// The note editor served to the phone.
//
// This is the screen the whole feature exists for: a real writing surface, with
// a formatting toolbar and a preview that shows what the e-paper will actually
// look like. Dictation needs no code of ours — the phone keyboard's microphone
// key works in the text area, and on iOS/Android with a downloaded language pack
// it runs on-device, which matters because this access point has no internet.
#pragma once
#include "lock_image.h"
#include "tools_ui.h"
#include "web_gz.h"
#include "clock_set.h"
#include "note_store.h"
#include "portal.h"

namespace nweb {

#ifdef TOYBOX_HOST

// Preview scaffolding: a phone picture "arrives" on the next loop.
inline const char* g_hostPic = nullptr;
inline const char* g_hostCard = nullptr;  // ...with this name kept on the card

class NoteServer {
 public:
  void setHost(ToolsHost* h) { (void)h; }
  // d44: the card copy of the last picture, once; "" when none was kept.
  const char* takeCardName() {
    const char* n = _cardNew ? _cardNew : "";
    _cardNew = nullptr;
    return n;
  }
  bool takeCardTouched() {
    const bool t = _cardTouched;
    _cardTouched = false;
    return t;
  }
  // d43: which picture file a phone just replaced, once; nullptr otherwise.
  const char* takePicture() {
    const char* p = _picNew;
    _picNew = nullptr;
    return p;
  }
  bool start() { return _portal.begin(); }
  bool startHome(Preferences& pr, const char* path) { return _portal.beginHome(pr, path); }
  bool home() const { return _portal.home(); }
  const char* homeUrl() const { return _portal.homeUrl(); }
  const char* ipUrl() const { return _portal.ipUrl(); }
  void stop() { _portal.end(); }
  // Preview scaffolding: a phone joins on the first poll and posts a note a
  // couple of polls later, which is the order it happens in.
  void loop() {
    if (g_hostPic) {
      _picNew = g_hostPic;
      g_hostPic = nullptr;
      _cardNew = g_hostCard;
      _cardTouched = g_hostCard != nullptr;
      g_hostCard = nullptr;
    }
    _ticks++;
    if (_ticks >= 1) _portal.hostSetClient(true);
    if (_ticks == 3) fakeResult("shopping", 214);
  }
  bool received() const { return _received; }
  const char* lastName() const { return _last; }
  int lastBytes() const { return _bytes; }
  void clearReceived() { _received = false; }
  const char* ssid() const { return _portal.ssid(); }
  const char* password() const { return _portal.password(); }
  const char* url() const { return _portal.url(); }
  String wifiPayload() const { return _portal.wifiPayload(); }
  bool hasClient() const { return _portal.hasClient(); }
  bool pictureStored() const { return lockimg::have(); }
  void fakeResult(const char* n, int b) {
    strncpy(_last, n, note::NAME_LEN);
    _bytes = b;
    _received = true;
  }

 private:
  portal::Portal _portal;
  const char* _picNew = nullptr;
  const char* _cardNew = nullptr;
  bool _cardTouched = false;
  bool _received = false;
  int _bytes = 0, _ticks = 0;
  char _last[note::NAME_LEN + 1] = {};
};

#else

class NoteServer {
 public:
  // d44: the card, for the copy of every phone picture kept in /wallpapers.
  void setHost(ToolsHost* h) { _host = h; }
  // The card copy of the last picture, once; "" when none was kept (no card).
  const char* takeCardName() {
    const char* n = _cardNew[0] ? _cardKept : "";
    _cardNew[0] = 0;
    return n;
  }
  // The card bus was taken and given back: the next paint must be full.
  bool takeCardTouched() {
    const bool t = _cardTouched;
    _cardTouched = false;
    return t;
  }
  bool start() {
    if (_portal.running()) return true;
    _received = false;
    if (!_portal.begin()) return false;

    _portal.serveIndex([this] { sendPage(); });
    routes();
    return true;
  }
  // On the home Wi-Fi (v2, as the Picker does): the page at toybox.local/write,
  // the phone keeping its own network. The access point stays the backup.
  bool startHome(Preferences& pr, const char* path) {
    _received = false;
    if (!_portal.beginHome(pr, path)) return false;
    _portal.on("/", HTTP_GET, [this] { sendPage(); });
    _portal.on(path, HTTP_GET, [this] { sendPage(); });
    routes();
    return true;
  }
  bool home() const { return _portal.home(); }
  const char* homeUrl() const { return _portal.homeUrl(); }
  const char* ipUrl() const { return _portal.ipUrl(); }

