// The card, managed from a phone.
//
// Until now the only way to put a book on the card was to take the card out.
// This raises the same access point the notes and flashcards screens use, and
// serves a page that lists the card, uploads files onto it, and renames or
// deletes what is already there.
//
// The one thing that makes this different from every other pairing screen is
// the bus. The card shares the display's SPI lines, so while a transfer is
// running the panel cannot be touched at all. The claim is therefore lazy and
// batched: nothing is claimed while the phone is only pairing, the first file
// operation claims, and a couple of quiet seconds after the last one the
// session lets go and the screen catches up. A phone sending six books holds
// the bus once, not six times.
#pragma once
#include <new>
#include "cal_store.h"
#include "clock_set.h"
#include "lock_image.h"
#include "note_store.h"
#include "portal.h"
#include "tiny_fs.h"
#include "web_gz.h"
#include "tools_ui.h"

namespace fweb {

// How long the card sits idle before the session gives the bus back and the
// device screen redraws. Long enough that a phone queueing files back to back
// never loses the claim between them.
inline constexpr uint32_t IDLE_RELEASE_MS = 2000;

struct Counts {
  uint16_t added = 0, removed = 0, renamed = 0, pictures = 0;
  uint16_t notes = 0, events = 0;  // d77: the quick-add forms
  uint32_t bytes = 0;  // KB, so a card's worth still fits
};

// d77 (owner): the two small forms at the top of the phone page. Both land in
// flash, not on the card, so neither needs the bus. Shared by both builds so
// the harness runs the same code a phone's request does.
namespace quick {
// A note from a text box: named after its first line.
inline bool note(const char* text, char* nameOut) {
  char first[note::NAME_LEN + 1];
  int k = 0;
  const char* p = text;
  while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '#') p++;
  for (; *p && *p != '\n' && *p != '\r' && k < note::NAME_LEN; p++) first[k++] = *p;
  while (k > 0 && first[k - 1] == ' ') k--;
  first[k] = 0;
  note::sanitizeName(k ? first : "quick note", nameOut);
  if (!nameOut[0]) note::sanitizeName("quick note", nameOut);
  return note::save(nameOut, text, strlen(text));
}
// An event: title, "yyyy-mm-dd", "hh:mm" or "" for all day. Pops up on Home
// when it is due, as one made on the Sticky does by default. 0 ok, 1 bad
// input, 2 the calendar is full.
inline int event(const char* title, const char* date, const char* time) {
  int y = 0, m = 0, d = 0, hh = 0, mm = 0;
  if (!title || !title[0] || sscanf(date ? date : "", "%d-%d-%d", &y, &m, &d) != 3 || y < 2000 ||
      y > 2099 || m < 1 || m > 12 || d < 1 || d > cal::daysIn(y, m))
    return 1;
  const bool allDay = !time || !time[0];
  if (!allDay && (sscanf(time, "%d:%d", &hh, &mm) != 2 || hh < 0 || hh > 23 || mm < 0 || mm > 59))
    return 1;
  cal::Item it{};
  it.year = (uint16_t)y;
  it.month = (uint8_t)m;
  it.day = (uint8_t)d;
  it.hour = (uint8_t)hh;
  it.minute = (uint8_t)mm;
  it.allDay = allDay ? 1 : 0;
  it.popup = 1;
  strncpy(it.title, title, cal::TITLE - 1);
  it.title[cal::TITLE - 1] = 0;
  // 2.9 KB, borrowed for the request: not the web task's stack, and not
  // BSS held for a form used once in a while.
  cal::Store* st = (cal::Store*)malloc(sizeof(cal::Store));
  if (!st) return 2;
  new (st) cal::Store();
  cal::load(*st);
  const int r = !cal::add(*st, it) ? 2 : cal::save(*st) ? 0 : 2;
  free(st);
  return r;
}
}  // namespace quick

#ifdef TOYBOX_HOST

