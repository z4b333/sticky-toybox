// The note editor served to the phone.
//
// This is the screen the whole feature exists for: a real writing surface, with
// a formatting toolbar and a preview that shows what the e-paper will actually
// look like. Dictation needs no code of ours — the phone keyboard's microphone
// key works in the text area, and on iOS/Android with a downloaded language pack
// it runs on-device, which matters because this access point has no internet.
#pragma once
#include "lock_image.h"
#include "web_gz.h"
#include "clock_set.h"
#include "note_store.h"
#include "portal.h"

namespace nweb {

#ifdef TOYBOX_HOST

// Preview scaffolding: a phone picture "arrives" on the next loop.
inline const char* g_hostPic = nullptr;

class NoteServer {
 public:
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
  bool _received = false;
  int _bytes = 0, _ticks = 0;
  char _last[note::NAME_LEN + 1] = {};
};

#else

class NoteServer {
 public:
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
        tfs::remove(wallimg::PATH);
      else
        lockimg::remove();
      _portal.server().send(200, "text/plain", "ok");
    });
    _portal.on("/picture", HTTP_GET, [this] { sendPicturePage(); });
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
    return _portal.server().arg("to") == "wall" ? wallimg::PATH : lockimg::PATH;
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
      _picOk = (_picLen == tbimg::FILE_SIZE);
      if (!_picOk) tfs::remove(_picPath);
      // A fresh phone picture for the lock screen replaces a grey one taken
      // from a card .bmp: one picture, whichever way it last arrived.
      if (_picOk && strcmp(_picPath, lockimg::PATH) == 0) tfs::remove(lockimg::G2_PATH);
      if (_picOk) _picNew = _picPath;
    } else {
      if (_picFile) _picFile.close();
      tfs::remove(_picPath);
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
