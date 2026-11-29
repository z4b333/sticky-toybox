// The clock, set from a phone.
//
// Until now the only way to set this device's clock was to send it a note: the
// notes page posts the phone's local time alongside the note, and the firmware
// takes it. That works, and nobody could be expected to guess it. This is the
// same handover with nothing else attached — the phone opens the page and the
// page sends the time by itself, so the whole interaction is "scan this".
//
// The page still offers a button, for the second time and the times after
// that: a phone that crossed a timezone is the one case where somebody knows
// the device is wrong and wants to say so.
#pragma once
#include "clock_set.h"
#include "web_gz.h"
#include "home_net.h"
#include "kosync.h"
#include "portal.h"
#include "tools_ui.h"
#include "weather.h"

namespace cweb {

// d59 (owner): one phone page, showing only what it was opened for. The
// device's own screen says which; the page asks /i and shows those cards.
enum : uint8_t { M_WIFI = 0, M_CLOCK, M_PLACE, M_SYNC, M_ALL };
inline const char* modeName(uint8_t m) {
  static const char* k[] = {"wifi", "clock", "place", "sync", "all"};
  return m <= M_ALL ? k[m] : "wifi";
}

// The page's "Your Sticky" card (v2, kit "PhoneHub"): what the device is
// running, its battery and its font, and the home Wi-Fi it knows. Built by the
// settings page before the portal starts, served at /i as JSON.
inline void infoJson(char* out, size_t n, const char* fw, int battery, const char* font,
                     const char* wifi) {
  auto clean = [](const char* in, char* o, size_t m) {
    size_t k = 0;
    for (const char* q = in ? in : ""; *q && k + 2 < m; q++) {
      if (*q == '"' || *q == '\\') o[k++] = '\\';
      if ((unsigned char)*q >= 0x20) o[k++] = *q;
    }
    o[k] = 0;
  };
  char a[48], b[48], c[72];
  clean(fw, a, sizeof(a));
  clean(font, b, sizeof(b));
  clean(wifi, c, sizeof(c));
  snprintf(out, n, "{\"fw\":\"%s\",\"bat\":%d,\"font\":\"%s\",\"wifi\":\"%s\"}", a, battery, b, c);
}

#ifdef TOYBOX_HOST

// Preview scaffolding, in the order a real session goes in: the phone joins on
// the first poll and its page sends the time a couple of polls later.
class ClockServer {
 public:
  bool start(Preferences& prefs, bool tryHome = false, uint8_t mode = M_WIFI) {
    _prefs = &prefs;
    _mode = mode;
    _ticks = 0;
    _set = false;
    _refused = false;
    _wifiSaved = false;
    _placeSaved = false;
    _acctSaved = false;
    _homeFailed = false;
    if (tryHome && homenet::haveWifi(prefs)) {
      if (_portal.beginHome(prefs, "/")) return true;
      _homeFailed = true;
    }
    return _portal.begin();
  }
  void setInfo(const char* fw, int battery, const char* font, const char* wifi) {
    infoJson(_info, sizeof(_info), fw, battery, font, wifi);
  }
  const char* hostInfo() const { return _info; }
  void stop() { _portal.end(); }
  void loop() {
    _ticks++;
    if (_ticks >= 1) _portal.hostSetClient(true);
    if (_ticks == 3) hostSendTime(1787305260000LL, "STD-7");  // 21 Aug 2026, 09:41 in Bangkok
  }
  // The harness posts through the same door a phone would, including the door
  // slamming: a hook that says no leaves the page refused, never set.
  void hostSendTime(int64_t localEpochMs, const char* tz = nullptr) {
    if (tz && _prefs) homenet::saveTz(*_prefs, tz);
    if (clockset::apply(localEpochMs))
      _set = true;
    else
      _refused = true;
  }
  // The page's home-Wi-Fi form, through the same rules the device applies.
  bool hostSendWifi(const char* ssid, const char* pass, int slot = 0) {
    const bool ok = _prefs && homenet::saveWifi(*_prefs, ssid, pass, slot);
    if (ok) _wifiSaved = true;
    return ok;
  }
  bool hostSendPlace(const char* city) {
    const bool ok = _prefs && wx::saveCity(*_prefs, city);
    if (ok) _placeSaved = true;
    return ok;
  }
  bool hostSendAccount(const char* server, const char* user, const char* pass) {
    const bool ok = _prefs && kosync::saveAccount(*_prefs, server, user, pass);
    if (ok) _acctSaved = true;
    return ok;
  }
  uint8_t mode() const { return _mode; }
  bool wasSet() const { return _set; }
  bool wasRefused() const { return _refused; }
  bool wifiSaved() const { return _wifiSaved; }
  bool placeSaved() const { return _placeSaved; }
  bool accountSaved() const { return _acctSaved; }
  bool hasClient() const { return _portal.hasClient(); }
  bool home() const { return _portal.home(); }
  const char* homeUrl() const { return _portal.homeUrl(); }
  const char* ipUrl() const { return _portal.ipUrl(); }
  bool homeFailed() const { return _homeFailed; }
  const char* ssid() const { return _portal.ssid(); }
  const char* password() const { return _portal.password(); }
  const char* url() const { return _portal.url(); }
  String wifiPayload() const { return _portal.wifiPayload(); }