// Preview scaffolding: a phone joins on the first poll, then sends a book and
// deletes something, which is the order a real session tends to go in.
class FilesServer {
 public:
  bool start(ToolsHost& h, bool tryHome = false) {
    _host = &h;
    _counts = Counts{};
    _ticks = 0;
    _busy = false;
    _dirty = false;
    _homeFailed = false;
    if (tryHome && homenet::canJoin(h.prefs())) {
      if (_portal.beginHome(h.prefs(), "/")) return true;
      _homeFailed = true;
    }
    return _portal.begin();
  }
  void stop() {
    if (_busy && _host) _host->sdMgrClose();
    _busy = false;
    _portal.end();
  }
  void loop() {
    _ticks++;
    if (_ticks >= 1) _portal.hostSetClient(true);
    if (_ticks == 3) hostUpload("books", "ships-log.epub", 640000);
    if (_busy && _ticks >= 5) settle();
  }

  // The harness drives real host calls through these, so the fake card sees
  // exactly what a phone would have done to a real one.
  bool hostUpload(const char* dir, const char* name, uint32_t bytes) {
    if (!claim()) return false;
    if (!_host->sdMgrWriteOpen(dir, name)) return false;
    _host->sdMgrWriteChunk(nullptr, bytes);
    if (!_host->sdMgrWriteClose(true)) return false;
    _counts.added++;
    _counts.bytes += bytes / 1024;
    return true;
  }
  bool hostDelete(const char* path) {
    if (!claim()) return false;
    if (!_host->sdMgrDelete(path)) return false;
    _counts.removed++;
    return true;
  }
  bool hostRename(const char* path, const char* bare) {
    if (!claim()) return false;
    if (!_host->sdMgrRename(path, bare)) return false;
    _counts.renamed++;
    return true;
  }
  int hostList(ToolsHost::SdFile* out, int max) {
    if (!claim()) return -1;
    return _host->sdMgrList(out, max);
  }
  bool hostQuickNote(const char* text) {
    char nm[note::NAME_LEN + 1];
    if (!quick::note(text, nm)) return false;
    _counts.notes++;
    return true;
  }
  int hostQuickEvent(const char* t, const char* d, const char* tm) {
    const int r = quick::event(t, d, tm);
    if (r == 0) _counts.events++;
    return r;
  }

  bool holdingBus() const { return _busy; }
  bool dirty() const { return _dirty; }
  void clearDirty() { _dirty = false; }
  const Counts& counts() const { return _counts; }
  bool touched() const {
    return _counts.added || _counts.removed || _counts.renamed || _counts.pictures || _counts.notes ||
           _counts.events;
  }
  const char* ssid() const { return _portal.ssid(); }
  const char* password() const { return _portal.password(); }
  const char* url() const { return _portal.url(); }
  String wifiPayload() const { return _portal.wifiPayload(); }
  bool hasClient() const { return _portal.hasClient(); }
  bool home() const { return _portal.home(); }
  const char* homeUrl() const { return _portal.homeUrl(); }
  const char* ipUrl() const { return _portal.ipUrl(); }
  bool homeFailed() const { return _homeFailed; }

 private:
  bool claim() {
    if (_busy) return true;
    if (!_host || !_host->sdMgrOpen()) return false;
    _busy = true;
    return true;
  }
  void settle() {
    if (!_busy) return;
    _host->sdMgrClose();
    _busy = false;
    _dirty = true;
  }

  portal::Portal _portal;
  bool _homeFailed = false;
  ToolsHost* _host = nullptr;
  Counts _counts;
  int _ticks = 0;
  bool _busy = false, _dirty = false;
};

#else

