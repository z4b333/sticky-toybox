// World clock (d38, owner, UTILITY). Your time big at the top, then four
// cities with their time, the day (yesterday / today / tomorrow) and how far
// ahead or behind they are. Tap a city to choose another from a list on the
// device, grouped by region. Each city carries its own POSIX zone rule, so
// summer time is followed without a network.
//
// Your own zone is the one the phone sent with the time (Settings > CONNECT >
// Clock); without it the device's time is taken as UTC and the screen says so.
#pragma once
#include "kit_game.h"
#include "home_net.h"
#include "mid_digits.h"
#include "import_screen.h"
#include "wc_web.h"

namespace wclock {

struct City {
  const char* name;
  const char* tz;  // POSIX rule, plain abbreviations (newlib reads no <+07>)
  uint8_t region;  // 0 Asia, 1 Europe, 2 Americas, 3 More
};

inline constexpr City CITIES[] = {
    // Asia
    {"Bangkok", "ICT-7", 0},
    {"Ho Chi Minh", "ICT-7", 0},
    {"Jakarta", "WIB-7", 0},
    {"Singapore", "SGT-8", 0},
    {"Kuala Lumpur", "MYT-8", 0},
    {"Manila", "PHT-8", 0},
    {"Hong Kong", "HKT-8", 0},
    {"Shanghai", "CST-8", 0},
    {"Taipei", "CST-8", 0},
    {"Seoul", "KST-9", 0},
    {"Tokyo", "JST-9", 0},
    {"Yangon", "MMT-6:30", 0},
    {"Dhaka", "BDT-6", 0},
    {"Kathmandu", "NPT-5:45", 0},
    {"Delhi", "IST-5:30", 0},
    {"Karachi", "PKT-5", 0},
    {"Dubai", "GST-4", 0},
    // Europe
    {"London", "GMT0BST,M3.5.0/1,M10.5.0", 1},
    {"Dublin", "GMT0IST,M3.5.0/1,M10.5.0", 1},
    {"Lisbon", "WET0WEST,M3.5.0/1,M10.5.0", 1},
    {"Paris", "CET-1CEST,M3.5.0,M10.5.0/3", 1},
    {"Berlin", "CET-1CEST,M3.5.0,M10.5.0/3", 1},
    {"Amsterdam", "CET-1CEST,M3.5.0,M10.5.0/3", 1},
    {"Madrid", "CET-1CEST,M3.5.0,M10.5.0/3", 1},
    {"Rome", "CET-1CEST,M3.5.0,M10.5.0/3", 1},
    {"Zurich", "CET-1CEST,M3.5.0,M10.5.0/3", 1},
    {"Stockholm", "CET-1CEST,M3.5.0,M10.5.0/3", 1},
    {"Athens", "EET-2EEST,M3.5.0/3,M10.5.0/4", 1},
    {"Helsinki", "EET-2EEST,M3.5.0/3,M10.5.0/4", 1},
    {"Kyiv", "EET-2EEST,M3.5.0/3,M10.5.0/4", 1},
    {"Istanbul", "TRT-3", 1},
    {"Moscow", "MSK-3", 1},
    // Americas
    {"New York", "EST5EDT,M3.2.0,M11.1.0", 2},
    {"Toronto", "EST5EDT,M3.2.0,M11.1.0", 2},
    {"Chicago", "CST6CDT,M3.2.0,M11.1.0", 2},
    {"Mexico City", "CST6", 2},
    {"Denver", "MST7MDT,M3.2.0,M11.1.0", 2},
    {"Phoenix", "MST7", 2},
    {"Los Angeles", "PST8PDT,M3.2.0,M11.1.0", 2},
    {"Vancouver", "PST8PDT,M3.2.0,M11.1.0", 2},
    {"Anchorage", "AKST9AKDT,M3.2.0,M11.1.0", 2},
    {"Honolulu", "HST10", 2},
    {"Bogota", "COT5", 2},
    {"Lima", "PET5", 2},
    {"Santiago", "CLT4CLST,M9.1.0,M4.1.0", 2},
    {"Sao Paulo", "BRT3", 2},
    {"Buenos Aires", "ART3", 2},
    // More: Oceania, Africa, UTC
    {"Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3", 3},
    {"Melbourne", "AEST-10AEDT,M10.1.0,M4.1.0/3", 3},
    {"Brisbane", "AEST-10", 3},
    {"Perth", "AWST-8", 3},
    {"Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3", 3},
    {"Cairo", "EET-2EEST,M4.5.5/0,M10.5.4/23", 3},
    {"Johannesburg", "SAST-2", 3},
    {"Lagos", "WAT-1", 3},
    {"Nairobi", "EAT-3", 3},
    {"UTC", "UTC0", 3},
};
inline constexpr int NCITIES = (int)(sizeof(CITIES) / sizeof(CITIES[0]));
inline constexpr int REGIONS = 4;
inline const char* const REGION_NAMES[REGIONS] = {"Asia", "Europe", "Americas", "More"};
inline constexpr int ROWS = 4;
inline constexpr int DEFAULTS[ROWS] = {17, 32, 10, 47};  // London, New York, Tokyo, Sydney
// Custom cities from the phone (owner): up to four, kept as a name and a rule,
// numbered CUSTOM + slot wherever a city index goes. They sit under "More".
inline constexpr int CUSTOM = 100, CUSTOMS = 4;
inline constexpr int ADD_ROW = -1;  // the picker's "+ Custom city" row

// Geometry the harness aims at.
inline constexpr int ROW_Y0 = 316, ROW_H = 92;
inline TRect rowRect(int i) { return TRect{16, ROW_Y0 + i * ROW_H, 448, ROW_H - 8}; }
inline constexpr int TAB_Y = 64, TAB_H = 48;
inline TRect tabRect(int r) { return TRect{16 + r * 114, TAB_Y, 106, TAB_H}; }
inline constexpr int PICK_Y0 = 128, PICK_H = 56;
// The picker: two columns of nine.
inline TRect pickRect(int k) { return TRect{16 + (k / 9) * 228, PICK_Y0 + (k % 9) * PICK_H, 220, PICK_H - 6}; }

// Local wall-clock milliseconds (the number localEpochMs gives) for a date.
inline int64_t wallMs(int y, int mo, int d, int h, int mi) {
  return ((homenet::daysFromCivil(y, (unsigned)mo, (unsigned)d) * 24 + h) * 60 + mi) * 60000LL;
}
// The UTC second behind a wall time under `rule`: two passes settle it, the
// second one catching a summer-time edge between the guess and the answer.
inline time_t utcOf(int64_t wall, const char* rule) {
  const time_t w = (time_t)(wall / 1000);
  time_t utc = w - (time_t)(homenet::localEpochMs(w, rule) / 1000 - w);
  utc = w - (time_t)(homenet::localEpochMs(utc, rule) / 1000 - utc);
  return utc;
}

}  // namespace wclock

