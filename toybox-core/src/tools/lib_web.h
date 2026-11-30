// The phone page for searching the Readest library, served over the HOME
// Wi-Fi (owner, 18 Nov): the Sticky has already joined the router to talk to
// Readest, so it serves this page at its own address there and the phone --
// on the same Wi-Fi, keeping its internet -- opens it from a QR code. Typing
// a title on a phone beats typing it on the panel.
//
// The page never talks to Readest itself. It hands the device a search (POST
// /q) or a download (POST /d); the reader does the work in its own tick, puts
// the results on the panel, and publishes them back for the page (GET /r,
// with a version number so the page knows when they changed). The device
// stays the only thing holding the account key.
//
// Unlike the clock page there is no access point and no captive DNS: just a
// WebServer on port 80 of the station interface, alive while the library
// screen shows the QR code or its results.
#pragma once
#include <Arduino.h>
#include <string.h>

#ifndef TOYBOX_HOST
#include <WebServer.h>
#include <WiFi.h>
#include "web_gz.h"
#endif

namespace libweb {

inline constexpr int QUERY_MAX = 64;
inline constexpr int ID_MAX = 33;

class ServerBase {
 public:
  // A search the phone asked for, once.
  bool takeQuery(char* out, int cap) {
    if (!_hasQuery) return false;
    snprintf(out, (size_t)cap, "%s", _query);
    _hasQuery = false;
    return true;
  }
  // A download the phone asked for, once.
  bool takeDownload(char* out, int cap) {
    if (!_hasDl) return false;
    snprintf(out, (size_t)cap, "%s", _dl);
    _hasDl = false;
    return true;
  }
  // What GET /r answers: {"v":N,"q":"..","busy":"..","items":[..]}. Built by
  // the reader; the version is bumped here.
  void publish(const String& json) {
    _results = json;
    _version++;
  }
  uint32_t version() const { return _version; }

 protected:
  void gotQuery(const char* q) {
    snprintf(_query, sizeof(_query), "%s", q);
    _hasQuery = true;
  }
  void gotDownload(const char* id) {
    snprintf(_dl, sizeof(_dl), "%s", id);
    _hasDl = true;
  }
  String _results = "{\"v\":0,\"items\":[]}";
  uint32_t _version = 0;
  char _query[QUERY_MAX] = {}, _dl[ID_MAX] = {};
  bool _hasQuery = false, _hasDl = false;
};

#ifdef TOYBOX_HOST

class Server : public ServerBase {
 public:
  bool start() {
    _up = true;
    return true;
  }
  void stop() { _up = false; }
  void loop() {}
  bool running() const { return _up; }
  const char* url() const { return "http://192.168.1.23/"; }
  // The harness plays the phone.
  void hostSearch(const char* q) { gotQuery(q); }
  void hostDownload(const char* id) { gotDownload(id); }
  const String& hostResults() const { return _results; }

 private:
  bool _up = false;
};

#else

class Server : public ServerBase {
 public:
  ~Server() { stop(); }
  bool start() {
    if (_srv) return true;
    if (WiFi.status() != WL_CONNECTED) return false;
    snprintf(_url, sizeof(_url), "http://%s/", WiFi.localIP().toString().c_str());
    _srv = new WebServer(80);
    _srv->on("/", HTTP_GET, [this] {  // toybox-core/web/lib.html
      _srv->sendHeader("Content-Encoding", "gzip");
      _srv->send_P(200, "text/html", (PGM_P)webgz::LIB, webgz::LIB_LEN);
    });
    _srv->on("/q", HTTP_POST, [this] {
      if (_srv->hasArg("q")) gotQuery(_srv->arg("q").c_str());
      _srv->send(200, "application/json", "{\"ok\":1}");
    });
    _srv->on("/d", HTTP_POST, [this] {
      const bool ok = _srv->hasArg("id") && _srv->arg("id").length() < ID_MAX;
      if (ok) gotDownload(_srv->arg("id").c_str());
      _srv->send(200, "application/json", ok ? "{\"ok\":1}" : "{\"ok\":0}");
    });
    _srv->on("/r", HTTP_GET, [this] { _srv->send(200, "application/json", _results); });
    _srv->onNotFound([this] { _srv->send(404, "text/plain", "not here"); });
    _srv->begin();
    return true;
  }
  void stop() {
    if (!_srv) return;
    _srv->stop();
    delete _srv;
    _srv = nullptr;
  }
  void loop() {
    if (_srv) _srv->handleClient();
  }
  bool running() const { return _srv != nullptr; }
  const char* url() const { return _url; }

 private:
  WebServer* _srv = nullptr;
  char _url[40] = {};
};

#endif

}  // namespace libweb
