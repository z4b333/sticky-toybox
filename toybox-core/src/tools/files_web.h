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
#include "portal.h"
#include "web_gz.h"
#include "tools_ui.h"

namespace fweb {

// How long the card sits idle before the session gives the bus back and the
// device screen redraws. Long enough that a phone queueing files back to back
// never loses the claim between them.
inline constexpr uint32_t IDLE_RELEASE_MS = 2000;

struct Counts {
  uint16_t added = 0, removed = 0, renamed = 0;
  uint32_t bytes = 0;  // KB, so a card's worth still fits
};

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
    if (tryHome && homenet::haveWifi(h.prefs())) {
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

  bool holdingBus() const { return _busy; }
  bool dirty() const { return _dirty; }
  void clearDirty() { _dirty = false; }
  const Counts& counts() const { return _counts; }
  bool touched() const { return _counts.added || _counts.removed || _counts.renamed; }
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
    if (tryHome && homenet::haveWifi(h.prefs())) {
      up = _portal.beginHome(h.prefs(), "/");
      _homeFailed = !up;
    }
    if (!up && !_portal.begin()) return false;

    _portal.serveIndex([this] { sendPage(); });
    _portal.on("/ls", HTTP_GET, [this] { listFiles(); });
    _portal.on("/rm", HTTP_POST, [this] { removeFile(); });
    _portal.on("/mv", HTTP_POST, [this] { renameFile(); });
    // Uploads arrive as multipart and are written straight through to the
    // card: a book is megabytes, and this device has kilobytes.
    _portal.server().on(
        "/up", HTTP_POST, [this] { _portal.server().send(200, "text/plain", _upOk ? "ok" : "bad"); },
        [this] { receiveFile(); });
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
  bool touched() const { return _counts.added || _counts.removed || _counts.renamed; }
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
    static ToolsHost::SdFile files[LIST_MAX];
    const int n = _host->sdMgrList(files, LIST_MAX);
    String out;
    out.reserve(2048);  // one allocation rather than a dozen reallocs
    out = "{\"card\":1,\"freeMb\":";
    out += _host->sdMgrFreeMb();
    out += ",\"files\":[";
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

  void sendPage();

  portal::Portal _portal;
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