 private:
  portal::Portal _portal;
  bool _homeFailed = false;
  Preferences* _prefs = nullptr;
  bool _set = false, _refused = false, _wifiSaved = false, _placeSaved = false, _acctSaved = false;
  uint8_t _mode = M_WIFI;
  int _ticks = 0;
  char _info[256] = "{}";
};

#else

class ClockServer {
 public:
  // d37 (owner): from Settings, the home Wi-Fi first; setup's phone step
  // keeps the Sticky's own access point (there may be no home Wi-Fi yet).
  bool start(Preferences& prefs, bool tryHome = false, uint8_t mode = M_WIFI) {
    if (_portal.running()) return true;
    _prefs = &prefs;
    _mode = mode;
    _set = false;
    _refused = false;
    _wifiSaved = false;
    _placeSaved = false;
    _acctSaved = false;
    _homeFailed = false;
    bool up = false;
    if (tryHome && homenet::haveWifi(prefs)) {
      up = _portal.beginHome(prefs, "/");
      _homeFailed = !up;
    }
    if (!up && !_portal.begin()) return false;
    _portal.serveIndex([this] { sendPage(); });
    _portal.on("/t", HTTP_POST, [this] { takeTime(); });
    _portal.on("/w", HTTP_POST, [this] { takeWifi(); });
    _portal.on("/k", HTTP_POST, [this] { takeAccount(); });
    _portal.on("/l", HTTP_POST, [this] { takePlace(); });
    _portal.on("/s", HTTP_GET, [this] { sendScan(); });
    _portal.on("/i", HTTP_GET, [this] { sendInfo(); });
    // The networks around, for the page's pick list: the station half of the
    // radio scans while the access point keeps serving. Started now, so the
    // list is usually ready by the time the page asks.
    if (_mode == M_WIFI || _mode == M_ALL) {  // only a page with Wi-Fi forms wants the list
      if (!_portal.home()) WiFi.mode(WIFI_AP_STA);  // on the home Wi-Fi the station is up already
      WiFi.scanNetworks(true);
    }
    return true;
  }
  void stop() { _portal.end(); }
  void loop() { _portal.loop(); }
  void setInfo(const char* fw, int battery, const char* font, const char* wifi) {
    infoJson(_info, sizeof(_info), fw, battery, font, wifi);
  }
  bool wasSet() const { return _set; }
  // The phone sent, the firmware could not keep it. Its own state, because a
  // page that shows "waiting for the phone" after a refusal sends somebody
  // back to scan a QR code that was never the problem.
  bool wasRefused() const { return _refused; }
  bool wifiSaved() const { return _wifiSaved; }
  bool placeSaved() const { return _placeSaved; }
  bool accountSaved() const { return _acctSaved; }
  uint8_t mode() const { return _mode; }
  bool hasClient() const { return _portal.hasClient(); }
  bool home() const { return _portal.home(); }
  const char* homeUrl() const { return _portal.homeUrl(); }
  const char* ipUrl() const { return _portal.ipUrl(); }
  bool homeFailed() const { return _homeFailed; }
  const char* ssid() const { return _portal.ssid(); }
  const char* password() const { return _portal.password(); }
  const char* url() const { return _portal.url(); }
  String wifiPayload() const { return _portal.wifiPayload(); }

 private:
  // The device's details, and which cards this page is for.
  void sendInfo() {
    String j = _info;
    if (j.length() > 1 && j[j.length() - 1] == '}') {
      j.remove(j.length() - 1);
      j += j.length() > 1 ? ",\"m\":\"" : "\"m\":\"";
      j += modeName(_mode);
      j += "\"}";
    }
    _portal.server().send(200, "application/json", j);
  }

  void takeTime() {
    WebServer& s = _portal.server();
    // The zone rides along with the time: the phone is the only thing here
    // that knows it, and the internet clock (home_net.h) cannot work without.
    if (s.hasArg("z") && _prefs) homenet::saveTz(*_prefs, s.arg("z").c_str());
    // atoll rather than toInt(): the number is milliseconds since 1970 and
    // overflowed a 32-bit int in 1970 + 24 days.
    if (s.hasArg("t")) {
      if (clockset::apply(atoll(s.arg("t").c_str()))) {
        _set = true;
        _refused = false;
      } else {
        _refused = true;
      }
    }
    s.send(200, "application/json", _set ? "{\"ok\":1}" : "{\"ok\":0}");
  }