class FilesServer {
 public:
  // d37 (owner): the home Wi-Fi first, as every phone page but setup's; the
  // Sticky's own access point when none is saved or it does not answer.
  bool start(ToolsHost& h, bool tryHome = false) {
    _host = &h;
    _counts = Counts{};
    _busy = false;
    _dirty = false;
    _homeFailed = false;
    if (_portal.running()) return true;
    bool up = false;
    if (tryHome && homenet::canJoin(h.prefs())) {
      up = _portal.beginHome(h.prefs(), "/");
      _homeFailed = !up;
    }
    if (!up && !_portal.begin()) return false;

    _portal.serveIndex([this] { sendPage(); });
    _portal.on("/ls", HTTP_GET, [this] { listFiles(); });
    _portal.on("/rm", HTTP_POST, [this] { removeFile(); });
    _portal.on("/mv", HTTP_POST, [this] { renameFile(); });
    // d77 (owner): New note / New event, the forms at the top of the page.
    _portal.on("/qnote", HTTP_POST, [this] { quickNote(); });
    _portal.on("/qevent", HTTP_POST, [this] { quickEvent(); });
    // Uploads arrive as multipart and are written straight through to the
    // card: a book is megabytes, and this device has kilobytes.
    _portal.server().on(
        "/up", HTTP_POST, [this] { _portal.server().send(200, "text/plain", _upOk ? "ok" : "bad"); },
        [this] { receiveFile(); });
    // d52 (owner): Files is the one place pictures come in. A picture saved to
    // /wallpapers can also be set: the page sends the device's own copy here
    // (1-bit, or the 4-grey file), named after the card file it came with.
    _portal.server().on(
        "/pic", HTTP_POST, [this] { _portal.server().send(200, "text/plain", _picOk ? "ok" : "bad"); },
        [this] { receivePicture(); });
    return true;
  }

  void stop() {
    if (_busy) {
      _host->sdMgrClose();
      _busy = false;
    }
    _portal.end();
  }

  void loop() {
    _portal.loop();
    // Quiet for long enough? Give the bus back so the panel can speak again.
    if (_busy && millis() - _lastOp > IDLE_RELEASE_MS) {
      _host->sdMgrClose();
      _busy = false;
      _dirty = true;
    }
  }

  bool holdingBus() const { return _busy; }
  bool dirty() const { return _dirty; }
  void clearDirty() { _dirty = false; }
  const Counts& counts() const { return _counts; }
  bool touched() const {
    return _counts.added || _counts.removed || _counts.renamed || _counts.pictures || _counts.notes ||
           _counts.events;
  }
  const char* ssid() const { return _portal.ssid(); }
  const char* password() const { return _portal.password(); }
  const char* url() const { return _portal.url(); }
  String wifiPayload() const { return _portal.wifiPayload(); }
  bool hasClient() const { return _portal.hasClient(); }
  bool home() const { return _portal.home(); }
  const char* homeUrl() const { return _portal.homeUrl(); }
  const char* ipUrl() const { return _portal.ipUrl(); }
  bool homeFailed() const { return _homeFailed; }

 private:
  // Every handler goes through this: the bus is taken on demand and the idle
  // clock restarted, so a burst of requests is one claim.
  bool claim() {
    _lastOp = millis();
    if (_busy) return true;
    if (!_host->sdMgrOpen()) return false;
    _busy = true;
    return true;
  }

  void quickNote() {
    WebServer& s = _portal.server();
    if (s.hasArg("t")) clockset::apply(atoll(s.arg("t").c_str()));
    const String text = s.arg("data");
    if (!text.length()) return s.send(400, "text/plain", "empty");
    char nm[note::NAME_LEN + 1];
    if (!quick::note(text.c_str(), nm)) return s.send(500, "text/plain", "full");
    _counts.notes++;
    if (!_busy) _dirty = true;  // with the card held, its release repaints
    s.send(200, "text/plain", nm);
  }
  void quickEvent() {
    WebServer& s = _portal.server();
    if (s.hasArg("t")) clockset::apply(atoll(s.arg("t").c_str()));
    const int r = quick::event(s.arg("title").c_str(), s.arg("date").c_str(), s.arg("time").c_str());
    if (r == 0) {
      _counts.events++;
      if (!_busy) _dirty = true;
    }
    s.send(r == 0 ? 200 : 400, "text/plain", r == 0 ? "ok" : r == 1 ? "bad" : "full");
  }

  static void appendEscaped(String& out, const char* s) {
    for (const char* p = s; *p; p++) {
      if (*p == '"' || *p == '\\') out += '\\';
      out += *p;
    }
  }

