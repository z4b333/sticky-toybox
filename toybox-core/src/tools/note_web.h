// The note editor served to the phone.
//
// This is the screen the whole feature exists for: a real writing surface, with
// a formatting toolbar and a preview that shows what the e-paper will actually
// look like. Dictation needs no code of ours — the phone keyboard's microphone
// key works in the text area, and on iOS/Android with a downloaded language pack
// it runs on-device, which matters because this access point has no internet.
#pragma once
#include "web_gz.h"
#include "clock_set.h"
#include "note_store.h"
#include "portal.h"

namespace nweb {

#ifdef TOYBOX_HOST

class NoteServer {
 public:
  bool start() { return _portal.begin(); }
  bool startHome(Preferences& pr, const char* path) { return _portal.beginHome(pr, path); }
  bool home() const { return _portal.home(); }
  const char* homeUrl() const { return _portal.homeUrl(); }
  const char* ipUrl() const { return _portal.ipUrl(); }
  void stop() { _portal.end(); }
  // Preview scaffolding: a phone joins on the first poll and posts a note a
  // couple of polls later, which is the order it happens in.
  void loop() {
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
  void fakeResult(const char* n, int b, bool pin = false) {
    strncpy(_last, n, note::NAME_LEN);
    _bytes = b;
    _pin = pin;
    _received = true;
  }
  bool lastPin() const { return _pin; }
  void setEdit(const char* n) { strncpy(_edit, n ? n : "", note::NAME_LEN); _edit[note::NAME_LEN] = 0; }
  const char* editName() const { return _edit; }
  void hostNoAutoNote() { _ticks = -1000000; }

 private:
  portal::Portal _portal;
  bool _pin = false;
  char _edit[note::NAME_LEN + 1] = {};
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
    // d77 (owner): "Edit on phone" from the Sticky's list -- the page opens
    // with that note already chosen.
    _portal.on("/edit", HTTP_GET, [this] { _portal.server().send(200, "text/plain", _edit); });
  }

 public:
  void stop() { _portal.end(); }
  void loop() { _portal.loop(); }

  bool received() const { return _received; }
  void clearReceived() { _received = false; }
  const char* lastName() const { return _last; }
  int lastBytes() const { return _bytes; }
  bool lastPin() const { return _pin; }  // d77: "Pin on the Sticky" was ticked
  void setEdit(const char* n) { strncpy(_edit, n ? n : "", note::NAME_LEN); _edit[note::NAME_LEN] = 0; }
  const char* editName() const { return _edit; }
  const char* ssid() const { return _portal.ssid(); }
  const char* password() const { return _portal.password(); }
  const char* url() const { return _portal.url(); }
  String wifiPayload() const { return _portal.wifiPayload(); }
  bool hasClient() const { return _portal.hasClient(); }

 private:
  void sendPage();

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
    _pin = s.hasArg("pin") && s.arg("pin") == "1";
    _received = true;
    s.send(200, "application/json", "{\"ok\":1}");
  }

  portal::Portal _portal;
  bool _received = false, _pin = false;
  int _bytes = 0;
  char _last[note::NAME_LEN + 1] = {};
  char _edit[note::NAME_LEN + 1] = {};
};

inline void NoteServer::sendPage() {
  _portal.server().sendHeader("Content-Encoding", "gzip");
  _portal.server().send_P(200, "text/html", (PGM_P)webgz::NOTE, webgz::NOTE_LEN);  // toybox-core/web/note.html
}

#endif  // TOYBOX_HOST

}  // namespace nweb