  // The home network, for the device to fetch the time (and, later, sync)
  // on its own. Kept until replaced; the device never shows the password.
  void takeWifi() {
    WebServer& s = _portal.server();
    const int slot = s.hasArg("b") && s.arg("b") == "1" ? 1 : 0;  // the backup
    const bool ok = _prefs && s.hasArg("s") &&
                    homenet::saveWifi(*_prefs, s.arg("s").c_str(),
                                      s.hasArg("p") ? s.arg("p").c_str() : "", slot);
    if (ok) _wifiSaved = true;
    s.send(200, "application/json", ok ? "{\"ok\":1}" : "{\"ok\":0}");
  }

  // Climate's weather place (C5): a name, looked up on the first fetch.
  void takePlace() {
    WebServer& s = _portal.server();
    const bool ok = _prefs && s.hasArg("c") && wx::saveCity(*_prefs, s.arg("c").c_str());
    if (ok) _placeSaved = true;
    s.send(200, "application/json", ok ? "{\"ok\":1}" : "{\"ok\":0}");
  }

  // The KOReader sync account. The password is hashed on arrival
  // (kosync::saveAccount) and never stored or sent anywhere as typed.
  void takeAccount() {
    WebServer& s = _portal.server();
    const bool ok = _prefs && s.hasArg("u") && s.hasArg("p") &&
                    kosync::saveAccount(*_prefs, s.hasArg("s") ? s.arg("s").c_str() : "",
                                        s.arg("u").c_str(), s.arg("p").c_str());
    if (ok) _acctSaved = true;
    s.send(200, "application/json", ok ? "{\"ok\":1}" : "{\"ok\":0}");
  }

  // The scan as JSON: {"busy":1} while it runs, else the networks heard,
  // strongest first, one row per name (a mesh repeats its name on every
  // node), hidden ones left out. Only 2.4 GHz is ever heard: the ESP32-S3's
  // radio has no 5 GHz band, so the list is also the list it can join.
  // GET /s?r=1 asks for a fresh scan.
  void sendScan() {
    WebServer& s = _portal.server();
    const int16_t n = WiFi.scanComplete();
    if (s.hasArg("r") || n == WIFI_SCAN_FAILED) {
      if (n != WIFI_SCAN_RUNNING) {
        WiFi.scanDelete();
        WiFi.scanNetworks(true);
      }
      s.send(200, "application/json", "{\"busy\":1}");
      return;
    }
    if (n == WIFI_SCAN_RUNNING) {
      s.send(200, "application/json", "{\"busy\":1}");
      return;
    }
    // Strongest first: an index sort over at most the first 40 heard.
    int idx[40], m = 0;
    for (int i = 0; i < n && m < 40; i++) {
      const String id = WiFi.SSID(i);
      if (!id.length()) continue;
      int same = -1;
      for (int k = 0; k < m && same < 0; k++)
        if (WiFi.SSID(idx[k]) == id) same = k;
      if (same >= 0) {  // the same name again: keep whichever node is louder
        if (WiFi.RSSI(i) > WiFi.RSSI(idx[same])) idx[same] = i;
        continue;
      }
      idx[m++] = i;
    }
    for (int a = 1; a < m; a++)
      for (int b = a; b > 0 && WiFi.RSSI(idx[b]) > WiFi.RSSI(idx[b - 1]); b--) {
        const int t = idx[b];
        idx[b] = idx[b - 1];
        idx[b - 1] = t;
      }
    String j = "{\"nets\":[";
    for (int k = 0; k < m && k < 20; k++) {
      if (k) j += ",";
      j += "{\"s\":\"";
      const String id = WiFi.SSID(idx[k]);
      for (size_t c = 0; c < id.length(); c++) {
        const char ch = id[c];
        if (ch == '"' || ch == '\\') j += '\\';
        if ((unsigned char)ch >= 0x20) j += ch;
      }
      j += "\",\"r\":";
      j += (int)WiFi.RSSI(idx[k]);
      j += ",\"l\":";
      j += WiFi.encryptionType(idx[k]) == WIFI_AUTH_OPEN ? "0}" : "1}";
    }
    j += "]}";
    s.send(200, "application/json", j);
  }

  void sendPage();

  portal::Portal _portal;
  bool _homeFailed = false;
  Preferences* _prefs = nullptr;
  bool _set = false, _refused = false, _wifiSaved = false, _placeSaved = false, _acctSaved = false;
  uint8_t _mode = M_WIFI;
  char _info[256] = "{}";
};

// The phone's page. It sends on load and says what it sent, because the device
// screen cannot be watched and typed on at the same time -- the phone is the
// half of this the person is looking at.
inline void ClockServer::sendPage() {
  _portal.server().sendHeader("Content-Encoding", "gzip");
  _portal.server().send_P(200, "text/html", (PGM_P)webgz::CLOCK, webgz::CLOCK_LEN);  // toybox-core/web/clock.html
}

#endif

}  // namespace cweb