  // Forty is plenty for a shelf and keeps the JSON -- built in RAM, while
  // WiFi is up -- to a few kilobytes.
  static constexpr int LIST_MAX = 40;

  void listFiles() {
    WebServer& s = _portal.server();
    if (!claim()) {
      // Not just "no card". Claiming needs the SD library to mount, which
      // needs heap, and this page runs with a softAP and a web server already
      // holding a good deal of it -- so a card that is plainly in the slot can
      // still fail to open. The numbers say which it was.
      char why[96];
      snprintf(why, sizeof(why), "{\"card\":0,\"free\":%lu,\"big\":%lu}",
               (unsigned long)(_host->heapFree() / 1024),
               (unsigned long)(_host->heapLargest() / 1024));
      return s.send(503, "application/json", why);
    }
    // d52 (owner): ?dir=/books lists one folder (the phone's folder view);
    // with none, the first LIST_MAX across all of them. Every reply carries
    // each folder's count, so the folder chips are right however long a
    // folder is.
    static ToolsHost::SdFile files[LIST_MAX];
    const String dir = s.arg("dir");
    const int n = dir.length() ? _host->sdMgrListIn(dir.c_str(), files, LIST_MAX)
                               : _host->sdMgrList(files, LIST_MAX);
    String out;
    out.reserve(2048);  // one allocation rather than a dozen reallocs
    out = "{\"card\":1,\"freeMb\":";
    out += _host->sdMgrFreeMb();
    out += ",\"max\":";
    out += LIST_MAX;
    out += ",\"dirs\":[";
    static const char* const kDirs[] = {"/books", "/wallpapers", "/fonts", "/decks", "/notes", "/recipes", "/"};
    for (size_t i = 0; i < sizeof(kDirs) / sizeof(kDirs[0]); i++) {
      if (i) out += ',';
      out += "{\"d\":\"";
      out += kDirs[i];
      out += "\",\"n\":";
      out += _host->sdMgrCount(kDirs[i]);
      out += '}';
    }
    out += "],\"files\":[";
    for (int i = 0; i < (n < 0 ? 0 : n); i++) {
      if (i) out += ',';
      out += "{\"p\":\"";
      appendEscaped(out, files[i].path);
      out += "\",\"s\":";
      out += files[i].size;
      out += '}';
    }
    out += "]}";
    s.send(200, "application/json", out);
  }

  void removeFile() {
    WebServer& s = _portal.server();
    if (!s.hasArg("p") || !claim()) return s.send(400, "text/plain", "no");
    const bool ok = _host->sdMgrDelete(s.arg("p").c_str());
    if (ok) _counts.removed++;
    s.send(ok ? 200 : 400, "text/plain", ok ? "ok" : "no");
  }

  void renameFile() {
    WebServer& s = _portal.server();
    if (!s.hasArg("p") || !s.hasArg("to") || !claim()) return s.send(400, "text/plain", "no");
    const bool ok = _host->sdMgrRename(s.arg("p").c_str(), s.arg("to").c_str());
    if (ok) _counts.renamed++;
    s.send(ok ? 200 : 400, "text/plain", ok ? "ok" : "no");
  }

  void receiveFile() {
    HTTPUpload& up = _portal.server().upload();
    WebServer& s = _portal.server();
    if (up.status == UPLOAD_FILE_START) {
      _upOk = false;
      _upBytes = 0;
      _upOpen = false;
      if (!claim()) return;
      const String dir = s.hasArg("dir") ? s.arg("dir") : String("books");
      // The phone names the file; the device names the folder. That is the
      // whole of the path safety: a name with a slash in it is refused
      // downstairs rather than pasted into a path here.
      _upOpen = _host->sdMgrWriteOpen(dir.c_str(), up.filename.c_str());
    } else if (up.status == UPLOAD_FILE_WRITE) {
      _lastOp = millis();
      if (_upOpen && !_host->sdMgrWriteChunk(up.buf, up.currentSize)) _upOpen = false;
      _upBytes += up.currentSize;
    } else if (up.status == UPLOAD_FILE_END) {
      if (_upOpen) {
        _upOk = _host->sdMgrWriteClose(true);
        if (_upOk) {
          _counts.added++;
          _counts.bytes += _upBytes / 1024;
        }
      }
      _upOpen = false;
      _lastOp = millis();
    } else {
      // Aborted: throw the part away rather than leave a book that ends
      // halfway through chapter four.
      if (_upOpen) _host->sdMgrWriteClose(false);
      _upOpen = false;
      _upOk = false;
    }
  }