 private:
  void routes() {
    _portal.on("/notes", HTTP_GET, [this] { listNotes(); });
    _portal.on("/note", HTTP_GET, [this] { getNote(); });
    _portal.on("/save", HTTP_POST, [this] { saveNote(); });
    // The picture arrives as a multipart upload rather than a form field: it is
    // 48 KB of packed bits and full of zero bytes, and an Arduino String would
    // stop at the first one.
    _portal.server().on(
        "/pic", HTTP_POST, [this] { _portal.server().send(200, "text/plain", _picOk ? "ok" : "bad"); },
        [this] { receivePicture(); });
    _portal.on("/pic", HTTP_DELETE, [this] {
      // The lock screen may be holding its picture as either file -- the
      // phone's 1-bit or a card .bmp's grey -- so removing means both.
      if (_portal.server().arg("to") == "wall")
        wallimg::remove();  // both files (d47)
      else
        lockimg::remove();
      _portal.server().send(200, "text/plain", "ok");
    });
    _portal.on("/picture", HTTP_GET, [this] { sendPicturePage(); });
    // d44 (owner): every phone picture is also kept on the card, as a .bmp
    // in /wallpapers, under the name typed on the phone. The phone asks first
    // whether the name is taken, so it can ask before replacing.
    _portal.on("/cardhas", HTTP_GET, [this] { cardHas(); });
    _portal.server().on(
        "/cardpic", HTTP_POST,
        [this] { _portal.server().send(200, "text/plain", _cardOk ? "ok" : _cardNoCard ? "nocard" : "bad"); },
        [this] { receiveCard(); });
    _portal.on("/picstat", HTTP_GET, [this] {
      _portal.server().send(200, "text/plain", lockimg::have() ? "1" : "0");
    });
  }

 public:
  // d43 (owner): which picture file a phone just replaced, once. The tool
  // clears the card file's name the settings page remembers, so the page
  // stops showing that file as the one in use.
  const char* takePicture() {
    const char* p = _picNew;
    _picNew = nullptr;
    return p;
  }
  void stop() { _portal.end(); }
  void loop() { _portal.loop(); }

  bool received() const { return _received; }
  void clearReceived() { _received = false; }
  bool pictureStored() const { return lockimg::have(); }
  const char* lastName() const { return _last; }
  int lastBytes() const { return _bytes; }
  const char* ssid() const { return _portal.ssid(); }
  const char* password() const { return _portal.password(); }
  const char* url() const { return _portal.url(); }
  String wifiPayload() const { return _portal.wifiPayload(); }
  bool hasClient() const { return _portal.hasClient(); }

 private:
  void sendPage();
  void sendPicturePage();

  // Where a picture upload lands: the lock screen file, or the home screen's
  // wallpaper when the request says ?to=wall. Resolved once at the start of
  // the upload, because the arg is the same for every chunk and asking the
  // server again mid-stream buys nothing.
  const char* picPath() {
    // d45/d47 (owner): a 4-grey picture goes to the grey file -- the lock
    // screen's, or the wallpaper's beside its 1-bit one.
    const bool g2 = _portal.server().arg("g2") == "1";
    if (_portal.server().arg("to") == "wall") return g2 ? wallimg::G2_PATH : wallimg::PATH;
    return g2 ? lockimg::G2_PATH : lockimg::PATH;
  }
  static uint32_t picSize(const char* path) {
    return strcmp(path, lockimg::G2_PATH) == 0 || strcmp(path, wallimg::G2_PATH) == 0 ? tbg2::FILE_SIZE
                                                                                       : tbimg::FILE_SIZE;
  }

