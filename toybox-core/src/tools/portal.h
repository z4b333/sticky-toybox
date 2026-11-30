// Phone pairing plumbing, shared by every tool that needs a phone.
//
// The device raises its own access point and serves a captive portal, so there
// are no credentials to type on an e-paper keyboard, it works away from home,
// and the phone camera can join straight from a `WIFI:` QR (iOS 11+/Android
// 10+). The captive DNS answers every lookup with our own address, which makes
// the phone pop the page open by itself — so the user only ever scans one thing.
//
// A tool calls begin(), registers its routes, and pumps loop(). Only one tool is
// open at a time, so a single instance is enough. The AP lives only while that
// screen is open and the password is regenerated every session.
#pragma once
#include "lan_web.h"
#include <Arduino.h>

#ifndef TOYBOX_HOST
#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_random.h>
#endif

namespace portal {

#ifdef TOYBOX_HOST

// Host preview stub: pretends an AP is up so the screens can be rendered.
class Portal {
 public:
  bool begin() {
    strcpy(_ssid, "TOYBOX-4F2A");
    strcpy(_pass, "58204617");
    _running = true;
    return true;
  }
  bool beginHome(Preferences& p, const char* path) {
    if (!lanweb::join(p)) return false;
    _running = _home = true;
    snprintf(_homeUrl, sizeof(_homeUrl), "http://toybox.local%s", path);
    lanweb::ipUrl(path, _ipUrl, sizeof(_ipUrl));
    return true;
  }
  bool home() const { return _home; }
  const char* homeUrl() const { return _homeUrl; }
  const char* ipUrl() const { return _ipUrl; }
  void end() {
    if (_home) lanweb::leave();
    _running = _home = false;
    _fakeClient = false;
  }
  void loop() {}
  bool running() const { return _running; }
  bool hasClient() const { return _fakeClient && !_home; }  // as the real one: no AP, no count
  void hostSetClient(bool on) { _fakeClient = on; }
  const char* ssid() const { return _ssid; }
  const char* password() const { return _pass; }
  const char* url() const { return "http://192.168.4.1"; }
  String wifiPayload() const {
    return String("WIFI:T:WPA;S:") + _ssid + ";P:" + _pass + ";;";
  }

 private:
  bool _running = false, _fakeClient = false;
  char _ssid[20] = {}, _pass[12] = {};
  bool _home = false;
  char _homeUrl[40] = {}, _ipUrl[40] = {};
};

#else

class Portal {
 public:
  using Handler = std::function<void()>;

  ~Portal() { end(); }

  bool begin() {
    if (_running) return true;

    // The captive-portal DNS server is built only once WiFi is up, and torn
    // down before it goes away again. It owns an AsyncUDP, whose destructor
    // reaches into lwIP; destroying one that was never started asserts inside
    // FreeRTOS on a mutex that does not exist. Every tool with a pairing screen
    // owns a portal, so as a member by value this crashed on the way back to
    // the hub from Notes, Flashcards or the picker unless you had happened to
    // use the phone first.
    if (!_dns) _dns = new DNSServer();
    if (!_dns) return false;

    uint8_t mac[6] = {};
    WiFi.softAPmacAddress(mac);
    snprintf(_ssid, sizeof(_ssid), "TOYBOX-%02X%02X", mac[4], mac[5]);
    // WPA2 needs >= 8 characters; digits keep it easy to retype by hand.
    for (int i = 0; i < 8; i++) _pass[i] = '0' + (char)(esp_random() % 10);
    _pass[8] = 0;

    // From a clean radio: a station half left from a home Wi-Fi attempt (or
    // still joining) must be down before the access point comes up (owner,
    // 27 Nov: Notes failed when both were on at once).
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    delay(150);
    WiFi.mode(WIFI_AP);
    if (!WiFi.softAP(_ssid, _pass)) {
      // Straight after a home Wi-Fi attempt the radio can still be on its way
      // down (owner, 27 Nov: Notes said "could not start Wi-Fi" after trying
      // home). Let it settle, then once more.
      WiFi.mode(WIFI_OFF);
      delay(400);
      WiFi.mode(WIFI_AP);
      delay(100);
      if (!WiFi.softAP(_ssid, _pass)) return false;
    }
    delay(200);
    _ip = WiFi.softAPIP();

    _dns->setErrorReplyCode(DNSReplyCode::NoError);
    _dns->start(53, "*", _ip);  // every lookup resolves here -> captive portal
    _server.begin();
    _running = true;
    return true;
  }

  // On the home Wi-Fi: the same server at toybox.local<path>, no DNS, no AP.
  bool beginHome(Preferences& p, const char* path) {
    if (_running) end();
    if (!lanweb::join(p)) return false;
    _server.begin();
    _home = _running = true;
    snprintf(_homeUrl, sizeof(_homeUrl), "http://toybox.local%s", path);
    lanweb::ipUrl(path, _ipUrl, sizeof(_ipUrl));
    return true;
  }
  bool home() const { return _home; }
  const char* homeUrl() const { return _homeUrl; }
  const char* ipUrl() const { return _ipUrl; }

  void end() {
    if (_home) {
      _server.stop();
      lanweb::leave();
      _home = _running = false;
      return;
    }
    if (!_running) {
      // Nothing ran, but a DNS server may still have been built by a begin()
      // that failed later; it has to go while the stack is still up.
      delete _dns;
      _dns = nullptr;
      return;
    }
    _server.stop();
    _dns->stop();
    delete _dns;
    _dns = nullptr;
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    _running = false;
  }

  // Has anything joined the access point? The pairing screens ask this so they
  // can move on by themselves rather than asking the person whether something
  // happened that the device can see for itself.
  bool hasClient() const { return _running && !_home && WiFi.softAPgetStationNum() > 0; }

  void loop() {
    if (_running && _home) {
      _server.handleClient();
      return;
    }
    if (!_running || !_dns) return;
    _dns->processNextRequest();
    _server.handleClient();
  }

  // Point every entry path at the tool's page: "/", the captive-portal probes
  // iOS, Android and Windows use, and anything else the phone asks for.
  // Answering the probes with the page itself is what makes the "sign in to
  // network" sheet show the editor rather than a browser tab the user must find.
  void serveIndex(Handler h) {
    _server.on("/", HTTP_GET, h);
    _server.on("/hotspot-detect.html", HTTP_GET, h);
    _server.on("/generate_204", HTTP_GET, h);
    _server.on("/gen_204", HTTP_GET, h);
    _server.on("/ncsi.txt", HTTP_GET, h);
    _server.on("/connecttest.txt", HTTP_GET, h);
    _server.onNotFound(h);
  }
  void on(const char* path, HTTPMethod method, Handler h) { _server.on(path, method, h); }

  WebServer& server() { return _server; }
  bool running() const { return _running; }
  const char* ssid() const { return _ssid; }
  const char* password() const { return _pass; }
  const char* url() const { return _url; }
  String wifiPayload() const {
    // zxing WiFi config format, understood natively by phone cameras.
    return String("WIFI:T:WPA;S:") + _ssid + ";P:" + _pass + ";;";
  }

 private:
  WebServer _server{80};
  DNSServer* _dns = nullptr;
  IPAddress _ip;
  bool _running = false;
  char _ssid[20] = {}, _pass[12] = {};
  char _url[24] = "http://192.168.4.1";
  bool _home = false;
  char _homeUrl[40] = {}, _ipUrl[40] = {};
};

#endif

}  // namespace portal