class WorldClockTool : public KitGame {
 public:
  ~WorldClockTool() override { _net.stop(); }
  const char* title() const override { return "WORLD CLOCK"; }
  bool wantsTick() const override { return true; }
  bool napsOk() const override { return !_phone; }  // a page being served keeps the radio awake
  bool isGame() const override { return false; }

  // A new minute: redraw (partial -- digits on white).
  void tick() override {
    if (_phone) {
      _net.loop();
      if (_net.received()) {  // the phone sent a city: keep it, show it in that row
        _net.clearReceived();
        const int idx = saveCustom(_net.name(), _net.rule());
        _net.stop();
        _phone = false;
        choose(idx);
        host().refresh(true);
      }
      return;
    }
    if (_view != View::Play || _pick >= 0) return;
    int h = 0, m = 0;
    if (!host().clockHHMM(h, m)) return;
    if (h * 60 + m == _shownMin) return;
    _shownMin = h * 60 + m;
    host().refresh(false);
  }

  void onTap(int x, int y) override {
    // The city list goes back to the clocks, not to the hub.
    if (_phone) {
      if (host().isBackTap(x, y)) return closePhone();
      return tapPhone(x, y);
    }
    if (_view == View::Play && _pick >= 0 && host().isBackTap(x, y)) {
      _pick = -1;
      host().beep(1);
      host().refreshUi();
      return;
    }
    KitGame::onTap(x, y);
  }

#ifdef TOYBOX_HOST
  int hostCity(int row) const { return _city[row]; }
  int hostPick() const { return _pick; }
  bool hostPhone() const { return _phone; }
  wcweb::CityServer& hostNet() { return _net; }
#endif

 protected:
  const help::Text& rulesText() const override { return help::WORLDCLOCK; }
  const char* helpKey() const override { return "wc"; }