  // Which of the device's picture files this upload is, from the query:
  // to=wall for the home wallpaper, g2=1 for the 4-grey file.
  const char* picPath() {
    const bool g2 = _portal.server().arg("g2") == "1";
    if (_portal.server().arg("to") == "wall") return g2 ? wallimg::G2_PATH : wallimg::PATH;
    return g2 ? lockimg::G2_PATH : lockimg::PATH;
  }
  static uint32_t picSize(const char* path) {
    return strcmp(path, lockimg::G2_PATH) == 0 || strcmp(path, wallimg::G2_PATH) == 0 ? tbg2::FILE_SIZE
                                                                                       : tbimg::FILE_SIZE;
  }
  // Internal flash, not the card: no bus claim.
  void receivePicture() {
    HTTPUpload& up = _portal.server().upload();
    if (up.status == UPLOAD_FILE_START) {
      _picOk = false;
      _picLen = 0;
      _picPath = picPath();
      tfs::begin();
      _picFile = LittleFS.open(_picPath, "w");
    } else if (up.status == UPLOAD_FILE_WRITE) {
      if (_picFile) {
        _picFile.write(up.buf, up.currentSize);
        _picLen += up.currentSize;
      }
    } else if (up.status == UPLOAD_FILE_END) {
      if (_picFile) _picFile.close();
      // Half a picture would draw as a photo that turns to noise partway down.
      _picOk = _picLen == picSize(_picPath);
      if (!_picOk) {
        tfs::remove(_picPath);
        return;
      }
      // One lock picture, whichever way it last arrived; a black-and-white
      // wallpaper leaves no grey copy (the page sends the grey one after).
      const bool wall = strcmp(_picPath, wallimg::PATH) == 0 || strcmp(_picPath, wallimg::G2_PATH) == 0;
      if (strcmp(_picPath, lockimg::PATH) == 0) tfs::remove(lockimg::G2_PATH);
      if (strcmp(_picPath, lockimg::G2_PATH) == 0) tfs::remove(lockimg::PATH);
      if (strcmp(_picPath, wallimg::PATH) == 0) tfs::remove(wallimg::G2_PATH);
      // Settings ticks the card file this picture is, or says "sent from the
      // phone" when none was kept.
      if (strcmp(_picPath, wallimg::G2_PATH) != 0) {
        const char* key = wall ? "wp_src" : "lk_src";
        const String nm = _portal.server().arg("name");
        if (nm.length() && nm.length() < 40) _host->prefs().putString(key, nm.c_str());
        else _host->prefs().remove(key);
      }
      _counts.pictures++;
    } else {
      if (_picFile) _picFile.close();
      tfs::remove(_picPath);
    }
  }

  void sendPage();

  portal::Portal _portal;
  bool _picOk = false;
  uint32_t _picLen = 0;
  const char* _picPath = lockimg::PATH;
  File _picFile;
  bool _homeFailed = false;
  ToolsHost* _host = nullptr;
  Counts _counts;
  uint32_t _lastOp = 0, _upBytes = 0;
  bool _busy = false, _dirty = false, _upOk = false, _upOpen = false;
};

inline void FilesServer::sendPage() {
  _portal.server().sendHeader("Content-Encoding", "gzip");
  _portal.server().send_P(200, "text/html", (PGM_P)webgz::FILES, webgz::FILES_LEN);  // toybox-core/web/files.html
}

#endif

}  // namespace fweb