  // Streamed straight to the filesystem as it arrives. Buffering 48 KB in RAM
  // while WiFi is up is exactly the allocation this device cannot spare.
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
      // A half-arrived picture is worse than none: it would draw as a photo
      // that turns to noise partway down the panel.
      _picOk = (_picLen == picSize(_picPath));
      if (!_picOk) tfs::remove(_picPath);
      // One lock picture, whichever way it last arrived: a 1-bit one removes
      // the grey file and a grey one the 1-bit file.
      if (_picOk && strcmp(_picPath, lockimg::PATH) == 0) tfs::remove(lockimg::G2_PATH);
      if (_picOk && strcmp(_picPath, lockimg::G2_PATH) == 0) tfs::remove(lockimg::PATH);
      // A black-and-white wallpaper has no greys: the old grey copy goes. The
      // phone sends a grey one after its 1-bit one, never before.
      if (_picOk && strcmp(_picPath, wallimg::PATH) == 0) tfs::remove(wallimg::G2_PATH);
      // The grey wallpaper is the second half of one picture: the first half
      // already said a picture arrived.
      if (_picOk && strcmp(_picPath, wallimg::G2_PATH) != 0) _picNew = _picPath;
    } else {
      if (_picFile) _picFile.close();
      tfs::remove(_picPath);
    }
  }

  // A bare file name for /wallpapers: the phone sends "name.bmp".
  bool cardName(char* out, size_t n) {
    const String nm = _portal.server().arg("name");
    if (nm.length() < 5 || nm.length() >= n || !nm.endsWith(".bmp")) return false;
    strncpy(out, nm.c_str(), n - 1);
    out[n - 1] = 0;
    return true;
  }
  void cardHas() {
    char nm[CARD_NAME_MAX];
    if (!_host || !cardName(nm, sizeof(nm))) {
      _portal.server().send(400, "text/plain", "bad");
      return;
    }
    if (!_host->sdMgrOpen()) {
      _portal.server().send(200, "text/plain", "nocard");
      return;
    }
    char path[CARD_NAME_MAX + 16];
    snprintf(path, sizeof(path), "/wallpapers/%s", nm);
    const bool has = _host->sdMgrExists(path);
    _host->sdMgrClose();
    _cardTouched = true;
    _portal.server().send(200, "text/plain", has ? "1" : "0");
  }
  // Streamed through to the card as it arrives, the bus held for this one
  // upload and given back at its end.
  void receiveCard() {
    HTTPUpload& up = _portal.server().upload();
    if (up.status == UPLOAD_FILE_START) {
      _cardOk = _cardNoCard = _cardOpen = false;
      _cardLen = 0;
      _cardNew[0] = 0;
      if (!_host || !cardName(_cardNew, sizeof(_cardNew))) return;
      if (!_host->sdMgrOpen()) {
        _cardNoCard = true;
        _cardNew[0] = 0;
        return;
      }
      _cardTouched = true;
      _cardOpen = _host->sdMgrWriteOpen("wallpapers", _cardNew);
      if (!_cardOpen) _host->sdMgrClose();
    } else if (up.status == UPLOAD_FILE_WRITE) {
      if (_cardOpen && !_host->sdMgrWriteChunk(up.buf, up.currentSize)) {
        _host->sdMgrWriteClose(false);
        _host->sdMgrClose();
        _cardOpen = false;
      }
      _cardLen += up.currentSize;
    } else if (up.status == UPLOAD_FILE_END) {
      if (!_cardOpen) {
        _cardNew[0] = 0;
        return;
      }
      // The two sizes the phone makes: 1-bit (48,062) and 4-bit grey (192,118).
      const bool whole = _cardLen == 48062 || _cardLen == 192118;
      _cardOk = _host->sdMgrWriteClose(whole) && whole;
      _host->sdMgrClose();
      _cardOpen = false;
      if (_cardOk) strncpy(_cardKept, _cardNew, sizeof(_cardKept));
      else _cardNew[0] = 0;
    } else {
      if (_cardOpen) {
        _host->sdMgrWriteClose(false);
        _host->sdMgrClose();
      }
      _cardOpen = false;
      _cardNew[0] = 0;
    }
  }

  void listNotes() {
    note::Info infos[note::MAX_NOTES];
    const int n = note::list(infos, note::MAX_NOTES);
    String out = "[";
    for (int i = 0; i < n; i++) {
      if (i) out += ",";
      out += "\"";
      out += infos[i].name;
      out += "\"";
    }
    out += "]";
    _portal.server().send(200, "application/json", out);
  }

  void getNote() {
    WebServer& s = _portal.server();
    if (!s.hasArg("n")) return s.send(400, "text/plain", "");
    char clean[note::NAME_LEN + 1];
    note::sanitizeName(s.arg("n").c_str(), clean);
    String body;
    note::load(clean, body);
    s.send(200, "text/plain", body);
  }

  void saveNote() {
    WebServer& s = _portal.server();
    const String name = s.hasArg("name") ? s.arg("name") : String("note");
    const String data = s.hasArg("data") ? s.arg("data") : String();
    // The phone posts its local clock alongside the note. The device has no
    // network time and no way to ask the user, so this is the one moment it can
    // learn what time it is -- free, and exactly when someone is already here.
    if (s.hasArg("t")) clockset::apply(atoll(s.arg("t").c_str()));
    char clean[note::NAME_LEN + 1];
    note::sanitizeName(name.c_str(), clean);
    note::save(clean, data.c_str(), data.length());

    strncpy(_last, clean, note::NAME_LEN);
    _last[note::NAME_LEN] = 0;
    _bytes = (int)data.length();
    _received = true;
    s.send(200, "application/json", "{\"ok\":1}");
  }

  portal::Portal _portal;
  bool _received = false;
  bool _picOk = false;
  uint32_t _picLen = 0;
  const char* _picPath = lockimg::PATH;
  const char* _picNew = nullptr;
  File _picFile;
  static constexpr int CARD_NAME_MAX = 64;
  ToolsHost* _host = nullptr;
  bool _cardOk = false, _cardNoCard = false, _cardOpen = false, _cardTouched = false;
  uint32_t _cardLen = 0;
  char _cardNew[CARD_NAME_MAX] = {};   // set by a card save, cleared when taken
  char _cardKept[CARD_NAME_MAX] = {};  // what takeCardName hands out
  int _bytes = 0;
  char _last[note::NAME_LEN + 1] = {};
};

inline void NoteServer::sendPage() {
  _portal.server().sendHeader("Content-Encoding", "gzip");
  _portal.server().send_P(200, "text/html", (PGM_P)webgz::NOTE, webgz::NOTE_LEN);  // toybox-core/web/note.html
}

// The lock screen picture page.
//
// Everything that turns a photograph into something a one-bit panel can show
// happens here, in the phone's browser: it already decodes JPEG, PNG and the
// HEIC that iPhone photos actually are, and it can put the dithered result in
// front of you before it is sent. That last part is the whole argument. A badly
// chosen photograph becomes mud at one bit per pixel and there is no way to know
// but to look; doing this on the device would mean upload, refresh, squint,
// repeat, at 1.7 seconds a refresh.
//
// What leaves the phone is 48,000 bytes of packed bits in the panel's own
// convention, not a photograph.
inline void NoteServer::sendPicturePage() {
  _portal.server().sendHeader("Content-Encoding", "gzip");
  _portal.server().send_P(200, "text/html", (PGM_P)webgz::NOTE_PIC, webgz::NOTE_PIC_LEN);  // toybox-core/web/note_pic.html
}

#endif  // TOYBOX_HOST

}  // namespace nweb
