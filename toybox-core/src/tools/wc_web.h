// World clock's phone page (d38, owner): a city that is not on the device's
// list. Served on the home Wi-Fi at toybox.local/city when a home network is
// saved, the Sticky's own access point as the backup -- the same two roads as
// Climate's place page (place_web.h).
//
// The phone does the zone work, because it has the world's zones built in:
// suggestions come from Open-Meteo's place search when the phone has the
// internet (each answer carries its zone), and from the browser's own list of
// zone cities when it has not. The chosen zone becomes a POSIX rule in the
// page -- the standard offset, and summer time's offset and its two changes,
// found by stepping through this year -- and the name and rule are sent here.
#pragma once
#include <Preferences.h>

#include "home_net.h"
#include "phone_kit.h"
#include "portal.h"

namespace wcweb {

inline constexpr size_t CITY_NAME_MAX = 48;  // bytes, UTF-8

// What a phone may send: a name the panel can draw and a rule tzset reads.
inline bool accept(const char* name, const char* rule) {
  if (!name || !name[0] || strlen(name) >= CITY_NAME_MAX) return false;
  return homenet::tzLooksValid(rule);
}

#ifdef TOYBOX_HOST

class CityServer {
 public:
  bool start(Preferences& p) {
    (void)p;
    _got = false;
    return _portal.begin();
  }
  bool startHome(Preferences& p, const char* path) {
    _got = false;
    return _portal.beginHome(p, path);
  }
  void stop() { _portal.end(); }
  void loop() {}
  bool hostSend(const char* name, const char* rule) {  // the harness's phone
    if (!accept(name, rule)) return false;
    snprintf(_name, sizeof(_name), "%s", name);
    snprintf(_rule, sizeof(_rule), "%s", rule);
    _got = true;
    return true;
  }
  bool home() const { return _portal.home(); }
  const char* homeUrl() const { return _portal.homeUrl(); }
  const char* ipUrl() const { return _portal.ipUrl(); }
  bool received() const { return _got; }
  void clearReceived() { _got = false; }
  const char* name() const { return _name; }
  const char* rule() const { return _rule; }
  const char* ssid() const { return _portal.ssid(); }
  const char* password() const { return _portal.password(); }
  const char* url() const { return _portal.url(); }
  String wifiPayload() const { return _portal.wifiPayload(); }
  bool hasClient() const { return _portal.hasClient(); }

 private:
  portal::Portal _portal;
  bool _got = false;
  char _name[CITY_NAME_MAX] = {}, _rule[homenet::TZ_MAX] = {};
};

#else

class CityServer {
 public:
  bool start(Preferences& p) {
    (void)p;
    _got = false;
    if (_portal.running()) return true;
    if (!_portal.begin()) return false;
    _portal.serveIndex([this] { sendPage(); });
    _portal.on("/w", HTTP_POST, [this] { take(); });
    return true;
  }
  bool startHome(Preferences& p, const char* path) {
    _got = false;
    if (!_portal.beginHome(p, path)) return false;
    _portal.on("/", HTTP_GET, [this] { sendPage(); });
    _portal.on(path, HTTP_GET, [this] { sendPage(); });
    _portal.on("/w", HTTP_POST, [this] { take(); });
    return true;
  }
  void stop() { _portal.end(); }
  void loop() { _portal.loop(); }
  bool home() const { return _portal.home(); }
  const char* homeUrl() const { return _portal.homeUrl(); }
  const char* ipUrl() const { return _portal.ipUrl(); }
  bool received() const { return _got; }
  void clearReceived() { _got = false; }
  const char* name() const { return _name; }
  const char* rule() const { return _rule; }
  const char* ssid() const { return _portal.ssid(); }
  const char* password() const { return _portal.password(); }
  const char* url() const { return _portal.url(); }
  String wifiPayload() const { return _portal.wifiPayload(); }
  bool hasClient() const { return _portal.hasClient(); }

 private:
  portal::Portal _portal;
  bool _got = false;
  char _name[CITY_NAME_MAX] = {}, _rule[homenet::TZ_MAX] = {};

  void take() {
    WebServer& s = _portal.server();
    const bool ok = s.hasArg("n") && s.hasArg("r") && accept(s.arg("n").c_str(), s.arg("r").c_str());
    if (ok) {
      snprintf(_name, sizeof(_name), "%s", s.arg("n").c_str());
      snprintf(_rule, sizeof(_rule), "%s", s.arg("r").c_str());
      _got = true;
    }
    s.send(200, "application/json", ok ? "{\"ok\":1}" : "{\"ok\":0}");
  }