  void load() override {
    for (int i = 0; i < wclock::ROWS; i++) {
      char k[4] = {'w', 'c', (char)('0' + i), 0};
      int v = geti(k, wclock::DEFAULTS[i]);
      if (!valid(v)) v = wclock::DEFAULTS[i];
      _city[i] = v;
    }
    _pick = -1;
    _shownMin = -1;
  }
  int extraRows(gk::Row* rows) override {
    (void)rows;
    return 0;
  }
  bool pick(const char* what) override {
    (void)what;
    return false;
  }

  void renderPlay(ToolsCanvas& c) override {
    if (_phone) return renderPhone(c);
    if (_pick >= 0) return renderPicker(c);
    using namespace wclock;
    char buf[48];
    int y = 0, mo = 0, d = 0, hh = 0, mm = 0;
    const bool have = host().clockDate(y, mo, d) && host().clockHHMM(hh, mm) && mo >= 1 && mo <= 12;
    if (!have) {
      c.textCentered(c.width() / 2, 300, "The clock is not set", TS_LARGE, true, true);
      c.textCentered(c.width() / 2, 350, "Settings > CONNECT > Clock", TS_MED, true);
      return;
    }
    _shownMin = hh * 60 + mm;
    // Here: the time big, the date under it.
    c.textTrackedCentered(c.width() / 2, 66, "HERE", TS_SMALL, true, true, 2);
    {
      char a2[4], b2[4];
      snprintf(a2, sizeof(a2), "%02d", hh);
      snprintf(b2, sizeof(b2), "%02d", mm);
      const int wa = middigits::width(a2), wb = middigits::width(b2), gap = 28, ty = 96;
      const int x0 = c.width() / 2 - (wa + gap + wb) / 2;
      middigits::drawCentered(c, x0 + wa / 2, ty, a2, true);
      middigits::drawCentered(c, x0 + wa + gap + wb / 2, ty, b2, true);
      const int sq = 11, mx = x0 + wa + gap / 2 - sq / 2;
      c.fillRect(mx, ty + middigits::H * 3 / 10, sq, sq, true);
      c.fillRect(mx, ty + middigits::H * 7 / 10 - sq, sq, sq, true);
    }
    static const char* WD[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static const char* MON[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                  "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const int64_t days = homenet::daysFromCivil(y, (unsigned)mo, (unsigned)d);
    snprintf(buf, sizeof(buf), "%s %d %s", WD[(int)(((days % 7) + 11) % 7)], d, MON[mo - 1]);
    c.textCentered(c.width() / 2, 210, buf, TS_MED, true, true);

    char rule[homenet::TZ_MAX];
    homenet::tz(prefs(), rule, sizeof(rule));
    const bool zoneKnown = rule[0] != 0;
    if (!zoneKnown) snprintf(rule, sizeof(rule), "UTC0");
    const int64_t here = wallMs(y, mo, d, hh, mm);
    const time_t utc = utcOf(here, rule);
    if (!zoneKnown)
      c.textCentered(c.width() / 2, 250, "your zone isn't set: Settings > Clock", TS_SMALL, true);

    for (int i = 0; i < ROWS; i++) {
      char nm[wcweb::CITY_NAME_MAX], rl[homenet::TZ_MAX];
      cityOf(_city[i], nm, sizeof(nm), rl, sizeof(rl));
      const int64_t there = homenet::localEpochMs(utc, rl);
      const int64_t minOfDay = (there / 60000) % 1440;
      snprintf(buf, sizeof(buf), "%02d:%02d", (int)(minOfDay / 60), (int)(minOfDay % 60));
      const TRect r = rowRect(i);
      c.fillRect(r.x, r.y + r.h + 3, r.w, 1, true);
      const int tw = c.textWidth(buf, TS_HUGE, true);
      c.text(r.x + r.w - tw, r.y + (r.h - c.textHeight(TS_HUGE)) / 2, buf, TS_HUGE, true, true);
      c.textClipped(r.x + 4, r.y + 8, r.w - tw - 20, nm, TS_LARGE, true, true);
      // Yesterday / today / tomorrow, and how far ahead or behind.
      const int64_t dayDiff = there / 86400000LL - here / 86400000LL;
      const int diffMin = (int)((there - here) / 60000);
      char off[24];
      const int a = diffMin < 0 ? -diffMin : diffMin;
      if (a == 0)
        snprintf(off, sizeof(off), "same time");
      else if (a % 60)
        snprintf(off, sizeof(off), "%d:%02d h %s", a / 60, a % 60, diffMin > 0 ? "ahead" : "behind");
      else
        snprintf(off, sizeof(off), "%d h %s", a / 60, diffMin > 0 ? "ahead" : "behind");
      snprintf(buf, sizeof(buf), "%s \xc2\xb7 %s", dayDiff > 0 ? "Tomorrow" : dayDiff < 0 ? "Yesterday" : "Today", off);
      c.textClipped(r.x + 4, r.y + 8 + c.textHeight(TS_LARGE) + 4, r.w - tw - 20, buf, TS_SMALL, true);
    }
    // Leave the process's zone as the device's own.
    homenet::localEpochMs(utc, rule);
    c.textCentered(c.width() / 2, rowRect(ROWS - 1).y + ROW_H + 10, "tap a city to change it", TS_SMALL, true);
  }

  void renderPicker(ToolsCanvas& c) {
    using namespace wclock;
    for (int r = 0; r < REGIONS; r++) {
      const TRect t = tabRect(r);
      const bool on = r == _region;
      if (on) c.fillRect(t.x, t.y, t.w, t.h, true);
      else c.drawRect(t.x, t.y, t.w, t.h, 2, true);
      c.textInBox(t.x, t.y, t.w, t.h, REGION_NAMES[r], TS_SMALL, !on, true);
    }
    int ent[18];
    const int n = entries(ent);
    for (int k = 0; k < n; k++) {
      const TRect p = pickRect(k);
      if (ent[k] == ADD_ROW) {
        c.drawRect(p.x, p.y, p.w, p.h, 2, true);
        c.textInBox(p.x, p.y, p.w, p.h, "+ Custom city", TS_MED, true, true);
        continue;
      }
      char nm[wcweb::CITY_NAME_MAX];
      cityOf(ent[k], nm, sizeof(nm), nullptr, 0);
      const bool on = ent[k] == _city[_pick];
      if (on) c.fillRect(p.x, p.y, p.w, p.h, true);
      else c.fillRect(p.x, p.y + p.h + 2, p.w, 1, true);
      c.textClipped(p.x + 10, p.y + (p.h - c.textHeight(TS_MED)) / 2, p.w - 20, nm, TS_MED, !on, on);
    }
    char buf[40];
    snprintf(buf, sizeof(buf), "city %d of 4: tap one", _pick + 1);
    c.textCentered(c.width() / 2, PICK_Y0 + 9 * PICK_H + 14, buf, TS_SMALL, true);
  }

  void tapPlay(int x, int y) override {
    using namespace wclock;
    if (_pick < 0) {
      for (int i = 0; i < ROWS; i++) {
        if (!rowRect(i).hit(x, y)) continue;
        _pick = i;
        _region = _city[i] >= CUSTOM ? REGIONS - 1 : CITIES[_city[i]].region;
        host().beep(1);
        host().refreshUi();
        return;
      }
      return;
    }
    for (int r = 0; r < REGIONS; r++) {
      if (!tabRect(r).hit(x, y) || r == _region) continue;
      _region = r;
      host().beep(0);
      host().refreshUi();
      return;
    }
    int ent[18];
    const int n = entries(ent);
    for (int k = 0; k < n; k++) {
      if (!pickRect(k).hit(x, y)) continue;
      if (ent[k] == ADD_ROW) return openPhone();
      choose(ent[k]);
      return;
    }
  }

 private:
  // A city index's name and rule: one of the list, or a custom one.
  void cityOf(int idx, char* name, size_t nn, char* rule, size_t rn) {
    using namespace wclock;
    if (idx >= CUSTOM) {
      char k[6] = {'w', 'c', 'n', (char)('0' + idx - CUSTOM), 0};
      if (name) prefs().getString(k, name, nn);
      k[2] = 'z';
      if (rule) prefs().getString(k, rule, rn);
      return;
    }
    if (name) snprintf(name, nn, "%s", CITIES[idx].name);
    if (rule) snprintf(rule, rn, "%s", CITIES[idx].tz);
  }
  bool valid(int v) {
    using namespace wclock;
    if (v >= 0 && v < NCITIES) return true;
    if (v < CUSTOM || v >= CUSTOM + CUSTOMS) return false;
    char k[6] = {'w', 'c', 'n', (char)('0' + v - CUSTOM), 0};
    return prefs().isKey(k);
  }
  // The open tab's rows: its cities; under More also the custom ones and the
  // row that adds another.
  int entries(int* out) {
    using namespace wclock;
    int n = 0;
    for (int i = 0; i < NCITIES && n < 18; i++)
      if (CITIES[i].region == _region) out[n++] = i;
    if (_region == REGIONS - 1) {
      for (int s2 = 0; s2 < CUSTOMS && n < 17; s2++)
        if (valid(CUSTOM + s2)) out[n++] = CUSTOM + s2;
      out[n++] = ADD_ROW;
    }
    return n;
  }
  void choose(int idx) {
    _city[_pick < 0 ? 0 : _pick] = idx;
    char key[4] = {'w', 'c', (char)('0' + (_pick < 0 ? 0 : _pick)), 0};
    prefs().putInt(key, idx);
    _pick = -1;
    _shownMin = -1;
    host().beep(1);
    host().refreshUi();
  }
  // A new custom city: the first free slot, else the oldest (round robin).
  int saveCustom(const char* name, const char* rule) {
    using namespace wclock;
    int slot = -1;
    for (int s2 = 0; s2 < CUSTOMS && slot < 0; s2++)
      if (!valid(CUSTOM + s2)) slot = s2;
    if (slot < 0) {
      slot = geti("wcnext", 0) % CUSTOMS;
      prefs().putInt("wcnext", (slot + 1) % CUSTOMS);
    }
    char k[6] = {'w', 'c', 'n', (char)('0' + slot), 0};
    prefs().putString(k, name);
    k[2] = 'z';
    prefs().putString(k, rule);
    return CUSTOM + slot;
  }

  // The phone page: home Wi-Fi first, the Sticky's own as the backup.
  void openPhone() {
    _phone = true;
    _altQr = false;
    _netNote = nullptr;
    _netOk = false;
    if (homenet::canJoin(prefs())) {  // d67: not in Airplane mode
      homenet::wifiName(prefs(), _joinName, sizeof(_joinName));
      _joining = true;
      host().refresh(false);  // "Joining ..." while the radio looks
      _netOk = _net.startHome(prefs(), "/city");
      _joining = false;
      if (!_netOk) _netNote = "the home Wi-Fi did not answer";
    }
    if (!_netOk) _netOk = _net.start(prefs());
    importui::setWifiPopup(prefs(), _netNote != nullptr);
    host().beep(_netOk ? 1 : 2);
    host().refresh(true);
  }
  void closePhone() {
    _net.stop();
    _phone = false;
    _netOk = false;
    host().beep(1);
    host().refresh(true);
  }
  void renderPhone(ToolsCanvas& c) {
    using namespace importui;
    if (_joining) return drawJoining(c, _joinName);
    if (!_netOk) {
      c.textCentered(c.width() / 2, 300, "could not start Wi-Fi", TS_LARGE, true, true);
      c.button(DONE_BTN.x, DONE_BTN.y, DONE_BTN.w, DONE_BTN.h, "Back", true, TS_LARGE);
      return;
    }
    static const Words W{"Scan to add a city",
                         {"Type the city, pick it", "Tap Add to the clock", "It shows here at once"}};
    draw(c, _net, _altQr, W, _netNote);
  }
  void tapPhone(int x, int y) {
    if (importui::wifiPopupTap(host())) return;
    using namespace importui;
    if (DONE_BTN.hit(x, y)) return closePhone();
    if (!_netOk || !ALT_BTN.hit(x, y)) return;
    if (_net.home()) {  // the backup: the Sticky's own access point
      _net.stop();
      _netNote = nullptr;
      _altQr = false;
      _netOk = _net.start(prefs());
    } else {
      _altQr = !_altQr;
    }
    host().beep(_netOk ? 0 : 2);
    host().refresh(true);
  }

  wcweb::CityServer _net;
  bool _phone = false, _joining = false, _netOk = false, _altQr = false;
  const char* _netNote = nullptr;
  char _joinName[homenet::SSID_MAX] = {};
  int _city[wclock::ROWS] = {};
  int _pick = -1;    // which row is choosing, -1 = the clocks
  int _region = 0;   // the picker's open tab
  int _shownMin = -1;
};