  void sendPage() {
    WebServer& s = _portal.server();
    phonekit::begin(s, "Add a city", "World clock", "Add a city");
    s.sendContent(F(
        "<div class=\"card find\"><div class=\"lab\">City</div>"
        "<input id=\"c\" maxlength=\"40\" autocapitalize=\"words\" autocomplete=\"off\" "
        "placeholder=\"Start typing, e.g. Chiang\">"
        "<div id=\"s\" style=\"display:flex;flex-direction:column;gap:6px;margin-top:8px\"></div>"
        "<div class=\"hint\" id=\"h\" style=\"margin-top:8px\">Pick it from the list as you type. "
        "Summer time is worked out for you.</div></div>"
        "<div class=\"err\" id=\"e\"></div><div class=\"ok\" id=\"ok\"></div></main>"
        "<div class=\"go\"><button onclick=\"save()\">Add to the clock &rarr;</button></div>"
        "<script>function $(i){return document.getElementById(i)}"
        "var c=$('c'),S=$('s'),H=$('h'),sel=null,tm=0,seq=0,Z=[];"
        "try{Z=Intl.supportedValuesOf('timeZone')}catch(x){}"
        "function zl(z){var p=z.split('/');return p[p.length-1].replace(/_/g,' ')+' ('+p[0]+')'}"
        "function pick(n,z,l){sel={n:n,z:z};c.value=n;S.innerHTML='';H.textContent='Picked: '+l}"
        "function chip(l,f){var b=document.createElement('button');b.className='chip';"
        "b.style.textAlign='left';b.textContent=l;b.onclick=f;S.appendChild(b)}"
        "c.addEventListener('input',function(){sel=null;clearTimeout(tm);var q=c.value.trim();"
        "S.innerHTML='';if(q.length<2)return;var k=q.toLowerCase().replace(/ /g,'_');"
        "Z.filter(function(z){return z.toLowerCase().indexOf(k)>=0}).slice(0,5).forEach(function(z){"
        "chip(zl(z),function(){pick(z.split('/').pop().replace(/_/g,' '),z,zl(z))})});"
        "var my=++seq;tm=setTimeout(function(){fetch('https://geocoding-api.open-meteo.com/v1/search"
        "?count=6&format=json&language=en&name='+encodeURIComponent(q)).then(function(r){return r.json()})"
        ".then(function(j){if(my!==seq)return;(j.results||[]).forEach(function(r){if(!r.timezone)return;"
        "var l=r.name+(r.country?', '+r.country:'');chip(l,function(){pick(r.name,r.timezone,l)})})})"
        ".catch(function(){})},350)});"
        // The zone's offset (minutes east) at an instant, read off the browser.
        "function off(z,t){t=Math.floor(t/6e4)*6e4;var o={};new Intl.DateTimeFormat('en-US',{timeZone:z,hourCycle:'h23',"
        "year:'numeric',month:'numeric',day:'numeric',hour:'numeric',minute:'numeric'})"
        ".formatToParts(new Date(t)).forEach(function(x){o[x.type]=+x.value});"
        "return Math.round((Date.UTC(o.year,o.month-1,o.day,o.hour%24,o.minute)-t)/6e4)}"
        "function hm(m){m=-m;var s=m<0?'-':'';m=Math.abs(m);"
        "return s+Math.floor(m/60)+(m%60?':'+('0'+m%60).slice(-2):'')}"
        // A change as POSIX Mm.w.d/time, in the wall time before it.
        "function M(x){var w=new Date(x.t+x.f*6e4),mo=w.getUTCMonth()+1,d=w.getUTCDate(),"
        "dim=new Date(Date.UTC(w.getUTCFullYear(),mo,0)).getUTCDate(),wk=d+7>dim?5:Math.ceil(d/7),"
        "s=w.getUTCHours()*60+w.getUTCMinutes();return 'M'+mo+'.'+wk+'.'+w.getUTCDay()+"
        "(s!==120?'/'+Math.floor(s/60)+(s%60?':'+('0'+s%60).slice(-2):''):'')}"
        "function rule(z){var t0=Date.UTC(new Date().getUTCFullYear(),0,1),p=off(z,t0),tr=[];"
        "for(var d=1;d<=366;d++){var t=t0+d*864e5,o=off(z,t);if(o!==p){var lo=t-864e5,hi=t;"
        "while(hi-lo>6e4){var m=Math.floor((lo+hi)/12e4)*6e4;if(off(z,m)===p)lo=m;else hi=m}"
        "tr.push({t:hi,f:p,to:o});p=o}}"
        "if(tr.length<2)return 'LST'+hm(off(z,Date.now()));"
        "var a=tr[0],b=tr[1],sd=Math.min(a.f,a.to),dd=Math.max(a.f,a.to),st=a.to===dd?a:b,en=a.to===dd?b:a;"
        "return 'LST'+hm(sd)+'LDT'+(dd-sd!==60?hm(dd):'')+','+M(st)+','+M(en)}"
        "function save(){var v=c.value.trim(),e=$('e'),o=$('ok');e.textContent='';o.style.display='none';"
        "if(!v){e.textContent='Type a city first.';return}"
        "if(!sel){e.textContent='Pick the city from the list.';return}"
        "var b='n='+encodeURIComponent(v.slice(0,40))+'&r='+encodeURIComponent(rule(sel.z));"
        "fetch('/w',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:b})"
        ".then(function(r){return r.json()}).then(function(j){if(j.ok){o.style.display='block';"
        "o.textContent='Added. It shows on the Sticky now.'}else e.textContent='The device did not accept it.'})"
        ".catch(function(){e.textContent='Could not reach the device.'})}</script>"));
    phonekit::end(s);
  }
};

#endif

}  // namespace wcweb
