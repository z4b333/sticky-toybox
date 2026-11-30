#include "settings.h"
#include "home_style.h"
#include "tools/sync_page.h"

#include "applist.h"
#include "quick_open.h"
#include "tour.h"
#include "appvis.h"
#include "record.h"
#include "tools/book_thumbs.h"
#include "tools/charge_dash.h"
#include "tools/flash_qr.h"
#include "tools/home_net.h"
#include "tools/kosync.h"
#include "tools/readest_hl.h"
#include "tools/lock_image.h"
#include "tools/recents.h"
#include "tools/tool_icons.h"

namespace {

// Two columns of checkboxes, on two pages (owner, C5): PLAY's fourteen on the
// first, seven a column; UTILITY and STUDY side by side on the second. The
// rows keep their 52 px (5.6 mm) -- splitting the list is what bought them
// back after C4 had squeezed them to 46.
constexpr int COL_X[2] = {16, 248};
constexpr int COL_W = 216;
constexpr int ROW_H = 52, BOX = 28;
constexpr int HEAD_H = 26;
constexpr int LIST_TOP = 92;
constexpr int APPS_PAGES = 2;
int g_appsPage = 0;

// Which page a group is listed on, and which column it starts in.
int pageOf(int g) { return g == 0 ? 0 : 1; }
int columnOf(int g) { return g == 2 ? 1 : 0; }

//   f(item, group, headTop, rowTop, col, firstOfColumn)
template <typename F>
void walkList(int page, F f, int top = LIST_TOP) {
  for (int g = 0; g < applist::NGROUPS; g++) {
    if (pageOf(g) != page) continue;
    const applist::Group& grp = applist::GROUPS[g];
    // A group too long for one column (PLAY) carries on at the top of the next.
    const int perCol = grp.n > 9 ? (grp.n + 1) / 2 : grp.n;  // d38: UTILITY is nine
    for (int i = 0; i < grp.n; i++) {
      const int col = columnOf(g) + i / perCol, k = i % perCol;
      f(grp.items[i], grp, top, top + HEAD_H + k * ROW_H, col, k == 0);
    }
  }
}

}  // namespace

namespace setui {
TRect appsItemRect(int group, int i) {
  int k = i;  // its place among everything listed on that page
  for (int g = 0; g < group; g++)
    if (pageOf(g) == pageOf(group)) k += applist::GROUPS[g].n;
  TRect r{0, 0, 0, 0};
  int n = 0;
  walkList(pageOf(group),
           [&](const applist::Item&, const applist::Group&, int, int rowTop, int col, bool) {
             if (n++ == k) r = TRect{COL_X[col], rowTop, COL_W, ROW_H};
           });
  return r;
}
int appsPageOf(int group) { return pageOf(group); }
}  // namespace setui

namespace {

void checkbox(ToolsCanvas& c, int x, int y, bool on) {
  if (!on) {
    c.drawRect(x, y, BOX, BOX, 2, true);
    return;
  }
  c.fillRect(x, y, BOX, BOX, true);
  // A tick in the knocked-out white, so a ticked box reads as filled from
  // across the room and as a tick up close.
  c.drawLine(x + 6, y + 14, x + 12, y + 20, 3, false);
  c.drawLine(x + 12, y + 20, x + 22, y + 8, 3, false);
}

// The lock screen's mode, in the register a value-on-the-right speaks.
const char* emptyLabelSmall(uint8_t e) {
  switch (e) {
    case lock::EMPTY_PICTURE: return "my picture";
    case lock::EMPTY_COVER: return "full cover";
    case lock::EMPTY_COVER_ON_PAGE: return "cover on page";
    case lock::EMPTY_COVER_INK: return "see-through";
    case lock::EMPTY_PAGE: return "last page";
    case lock::EMPTY_READING: return "reading card";
    case lock::EMPTY_COMING: return "events";
    default: return "goodbye";
  }
}

const char* nameOf(const applist::Item& it) {
  return it.game ? gicons::NAMES[it.idx] : ticons::NAMES[it.idx];
}

// The short form lives with the version parser (welcome.h uses it too).
using ota::shortVersion;

// Little line icons for the settings rows, one per Action, drawn in a ~30 px
// box centred on (cx, cy). Primitives only, like the hub's app icons, so
// both font passes render them identically.
namespace setico {
inline void draw(ToolsCanvas& c, int act, int cx, int cy, bool dark) {
  using namespace setui;
  switch (act) {
    case ACT_WALL:  // a framed picture: mountain and sun
      c.drawRect(cx - 15, cy - 12, 30, 24, 2, dark);
      c.fillCircle(cx + 7, cy - 5, 3, dark);
      c.drawLine(cx - 11, cy + 8, cx - 3, cy - 2, 2, dark);
      c.drawLine(cx - 3, cy - 2, cx + 5, cy + 8, 2, dark);
      break;
    case ACT_LOCK:  // a padlock
      c.drawCircle(cx, cy - 6, 7, 2, dark);
      c.fillRect(cx - 11, cy - 3, 22, 15, dark);
      break;
    case ACT_APPS:  // four tiles
      c.drawRect(cx - 14, cy - 14, 12, 12, 2, dark);
      c.drawRect(cx + 2, cy - 14, 12, 12, 2, dark);
      c.drawRect(cx - 14, cy + 2, 12, 12, 2, dark);
      c.drawRect(cx + 2, cy + 2, 12, 12, 2, dark);
      break;
    case ACT_FILES:  // a phone
      c.drawRect(cx - 9, cy - 14, 18, 28, 2, dark);
      c.fillRect(cx - 4, cy + 8, 8, 2, dark);
      break;
    case ACT_SOUND:  // a speaker and its sound
      c.fillRect(cx - 13, cy - 5, 6, 10, dark);
      c.drawLine(cx - 7, cy - 5, cx - 1, cy - 11, 2, dark);
      c.drawLine(cx - 1, cy - 11, cx - 1, cy + 11, 2, dark);
      c.drawLine(cx - 1, cy + 11, cx - 7, cy + 5, 2, dark);
      c.fillRect(cx + 5, cy - 4, 2, 8, dark);
      c.fillRect(cx + 10, cy - 8, 2, 16, dark);
      break;
    case ACT_SYNC:  // two arrows chasing round
      c.drawCircle(cx, cy, 11, 2, dark);
      c.fillRect(cx - 14, cy - 2, 6, 4, !dark);
      c.fillRect(cx + 8, cy - 2, 6, 4, !dark);
      c.drawLine(cx + 11, cy - 1, cx + 7, cy - 6, 2, dark);
      c.drawLine(cx + 11, cy - 1, cx + 15, cy - 6, 2, dark);
      c.drawLine(cx - 11, cy + 1, cx - 7, cy + 6, 2, dark);
      c.drawLine(cx - 11, cy + 1, cx - 15, cy + 6, 2, dark);
      break;
    case ACT_AIR:  // a plane, nose up: body, wings, tail
      c.drawLine(cx, cy - 15, cx, cy + 13, 4, dark);
      c.drawLine(cx, cy - 2, cx - 14, cy + 6, 3, dark);
      c.drawLine(cx, cy - 2, cx + 14, cy + 6, 3, dark);
      c.drawLine(cx, cy + 11, cx - 6, cy + 15, 3, dark);
      c.drawLine(cx, cy + 11, cx + 6, cy + 15, 3, dark);
      break;
    case ACT_WIFI:  // three arcs over a dot
      for (int r = 6; r <= 16; r += 5)
        for (int t = -r * 7 / 10; t <= r * 7 / 10; t++) {
          const int yy = (int)sqrtf((float)(r * r - t * t));
          c.fillRect(cx + t - 1, cy + 8 - yy - 1, 2, 2, dark);
        }
      c.fillCircle(cx, cy + 8, 3, dark);
      break;
    case ACT_CLOCK:  // a clock face, hands at ten past ten
      c.drawCircle(cx, cy, 14, 2, dark);
      c.drawLine(cx, cy, cx, cy - 8, 2, dark);
      c.drawLine(cx, cy, cx + 6, cy + 3, 2, dark);
      break;
    case ACT_HOME:  // a house
      c.drawLine(cx - 13, cy - 1, cx, cy - 13, 2, dark);
      c.drawLine(cx, cy - 13, cx + 13, cy - 1, 2, dark);
      c.drawRect(cx - 10, cy - 2, 20, 15, 2, dark);
      c.fillRect(cx - 3, cy + 5, 6, 8, dark);
      break;
    case ACT_SETUP:  // a wand: a stick and a small star
      c.drawLine(cx - 12, cy + 12, cx + 4, cy - 4, 3, dark);
      decor::star(c, cx + 8, cy - 8, 8, 3, 4, 0.f, dark);
      break;
    case ACT_VOLUME:  // four rising bars
      for (int k = 0; k < 4; k++) c.fillRect(cx - 13 + k * 7, cy + 8 - (k + 1) * 5, 4, (k + 1) * 5, dark);
      break;
    case ACT_FONT:  // a letter, which is the only honest icon for a typeface
      c.textInBox(cx - 14, cy - 15, 28, 30, "Aa", TS_MED, dark, true);
      break;
    case ACT_CARE:  // a battery, most of the way full
      c.drawRect(cx - 14, cy - 8, 26, 16, 2, dark);
      c.fillRect(cx + 12, cy - 4, 3, 8, dark);
      c.fillRect(cx - 10, cy - 4, 15, 8, dark);
      break;
    case ACT_DASH:  // a small clock face over a plug's two pins
      c.drawRect(cx - 14, cy - 12, 28, 20, 2, dark);
      c.drawLine(cx, cy - 6, cx, cy - 1, 2, dark);
      c.drawLine(cx, cy - 1, cx + 5, cy + 2, 2, dark);
      c.fillRect(cx - 6, cy + 8, 3, 6, dark);
      c.fillRect(cx + 4, cy + 8, 3, 6, dark);
      break;
    case ACT_DOWN:  // a side button with an arrow pointing out of it
      c.drawRect(cx + 8, cy - 13, 7, 26, 2, dark);
      c.drawLine(cx - 14, cy, cx + 2, cy, 2, dark);
      c.drawLine(cx - 14, cy, cx - 8, cy - 6, 2, dark);
      c.drawLine(cx - 14, cy, cx - 8, cy + 6, 2, dark);
      break;
    case ACT_SLEEP:  // a crescent moon
      c.fillCircle(cx, cy, 12, dark);
      c.fillCircle(cx + 7, cy - 5, 10, !dark);
      break;
    case ACT_UPDATE:  // an arrow coming down into a tray
      c.drawLine(cx, cy - 14, cx, cy + 4, 2, dark);
      c.drawLine(cx - 7, cy - 3, cx, cy + 4, 2, dark);
      c.drawLine(cx + 7, cy - 3, cx, cy + 4, 2, dark);
      c.drawLine(cx - 13, cy + 4, cx - 13, cy + 12, 2, dark);
      c.drawLine(cx - 13, cy + 12, cx + 13, cy + 12, 2, dark);
      c.drawLine(cx + 13, cy + 12, cx + 13, cy + 4, 2, dark);
      break;
    default:  // reset stats (now on the update page): a circle coming back around
      c.drawCircle(cx, cy, 11, 2, dark);
      c.drawLine(cx + 6, cy - 12, cx + 13, cy - 13, 2, dark);
      c.drawLine(cx + 13, cy - 13, cx + 10, cy - 6, 2, dark);
      break;
  }
}
}  // namespace setico

// Must match the names the apps pass to help::suppressed(). The flashcards
// and reader cards live here too: the row says "how to play", but what it
// means is "show me the first-time cards again", all of them.
// Every rules card's "don't show again". C3 renamed Nonogram's to Mines'
// ("h_mns"), and C4 adds the six new games.
constexpr const char* HELP_KEYS[] = {"h_wrd", "h_mns", "h_g20", "h_xo", "h_sea", "h_sud",
                                     "h_fc",  "h_bk",  "h_ep",  "h_rcp", "h_c4", "h_bj",
                                     "h_hl",  "h_cb",  "h_hn",  "h_mp",  "h_lv", "h_cl",
                                     "h_nt",  "h_fo",  "h_wc"};

void lightSwitch(ToolsCanvas& c, int x, int y, bool on) { syncpg::lightSwitch(c, x, y, on); }

const char* dashPicName(int p) {
  static const char* N[4] = {"No picture", "Home wallpaper", "Lock-screen picture",
                             "Recent book cover"};
  return N[p < 0 || p > 3 ? 0 : p];
}
const char* dashPicShort(int p) {
  static const char* N[4] = {"No picture", "Wallpaper", "Lock picture", "Book cover"};
  return N[p < 0 || p > 3 ? 0 : p];
}
const char* dashPicPath(int p) {
  return p == 1 ? wallimg::PATH : p == 2 ? lockimg::PATH : p == 3 ? bthumb::LOCK_PATH : nullptr;
}

}  // namespace

void SettingsScreen::enter() {
  _armed = false;
  _note = nullptr;
  _page = 0;
}

bool SettingsScreen::back() {
  if (_page == 0) return false;
  _wifiPromptTitle = nullptr;
  if (_rsi.active()) {  // a Readest sign-in on its way: back stops it, the page stays
    _rsi.cancel();
    return true;
  }
  if (inTour()) {  // the tour came from the How step and goes back there
    _page = 10 + setui::SU_HOW;
    return true;
  }
  if (inSetup()) {
    if (_skipAsk) {  // d73: back takes the skip warning down, the step stays
      _skipAsk = false;
      return true;
    }
    if (_page > 10 + setui::SETUP_FIRST) {
      _page--;
      return true;
    }
    if (_setupBoot) {
      _setupBoot = false;
      _page = 0;
      return false;  // the shell takes a new device to the hub
    }
    _page = 0;
    return true;
  }
  if (_page == 6) {
    // d59: the phone page goes back where it was opened from -- a setup
    // step, the sync page, or the top. "With my phone" goes on to the
    // Reading sync step: Readest signs in on the device, not the phone.
    leaveClock();
    _netStage = 0;
    if (_setupPhone) {
      _setupPhone = false;
      _page = 10 + setui::SU_SYNC;
      return true;
    }
    backFromPhone();
    return true;
  }
  leaveFiles();  // no-op unless the files page was the one being left
  leaveClock();  // ditto for the clock page's access point
  _netStage = 0;
  if (_page == 9) {
    // Nothing to leave while the device is busy writing; the shell's back
    // tap cannot even arrive then (the tick blocks). The computer page is
    // the one that can be open, and it closes with the screen.
    leaveUpdate(_upHost);
    _upStage = 0;
    _armed = false;
  }
  // The picture list was opened from the lock screen page, so it goes back
  // there rather than all the way out; every other page came from the top.
  // The font page held the preview's face resident: let it go.
  if (_page == 8 && _fontHost) _fontHost->fontLeave();
  if ((_page == 2 || _page == 5) && _thumbs) {  // the grid's miniatures go with the page
    free(_thumbs);
    _thumbs = nullptr;
  }
  _page = _page == 5 ? 1 : 0;
  _note = nullptr;
  return true;
}

// Both ways out of the files page go through here: the access point comes
// down, and with it any claim the session still had on the card.
void SettingsScreen::leaveFiles() {
  if (!_filesOk) return;
  _files.stop();
  _filesOk = false;
  _filesSawClient = false;
}

void SettingsScreen::leave() {
  leaveFiles();
  leaveClock();
  leaveUpdate(_upHost);
}

bool SettingsScreen::tick(ToolsHost& host) {
  if (_page == 9) return tickUpdate(host);
  if (_rsi.wantsTick()) return _rsi.step(host);
  if (_clockStep == 1) {
    // The setup's clock step: the "asking" screen went up first; this is
    // the wait it promised.
    _clockRes = homenet::syncClock(host.prefs());
    if (homenet::g_joined[0]) snprintf(_netName, sizeof(_netName), "%s", homenet::g_joined);
    _clockStep = 2;
    host.beep(_clockRes == homenet::Result::Ok ? 1 : 2);
    return true;
  }
  if (_page == 6 && _koCheck == 1) {
    // The account arrived; the "checking" screen is up. The phone's page has
    // done its work, so its Wi-Fi comes down and the home one asks the server.
    leaveClock();
    Preferences& p = host.prefs();
    if (!homenet::haveWifi(p)) {
      _koRes = kosync::Result::NetworkError;
      kosync::g_lastCode = 0;
    } else {
      const homenet::Result j = homenet::connect(p);
      _koRes = j == homenet::Result::Ok ? kosync::authorize(p) : kosync::Result::NetworkError;
      homenet::off();
    }
    if (_koRes == kosync::Result::AuthFailed) {
      // Refused: it never counted. Whatever synced before syncs again.
      kosync::forget(p, kosync::Use::KOReader);
      if (_koPrev == kosync::Use::Readest) kosync::select(p, _koPrev);
    }
    _koCheck = 2;
    host.beep(_koRes == kosync::Result::Ok ? 1 : 2);
    return true;
  }
  if (_page == 6) {
    if (_netStage == 1) {
      // The "connecting" screen went up with the tap; this is the wait it
      // promised. The portal is already down -- one radio job at a time.
      _netResult = homenet::syncClock(host.prefs());
      if (homenet::g_joined[0])  // the backup may have answered instead
        snprintf(_netName, sizeof(_netName), "%s", homenet::g_joined);
      _netStage = 2;
      host.beep(_netResult == homenet::Result::Ok ? 1 : 2);
      return true;
    }
    if (!_clockOk) return false;
    _clock.loop();
    // Two repaints, both of which the screen learns about rather than causes:
    // a phone joining (step one becomes step two), and the time arriving.
    if (!_clockSawSet && phoneDone()) {
      _clockSawSet = true;
      if (_phoneMode == cweb::M_SYNC) _koCheck = 1;  // d62: checked before it counts
      return true;
    }
    if (!_clockSawClient && _clock.hasClient()) {
      _clockSawClient = true;
      return true;
    }
    return false;
  }
  if (_page != 4 || !_filesOk) return false;
  _files.loop();
  // Two things ask for a repaint: the first phone joining (step one becomes
  // step two), and the card being let go after a burst of work (the summary
  // can finally be drawn). Both are impossible to draw any earlier -- the
  // second because the panel's bus was busy.
  if (_files.dirty()) {
    _files.clearDirty();
    return true;
  }
  if (!_filesSawClient && _files.hasClient()) {
    _filesSawClient = true;
    return true;
  }
  return false;
}

// --- the wallpaper and lock-picture pages -------------------------------------
// What is on the device now, shown as the picture itself: a 1:5 miniature of
// the stored file, its source's name beside it, REMOVE underneath. Then what
// the card offers, the chosen row wearing a tick. One layout for both pages,
// because they are the same page pointed at different files.
void SettingsScreen::enterWall(ToolsHost& host) {
  _wallN = (int8_t)host.sdWallpapers(_wallNames, setui::WALL_MAX);
  _wallPage = 0;
}

// d36 (owner): a Working banner over the screen as it stands, pushed at once,
// for the card reads the wallpaper page waits on -- otherwise a tap there
// looks like nothing happened for a second or two.
namespace {
void busy(ToolsHost& host, const char* title, const char* detail) {
  host.fadeBehind();
  chrome2::working(host.canvas(), SCREEN_H / 2, title, detail, 0, 0);
  host.showAsIs();
}
}  // namespace

// d37 (owner): say so when a phone page could not use the home Wi-Fi, rather
// than quietly raising the Sticky's own -- the phone then needs to change
// networks, and it should know why.
void SettingsScreen::wifiPrompt(ToolsHost& host, bool homeFailed, bool clockPage) {
  _wifiPromptTitle = _wifiPromptSub = nullptr;
  if (homenet::airplane(host.prefs())) {
    _wifiPromptTitle = "Airplane mode is on";
    _wifiPromptSub = "Turn it off: Settings > Airplane mode";
  } else if (!homenet::haveWifi(host.prefs())) {
    _wifiPromptTitle = "No home Wi-Fi saved";
    _wifiPromptSub = clockPage ? "You can save yours on the phone page." : "Save yours: Settings > Home Wi-Fi";
  } else if (homeFailed) {
    _wifiPromptTitle = "Home Wi-Fi didn't connect";
    _wifiPromptSub = "Check the router, or try again later.";
  }
}

void SettingsScreen::drawWifiPrompt(ToolsCanvas& c) {
  if (!_wifiPromptTitle) return;
  chrome2::wifiPopup(c, _wifiPromptTitle, "Using the Sticky's own Wi-Fi.", _wifiPromptSub);
}

void SettingsScreen::loadThumbs(ToolsHost& host) {
  using namespace setui;
  _thumbOk = 0;
  if (_wallN <= 0) return;
  if (!_thumbs) _thumbs = (uint8_t*)malloc((size_t)THUMB_BYTES * WALL_PER);
  if (!_thumbs) return;
  const int first = _wallPage * WALL_PER;
  for (int i = 0; i < WALL_PER && first + i < _wallN; i++)
    if (host.sdPictureThumb(_wallNames[first + i], _thumbs + (size_t)i * THUMB_BYTES, THUMB_W, THUMB_H))
      _thumbOk |= (uint8_t)(1 << i);
}

namespace {
// The stored picture at a fifth: 480x800 sampled to 96x160, greys thresholded
// at the middle. Small, but unmistakably the picture -- which is the whole
// question this block answers.
void drawMiniPreview(ToolsCanvas& c, const char* path, int x, int y) {
  size_t len = 0;
  char* buf = tfs::readAlloc(path, len);
  if (buf) {
    if (len == tbimg::FILE_SIZE) {
      const uint8_t* bits = (const uint8_t*)buf + tbimg::HEADER;
      for (int py = 0; py < setui::CUR_PV_H; py++)
        for (int px = 0; px < setui::CUR_PV_W; px++) {
          const int sx = px * 5 + 2, sy = py * 5 + 2;
          if (!(bits[sy * 60 + (sx >> 3)] & (0x80 >> (sx & 7))))
            c.fillRect(x + px, y + py, 1, 1, true);
        }
    } else if (len == tbg2::FILE_SIZE) {
      const uint8_t* b2 = (const uint8_t*)buf + tbg2::HEADER;
      for (int py = 0; py < setui::CUR_PV_H; py++)
        for (int px = 0; px < setui::CUR_PV_W; px++) {
          const uint32_t i = (uint32_t)(py * 5 + 2) * 480 + (uint32_t)(px * 5 + 2);
          if (((b2[i >> 2] >> (6 - 2 * (i & 3))) & 3) < 2) c.fillRect(x + px, y + py, 1, 1, true);
        }
    }
    free(buf);
  }
  c.drawRect(x - 2, y - 2, setui::CUR_PV_W + 4, setui::CUR_PV_H + 4, 1, true);
}


// One page drawn for both destinations: the stored file(s), the pref that
// remembers where the picture came from, and the page's own words.
void renderPicturePage(ToolsHost& host, ToolsCanvas& c, const char* title, bool have,
                       const char* pvPath, const char* pvAlt, const char* srcKey,
                       const char* noneLine, const char* rows[][40], int, int) {
  (void)rows;
  using namespace setui;
  drawTopBar(c, title);
  c.textTracked(16, CUR_HEAD_Y, "CURRENT", TS_SMALL, true, false, 1);
  c.fillRect(16, CUR_HEAD_Y + 22, SCREEN_W - 32, 1, true);
  if (have) {
    // Whichever file exists is the one previewed: the 1-bit picture, or the
    // grey one a card .bmp became.
    drawMiniPreview(c, tfs::exists(pvPath) ? pvPath : pvAlt, 18, CUR_Y);
    char src[40] = "";
    host.prefs().getString(srcKey, src, sizeof(src));
    const int tx = 16 + CUR_PV_W + 20;
    c.textClipped(tx, CUR_Y + 6, SCREEN_W - tx - 16, src[0] ? src : "sent from the phone",
                  TS_MED, true);
    const TRect rm = wallRemoveRect();
    c.button(rm.x, rm.y, rm.w, rm.h, "Remove", false, TS_MED);
  } else {
    c.text(20, CUR_Y + 6, noneLine, TS_MED, true);
  }
}
}  // namespace

namespace {
void segment(ToolsCanvas& c, const TRect& r, const char* label, bool on, bool lastEdge);
}

// The card's pictures as miniatures, three by two, the one in use marked
// "on"; < and > beside the grid, the page under it. The wallpaper page and,
// since d71 (owner), the lock picture page.
void SettingsScreen::drawThumbGrid(ToolsHost& host, ToolsCanvas& c, const char* srcKey, bool have) {
  using namespace setui;
  char src[40] = "";
  host.prefs().getString(srcKey, src, sizeof(src));
  if (_wallN < 0) {
    c.textCentered(SCREEN_W / 2, WALL_Y0 + 60, "no card found", TS_LARGE, true);
    c.textCentered(SCREEN_W / 2, WALL_Y0 + 104, "is one in the slot?", TS_MED, true);
  } else if (_wallN == 0) {
    c.textCentered(SCREEN_W / 2, WALL_Y0 + 60, "no pictures on the card", TS_LARGE, true);
    c.textCentered(SCREEN_W / 2, WALL_Y0 + 104, "put .bmp pictures in the card's", TS_SMALL, true);
    c.textCentered(SCREEN_W / 2, WALL_Y0 + 132, "root or /wallpapers", TS_SMALL, true);
  } else {
    // d30 (kit): the pictures themselves, three by two, the one in use
    // marked "on"; < and > beside the grid, the page under it.
    const int pages = (_wallN + WALL_PER - 1) / WALL_PER;
    const int first = _wallPage * WALL_PER;
    char cnt[16];
    snprintf(cnt, sizeof(cnt), "%d", _wallN);
    c.text(SCREEN_W - 16 - c.textWidth(cnt, TS_SMALL), WALL_Y0 - 46, cnt, TS_SMALL, true, true);
    for (int i = 0; first + i < _wallN && i < WALL_PER; i++) {
      const TRect r = wallThumbRect(i);
      if (_thumbs && (_thumbOk & (1 << i))) {
        const uint8_t* b = _thumbs + (size_t)i * THUMB_BYTES;
        for (int y = 0; y < THUMB_H; y++) {
          int run = -1;
          for (int x = 0; x <= THUMB_W; x++) {
            const bool ink = x < THUMB_W && (b[y * THUMB_STRIDE + (x >> 3)] & (0x80 >> (x & 7)));
            if (ink && run < 0) run = x;
            if (!ink && run >= 0) {
              c.fillRect(r.x + run, r.y + y, x - run, 1, true);
              run = -1;
            }
          }
        }
      } else {
        // Unreadable: its name, so it can still be told apart.
        c.textClipped(r.x + 6, r.y + r.h / 2 - 12, r.w - 12, _wallNames[first + i], TS_SMALL, true);
      }
      c.drawRect(r.x - 1, r.y - 1, r.w + 2, r.h + 2, 2, true);
      if (have && strcmp(_wallNames[first + i], src) == 0) {
        c.drawRect(r.x - 4, r.y - 4, r.w + 8, r.h + 8, 2, true);
        c.fillRect(r.x + r.w - 40, r.y + r.h - 28, 40, 28, true);
        c.textInBox(r.x + r.w - 40, r.y + r.h - 28, 40, 28, "on", TS_SMALL, false, true);
      }
    }
    if (pages > 1) {
      const TRect pv = wallPagerPrev(false), nx = wallPagerNext(false);
      const int my = pv.y + pv.h / 2;
      if (_wallPage > 0) {
        c.drawLine(pv.x + pv.w / 2 + 6, my - 14, pv.x + pv.w / 2 - 6, my, 3, true);
        c.drawLine(pv.x + pv.w / 2 - 6, my, pv.x + pv.w / 2 + 6, my + 14, 3, true);
      }
      if (_wallPage < pages - 1) {
        c.drawLine(nx.x + nx.w / 2 - 6, my - 14, nx.x + nx.w / 2 + 6, my, 3, true);
        c.drawLine(nx.x + nx.w / 2 + 6, my, nx.x + nx.w / 2 - 6, my + 14, 3, true);
      }
      char b[16];
      snprintf(b, sizeof(b), "%d / %d", _wallPage + 1, pages);
      c.textCentered(SCREEN_W / 2, THUMB_Y0 + 2 * THUMB_ROW - 8, b, TS_SMALL, true);
    }
  }

}

namespace {
// d77 (owner): Fit | Fill, for a picture that came from the card as a .bmp
// (the only kind there is to convert again). "wp_fill" / "lk_fill".
bool picFromCardBmp(ToolsHost& host, const char* srcKey, char* src, size_t n) {
  src[0] = 0;
  host.prefs().getString(srcKey, src, n);
  const size_t len = strlen(src);
  return len > 4 && strcasecmp(src + len - 4, ".bmp") == 0;
}
void drawPicFit(ToolsHost& host, ToolsCanvas& c, const char* srcKey, const char* fillKey) {
  using namespace setui;
  char src[40];
  if (!picFromCardBmp(host, srcKey, src, sizeof(src))) return;
  const bool fill = host.prefs().getBool(fillKey, false);
  segment(c, picFitChip(0), "Fit", !fill, false);
  segment(c, picFitChip(1), "Fill", fill, false);
  const TRect r = picFitChip(1);
  const int hx = r.x + r.w + 12;
  c.textClipped(hx, r.y + (r.h - c.textHeight(TS_SMALL)) / 2, SCREEN_W - hx - 16,
                fill ? "fills the screen" : "whole picture", TS_SMALL, true);
}
}  // namespace

// The Fit | Fill chips: a change converts the card's picture again.
bool SettingsScreen::tapPicFit(ToolsHost& host, int x, int y, bool lock) {
  using namespace setui;
  const char* srcKey = lock ? "lk_src" : "wp_src";
  const char* fillKey = lock ? "lk_fill" : "wp_fill";
  char src[40];
  if (!(lock ? lockimg::have() : wallimg::have()) || !picFromCardBmp(host, srcKey, src, sizeof(src)))
    return false;
  for (int k = 0; k < 2; k++) {
    if (!picFitChip(k).hit(x, y)) continue;
    const bool fill = k == 1;
    if (fill == host.prefs().getBool(fillKey, false)) return true;
    host.prefs().putBool(fillKey, fill);
    busy(host, fill ? "Filling the screen" : "Fitting the whole picture", src);
    picfit::fill = fill;
    const bool ok = lock ? host.sdLockTake(src) : host.sdWallpaperTake(src);
    picfit::fill = false;
    _note = ok ? (fill ? "the picture fills the screen" : "the whole picture shows")
               : "could not read it from the card";
    host.beep(ok ? 1 : 2);
    host.refresh(true);  // the card had the bus: a full repaint
    _picFitDone = true;
    return true;
  }
  return false;
}

void SettingsScreen::renderWall(ToolsHost& host, ToolsCanvas& c) {
  using namespace setui;
  renderPicturePage(host, c, "WALLPAPER", wallimg::have(), wallimg::PATH, wallimg::PATH,
                    "wp_src", "none set - the home screen is plain", nullptr, 0, 0);
  if (wallimg::have()) {
    // d47 (owner): the wallpaper in four greys when Home first appears; the
    // first tap after goes back to black and white, as Home always is.
    const int tx = 16 + CUR_PV_W + 20;
    const bool on = wallimg::greyHome(host.prefs());
    // d77: Fit | Fill under the name, so the greys say it in one line.
    drawPicFit(host, c, "wp_src", "wp_fill");
    c.textClipped(tx, CUR_Y + 86, SCREEN_W - tx - 16,
                  wallimg::haveG2() ? "Greys on Home" : "Greys on Home - none here", TS_SMALL,
                  true, true);
    segment(c, homeGreyChip(0), "Off", !on, false);
    segment(c, homeGreyChip(1), "On", on, false);
  }

  c.textTracked(16, WALL_Y0 - 44, "ON THE SD CARD", TS_SMALL, true, false, 1);
  c.fillRect(16, WALL_Y0 - 22, SCREEN_W - 32, 1, true);

  drawThumbGrid(host, c, "wp_src", wallimg::have());

  if (_note) c.textCentered(SCREEN_W / 2, 776, _note, TS_SMALL, true);
}

bool SettingsScreen::tapWall(ToolsHost& host, int x, int y) {
  using namespace setui;
  _note = nullptr;
  _picFitDone = false;
  if (tapPicFit(host, x, y, false)) return !_picFitDone;
  if (wallimg::have())
    for (int k = 0; k < 2; k++)
      if (homeGreyChip(k).hit(x, y)) {
        host.prefs().putBool("wp_grey", k == 1);
        host.beep(0);
        return true;
      }
  if (wallimg::have() && wallRemoveRect().hit(x, y)) {
    wallimg::remove();
    host.prefs().remove("wp_src");
    _note = "removed - the home screen is plain again";
    host.beep(2);
    return true;
  }
  const int pages = _wallN > 0 ? (_wallN + WALL_PER - 1) / WALL_PER : 1;
  if (pages > 1) {
    const bool prev = _wallPage > 0 && wallPagerPrev(false).hit(x, y);
    const bool next = _wallPage < pages - 1 && wallPagerNext(false).hit(x, y);
    if (prev || next) {
      _wallPage += prev ? -1 : 1;
      host.beep(1);
      busy(host, "Loading pictures", "from the card");
      loadThumbs(host);  // the card's turn of the bus: repaint in full
      host.refresh(true);
      return false;
    }
  }
  const int first = _wallPage * WALL_PER;
  for (int row = 0; row < WALL_PER && first + row < _wallN; row++) {
    const int i = first + row;
    if (!wallThumbRect(row).hit(x, y)) continue;
    busy(host, "Setting the wallpaper", _wallNames[i]);
    picfit::fill = host.prefs().getBool("wp_fill", false);
    const bool took = host.sdWallpaperTake(_wallNames[i]);
    picfit::fill = false;
    if (took) {
      host.prefs().putString("wp_src", _wallNames[i]);
      _note = "wallpaper set";
      host.beep(1);
    } else {
      _note = "could not read it from the card";
      host.beep(2);
    }
    // The card had the bus and the panel was re-initialised on the way out, so
    // a differential repaint would difference against nothing. Refresh in full
    // here and tell the shell not to repaint again.
    host.refresh(true);
    return false;
  }
  return false;
}

// --- the lock screen's picture ------------------------------------------------
// The same list as the wallpaper page, because it is the same kind of file, and
// a card that already holds pictures for one of them holds them for the other.
// The card comes first here for the reason it comes first there: a picture that
// is already on the card is one tap away, where the phone route is an access
// point, a browser, a pairing step and a transfer -- worth it once, for a photo
// that only exists on a phone, and worth nothing at all the other times.
//
// So the phone is still reachable, as one line at the foot of the page. It has
// to be: a device with an empty card slot has no other way to get a picture in.
void SettingsScreen::renderLockPic(ToolsHost& host, ToolsCanvas& c) {
  using namespace setui;
  renderPicturePage(host, c, "LOCK PICTURE", lockimg::have(), lockimg::PATH, lockimg::G2_PATH,
                    "lk_src", "none set yet", nullptr, 0, 0);
  if (lockimg::have()) drawPicFit(host, c, "lk_src", "lk_fill");

  c.textTracked(16, WALL_Y0 - 44, "ON THE SD CARD", TS_SMALL, true, false, 1);
  c.fillRect(16, WALL_Y0 - 22, SCREEN_W - 32, 1, true);

  // d71 (owner): the same miniatures as the wallpaper page.
  drawThumbGrid(host, c, "lk_src", lockimg::have());

  // d71: under the grid's page line; a note after a tap takes its place
  // until the next one.
  const TRect ph = lockPhoneRect();
  c.fillRect(ph.x, ph.y - 8, ph.w, 1, true);
  if (_note) c.textCentered(SCREEN_W / 2, ph.y + 8, _note, TS_SMALL, true);
  else c.text(ph.x + 4, ph.y + 8, "or send from a phone: Add files over Wi-Fi", TS_SMALL, true);
}

// Add over Wi-Fi: the phone's way onto the card -- and since d52 (owner) the
// one place pictures come in, so the Lock picture page leads here too.
void SettingsScreen::openFiles(ToolsHost& host) {
  if (homenet::haveWifi(host.prefs())) {
    char nm[homenet::SSID_MAX];
    homenet::wifiName(host.prefs(), nm, sizeof(nm));
    busy(host, "Joining your Wi-Fi", nm);
  }
  _filesOk = _files.start(host, true);  // d37: home Wi-Fi first
  wifiPrompt(host, _files.homeFailed(), false);
  _filesSawClient = false;
  _page = 4;
  // Full, not differential: a QR code with the last screen ghosted through
  // it is a QR code a camera may refuse, and this page is mostly QR.
  host.refresh(true);
}

bool SettingsScreen::tapLockPic(ToolsHost& host, int x, int y) {
  using namespace setui;
  _note = nullptr;
  _picFitDone = false;
  if (tapPicFit(host, x, y, true)) return !_picFitDone;
  if (lockimg::have() && wallRemoveRect().hit(x, y)) {
    lockimg::remove();
    host.prefs().remove("lk_src");
    _note = "removed";
    host.beep(2);
    return true;
  }
  if (lockPhoneRect().hit(x, y)) {
    // d52 (owner): pictures come in through Add over Wi-Fi now.
    host.beep(1);
    openFiles(host);
    return false;
  }
  const int pages = _wallN > 0 ? (_wallN + WALL_PER - 1) / WALL_PER : 1;
  if (pages > 1) {
    const bool prev = _wallPage > 0 && wallPagerPrev(false).hit(x, y);
    const bool next = _wallPage < pages - 1 && wallPagerNext(false).hit(x, y);
    if (prev || next) {
      _wallPage += prev ? -1 : 1;
      host.beep(1);
      busy(host, "Loading pictures", "from the card");
      loadThumbs(host);
      host.refresh(true);
      return false;
    }
  }
  const int first = _wallPage * WALL_PER;
  for (int i = 0; i < WALL_PER && first + i < _wallN; i++) {
    if (!wallThumbRect(i).hit(x, y)) continue;
    busy(host, "Setting the lock picture", _wallNames[first + i]);
    picfit::fill = host.prefs().getBool("lk_fill", false);
    const bool took = host.sdLockTake(_wallNames[first + i]);
    picfit::fill = false;
    if (took) {
      host.prefs().putString("lk_src", _wallNames[first + i]);
      _note = "lock picture set";
      host.beep(1);
    } else {
      _note = "could not read it from the card";
      host.beep(2);
    }
    // The card had the bus and the panel was re-initialised on the way out, so
    // a differential repaint would difference against nothing.
    host.refresh(true);
    return false;
  }
  return false;
}

// --- the files page -----------------------------------------------------------
// Pair, then get out of the way. The file list is on the phone because that is
// where the person is looking -- and because while the card is being written
// to, this panel physically cannot be redrawn.
void SettingsScreen::renderFiles(ToolsHost& host, ToolsCanvas& c) {
  using namespace setui;
  drawTopBar(c, "ADD FILES OVER WI-FI");
  char buf[72];

  if (!_filesOk) {
    c.textCentered(SCREEN_W / 2, 320, "could not start Wi-Fi", TS_LARGE, true, true);
    c.button(filesDoneRect().x, filesDoneRect().y, filesDoneRect().w, filesDoneRect().h, "Back",
             true, TS_LARGE);
    return;
  }

  // d30 (kit "Add over Wi-Fi"): the code small at the top left with what it
  // joins beside it, then what can be sent, then what has arrived.
  const int qs = 150, qx = 16, qy = 60;
  const bool joined = _files.hasClient();
  if (_files.home()) {
    // d37: on the home Wi-Fi the code is the page's address; the phone stays
    // on its own network, with its internet.
    char nm[homenet::SSID_MAX];
    homenet::wifiName(host.prefs(), nm, sizeof(nm));
    fqr::draw(c, qx, qy, qs, _files.homeUrl());
    c.text(qx + qs + 16, qy + 4, "ON YOUR WI-FI", TS_SMALL, true, true);
    c.textClipped(qx + qs + 16, qy + 32, SCREEN_W - qx - qs - 32, nm, TS_MED, true, true);
    c.text(qx + qs + 16, qy + 66, "scan, or open", TS_SMALL, true);
    c.textClipped(qx + qs + 16, qy + 88, SCREEN_W - qx - qs - 32, "toybox.local", TS_SMALL, true, true);
    const TRect o = filesOwnRect();
    c.button(o.x, o.y, o.w, o.h, "Use the Sticky's Wi-Fi", false, TS_SMALL);
  } else if (!joined) {
    const String wifi = _files.wifiPayload();
    fqr::draw(c, qx, qy, qs, wifi.c_str());
    c.text(qx + qs + 16, qy + 4, "SCAN TO JOIN", TS_SMALL, true, true);
    c.textClipped(qx + qs + 16, qy + 36, SCREEN_W - qx - qs - 32, _files.ssid(), TS_MED, true, true);
    snprintf(buf, sizeof(buf), "key %s", _files.password());
    c.text(qx + qs + 16, qy + 72, buf, TS_SMALL, true);
    c.text(qx + qs + 16, qy + 104, "then the page opens", TS_SMALL, true);
  } else {
    fqr::draw(c, qx, qy, qs, _files.url());
    c.text(qx + qs + 16, qy + 4, "PHONE JOINED", TS_SMALL, true, true);
    c.textClipped(qx + qs + 16, qy + 36, SCREEN_W - qx - qs - 32, _files.url(), TS_SMALL, true, true);
    c.text(qx + qs + 16, qy + 72, "the page should be open;", TS_SMALL, true);
    c.text(qx + qs + 16, qy + 100, "if not, scan this", TS_SMALL, true);
  }

  c.textTracked(16, 232, "WHAT YOU CAN SEND", TS_SMALL, true, true, 1);
  c.fillRect(16, 256, SCREEN_W - 32, 1, true);
  struct Kind { int icon; const char* name; const char* ext; };
  static const Kind kKinds[6] = {{10, "Books", ".epub"},     {6, "Notes", ".md .txt"},
                                 {11, "Recipes", ".json"},  {5, "Flashcards", ".csv"},
                                 {-1, "Pictures", "photo .bmp"},   {-2, "Fonts", ".cpfont"}};
  for (int i = 0; i < 6; i++) {
    const int tw = (SCREEN_W - 32 - 2 * 8) / 3, th = 96;
    const int tx = 16 + (i % 3) * (tw + 8), ty = 268 + (i / 3) * (th + 8);
    c.drawRect(tx, ty, tw, th, 2, true);
    const int ix = tx + 22, iy = ty + 24;
    if (kKinds[i].icon >= 0) {
      ticons::draw(c, kKinds[i].icon, ix, iy, 30);
    } else if (kKinds[i].icon == -1) {  // a picture: a frame and a hill
      c.drawRect(ix - 13, iy - 11, 26, 22, 2, true);
      c.drawLine(ix - 11, iy + 9, ix - 2, iy - 2, 2, true);
      c.drawLine(ix - 2, iy - 2, ix + 11, iy + 9, 2, true);
    } else {
      c.text(ix - 14, iy - 14, "Aa", TS_SMALL, true, true);
    }
    c.text(tx + 8, ty + 44, kKinds[i].name, TS_SMALL, true, true);
    c.text(tx + 8, ty + 68, kKinds[i].ext, TS_SMALL, true);
  }

  // What the phone has done so far. Written after the fact, because while it
  // was happening the card had the wire this screen draws on.
  c.textTracked(16, 488, "SO FAR", TS_SMALL, true, true, 1);
  c.fillRect(16, 512, SCREEN_W - 32, 1, true);
  const fweb::Counts& n = _files.counts();
  if (_files.touched()) {
    int y = 524;
    if (n.added) {
      if (n.bytes >= 1024)  // counted in KB
        snprintf(buf, sizeof(buf), "%u added \xc2\xb7 %u MB", (unsigned)n.added, (unsigned)(n.bytes / 1024));
      else
        snprintf(buf, sizeof(buf), "%u added \xc2\xb7 %u KB", (unsigned)n.added, (unsigned)n.bytes);
      c.text(16, y, buf, TS_MED, true, true);
      y += 34;
    }
    if (n.removed) {
      snprintf(buf, sizeof(buf), "%u deleted", (unsigned)n.removed);
      c.text(16, y, buf, TS_MED, true);
      y += 34;
    }
    if (n.renamed) {
      snprintf(buf, sizeof(buf), "%u renamed", (unsigned)n.renamed);
      c.text(16, y, buf, TS_MED, true);
      y += 34;
    }
    if (n.pictures) {  // d52: set as the lock screen or the wallpaper
      c.text(16, y, n.pictures == 1 ? "1 picture set" : "pictures set", TS_MED, true);
      y += 34;
    }
    if (n.notes || n.events) {  // d77: the quick-add forms
      if (n.notes && n.events)
        snprintf(buf, sizeof(buf), "%u note%s \xc2\xb7 %u event%s added", (unsigned)n.notes,
                 n.notes == 1 ? "" : "s", (unsigned)n.events, n.events == 1 ? "" : "s");
      else if (n.notes)
        snprintf(buf, sizeof(buf), "%u note%s added", (unsigned)n.notes, n.notes == 1 ? "" : "s");
      else
        snprintf(buf, sizeof(buf), "%u event%s added", (unsigned)n.events, n.events == 1 ? "" : "s");
      c.textClipped(16, y, SCREEN_W - 32, buf, TS_MED, true);
    }
  } else {
    c.text(16, 524, "nothing sent yet", TS_SMALL, true);
  }

  const TRect d = filesDoneRect();
  c.button(d.x, d.y, d.w, d.h, "Done", true, TS_LARGE);
  drawWifiPrompt(c);
}

// --- the font page ------------------------------------------------------------
// The families the card offers, one per row, the one in use wearing a tick.
// The firmware's own face is the first row rather than a separate button: "put
// it back" is the same kind of choice as "use that one", and a REMOVE off to
// one side would say otherwise.
void SettingsScreen::enterFont(ToolsHost& host) {
  _fontHost = &host;
  _fontN = (int8_t)host.fontFamilies(_fontNames, setui::FONT_MAX);
  _fontPage = 0;
  // The preview draws in this slot's face: load it now, once, rather than at
  // every repaint -- a card face is megabytes.
  host.fontEnter(_fontSlot);
}

namespace {
struct FontWho {
  int slot;
  const char* tab;
  const char* name;
};
const FontWho kFontWho[ToolsHost::FONT_SLOTS] = {
    {ToolsHost::FONT_DEVICE, "The device", "THE DEVICE"},
    {ToolsHost::FONT_READER, "Books", "BOOKS"},
    {ToolsHost::FONT_NOTES, "Notes", "NOTES"},
    {ToolsHost::FONT_CARDS, "Cards", "FLASHCARDS"},
    {ToolsHost::FONT_RECIPES, "Recipes", "RECIPES"},
};
// What each face is shown with: a line that has Thai, Latin and a number.
constexpr const char* kFontSample = "\xe0\xb8\xaa\xe0\xb8\xa7\xe0\xb8\xb1\xe0\xb8\xaa\xe0\xb8\x94"
                                    "\xe0\xb8\xb5 \xc2\xb7 Hello \xc2\xb7 Xin ch\xc3\xa0o 123";
}  // namespace

// d29 (kit "Settings, Font"): one page instead of two. The tabs say whose
// text; the preview is that text's face; the rows are the faces, built-in
// ones each drawn in itself, then the card's families.
void SettingsScreen::renderFont(ToolsHost& host, ToolsCanvas& c) {
  using namespace setui;
  drawTopBar(c, "FONT");
  const int slot = _fontSlot < ToolsHost::FONT_SLOTS ? _fontSlot : 0;
  const int tabOn = fontTabOf(slot);
  for (int t = 0; t < FONT_TABS; t++) {
    const TRect r = fontTabRect(t);
    const char* label = t < 3 ? kFontWho[t].tab : (tabOn == 3 ? kFontWho[slot].tab : "More...");
    if (t == tabOn) {
      c.fillRect(r.x, r.y, r.w, r.h, true);
      c.textInBox(r.x, r.y, r.w, r.h, label, TS_SMALL, false, true);
    } else {
      c.drawRect(r.x, r.y, r.w, r.h, 2, true);
      c.textInBox(r.x, r.y, r.w, r.h, label, TS_SMALL, true);
    }
  }

  // The preview, in the face this text wears now.
  const char* chosen = host.fontFor(slot);
  const char* shown = chosen[0] ? chosen : host.typefaceName(0);
  {
    const TRect p = FONT_PREVIEW;
    c.fillRect(p.x + 5, p.y + 5, p.w, p.h, true);  // the kit's offset shadow
    c.fillRect(p.x, p.y, p.w, p.h, false);
    c.drawRect(p.x, p.y, p.w, p.h, 2, true);
    char head[48];
    snprintf(head, sizeof(head), "PREVIEW \xc2\xb7 %s", shown);
    for (char* q = head; *q; q++)
      if (*q >= 'a' && *q <= 'z') *q = (char)(*q - 32);
    c.textClipped(p.x + 14, p.y + 10, p.w - 28, head, TS_SMALL, true, true);
    c.fillRect(p.x + 14, p.y + 40, p.w - 28, 1, true);
    host.fontContent(true);
    c.textClipped(p.x + 14, p.y + 48, p.w - 28,
                  "\xe0\xb8\xad\xe0\xb9\x88\xe0\xb8\xb2\xe0\xb8\x99\xe0\xb9\x80\xe0\xb8\xa5\xe0\xb9\x88"
                  "\xe0\xb8\x99\xe0\xb8\x81\xe0\xb9\x88\xe0\xb8\xad\xe0\xb8\x99\xe0\xb8\x99\xe0\xb8\xad"
                  "\xe0\xb8\x99",
                  TS_MED, true, true);
    c.textClipped(p.x + 14, p.y + 82, p.w - 28, "The quick brown fox jumps over", TS_MED, true);
    c.textClipped(p.x + 14, p.y + 114, p.w - 28, "the lazy dog. Ti\xe1\xba\xbfng Vi\xe1\xbb\x87t.", TS_MED,
                  true);
    host.fontContent(false);
  }

  // The built-in faces, each a line in itself; the chosen row is black.
  const int builtIns = host.typefaceCount() < FONT_BI_MAX ? host.typefaceCount() : FONT_BI_MAX;
  c.textTracked(16, FONT_BI_HEAD, "BUILT IN", TS_SMALL, true, true, 1);
  c.fillRect(16, FONT_BI_HEAD + 24, SCREEN_W - 32, 1, true);
  for (int i = 0; i < builtIns; i++) {
    const TRect r = fontRect(i, builtIns);
    const char* name = host.typefaceName(i);
    const bool on = i == 0 ? !chosen[0] : strcmp(chosen, name) == 0;
    if (on) c.fillRect(r.x - 16, r.y, r.w + 32, r.h, true);
    char lbl[48];
    snprintf(lbl, sizeof(lbl), "%s%s", name, i == 0 ? "  default" : "");
    c.text(r.x, r.y + 4, lbl, TS_SMALL, !on, true);
    host.typefaceDraw(i);
    c.textClipped(r.x, r.y + 30, r.w - 40, kFontSample, TS_MED, !on);
    host.fontContent(false);
    if (on) {
      const int cy = r.y + r.h / 2;
      c.drawLine(r.x + r.w - 30, cy, r.x + r.w - 20, cy + 10, 3, false);
      c.drawLine(r.x + r.w - 20, cy + 10, r.x + r.w, cy - 10, 3, false);
    } else {
      c.fillRect(r.x, r.y + r.h + 1, r.w, 1, true);
    }
  }

  // The card's families: names only -- drawing each in itself would read
  // megabytes per row. The preview shows one once it is chosen.
  c.textTracked(16, FONT_CARD_HEAD, "ON THE CARD", TS_SMALL, true, true, 1);
  c.fillRect(16, FONT_CARD_HEAD + 24, SCREEN_W - 32, 1, true);
  const int cardN = _fontN > 0 ? _fontN : 0;
  const int pages = (cardN + FONT_PER - 1) / FONT_PER;
  for (int k = 0; k < FONT_PER; k++) {
    const int idx = _fontPage * FONT_PER + k;
    if (idx >= cardN) break;
    const TRect r = fontRect(builtIns + k, builtIns);
    const char* name = _fontNames[idx];
    const bool on = strcmp(chosen, name) == 0;
    if (on) c.fillRect(r.x - 16, r.y, r.w + 32, r.h, true);
    c.text(r.x, r.y + (r.h - c.textHeight(TS_MED)) / 2, name, TS_MED, !on, true);
    const char* tag = "card";
    c.text(r.x + r.w - c.textWidth(tag, TS_SMALL), r.y + (r.h - c.textHeight(TS_SMALL)) / 2, tag,
           TS_SMALL, !on);
    if (!on) c.fillRect(r.x, r.y + r.h + 1, r.w, 1, true);
  }
  if (pages > 1) {
    char buf[24];
    snprintf(buf, sizeof(buf), "%d / %d", _fontPage + 1, pages);
    c.textCentered(SCREEN_W / 2, fontPagerY() + 10, buf, TS_SMALL, true);
    if (_fontPage > 0) {
      const TRect p = fontPagerPrev();
      c.button(p.x, p.y, p.w, p.h, "< Prev", false, TS_SMALL);
    }
    if (_fontPage < pages - 1) {
      const TRect n = fontPagerNext();
      c.button(n.x, n.y, n.w, n.h, "Next >", false, TS_SMALL);
    }
  }
  if (_fontN <= 0) {
    const int y0 = FONT_CARD_Y0 + 6;
    c.text(16, y0, _fontN < 0 ? "No card found." : "No fonts on the card yet.", TS_MED, true);
    c.text(16, y0 + 40, "Put a family's folder in /fonts:", TS_SMALL, true);
    c.text(16, y0 + 68, "/fonts/Literata/Literata_10.cpfont", TS_SMALL, true, true);
  }
  if (_note) c.textCentered(SCREEN_W / 2, 776, _note, TS_SMALL, true);
}

bool SettingsScreen::tapFont(ToolsHost& host, int x, int y) {
  using namespace setui;
  _note = nullptr;
  // The tabs: whose text. More... goes to Flashcards, then Recipes and back.
  for (int t = 0; t < FONT_TABS; t++) {
    if (!fontTabRect(t).hit(x, y)) continue;
    int slot = t;
    if (t == 3) slot = _fontSlot == ToolsHost::FONT_CARDS ? ToolsHost::FONT_RECIPES : ToolsHost::FONT_CARDS;
    if (slot == _fontSlot) return false;
    host.beep(0);
    _fontSlot = (int8_t)slot;
    host.fontEnter(_fontSlot);
    // Loading a card face takes the panel's bus with it: draw from nothing.
    host.refresh(true);
    return false;
  }
  const int builtIns = host.typefaceCount() < FONT_BI_MAX ? host.typefaceCount() : FONT_BI_MAX;
  const int cardN = _fontN > 0 ? _fontN : 0;
  const int pages = (cardN + FONT_PER - 1) / FONT_PER;
  if (pages > 1 && y >= fontPagerY()) {
    if (_fontPage > 0 && fontPagerPrev().hit(x, y)) {
      _fontPage--;
      host.beep(0);
      return true;
    }
    if (_fontPage < pages - 1 && fontPagerNext().hit(x, y)) {
      _fontPage++;
      host.beep(0);
      return true;
    }
    return false;
  }
  const char* pick = nullptr;
  for (int i = 0; i < builtIns && !pick; i++)
    if (fontRect(i, builtIns).hit(x, y)) pick = i == 0 ? "" : host.typefaceName(i);
  for (int k = 0; k < FONT_PER && !pick; k++) {
    const int idx = _fontPage * FONT_PER + k;
    if (idx >= cardN) break;
    if (fontRect(builtIns + k, builtIns).hit(x, y)) pick = _fontNames[idx];
  }
  if (!pick) return false;
  host.beep(1);
  if (!host.fontSet(_fontSlot, pick)) {
    _note = "that family could not be read";
    return true;
  }
  host.fontEnter(_fontSlot);  // the preview wears it at once
  // Every glyph on the panel may have changed, and reading the card took the
  // panel's bus with it.
  host.refresh(true);
  return false;
}

// d59: what scanning the phone page's code does, by what it was opened for.
const char* SettingsScreen::scanLine() const {
  switch (_phoneMode) {
    case cweb::M_CLOCK: return "Scan to send your phone's time";
    case cweb::M_PLACE: return "Scan to set the weather location";
    case cweb::M_SYNC: return "Scan to sign in to KOReader";
    default: return "Scan to add your home Wi-Fi";
  }
}

// --- the clock page -----------------------------------------------------------
// The same two pairing steps as the files page, because it is the same act,
// and then a third state the files page has no equivalent of: the phone's page
// sends the time by itself on load, so the device can say what it now believes
// without anybody pressing anything.
void SettingsScreen::renderClock(ToolsHost& host, ToolsCanvas& c) {
  using namespace setui;
  static const char* kBar[] = {"HOME WI-FI", "CLOCK", "WEATHER LOCATION", "KOREADER SYNC", "WITH MY PHONE"};
  drawTopBar(c, kBar[_phoneMode <= cweb::M_ALL ? _phoneMode : 0]);
  char buf[72];
  const bool clockMode = _phoneMode == cweb::M_CLOCK;

  if (_netStage == 1) {
    c.textCentered(SCREEN_W / 2, 260, "CONNECTING", TS_MED, true, true);
    c.textCentered(SCREEN_W / 2, 320, _netName, TS_LARGE, true);
    c.textCentered(SCREEN_W / 2, 400, "asking the internet for the time", TS_MED, true);
    c.textCentered(SCREEN_W / 2, 436, "this takes up to half a minute", TS_SMALL, true);
    return;
  }
  if (_phoneMode == cweb::M_SYNC && _koCheck) {
    char name[kosync::USER_MAX] = "";
    kosync::savedUser(host.prefs(), kosync::Use::KOReader, name, sizeof(name));
    const char* head = "CHECKING THE ACCOUNT";
    const char* l1 = "asking the KOReader server";
    const char* l2 = "over the home Wi-Fi";
    char why[64] = "";
    if (_koCheck == 2) {
      if (_koRes == kosync::Result::Ok) {
        head = "SIGNED IN TO KOREADER";
        l1 = "the server knows this account;";
        l2 = "KOReader syncs your reading now";
      } else if (_koRes == kosync::Result::AuthFailed) {
        head = "NOT SIGNED IN";
        l1 = "the server refused this name or";
        l2 = "password - check them and send again";
      } else {
        head = "SAVED, NOT CHECKED";
        if (homenet::haveWifi(host.prefs())) kosync::why(host.prefs(), _koRes, why, sizeof(why));
        else snprintf(why, sizeof(why), "no home Wi-Fi to reach the server");
        l1 = why;
        l2 = "the first sync will tell";
      }
    }
    c.textCentered(SCREEN_W / 2, 160, head, TS_MED, true, true);
    if (name[0]) {
      const TSize vs = c.textWidth(name, TS_LARGE, true) <= SCREEN_W - 32 ? TS_LARGE : TS_MED;
      c.textCentered(SCREEN_W / 2, 230, name, vs, true, true);
    }
    c.fillRect(48, 320, SCREEN_W - 96, 1, true);
    c.textCentered(SCREEN_W / 2, 350, l1, TS_SMALL, true);
    c.textCentered(SCREEN_W / 2, 378, l2, TS_SMALL, true);
    if (_koCheck == 2) {
      const TRect d = clockDoneRect();
      c.button(d.x, d.y, d.w, d.h, "Done", true);
    }
    return;
  }
  if (_netStage == 2) {
    const bool ok = _netResult == homenet::Result::Ok;
    c.textCentered(SCREEN_W / 2, 120, ok ? "THE CLOCK IS SET" : "NOT SET", TS_MED, true, true);
    int hh = 0, mm = 0;
    if (ok && host.clockHHMM(hh, mm)) {
      snprintf(buf, sizeof(buf), "%02d:%02d", hh, mm);
      c.textCentered(SCREEN_W / 2, 220, buf, TS_HUGE, true, true);
      snprintf(buf, sizeof(buf), "from the internet, through %s", _netName);
      c.textCentered(SCREEN_W / 2, 340, buf, TS_SMALL, true);
    } else if (!ok) {
      c.textCentered(SCREEN_W / 2, 220, homenet::describe(_netResult), TS_LARGE, true);
      const char* hint = "";
      switch (_netResult) {
        case homenet::Result::NotFound: hint = "is the router on and in range?"; break;
        case homenet::Result::Refused: hint = "check it: Settings > Home Wi-Fi"; break;
        case homenet::Result::NoInternet: hint = "the Wi-Fi works; the internet did not"; break;
        case homenet::Result::ClockRefused: hint = "restart the device and try again"; break;
        default: hint = "set it from the phone once first"; break;
      }
      c.textCentered(SCREEN_W / 2, 300, hint, TS_MED, true);
    }
    c.textCentered(SCREEN_W / 2, 440, "the Wi-Fi is off again", TS_SMALL, true);
    const TRect d = clockDoneRect();
    c.button(d.x, d.y, d.w, d.h, "Done", true, TS_LARGE);
    return;
  }

  if (!_clockOk) {
    c.textCentered(SCREEN_W / 2, 320, "could not start Wi-Fi", TS_LARGE, true, true);
    const TRect d = clockDoneRect();
    c.button(d.x, d.y, d.w, d.h, "Back", true, TS_LARGE);
    return;
  }

  if (!clockMode && phoneDone()) {
    // d59: what the page was for has arrived; the time came along unasked.
    Preferences& p = host.prefs();
    char v[72] = "";
    const char* head = "SAVED";
    const char* l1 = "";
    const char* l2 = "";
    if (_phoneMode == cweb::M_PLACE) {
      head = "WEATHER LOCATION SAVED";
      wx::city(p, v, sizeof(v));
      l1 = "Climate fetches the weather there";
      l2 = "over the home Wi-Fi";
    } else if (_phoneMode == cweb::M_SYNC) {
      head = "SIGNED IN TO KOREADER";
      kosync::user(p, v, sizeof(v));
      l1 = "KOReader syncs your reading now;";
      l2 = "switch in Settings > Reading sync";
    } else {
      head = "HOME WI-FI SAVED";
      homenet::wifiName(p, v, sizeof(v));
      l1 = "the clock, sync and updates";
      l2 = "use it from now on";
    }
    c.textCentered(SCREEN_W / 2, 160, head, TS_MED, true, true);
    const TSize vs = c.textWidth(v, TS_LARGE, true) <= SCREEN_W - 32 ? TS_LARGE : TS_MED;
    c.textCentered(SCREEN_W / 2, 230, v, vs, true, true);
    c.fillRect(48, 320, SCREEN_W - 96, 1, true);
    c.textCentered(SCREEN_W / 2, 350, l1, TS_SMALL, true);
    c.textCentered(SCREEN_W / 2, 378, l2, TS_SMALL, true);
    if (_phoneMode == cweb::M_WIFI || _phoneMode == cweb::M_ALL) {
      c.textCentered(SCREEN_W / 2, 440, "a backup Wi-Fi can go on the", TS_SMALL, true);
      c.textCentered(SCREEN_W / 2, 468, "same page, if you want one", TS_SMALL, true);
    }
  } else if (_clock.wasRefused() && clockMode) {
    // The phone did its half. Saying "waiting for the phone" here would send
    // somebody back to a QR code that was never the problem.
    c.textCentered(SCREEN_W / 2, 120, "THE PHONE SENT THE TIME", TS_MED, true, true);
    c.textCentered(SCREEN_W / 2, 200, "the clock has not started yet", TS_LARGE, true);
    c.fillRect(48, 260, SCREEN_W - 96, 1, true);
    c.textCentered(SCREEN_W / 2, 300, "The time was written to the clock chip,", TS_SMALL, true);
    c.textCentered(SCREEN_W / 2, 328, "which has not begun keeping it. That", TS_SMALL, true);
    c.textCentered(SCREEN_W / 2, 356, "happens on a device just flashed, or", TS_SMALL, true);
    c.textCentered(SCREEN_W / 2, 384, "one whose backup cell ran flat.", TS_SMALL, true);
    c.textCentered(SCREEN_W / 2, 440, "Restart the device. The time is usually", TS_SMALL, true);
    c.textCentered(SCREEN_W / 2, 468, "there afterwards, and right -- the chip", TS_SMALL, true);
    c.textCentered(SCREEN_W / 2, 496, "kept what it was given.", TS_SMALL, true);
  } else if (_clock.wasSet() && clockMode) {
    c.textCentered(SCREEN_W / 2, 120, "THE CLOCK IS SET", TS_MED, true, true);
    int hh = 0, mm = 0;
    if (host.clockHHMM(hh, mm)) {
      snprintf(buf, sizeof(buf), "%02d:%02d", hh, mm);
      c.textCentered(SCREEN_W / 2, 220, buf, TS_HUGE, true, true);
    }
    c.textCentered(SCREEN_W / 2, 340, "from the phone that just joined", TS_MED, true);
    c.fillRect(48, 400, SCREEN_W - 96, 1, true);
    if (_clock.wifiSaved()) {
      char name[homenet::SSID_MAX];
      homenet::wifiName(host.prefs(), name, sizeof(name));
      snprintf(buf, sizeof(buf), "home Wi-Fi saved: %s", name);
      c.textCentered(SCREEN_W / 2, 430, buf, TS_SMALL, true);
      c.textCentered(SCREEN_W / 2, 458, "next time, the clock can come", TS_SMALL, true);
      c.textCentered(SCREEN_W / 2, 486, "from the internet instead", TS_SMALL, true);
    } else {
      c.textCentered(SCREEN_W / 2, 430, "The time zone came with it. Somewhere", TS_SMALL, true);
      c.textCentered(SCREEN_W / 2, 458, "else one day? Send again, or save your", TS_SMALL, true);
      c.textCentered(SCREEN_W / 2, 486, "Wi-Fi: Settings > Home Wi-Fi.", TS_SMALL, true);
    }
    c.textCentered(SCREEN_W / 2, CLOCK_BIG_Y, "it keeps time on its own from now on,", TS_SMALL,
                   true);
    c.textCentered(SCREEN_W / 2, CLOCK_BIG_Y + 28, "through reboots and reflashes", TS_SMALL, true);
  } else {
    // d29 (kit "Clock"): what the device believes now, one code, one line
    // saying what scanning it does, and the two ways out at the foot.
    static const char* kDay[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    static const char* kMon[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                   "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const char* what = clockMode ? "NOW" : _phoneMode == cweb::M_PLACE ? "PLACE NOW"
                                       : _phoneMode == cweb::M_SYNC    ? "ACCOUNT"
                                                                        : "SAVED NOW";
    c.textTrackedCentered(SCREEN_W / 2, 60, what, TS_SMALL, true, true, 1);
    int y = 0, mo = 0, d = 0, hh = 0, mm = 0;
    Preferences& pp = host.prefs();
    if (_phoneMode == cweb::M_PLACE) {
      if (wx::haveCity(pp)) wx::city(pp, buf, sizeof(buf));
      else snprintf(buf, sizeof(buf), "none yet");
    } else if (_phoneMode == cweb::M_SYNC) {
      if (kosync::haveSaved(pp, kosync::Use::KOReader)) kosync::savedUser(pp, kosync::Use::KOReader, buf, sizeof(buf));
      else snprintf(buf, sizeof(buf), "not signed in");
    } else if (!clockMode) {
      if (homenet::haveWifi(pp)) homenet::wifiName(pp, buf, sizeof(buf));
      else snprintf(buf, sizeof(buf), "none saved yet");
    } else if (host.clockDate(y, mo, d) && host.clockHHMM(hh, mm) && mo >= 1 && mo <= 12) {
      // Day of the week, Sakamoto's way: no table of years needed.
      static const int t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
      const int yy = mo < 3 ? y - 1 : y;
      const int wd = (yy + yy / 4 - yy / 100 + yy / 400 + t[mo - 1] + d) % 7;
      snprintf(buf, sizeof(buf), "%s %d %s \xc2\xb7 %02d:%02d", kDay[wd], d, kMon[mo - 1], hh, mm);
    } else {
      snprintf(buf, sizeof(buf), "not set yet");
    }
    c.textCentered(SCREEN_W / 2, 86, buf, TS_MED, true, true);
    const bool joined = _clock.hasClient();
    const int qx = FILES_QR_X, qy = 132;
    c.fillRect(qx - 8 + 5, qy - 8 + 5, FILES_QR + 16, FILES_QR + 16, true);  // the kit's shadow
    c.fillRect(qx - 8, qy - 8, FILES_QR + 16, FILES_QR + 16, false);
    c.drawRect(qx - 8, qy - 8, FILES_QR + 16, FILES_QR + 16, 2, true);
    if (_clock.home()) {
      // d37: on the home Wi-Fi: the page's address, the phone on the same network.
      char nm[homenet::SSID_MAX];
      homenet::wifiName(host.prefs(), nm, sizeof(nm));
      fqr::draw(c, qx, qy, FILES_QR, _clock.homeUrl());
      c.textCentered(SCREEN_W / 2, 404, scanLine(), TS_MED, true, true);
      snprintf(buf, sizeof(buf), "phone on %s", nm);
      c.textCentered(SCREEN_W / 2, 444, buf, TS_SMALL, true);
      c.textCentered(SCREEN_W / 2, 472, "or open toybox.local", TS_SMALL, true);
      const TRect o = clockOwnRect();
      c.button(o.x, o.y, o.w, o.h, "Use the Sticky's own Wi-Fi", false, TS_SMALL);
    } else if (!joined) {
      const String wifi = _clock.wifiPayload();
      fqr::draw(c, qx, qy, FILES_QR, wifi.c_str());
      c.textCentered(SCREEN_W / 2, 404, scanLine(), TS_MED, true, true);
      snprintf(buf, sizeof(buf), "or join the Wi-Fi %s", _clock.ssid());
      c.textCentered(SCREEN_W / 2, 444, buf, TS_SMALL, true);
      snprintf(buf, sizeof(buf), "key %s", _clock.password());
      c.textCentered(SCREEN_W / 2, 472, buf, TS_SMALL, true);
    } else {
      fqr::draw(c, qx, qy, FILES_QR, _clock.url());
      c.textCentered(SCREEN_W / 2, 404, "Phone joined", TS_MED, true, true);
      c.textCentered(SCREEN_W / 2, 444, clockMode ? "its page sends the time by itself;" : "fill in its page on the phone;",
                     TS_SMALL, true);
      c.textCentered(SCREEN_W / 2, 472, "if it did not open, scan this", TS_SMALL, true);
    }
    const bool net = clockMode && !joined && netReady(host);
    if (net) {
      const TRect n = clockNetRect();
      c.button(n.x, n.y, n.w, n.h, "From the internet", false, TS_SMALL);
    }
    const TRect dn = net ? clockDoneHalf() : clockDoneRect();
    c.button(dn.x, dn.y, dn.w, dn.h, "Done", true, TS_LARGE);
    drawWifiPrompt(c);
    return;
  }

  const TRect d = clockDoneRect();
  c.button(d.x, d.y, d.w, d.h, "Done", true, TS_LARGE);
}

bool SettingsScreen::netReady(ToolsHost& host) {
  return homenet::haveWifi(host.prefs()) && homenet::haveTz(host.prefs());
}

bool SettingsScreen::tapClock(ToolsHost& host, int x, int y) {
  if (_phoneMode == cweb::M_SYNC && _koCheck == 1) return false;  // d62: while it asks the server
  if (_wifiPromptTitle) {  // the popup first: any tap takes it down
    _wifiPromptTitle = nullptr;
    host.beep(0);
    return true;
  }
  if (_netStage == 0 && _clockOk && _clock.home() && !_clock.wasSet() && setui::clockOwnRect().hit(x, y)) {
    host.beep(1);
    _clock.stop();
    _clockOk = _clock.start(host.prefs(), false);  // the Sticky's own access point
    _clockSawClient = false;
    host.refresh(true);
    return false;
  }
  if (_netStage == 0 && _clockOk && _phoneMode == cweb::M_CLOCK && !_clock.hasClient() && !_clock.wasSet() &&
      !_clock.wasRefused() && netReady(host) && setui::clockNetRect().hit(x, y)) {
    host.beep(1);
    leaveClock();  // the device's own access point down before joining the router
    homenet::wifiName(host.prefs(), _netName, sizeof(_netName));
    _netStage = 1;
    host.refresh(true);  // the QR code goes; the next tick does the waiting
    return false;
  }
  if (_netStage == 1) return false;  // nothing to press while it connects
  const bool netOffered = _netStage == 0 && _clockOk && _phoneMode == cweb::M_CLOCK && !_clock.hasClient() &&
                          !_clock.wasSet() && !_clock.wasRefused() && netReady(host);
  if (setui::clockDoneRect().hit(x, y) && !(netOffered && setui::clockNetRect().hit(x, y))) {
    leavePhone(host);
    return false;
  }
  return false;
}

// d59: the phone page, opened for one thing (cweb::M_*), going back to `back`.
void SettingsScreen::openPhone(ToolsHost& host, uint8_t mode, uint8_t back, bool tryHome) {
  host.beep(1);
  clockInfo(host);
  _phoneMode = mode;
  _phoneBack = back;
  _koCheck = 0;
  _koPrev = kosync::use(host.prefs());
  _wifiPromptTitle = nullptr;
  if (tryHome && homenet::canJoin(host.prefs())) {
    char nm[homenet::SSID_MAX];
    homenet::wifiName(host.prefs(), nm, sizeof(nm));
    busy(host, "Joining your Wi-Fi", nm);
  }
  _clockOk = _clock.start(host.prefs(), tryHome, mode);
  // Setup's own phone steps use the Sticky's own Wi-Fi by design: no popup.
  if (tryHome) wifiPrompt(host, _clock.homeFailed(), mode == cweb::M_WIFI || mode == cweb::M_ALL);
  _netStage = 0;
  _clockSawClient = false;
  _clockSawSet = false;
  _page = 6;
  // Full: a QR code with the last screen ghosted through it is one a camera
  // may refuse.
  host.refresh(true);
}

void SettingsScreen::leavePhone(ToolsHost& host) {
  _netStage = 0;
  leaveClock();
  if (_setupPhone) {
    _setupPhone = false;
    _page = 10 + setui::SU_SYNC;
  } else {
    backFromPhone();
  }
  host.beep(1);
  host.refresh(true);  // the page was mostly QR; a difference of one is worse
}

// What the phone page was opened for has arrived.
bool SettingsScreen::phoneDone() const {
  switch (_phoneMode) {
    case cweb::M_CLOCK: return _clock.wasSet() || _clock.wasRefused();
    case cweb::M_PLACE: return _clock.placeSaved();
    case cweb::M_SYNC: return _clock.accountSaved();
    default: return _clock.wifiSaved();
  }
}

// Both ways out of the clock page go through here: the access point comes down
// with the screen that raised it, never after.
// The phone page goes back where it was opened from. d73: back on setup's
// Home Wi-Fi step, a newly saved Wi-Fi asks the internet for the time (the
// step shows it), and a time the phone sent is simply the time now.
void SettingsScreen::backFromPhone() {
  _page = _phoneBack;
  if (_page != 10 + setui::SU_WIFI) return;
  if (_phoneMode == cweb::M_CLOCK && _clock.wasSet()) {
    _clockStep = 0;
  } else if (_phoneMode == cweb::M_WIFI && _clock.wifiSaved() &&
             !(_clockStep == 2 && _clockRes == homenet::Result::Ok)) {
    _clockTried = true;
    _clockStep = 1;
  }
}

void SettingsScreen::leaveClock() {
  if (!_clockOk) return;
  _clock.stop();
  _clockOk = false;
  _clockSawClient = false;
  _clockSawSet = false;
}

bool SettingsScreen::tapFiles(ToolsHost& host, int x, int y) {
  if (_wifiPromptTitle) {  // the popup first: any tap takes it down
    _wifiPromptTitle = nullptr;
    host.beep(0);
    return true;
  }
  if (_filesOk && _files.home() && setui::filesOwnRect().hit(x, y)) {
    host.beep(1);
    _files.stop();
    _filesOk = _files.start(host, false);  // the Sticky's own access point
    _filesSawClient = false;
    host.refresh(true);  // a new code: drawn clean
    return false;
  }
  if (setui::filesDoneRect().hit(x, y)) {
    leaveFiles();
    _page = 0;
    host.beep(1);
    // The card may have been claimed a moment ago, so the panel starts again
    // from nothing rather than from a difference.
    host.refresh(true);
    return false;
  }
  return false;
}

void SettingsScreen::render(ToolsHost& host, ToolsCanvas& c) {
  if (inTour()) {
    tour::render(c, _page - setui::TOUR_PAGE0);
    return;
  }
  if (inSetup()) {
    renderSetup(host, c);
    return;
  }
  if (_page == 1 || _page == 23) {
    renderLock(host, c);
    return;
  }
  if (_page == 2) {
    renderWall(host, c);
    return;
  }
  if (_page == 5) {
    renderLockPic(host, c);
    return;
  }
  if (_page == 4) {
    renderFiles(host, c);
    return;
  }
  if (_page == 6) {
    renderClock(host, c);
    return;
  }
  if (_page == 9) {
    renderUpdate(host, c);
    return;
  }
  if (_page == 8) {
    renderFont(host, c);
    return;
  }
  if (_page == 3) {
    renderApps(host, c);
    return;
  }
  if (_page == 20) {
    renderDash(host, c);
    return;
  }
  if (_page == 21) {
    renderSync(host, c);
    return;
  }
  if (_page == 22) {
    renderHomeStyle(host, c);
    return;
  }
  if (_page == 24) {
    renderDown(host, c);
    return;
  }
  drawTopBar(c, "SETTINGS");

  using namespace setui;
  // The tabs: the open one filled.
  {
    static const char* kTabs[TAB_COUNT] = {"LOOK", "CONNECT", "DEVICE"};
    for (int t = 0; t < TAB_COUNT; t++) {
      const TRect r = tabRect(t);
      const bool on = t == _tab;
      if (on) c.fillRect(r.x, r.y, r.w, r.h, true);
      else c.drawRect(r.x, r.y, r.w, r.h, 2, true);
      const char* lab = kTabs[t];  // d33 (owner): the name alone, no count
      const int tw = c.textTrackedWidth(lab, TS_SMALL, true, 1);
      c.textTracked(r.x + (r.w - tw) / 2, r.y + (r.h - c.textHeight(TS_SMALL)) / 2, lab, TS_SMALL,
                    !on, true, 1);
    }
  }

  // Each row: icon, name, and the CURRENT VALUE on the right -- the page
  // answers before it is asked. A chevron on the rows that open pages.
  char apps[16];
  snprintf(apps, sizeof(apps), "%d shown", appvis::shown());
  // The clock row answers the question it exists for before it is tapped: the
  // time the device believes, or that it has never been told one.
  char clockV[12];
  {
    int hh = 0, mm = 0;
    if (host.clockHHMM(hh, mm))
      snprintf(clockV, sizeof(clockV), "%02d:%02d", hh, mm);
    else
      snprintf(clockV, sizeof(clockV), "not set");
  }
  // d59: the Home Wi-Fi row names the network saved, or says there is none.
  char wifiV[homenet::SSID_MAX] = "none";
  if (homenet::haveWifi(host.prefs())) homenet::wifiName(host.prefs(), wifiV, sizeof(wifiV));
  if (homenet::airplane(host.prefs())) snprintf(wifiV, sizeof(wifiV), "off: airplane");
  // The version, as far as it fits beside the row's name: a development
  // build's "-7-gab89111" tail is for the service screen, not this row.
  char upV[24] = "";
  if (ota::Device* d = host.otaDevice()) shortVersion(d->version(), upV, sizeof(upV));
  char sleepV[12];
  {
    const int m = lock::SLEEP_MINUTES[lock::config().sleepIdx];
    if (m) snprintf(sleepV, sizeof(sleepV), "%d min", m);
    else snprintf(sleepV, sizeof(sleepV), "never");
  }
  const int dnPick = qopen::get(host.prefs());
  const char* dnV = dnPick == qopen::BOOK ? "last book"
                    : dnPick == qopen::LAST ? "last app"
                    : qopen::gameOf(dnPick) ? gicons::NAMES[qopen::idxOf(dnPick)]
                                            : ticons::NAMES[qopen::idxOf(dnPick)];
  struct Row {
    int act;
    const char* name;
    const char* value;
    bool page;  // opens a page of its own
  };
  const Row rows[ACT_COUNT] = {
      {ACT_HOME, "Home screen", homestyle::NAMES[homestyle::get(host.prefs())], true},
      {ACT_WALL, "Wallpaper", wallimg::have() ? "set" : "none", true},
      {ACT_LOCK, "Lock screen", emptyLabelSmall(lock::config().empty), true},
      {ACT_FONT, "Font", host.fontFor(ToolsHost::FONT_DEVICE)[0]
                             ? host.fontFor(ToolsHost::FONT_DEVICE)
                             : host.typefaceName(0),
       true},
      {ACT_APPS, "Apps on the hub", apps, true},
      {ACT_FILES, "Add files over Wi-Fi", "", true},
      {ACT_CLOCK, "Clock", clockV, true},
      {ACT_WIFI, "Home Wi-Fi", wifiV, true},
      {ACT_AIR, "Airplane mode", homenet::airplane(host.prefs()) ? "on" : "off", true},
      {ACT_SYNC, "Reading sync",
       !kosync::haveAccount(host.prefs()) ? "off" : kosync::isReadest(host.prefs()) ? "Readest" : "KOReader",
       true},
      {ACT_SOUND, "Sound", "", false},
      {ACT_VOLUME, "Volume", "", false},
      {ACT_SETUP, "Setup", "run again", true},
      {ACT_UPDATE, "Update & about", upV, true},
      {ACT_CARE, "Battery care 80%", "", false},
      {ACT_SLEEP, "Sleep & wake", sleepV, true},
      {ACT_DOWN, "Quick open", dnV, true},
      {ACT_DASH, "Charging dashboard", host.chargeDash() ? dashPicShort(host.chargePic()) : "Off",
       true},
  };
  for (const Row& r : rows) {
    if (TAB_OF[r.act] != _tab) continue;
    const TRect a = actionRect(r.act);
    c.fillRect(a.x, a.y + a.h + (BTN_STEP - a.h) / 2, a.w, 1, true);  // the row's hairline
    if (r.act == ACT_CARE) {
      lightSwitch(c, a.x + a.w - SWITCH_W - 4, a.y + (a.h - SWITCH_H) / 2, host.batteryCare());
    } else if (r.act == ACT_SOUND) {
      // d18: Sound and Volume are one row -- Off / Low / Mid / High.
      static const char* kVol[4] = {"Off", "Low", "Mid", "High"};
      const int lv = host.soundLevel();  // 0 = off, 1..3
      for (int k = 0; k < 4; k++) {
        const TRect g = soundSeg(k);
        const bool sel = lv == k;
        if (sel) c.fillRect(g.x, g.y, g.w, g.h, true);
        else c.drawRect(g.x, g.y, g.w, g.h, 2, true);
        c.textInBox(g.x, g.y, g.w, g.h, kVol[k], TS_SMALL, !sel, true);
      }
    }
    const bool inverted = false;
    if (inverted) c.fillRect(a.x, a.y, a.w, a.h, true);
    setico::draw(c, r.act, a.x + 22, a.y + a.h / 2, !inverted);
    c.text(a.x + 52, a.y + (a.h - c.textHeight(TS_MED)) / 2, r.name, TS_MED, !inverted);
    int rx = a.x + a.w - 8;
    if (r.page) {
      // The chevron: two strokes, quieter than a glyph and always the same.
      const int cy = a.y + a.h / 2;
      c.drawLine(rx - 14, cy - 9, rx - 5, cy, 2, !inverted);
      c.drawLine(rx - 5, cy, rx - 14, cy + 9, 2, !inverted);
      rx -= 26;
    }
    if (r.value[0]) {
      const int vw = c.textWidth(r.value, TS_MED, true);
      c.text(rx - vw, a.y + (a.h - c.textHeight(TS_MED)) / 2, r.value, TS_MED, !inverted, true);
    }
  }

  // The version, quietly at the foot of every tab (kit), so "which one am I
  // running?" is answered without opening Update & about.
  if (upV[0]) {
    char ver[40];
    snprintf(ver, sizeof(ver), "Toybox %s", upV);
    c.textCentered(SCREEN_W / 2, ROOT_VER_Y, ver, TS_SMALL, true);
  }
  if (_note) c.textCentered(SCREEN_W / 2, 776, _note, TS_SMALL, true);
}

// --- the apps page ------------------------------------------------------------
// Which apps the hub's folders show, as the checkbox list the main settings
// page used to carry. On its own page both it and the buttons stopped elbowing
// each other for height.
void SettingsScreen::renderApps(ToolsHost& host, ToolsCanvas& c) {
  (void)host;
  drawTopBar(c, "APPS");

  c.textTracked(16, 56, "SHOW ON THE HUB", TS_MED, true, false, 1);

  walkList(g_appsPage, [&c](const applist::Item& it, const applist::Group& grp, int headTop,
                            int rowTop, int col, bool first) {
    const int x = COL_X[col];
    if (first) {
      // Same weight and rule as the hub's group headings, so the checkbox list
      // reads as the hub in another form rather than as a separate inventory.
      c.textTracked(x, headTop, grp.name, TS_MED, true, false, 1);
      c.fillRect(x, headTop + 20, COL_W, 1, true);
    }
    checkbox(c, x, rowTop + (ROW_H - BOX) / 2, appvis::visible(it.game, it.idx));
    c.text(x + BOX + 12, rowTop + (ROW_H - c.textHeight(TS_MED)) / 2, nameOf(it), TS_MED, true);
  });

  // The page turn: the drawers' bold arrows, the page between them.
  const TRect pv = setui::appsPrevRect(), nx = setui::appsNextRect();
  if (g_appsPage > 0) c.textInBox(pv.x, pv.y, pv.w, pv.h, "<<", TS_HUGE, true, true);
  if (g_appsPage < APPS_PAGES - 1) c.textInBox(nx.x, nx.y, nx.w, nx.h, ">>", TS_HUGE, true, true);
  char pg[8];
  snprintf(pg, sizeof(pg), "%d / %d", g_appsPage + 1, APPS_PAGES);
  c.textCentered(SCREEN_W / 2, pv.y + (pv.h - c.textHeight(TS_MED)) / 2, pg, TS_MED, true);

  // The cards row came off the settings page: it is a row about apps, and this
  // is the page about apps.
  // d18: and Reset stats, which came here from Update & about -- both are
  // about the apps, side by side. The reset asks once more before it erases.
  const TRect r = setui::appsCardsRect();
  c.button(r.x, r.y, r.w, r.h, "How-to cards", false, TS_MED);
  const TRect z = setui::appsResetRect();
  if (_armed) {
    c.fillRect(z.x, z.y, z.w, z.h, true);
    c.textInBox(z.x, z.y, z.w, z.h, "Tap to erase", TS_MED, false, true);
  } else {
    c.button(z.x, z.y, z.w, z.h, "Reset scores", false, TS_MED);
  }
  if (_note) c.textCentered(SCREEN_W / 2, 770, _note, TS_SMALL, true);
}

// --- Reading sync (D) ----------------------------------------------------------------
// The page itself is shared with the reader's Book settings (sync_page.h).
void SettingsScreen::renderSync(ToolsHost& host, ToolsCanvas& c) {
  drawTopBar(c, "READING SYNC");
  if (_rsi.active()) {
    _rsi.render(c, host.prefs());
    return;
  }
  syncpg::render(c, host.prefs(), _armed, _note);
}

// d59: a segment that needs a sign-in starts it here -- Readest with a code
// on this screen, KOReader on the phone page.
bool SettingsScreen::wantSignIn(ToolsHost& host, syncpg::Want want, uint8_t back) {
  if (want == syncpg::WANT_READEST) {
    if (!homenet::haveWifi(host.prefs())) {
      _note = "Readest needs the home Wi-Fi: save it first";
      host.beep(2);
      return true;
    }
    _rsi.start();
    host.refresh(true);  // the code page: a clean paint, and the tick asks next
    return false;
  }
  if (want == syncpg::WANT_KOREADER) {
    openPhone(host, cweb::M_SYNC, back, true);
    return false;
  }
  return false;
}

bool SettingsScreen::tapSync(ToolsHost& host, int x, int y) {
  if (_rsi.active()) {
    bool changed = false;
    if (_rsi.tap(host, x, y, changed)) {
      if (kosync::use(host.prefs()) == kosync::Use::Readest) _note = "Readest syncs now";
      host.refresh(true);
      return false;
    }
    return changed;
  }
  syncpg::Want want = syncpg::WANT_NONE;
  const bool changed = syncpg::tap(host, x, y, _armed, _note, want);
  if (want != syncpg::WANT_NONE) return wantSignIn(host, want, 21);
  return changed;
}

// --- the charging dashboard page (C6) ---------------------------------------------
void SettingsScreen::renderDash(ToolsHost& host, ToolsCanvas& c) {
  using namespace setui;
  drawTopBar(c, "DASHBOARD");
  const TRect sw = dashSwitchRow();
  c.text(sw.x + 14, sw.y + (sw.h - c.textHeight(TS_MED)) / 2, "Show when plugged in", TS_MED, true);
  lightSwitch(c, sw.x + sw.w - SWITCH_W - 4, sw.y + (sw.h - SWITCH_H) / 2, host.chargeDash());
  c.fillRect(sw.x, sw.y + sw.h + 2, sw.w, 1, true);
  const TRect br = dashBorderRow();
  c.text(br.x + 14, br.y + (br.h - c.textHeight(TS_MED)) / 2, "Picture border", TS_MED, true);
  lightSwitch(c, br.x + br.w - SWITCH_W - 4, br.y + (br.h - SWITCH_H) / 2, host.chargePicBorder());
  c.fillRect(br.x, br.y + br.h + 2, br.w, 1, true);
  c.textTracked(BTN_X, DASH_LABEL_Y, "PICTURE BESIDE THE WEATHER", TS_SMALL, true, false, 3);
  c.fillRect(BTN_X, DASH_PIC_Y - 4, BTN_W, 2, true);
  const int chosen = host.chargePic();
  for (int i = 0; i < DASH_PICS; i++) {
    const TRect r = dashPicRow(i);
    const bool sel = i == chosen;
    if (sel) c.fillRect(r.x, r.y, r.w, r.h, true);
    // The thumbnail: the picture itself at a tenth (48x80), or a dashed
    // frame where there is none.
    const int tx = r.x + 14, ty = r.y + (r.h - 80) / 2;
    const char* path = dashPicPath(i);
    const bool grey = i == 2 && !tbimg::have(lockimg::PATH) && lockimg::haveG2();
    if (grey) path = lockimg::G2_PATH;
    if (!path || !chgdash::drawSmooth(c, path, grey, tx, ty, 1, 10)) {
      if (sel) c.fillRect(tx, ty, 48, 80, false);
      for (int k = 0; k < 80; k += 8) {
        c.fillRect(tx, ty + k, 2, 4, true);
        c.fillRect(tx + 46, ty + k, 2, 4, true);
      }
      for (int k = 0; k < 48; k += 8) {
        c.fillRect(tx + k, ty, 4, 2, true);
        c.fillRect(tx + k, ty + 78, 4, 2, true);
      }
    } else {
      c.drawRect(tx - 1, ty - 1, 50, 82, 1, !sel);
    }
    c.text(tx + 48 + 18, r.y + (r.h - c.textHeight(TS_MED)) / 2, dashPicName(i), TS_MED, !sel);
    if (sel) {
      const int w = c.textTrackedWidth("CHOSEN", TS_SMALL, false, 3);
      c.textTracked(r.x + r.w - 14 - w, r.y + (r.h - c.textHeight(TS_SMALL)) / 2, "CHOSEN", TS_SMALL,
                    false, false, 3);
    }
    c.fillRect(r.x, r.y + r.h - 1, r.w, 1, true);
  }
  c.text(BTN_X, DASH_PIC_Y + DASH_PICS * DASH_PIC_H + 16, "No picture yet: weather only.", TS_SMALL,
         true);
}

bool SettingsScreen::tapDash(ToolsHost& host, int x, int y) {
  using namespace setui;
  if (dashSwitchRow().hit(x, y)) {
    host.setChargeDash(!host.chargeDash());
    host.beep(1);
    return true;
  }
  if (dashBorderRow().hit(x, y)) {
    host.setChargePicBorder(!host.chargePicBorder());
    host.beep(1);
    return true;
  }
  for (int i = 0; i < DASH_PICS; i++) {
    if (!dashPicRow(i).hit(x, y)) continue;
    if (host.chargePic() == i) return false;
    host.setChargePic(i);
    host.beep(0);
    return true;
  }
  return false;
}

bool SettingsScreen::tapApps(ToolsHost& host, int x, int y) {
  const bool wasArmed = _armed;
  _armed = false;
  _note = nullptr;
  if (setui::appsResetRect().hit(x, y)) {
    if (!wasArmed) {
      _armed = true;
      host.beep(2);
    } else {
      record::clearAll(host.prefs());
      _note = "scores and tallies cleared";
      host.beep(1);
    }
    return true;
  }
  if (setui::appsCardsRect().hit(x, y)) {
    for (const char* k : HELP_KEYS) host.prefs().remove(k);
    _note = "the how-to cards will show again";
    host.beep(1);
    return true;
  }
  if (g_appsPage > 0 && setui::appsPrevRect().hit(x, y)) {
    g_appsPage--;
    host.beep(0);
    return true;
  }
  if (g_appsPage < APPS_PAGES - 1 && setui::appsNextRect().hit(x, y)) {
    g_appsPage++;
    host.beep(0);
    return true;
  }
  bool hit = false;
  walkList(g_appsPage, [&](const applist::Item& it, const applist::Group&, int, int rowTop, int col,
                           bool) {
    if (hit || !inRect(x, y, COL_X[col], rowTop, COL_W, ROW_H)) return;
    hit = true;
    appvis::toggle(it.game, it.idx);
  });
  if (!hit) return wasArmed;  // repaint only if a question came down
  appvis::save(host.prefs());
  host.beep(0);
  return true;
}

// --- Hold DOWN (d32) -----------------------------------------------------------
// What holding DOWN on Home opens: the last book, the last app, or any one
// app. A radio mark on each choice, the chosen one filled.
namespace {
void radio(ToolsCanvas& c, int cx, int cy, bool on) {
  if (on) {
    c.fillCircle(cx, cy, 13, true);
    c.fillCircle(cx, cy, 5, false);
  } else {
    c.drawCircle(cx, cy, 13, 2, true);
  }
}
}  // namespace

void SettingsScreen::renderDown(ToolsHost& host, ToolsCanvas& c) {
  using namespace setui;
  drawTopBar(c, "QUICK OPEN");
  c.textTracked(16, 58, "HOLD DOWN ON HOME TO OPEN", TS_SMALL, true, true, 2);
  const int pick = qopen::get(host.prefs());
  static const char* kOpt[2] = {"Last book", "Last app"};
  static const int kVal[2] = {qopen::BOOK, qopen::LAST};
  for (int k = 0; k < 2; k++) {
    const TRect r = downOptRect(k);
    c.drawRect(r.x, r.y, r.w, r.h, pick == kVal[k] ? 3 : 2, true);
    radio(c, r.x + 26, r.y + r.h / 2, pick == kVal[k]);
    c.text(r.x + 50, r.y + (r.h - c.textHeight(TS_MED)) / 2, kOpt[k], TS_MED, true, true);
  }
  walkList(
      g_appsPage,
      [&](const applist::Item& it, const applist::Group& grp, int headTop, int rowTop, int col, bool first) {
        const int x = COL_X[col];
        if (first) {
          c.textTracked(x, headTop, grp.name, TS_MED, true, false, 1);
          c.fillRect(x, headTop + 20, COL_W, 1, true);
        }
        const bool on = qopen::isApp(pick) && qopen::gameOf(pick) == it.game && qopen::idxOf(pick) == it.idx;
        radio(c, x + 14, rowTop + ROW_H / 2, on);
        c.text(x + 38, rowTop + (ROW_H - c.textHeight(TS_MED)) / 2, nameOf(it), TS_MED, true, on);
      },
      LIST_TOP + DOWN_LIST_SHIFT);
  const TRect pv = downPrevRect(), nx = downNextRect();
  if (g_appsPage > 0) c.textInBox(pv.x, pv.y, pv.w, pv.h, "<<", TS_HUGE, true, true);
  if (g_appsPage < APPS_PAGES - 1) c.textInBox(nx.x, nx.y, nx.w, nx.h, ">>", TS_HUGE, true, true);
  char pg[8];
  snprintf(pg, sizeof(pg), "%d / %d", g_appsPage + 1, APPS_PAGES);
  c.textCentered(SCREEN_W / 2, pv.y + (pv.h - c.textHeight(TS_MED)) / 2, pg, TS_MED, true);
  c.textCentered(SCREEN_W / 2, 728, _note ? _note : "hold for about a second", TS_SMALL, true);
}

bool SettingsScreen::tapDown(ToolsHost& host, int x, int y) {
  using namespace setui;
  _note = nullptr;
  for (int k = 0; k < 2; k++) {
    if (!downOptRect(k).hit(x, y)) continue;
    qopen::set(host.prefs(), k == 0 ? qopen::BOOK : qopen::LAST);
    host.beep(0);
    return true;
  }
  if (g_appsPage > 0 && downPrevRect().hit(x, y)) {
    g_appsPage--;
    host.beep(0);
    return true;
  }
  if (g_appsPage < APPS_PAGES - 1 && downNextRect().hit(x, y)) {
    g_appsPage++;
    host.beep(0);
    return true;
  }
  bool hit = false;
  walkList(
      g_appsPage,
      [&](const applist::Item& it, const applist::Group&, int, int rowTop, int col, bool) {
        if (hit || !inRect(x, y, COL_X[col], rowTop, COL_W, ROW_H)) return;
        hit = true;
        qopen::set(host.prefs(), qopen::encode(it.game, it.idx));
        // Picking an app the hub hides is allowed, but the hold would only
        // give the low note -- say so now rather than then.
        if (!appvis::visible(it.game, it.idx)) _note = "hidden on the hub: show it in Apps";
      },
      LIST_TOP + DOWN_LIST_SHIFT);
  if (!hit) return false;
  host.beep(0);
  return true;
}

// --- the lock screen page -----------------------------------------------------
// One row per setting, each showing what it is set to and cycling on a tap.
// Seven rows of two-state and three-state choices do not want seven different
// controls; a row that names the thing and states the answer is enough, and it
// reads as a list of decisions rather than a panel of switches.
namespace {
const char* emptyLabel(uint8_t e) {
  switch (e) {
    case lock::EMPTY_PICTURE: return "MY PICTURE";
    case lock::EMPTY_COVER: return "FULL COVER";
    case lock::EMPTY_COVER_ON_PAGE: return "COVER ON PAGE";
    case lock::EMPTY_COVER_INK: return "SEE-THROUGH";
    case lock::EMPTY_PAGE: return "LAST PAGE";
    case lock::EMPTY_READING: return "READING";
    case lock::EMPTY_COMING: return "EVENTS";
    default: return "GOODBYE";
  }
}
// The four on/off rows.
const char* rowName(int i) {
  switch (i) {
    case setui::LR_ROTATE: return "Turn with the device";
    case setui::LR_TIME: return "Show the time";
    case setui::LR_TEMP: return "Show the temperature";
    default: return "Show the battery";
  }
}
// A section heading in the root page's register: small tracked caps over a
// hairline, with one quiet line of explanation.
void lockHead(ToolsCanvas& c, int y, const char* name, const char* sub) {
  c.textTracked(setui::LOCK_X, y, name, TS_SMALL, true, false, 1);
  if (sub) {
    const int sw = c.textWidth(sub, TS_SMALL);
    c.text(setui::LOCK_X + setui::LOCK_W - sw, y, sub, TS_SMALL, true);
  }
  chrome2::dottedRule(c, setui::LOCK_X, y + 24, setui::LOCK_W);
}
}  // namespace

namespace {
// A tile's little picture of what the sleeping panel will show.
void lockThumb(ToolsCanvas& c, uint8_t v, int x, int y, int w, int h) {
  c.fillRect(x, y, w, h, false);
  c.drawRect(x, y, w, h, 2, true);
  const int ix = x + 8, iw = w - 16;
  switch (v) {
    case lock::EMPTY_PICTURE:  // a dotted field: a picture
      for (int yy = y + 6; yy < y + h - 6; yy += 6)
        for (int xx = x + 6 + ((yy / 6) & 1) * 3; xx < x + w - 6; xx += 6) c.fillRect(xx, yy, 2, 2, true);
      break;
    case lock::EMPTY_COVER:  // faint lines behind a hatched cover
      for (int yy = y + 10; yy < y + h - 8; yy += 8) c.fillRect(ix, yy, iw - (yy % 3) * 8, 1, true);
      c.fillRect(x + w / 2 - 24, y + 18, 48, h - 36, false);
      c.drawRect(x + w / 2 - 24, y + 18, 48, h - 36, 2, true);
      for (int d = 0; d < 48 + h - 36; d += 7)
        c.drawLine(x + w / 2 - 24 + (d < 48 ? d : 48), y + 18 + (d < 48 ? 0 : d - 48),
                   x + w / 2 - 24 + (d < h - 36 ? 0 : d - (h - 36)),
                   y + 18 + (d < h - 36 ? d : h - 36), 1, true);
      break;
    case lock::EMPTY_COVER_ON_PAGE:  // a small framed cover over a page of text
    case lock::EMPTY_COVER_INK: {  // the cover's ink straight on the page
      for (int yy = y + 10, k = 0; yy < y + h - 8; yy += 8, k++)
        if (k % 2 == 0 || v == lock::EMPTY_COVER_INK) c.fillRect(ix, yy, iw - ((k * 7) % 4) * 6, 1, true);
      if (v == lock::EMPTY_COVER_ON_PAGE) {
        const int cw = w / 2, ch = h / 2, cx0 = x + (w - cw) / 2, cy0 = y + (h - ch) / 2;
        c.fillRect(cx0 + 3, cy0 + 3, cw, ch, true);
        c.fillRect(cx0, cy0, cw, ch, false);
        c.drawRect(cx0, cy0, cw, ch, 2, true);
        for (int d = 4; d < cw + ch; d += 6)
          c.drawLine(cx0 + (d < cw ? d : cw - 1), cy0 + (d < cw ? 0 : d - cw),
                     cx0 + (d < ch ? 0 : d - ch), cy0 + (d < ch ? d : ch - 1), 1, true);
      } else {
        const int cw = w * 2 / 3, ch = h - 24, cx0 = x + (w - cw) / 2, cy0 = y + 12;
        for (int d = 0; d < cw + ch; d += 9)
          c.drawLine(cx0 + (d < cw ? d : cw - 1), cy0 + (d < cw ? 0 : d - cw),
                     cx0 + (d < ch ? 0 : d - ch), cy0 + (d < ch ? d : ch - 1), 2, true);
      }
      break;
    }
    case lock::EMPTY_PAGE:  // a page of text
      for (int yy = y + 12, k = 0; yy < y + h - 10; yy += 9, k++)
        c.fillRect(ix, yy, iw - ((k * 7) % 4) * 6, 3, true);
      break;
    case lock::EMPTY_READING: {  // a cover, two lines, a bar, the black streak band
      const int cw = w * 3 / 5, ch = cw * 5 / 3, cx0 = x + (w - cw) / 2, cy0 = y + 8;
      c.drawRect(cx0, cy0, cw, ch, 2, true);
      for (int d = 4; d < cw + ch; d += 6)
        c.drawLine(cx0 + (d < cw ? d : cw - 1), cy0 + (d < cw ? 0 : d - cw), cx0 + (d < ch ? 0 : d - ch),
                   cy0 + (d < ch ? d : ch - 1), 1, true);
      int ly = cy0 + ch + 10;
      c.fillRect(x + w / 2 - iw / 3, ly, iw * 2 / 3, 3, true);
      c.fillRect(x + w / 2 - iw / 4, ly + 8, iw / 2, 2, true);
      c.drawRect(ix, ly + 18, iw, 7, 1, true);
      c.fillRect(ix + 2, ly + 20, iw / 2, 3, true);
      c.fillRect(x + 2, y + h - 24, w - 4, 16, true);
      break;
    }
    case lock::EMPTY_COMING: {  // day headings and rows: time, title
      c.fillRect(ix, y + 12, iw, 2, true);
      int yy = y + 22;
      for (int dday = 0; dday < 3 && yy < y + h - 20; dday++) {
        c.fillRect(ix, yy, iw / 3, 3, true);
        yy += 10;
        for (int r = 0; r < 2 && yy < y + h - 12; r++, yy += 10) {
          c.fillRect(ix, yy, 10, 4, true);
          c.fillRect(ix + 14, yy, iw - 14 - ((dday + r) % 3) * 8, 2, true);
        }
        yy += 6;
      }
      break;
    }
    default: {  // goodbye: the box with TB
      const int bw = 44, bh = 32, bx = x + (w - bw) / 2, by = y + h / 2 - 10;
      c.fillRect(bx, by, bw, bh, true);
      c.textInBox(bx, by, bw, bh, "TB", TS_SMALL, false, true);
      decor::star(c, bx + bw / 2, by - 12, 7, 2, 4, 0.f, true);
      decor::star(c, bx + 6, by - 6, 4, 1, 4, 0.f, true);
      decor::star(c, bx + bw - 6, by - 6, 4, 1, 4, 0.f, true);
      break;
    }
  }
}
// One segment of a segmented control: filled when chosen.
void segment(ToolsCanvas& c, const TRect& r, const char* label, bool on, bool lastEdge) {
  (void)lastEdge;
  if (on) c.fillRect(r.x, r.y, r.w, r.h, true);
  else c.drawRect(r.x, r.y, r.w, r.h, 2, true);
  c.textInBox(r.x, r.y, r.w, r.h, label, TS_SMALL, !on, true);
}
}  // namespace

void SettingsScreen::renderLock(ToolsHost& host, ToolsCanvas& c) {
  using namespace setui;
  (void)host;
  if (_page == 23) {
    renderSleep(c);
    return;
  }
  drawTopBar(c, "LOCK SCREEN");

  // WHEN NOTHING IS PINNED: the four faces as tiles, each a small picture of
  // what the sleeping panel shows, then the picture's own row.
  lockHead(c, 58, "WHEN NOTHING IS PINNED", nullptr);
  for (int k = 0; k < lock::EMPTY_COUNT; k++) {
    const uint8_t v = lock::emptyAt(k);
    const TRect t = chipRect(k);
    const bool on = _lock.empty == v || (v == lock::EMPTY_COVER && lock::coverMode(_lock.empty));
    const int th = t.h - 34;
    lockThumb(c, v, t.x, t.y, t.w, th);
    if (on) c.drawRect(t.x - 2, t.y - 2, t.w + 4, th + 4, 2, true);
    // d40: four to a row, so the tiles wear short names.
    const char* name = v == lock::EMPTY_PICTURE   ? "Picture"
                       : v == lock::EMPTY_COVER   ? "Cover"
                       : v == lock::EMPTY_READING ? "Reading"
                       : v == lock::EMPTY_COMING  ? "Events"  // d62 (owner)
                                                  : "Logo";
    // d40: four to a row -- the name may use the gap, and is clipped there.
    const int maxW = t.w + LOCK_TILE_GAP - 2;
    int lw = c.textWidth(name, TS_SMALL, true);
    if (lw > maxW) lw = maxW;
    const int lx = t.x + (t.w - lw) / 2;
    const int ly = t.y + th + 8;
    if (on) c.fillRect(lx - 4, ly - 2, lw + 8, c.textHeight(TS_SMALL) + 4, true);
    c.textClipped(lx, ly, lw, name, TS_SMALL, !on, true);
  }
  if (lock::usesTones(_lock.empty)) {
    // d47 (owner): the lock picture and the book covers in four greys, or in
    // black and white.
    c.text(LOCK_X + 4, TONES_Y + 2, "Tones", TS_MED, true);
    c.textClipped(LOCK_X + 4, TONES_Y + 30, toneChip(0).x - LOCK_X - 12, "picture, covers", TS_SMALL, true);
    segment(c, toneChip(0), "B & W", !_lock.grey, false);
    segment(c, toneChip(1), "4 greys", _lock.grey, false);
  }
  if (lock::coverMode(_lock.empty)) {
    // d41 (owner): the one Cover style's size -- the whole screen, 3/5 over
    // the page you are reading, or its ink straight on the page.
    c.text(LOCK_X + 4, COVER_SIZE_Y + 2, "Size", TS_MED, true);
    c.textClipped(LOCK_X + 4, COVER_SIZE_Y + 30, coverSizeChip(0).x - LOCK_X - 12, "of the cover", TS_SMALL, true);
    static const char* kSize[3] = {"Full", "On page", "See-thru"};
    static const uint8_t kMode[3] = {lock::EMPTY_COVER, lock::EMPTY_COVER_ON_PAGE, lock::EMPTY_COVER_INK};
    for (int k = 0; k < 3; k++) segment(c, coverSizeChip(k), kSize[k], _lock.empty == kMode[k], false);
  }
  if (_lock.empty == lock::EMPTY_COVER_INK) {
    c.text(LOCK_X + 4, INK_SRC_Y + 2, "Shows", TS_MED, true);
    c.textClipped(LOCK_X + 4, INK_SRC_Y + 30, inkSrcChip(0).x - LOCK_X - 12, "at full size", TS_SMALL, true);
    segment(c, inkSrcChip(0), "Cover", !_lock.inkPicture, false);
    segment(c, inkSrcChip(1), "Picture", _lock.inkPicture, false);
  }
  if (lock::overPage(_lock.empty)) {
    // d40 (owner): how strong the page's text stays behind it.
    c.text(LOCK_X + 4, PAGE_TEXT_Y + 2, "Page text", TS_MED, true);
    c.textClipped(LOCK_X + 4, PAGE_TEXT_Y + 30, pageTextChip(0).x - LOCK_X - 12, "how strong", TS_SMALL, true);
    // d42 (owner): how much of the page's ink stays, so the order reads at a glance.
    static const char* kDim[lock::PAGE_DIM_COUNT] = {"100%", "75%", "50%", "25%"};
    for (int k = 0; k < lock::PAGE_DIM_COUNT; k++) segment(c, pageTextChip(k), kDim[k], _lock.pageDim == k, false);
  }
  {
    const TRect r = lockRect(LR_PICTURE);
    c.text(r.x + 4, r.y + 4, "The picture", TS_MED, true);
    const char* kind = !lockimg::have()      ? "none chosen yet"
                       : lockimg::haveG2()   ? "stored, in grey"
                                             : "black & white";
    // d42: clipped short of the x button, which sits on this row.
    const int kindW = (lockimg::have() ? removeRect().x : sendRect().x) - r.x - 12;
    c.textClipped(r.x + 4, r.y + 32, kindW, kind, TS_SMALL, true);
    const TRect sr = sendRect();
    c.button(sr.x, sr.y, sr.w, sr.h, lockimg::have() ? "Replace" : "From card", false, TS_MED);
    if (lockimg::have()) {
      const TRect rm = removeRect();
      c.button(rm.x, rm.y, rm.w, rm.h, "x", false, TS_MED);
    }
  }

  // d40 (owner): what the book faces do when there is no book to show.
  {
    const uint8_t e = _lock.empty;
    const char* l1 = nullptr;
    const char* l2 = nullptr;
    if (lock::overPage(e)) {
      l1 = e == lock::EMPTY_COVER_INK && _lock.inkPicture ? "Your picture over your open book's page."
                                                           : "The cover over your open book's page.";
      l2 = "No book open? It shows your picture.";
    } else if (e == lock::EMPTY_COVER || e == lock::EMPTY_READING) {
      l1 = "Shows the book you read last.";
      l2 = "No book yet? It shows your picture.";
    } else if (e == lock::EMPTY_COMING) {
      l1 = "Today and the next six days,";
      l2 = "from the Calendar app.";
    }
    if (l1) {
      // d42: under the last row showing, not at one fixed place.
      const int ny = lock::overPage(e)      ? PAGE_TEXT_Y + PAGE_TEXT_H + 20
                     : lock::coverMode(e) ? COVER_SIZE_Y + 56 + 20
                     : lock::usesTones(e) ? TONES_Y + 56 + 20
                                          : lockRect(LR_PICTURE).y + lockRect(LR_PICTURE).h + 20;
      c.textClipped(LOCK_X + 4, ny, LOCK_W - 8, l1, TS_SMALL, true);
      c.textClipped(LOCK_X + 4, ny + c.textHeight(TS_SMALL) + 4, LOCK_W - 8, l2, TS_SMALL, true);
    }
  }
  if (_note) c.textCentered(SCREEN_W / 2, 776, _note, TS_SMALL, true);
}

// d18: Settings > DEVICE > Sleep & wake. The two sections that crowded the
// lock screen page, on a page of their own.
void SettingsScreen::renderSleep(ToolsCanvas& c) {
  using namespace setui;
  drawTopBar(c, "SLEEP & WAKE");
  // SLEEP: one row, five segments.
  lockHead(c, 58, "SLEEP", nullptr);
  {
    const TRect r = lockRect(LR_SLEEP);
    c.text(r.x + 4, r.y + 2, "Sleep after", TS_MED, true);
    // d38: short, so a wider face stays clear of the chips.
    c.textClipped(r.x + 4, r.y + 30, sleepChipRect(1).x - r.x - 12, "minutes idle", TS_SMALL, true);
    static const char* kSleep[lock::SLEEP_COUNT] = {"Never", "1", "5", "15", "30"};
    for (int k = 0; k < lock::SLEEP_COUNT; k++)
      segment(c, sleepChipRect(k), kSleep[k], _lock.sleepIdx == k, false);
  }

  // WAKING: where the power button lands, and whether the note follows the
  // device's angle while it sleeps.
  lockHead(c, 172, "WAKING", nullptr);
  {
    const TRect r = lockRect(LR_WAKE);
    // d38 (owner): a pinned note always opens on wake, ready to tick; this
    // is where it goes when nothing is pinned. "Turn with the device" is gone.
    c.text(r.x + 4, r.y + 2, "Wake to", TS_MED, true);
    c.textClipped(r.x + 4, r.y + 30, wakeChipRect(0).x - r.x - 12, "a pinned note first", TS_SMALL, true);
    segment(c, wakeChipRect(0), "Last app", _lock.wake == lock::WAKE_APP, false);
    segment(c, wakeChipRect(1), "Home", _lock.wake != lock::WAKE_APP, false);
  }

  if (_note) c.textCentered(SCREEN_W / 2, 776, _note, TS_SMALL, true);
}

bool SettingsScreen::tapLock(ToolsHost& host, int x, int y) {
  using namespace setui;
  // The parts inside rows come first: a row-sized hit test would swallow every
  // one of them.
  if (_page == 23) return tapSleep(host, x, y);
  if (lockimg::have() && removeRect().hit(x, y)) {
    lockimg::remove();
    host.beep(2);
    return true;
  }
  if (sendRect().hit(x, y)) {
    // Straight to the card's list. Reading it borrows the display's bus and
    // re-initialises the panel on the way out, so the repaint is full and the
    // shell is told not to do one of its own.
    host.beep(1);
    _note = nullptr;
    busy(host, "Loading pictures", "from the card");
    enterWall(host);
    loadThumbs(host);  // d71: miniatures, as on the wallpaper page
    _page = 5;
    host.refresh(true);
    return false;
  }
  if (lock::usesTones(_lock.empty)) {
    for (int k = 0; k < 2; k++) {
      if (!toneChip(k).hit(x, y) || _lock.grey == (k == 1)) continue;
      busy(host, "Setting the lock screen", k ? "4 greys" : "black & white");
      _lock.grey = k == 1;
      lock::save(host.prefs(), _lock);
      lock::setConfig(_lock);
      // The grey cover of the book in hand, if the card has it; otherwise it
      // is made the next time that book opens.
      if (lock::usesCover(_lock.empty)) {
        recents::Entry rec[recents::MAX];
        if (recents::list(host.prefs(), rec) > 0) bthumb::stashForLock(host, rec[0].file);
      }
      host.beep(0);
      host.refresh(true);
      return false;
    }
  }
  if (lock::coverMode(_lock.empty)) {
    static const uint8_t kMode[3] = {lock::EMPTY_COVER, lock::EMPTY_COVER_ON_PAGE, lock::EMPTY_COVER_INK};
    for (int k = 0; k < 3; k++) {
      if (!coverSizeChip(k).hit(x, y)) continue;
      static const char* kSize[3] = {"Full", "On page", "See-thru"};
      busy(host, "Setting the lock screen", kSize[k]);
      _lock.empty = kMode[k];
      lock::save(host.prefs(), _lock);
      lock::setConfig(_lock);
      host.beep(0);
      host.refresh(true);
      return false;
    }
  }
  if (_lock.empty == lock::EMPTY_COVER_INK) {
    for (int k = 0; k < 2; k++) {
      if (!inkSrcChip(k).hit(x, y)) continue;
      _lock.inkPicture = k == 1;
      lock::save(host.prefs(), _lock);
      lock::setConfig(_lock);
      host.beep(0);
      return true;
    }
  }
  if (lock::overPage(_lock.empty)) {
    for (int k = 0; k < lock::PAGE_DIM_COUNT; k++) {
      if (!pageTextChip(k).hit(x, y)) continue;
      _lock.pageDim = (uint8_t)k;
      lock::save(host.prefs(), _lock);
      lock::setConfig(_lock);
      host.beep(0);
      return true;
    }
  }
  for (int k = 0; k < lock::EMPTY_COUNT; k++) {
    if (!chipRect(k).hit(x, y)) continue;
    const uint8_t was = _lock.empty;
    // d42 (owner): say it is working -- the page redraws its pictures and a
    // book style copies the cover from the card.
    {
      static const char* kName[] = {"Picture", "Logo", "Cover", "Reading", "Events"};
      busy(host, "Setting the lock screen", kName[k < 5 ? k : 0]);
    }
    // d41: the Cover tile keeps the size already chosen.
    if (!(lock::emptyAt(k) == lock::EMPTY_COVER && lock::coverMode(was))) _lock.empty = lock::emptyAt(k);
    lock::save(host.prefs(), _lock);
    lock::setConfig(_lock);
    host.beep(0);
    if (_lock.empty == lock::EMPTY_PAGE) {
      // Tapping PAGE again steps how far back the page goes. How faint it
      // should be is taste rather than correctness -- a picture wants the page
      // barely there, a reader wants to still see what they were reading --
      // and putting it behind a second tap on the chip that already says PAGE
      // costs no room on a page that has none, the way the reader's own page
      // turns are cycled by tapping their row.
      if (was == lock::EMPTY_PAGE)
        _lock.pageDim = (uint8_t)((_lock.pageDim + 1) % lock::PAGE_DIM_COUNT);
      lock::save(host.prefs(), _lock);
      lock::setConfig(_lock);
      snprintf(_pageNote, sizeof(_pageNote), "the page %s  -  %s",
               lock::pageDimName(_lock.pageDim),
               lockimg::have() ? "tap Last page to change" : "no picture stored yet");
      _note = _pageNote;
      return true;
    }
    if (!lock::usesCover(_lock.empty)) {
      _note = nullptr;
      host.refresh(true);  // the popup faded the page; draw it back in full
      return false;
    }
    // Take the copy now rather than at the next book open, so choosing this
    // does something today. It reads the card, which re-initialises the panel
    // on the way out -- hence the full repaint here instead of the partial the
    // shell would otherwise do.
    recents::Entry rec[recents::MAX];
    const int n = recents::list(host.prefs(), rec);
    if (n > 0 && bthumb::stashForLock(host, rec[0].file)) {
      _note = nullptr;
    } else if (n <= 0) {
      _note = "no cover yet - open a book first";
    } else {
      // A book HAS been read, so the copy failing is about memory or the
      // card, not about having nothing to copy. Say which.
      snprintf(_coverNote, sizeof(_coverNote),
               "could not copy the cover - free %lu KB, biggest %lu KB",
               (unsigned long)(host.heapFree() / 1024),
               (unsigned long)(host.heapLargest() / 1024));
      _note = _coverNote;
    }
    host.refresh(true);
    return false;
  }

  return false;
}

bool SettingsScreen::tapSleep(ToolsHost& host, int x, int y) {
  using namespace setui;
  // The sleep and wake chips: a direct choice each, nothing to cycle through.
  for (int k = 0; k < lock::SLEEP_COUNT; k++) {
    if (!sleepChipRect(k).hit(x, y)) continue;
    _lock.sleepIdx = (uint8_t)k;
    lock::save(host.prefs(), _lock);
    lock::setConfig(_lock);
    host.beep(0);
    return true;
  }
  for (int k = 0; k < 2; k++) {
    if (!wakeChipRect(k).hit(x, y)) continue;
    _lock.wake = k == 0 ? lock::WAKE_APP : lock::WAKE_HUB;
    lock::save(host.prefs(), _lock);
    lock::setConfig(_lock);
    host.beep(0);
    return true;
  }

  return false;
}

bool SettingsScreen::onTap(ToolsHost& host, int x, int y) {
  if (inTour()) {
    // Any tap turns the card, as at first boot; Start goes back to How.
    (void)x;
    (void)y;
    host.beep(0);
    _page = _page < setui::TOUR_PAGE0 + tour::CARDS - 1 ? _page + 1 : 10 + setui::SU_HOW;
    host.refresh(true);
    return false;
  }
  if (inSetup()) return tapSetup(host, x, y);
  if (_page == 1 || _page == 23) return tapLock(host, x, y);
  if (_page == 2) return tapWall(host, x, y);
  if (_page == 5) return tapLockPic(host, x, y);
  if (_page == 3) return tapApps(host, x, y);
  if (_page == 20) return tapDash(host, x, y);
  if (_page == 21) return tapSync(host, x, y);
  if (_page == 22) return tapHomeStyle(host, x, y);
  if (_page == 24) return tapDown(host, x, y);
  if (_page == 4) return tapFiles(host, x, y);
  if (_page == 6) return tapClock(host, x, y);
  if (_page == 8) return tapFont(host, x, y);
  if (_page == 9) return tapUpdate(host, x, y);

  // Any tap that is not the reset takes the confirm back down, so an armed
  // button never survives long enough to be pressed by accident later.
  const bool wasArmed = _armed;
  _armed = false;
  _note = nullptr;

  using namespace setui;
  for (int t = 0; t < TAB_COUNT; t++) {
    if (tabRect(t).hit(x, y)) {
      if (_tab == t) return wasArmed;
      _tab = (uint8_t)t;
      host.beep(0);
      return true;
    }
  }
  // Only the open tab's rows answer.
  auto rowHit = [&](int act) { return TAB_OF[act] == _tab && actionRect(act).hit(x, y); };
  if (rowHit(ACT_APPS)) {
    _page = 3;
    g_appsPage = 0;  // the list opens on PLAY
    host.beep(1);
    return true;
  }

  if (rowHit(ACT_LOCK)) {
    _lock = lock::load(host.prefs());
    _page = 1;
    host.beep(1);
    return true;
  }
  if (rowHit(ACT_SLEEP)) {
    _lock = lock::load(host.prefs());
    _page = 23;
    host.beep(1);
    return true;
  }

  if (rowHit(ACT_WALL)) {
    host.beep(1);
    busy(host, "Loading pictures", "from the card");
    enterWall(host);  // powers the card once; the page then repaints from RAM
    loadThumbs(host);
    _page = 2;
    // The list read borrowed the display's bus and re-initialised the panel,
    // so the repaint has to be full. Done here rather than by the shell,
    // which would have done a partial.
    host.refresh(true);
    return false;
  }

  if (rowHit(ACT_FILES)) {
    host.beep(1);
    openFiles(host);
    return false;
  }

  if (rowHit(ACT_FONT)) {
    host.beep(1);
    _fontSlot = ToolsHost::FONT_DEVICE;
    enterFont(host);
    _page = 8;
    // Reading the card takes the panel's bus with it, so what comes back has
    // to be drawn from nothing rather than from a difference.
    host.refresh(true);
    return false;
  }

  if (rowHit(ACT_CLOCK)) {
    openPhone(host, cweb::M_CLOCK, 0, true);  // d37: home Wi-Fi first (not in setup)
    return false;
  }
  if (rowHit(ACT_AIR)) {  // d67: one tap each way
    homenet::setAirplane(host.prefs(), !homenet::airplane(host.prefs()));
    host.beep(1);
    return true;
  }
  if (rowHit(ACT_WIFI)) {
    openPhone(host, cweb::M_WIFI, 0, true);
    return false;
  }

  if (rowHit(ACT_UPDATE)) {
    host.beep(1);
    _page = 9;
    _upStage = 0;
    _upErr = ota::Err::Ok;
    _upRolled[0] = 0;
    if (ota::Device* d = host.otaDevice()) d->takeRollbackNotice(_upRolled, sizeof(_upRolled));
    host.refresh(true);
    return false;
  }

  if (rowHit(ACT_SETUP)) {
    host.beep(1);
    startSetup(false);
    return true;
  }
  if (TAB_OF[ACT_SOUND] == _tab) {
    // Off / Low / Mid / High, a direct choice each.
    for (int k = 0; k < 4; k++) {
      if (!soundSeg(k).hit(x, y)) continue;
      const int n = host.soundLevels();
      host.setSoundLevel(k < n ? k : n - 1);
      host.beep(0);  // at the level just chosen: the only useful preview
      return true;
    }
  }
  if (rowHit(ACT_CARE)) {
    // C6: stop charging at 80 %, start again below 75 %. Only while awake;
    // the note says so, because a Sticky left off on the cable fills up.
    host.setBatteryCare(!host.batteryCare());
    host.beep(1);
    return true;
  }
  if (rowHit(ACT_DOWN)) {
    _page = 24;
    // Open on the page that holds the app already chosen, if one is.
    g_appsPage = 0;
    const int pick = qopen::get(host.prefs());
    if (qopen::isApp(pick))
      for (int g = 0; g < applist::NGROUPS; g++)
        for (int i = 0; i < applist::GROUPS[g].n; i++)
          if (applist::GROUPS[g].items[i].game == qopen::gameOf(pick) &&
              applist::GROUPS[g].items[i].idx == qopen::idxOf(pick))
            g_appsPage = pageOf(g);
    host.beep(1);
    return true;
  }
  if (rowHit(ACT_HOME)) {
    _page = 22;
    host.beep(1);
    return true;
  }
  if (rowHit(ACT_SYNC)) {
    _page = 21;
    _armed = false;
    syncpg::resetPopup();
    host.beep(1);
    return true;
  }
  if (rowHit(ACT_DASH)) {
    _page = 20;
    host.beep(1);
    return true;
  }

  return wasArmed;  // only repaint if a question came down
}

// --- update & about -------------------------------------------------------------
// The version this Sticky runs, the two ways to a newer one, and the reset that
// moved here from the main page. The work itself is ota::Device's; this page
// only says what is happening, in the order it happens. Nothing here can touch
// notes or settings, and the page says so where people look before they press.

namespace {
const char* upHint(ota::Err e) {
  switch (e) {
    case ota::Err::NoWifiSaved: return "save one first: Settings > Home Wi-Fi";
    case ota::Err::WifiNotFound: return "is the router on and in range?";
    case ota::Err::WifiRefused: return "check it: Settings > Home Wi-Fi";
    case ota::Err::NoAnswer: return "the Wi-Fi works; the internet did not";
    case ota::Err::NoUpdateFile: return "try again later, or update from the website";
    case ota::Err::Download: return "move closer to the router and try again";
    case ota::Err::Mismatch: return "a damaged download; try again";
    case ota::Err::LowBattery: return "charge it, or plug it in, and try again";
    case ota::Err::LowMemory: return "restart the device and try again";
    default: return "update from the website instead";
  }
}

// A bar in the device's own language: an outlined box filling with ink.
void upBar(ToolsCanvas& c, uint32_t done, uint32_t total) {
  using namespace setui;
  c.drawRect(UPD_BAR_X, UPD_BAR_Y, UPD_BAR_W, UPD_BAR_H, 2, true);
  const int inner = UPD_BAR_W - 8;
  const int w = total ? (int)((uint64_t)inner * (done > total ? total : done) / total) : 0;
  if (w > 0) c.fillRect(UPD_BAR_X + 4, UPD_BAR_Y + 4, w, UPD_BAR_H - 8, true);
}

void upBytes(ToolsCanvas& c, int y, uint32_t done, uint32_t total) {
  char a[16], b[16], line[48];
  ota::sizeText(done, a, sizeof(a));
  if (total) {
    ota::sizeText(total, b, sizeof(b));
    snprintf(line, sizeof(line), "%s of %s", a, b);
  } else {
    snprintf(line, sizeof(line), "%s", a);
  }
  c.textCentered(SCREEN_W / 2, y, line, TS_SMALL, true);
}
}  // namespace

namespace {
// An SD card, 48x60 at (x, y): a cut corner and four contacts.
void sdIcon(ToolsCanvas& c, int x, int y) {
  c.drawLine(x, y, x + 34, y, 3, true);
  c.drawLine(x + 34, y, x + 48, y + 14, 3, true);
  c.drawLine(x + 48, y + 14, x + 48, y + 60, 3, true);
  c.drawLine(x + 48, y + 60, x, y + 60, 3, true);
  c.drawLine(x, y + 60, x, y, 3, true);
  for (int k = 0; k < 4; k++) c.fillRect(x + 8 + k * 8, y + 6, 4, 12, true);
}
// The order the card's files go in (packs, then the firmware) and where one
// stands in it, 1-based, for "STEP 2 OF 3".
int cardStep(const ota::Card& k, int idx) {
  int n = 0;
  for (int i = 1; i <= ota::CARD_FILES; i++) {
    const int j = i % ota::CARD_FILES;
    if (!k.files[j].found) continue;
    n++;
    if (j == idx) return n;
  }
  return n;
}
}  // namespace

void SettingsScreen::renderUpdate(ToolsHost& host, ToolsCanvas& c) {
  using namespace setui;
  _upHost = &host;
  ota::Device* d = host.otaDevice();
  drawTopBar(c, "UPDATE");
  char buf[96];

  // v2 banners: the page under them, faded, and a strip across the middle.
  auto overPage = [&](chrome2::BannerIcon icon, const char* label, const char* title,
                      const char* sub) {
    const uint8_t was = _upStage;
    _upStage = 0;
    c.clear();
    renderUpdate(host, c);
    _upStage = was;
    host.fadeBehind();
    chrome2::banner(c, SCREEN_H / 2, icon, label, title, sub);
  };
  if (_upStage == 1) {
    char lab[48];
    snprintf(lab, sizeof(lab), "CHECKING  %s", _netName);
    overPage(chrome2::BI_WORKING, lab, "Asking the update site", "Up to half a minute.");
    return;
  }

  if (_upStage == 2) {
    const ota::Remote& r = _upCheck.remote;
    const TRect dn = updDoneRect();
    if (_upErr != ota::Err::Ok) {
      c.textCentered(SCREEN_W / 2, 120, "NOT CHECKED", TS_MED, true, true);
      c.textCentered(SCREEN_W / 2, 220, ota::describe(_upErr), TS_LARGE, true);
      c.textCentered(SCREEN_W / 2, 300, upHint(_upErr), TS_MED, true);
      c.textCentered(SCREEN_W / 2, 440, "the Wi-Fi is off again", TS_SMALL, true);
      c.button(dn.x, dn.y, dn.w, dn.h, "Done", true, TS_LARGE);
      return;
    }
    if (!_upCheck.needApp && !_upCheck.needBase) {
      c.textCentered(SCREEN_W / 2, 120, "UP TO DATE", TS_MED, true, true);
      c.textCentered(SCREEN_W / 2, 220, d ? d->version() : r.version, TS_LARGE, true, true);
      snprintf(buf, sizeof(buf), "the newest on the site is %s", r.version);
      c.textCentered(SCREEN_W / 2, 300, buf, TS_SMALL, true);
      c.textCentered(SCREEN_W / 2, 440, "the Wi-Fi is off again", TS_SMALL, true);
      c.button(dn.x, dn.y, dn.w, dn.h, "Done", true, TS_LARGE);
      return;
    }
    c.textCentered(SCREEN_W / 2, 100, _upCheck.needApp ? "NEW VERSION" : "FONTS NEED REPAIR", TS_MED,
                   true, true);
    c.textCentered(SCREEN_W / 2, 170, _upCheck.needApp ? r.version : "CJK base set", TS_HUGE,
                   true, true);
    if (r.date[0]) c.textCentered(SCREEN_W / 2, 250, r.date, TS_SMALL, true);
    {
      uint32_t bytes = 0;
      if (_upCheck.needApp) bytes += r.app.bytes;
      if (_upCheck.needBase) bytes += r.base.bytes;
      char sz[16];
      ota::sizeText(bytes, sz, sizeof(sz));
      snprintf(buf, sizeof(buf), "%s to download%s", sz,
               _upCheck.needApp && _upCheck.needBase ? ", fonts included" : "");
      c.textCentered(SCREEN_W / 2, 290, buf, TS_MED, true);
    }
    snprintf(buf, sizeof(buf), "now: %s", d ? d->version() : "");
    c.textCentered(SCREEN_W / 2, 336, buf, TS_SMALL, true);
    c.fillRect(48, 392, SCREEN_W - 96, 1, true);
    c.textCentered(SCREEN_W / 2, 420, "about a minute, over the home Wi-Fi", TS_SMALL, true);
    c.textCentered(SCREEN_W / 2, 448, "notes, books and settings stay", TS_SMALL, true);
    c.textCentered(SCREEN_W / 2, 476, "if it will not start, it goes back by itself", TS_SMALL, true);
    const int bat = host.batteryPercent();
    const bool low = !host.charging() && bat >= 0 && bat < r.minBattery;
    const TRect in = updInstallRect();
    if (low) {
      snprintf(buf, sizeof(buf), "battery %d%%: charge to %d%% or plug in", bat, r.minBattery);
      c.textCentered(SCREEN_W / 2, in.y + 16, buf, TS_MED, true, true);
    } else {
      c.button(in.x, in.y, in.w, in.h, "Install", true, TS_LARGE);
    }
    c.button(dn.x, dn.y, dn.w, dn.h, "Not now", false, TS_LARGE);
    return;
  }

  if (_upStage == 3) {
    c.textCentered(SCREEN_W / 2, 120, "UPDATING", TS_MED, true, true);
    c.textCentered(SCREEN_W / 2, 190, _upCheck.remote.version, TS_LARGE, true, true);
    c.textCentered(SCREEN_W / 2, 296, _upPart ? "the fonts" : "the firmware", TS_MED, true);
    upBar(c, _upDone, _upTotal);
    upBytes(c, UPD_BAR_Y + UPD_BAR_H + 16, _upDone, _upTotal);
    c.textCentered(SCREEN_W / 2, 470, "keep it near the router", TS_MED, true);
    c.textCentered(SCREEN_W / 2, 506, "notes and settings are not touched", TS_SMALL, true);
    return;
  }

  if (_upStage == 4) {
    if (_upErr == ota::Err::Ok) {
      snprintf(buf, sizeof(buf), "into %s", _upCheck.remote.version);
      overPage(chrome2::BI_DOWNLOAD, "RESTARTING", buf, nullptr);
      return;
    }
    c.textCentered(SCREEN_W / 2, 120, "NOT UPDATED", TS_MED, true, true);
    c.textCentered(SCREEN_W / 2, 220, ota::describe(_upErr), TS_LARGE, true);
    c.textCentered(SCREEN_W / 2, 300, upHint(_upErr), TS_MED, true);
    c.textCentered(SCREEN_W / 2, 380, "this version keeps running", TS_SMALL, true);
    const TRect dn = updDoneRect();
    c.button(dn.x, dn.y, dn.w, dn.h, "Done", true, TS_LARGE);
    return;
  }

  // --- FROM SD CARD --------------------------------------------------------------
  if (_upStage == 7) {
    overPage(chrome2::BI_WORKING, "FROM SD CARD", "Reading the card", "A second or two.");
    return;
  }
  if (_upStage == 8) {
    const ota::Card& k = _card;
    if (k.state != ota::Card::Found) {
      const char* t = "Nothing to install";
      const char* l1 = "Copy toybox-app.bin, and any packs,";
      const char* l2 = "to toybox/update on the card.";
      const char* note = "Files from the release page, as they are.";
      const char* lab = "FROM SD CARD";
      if (k.state == ota::Card::NoCard) {
        t = "No card in the slot";
        l1 = "Put the card in, then try again.";
        l2 = nullptr;
        note = "The card is read only when you ask.";
      } else if (k.state == ota::Card::NotToybox || k.state == ota::Card::TooBig) {
        lab = "NOT INSTALLED";
        t = k.state == ota::Card::NotToybox ? "Not a Toybox file" : "Too big for its place";
        snprintf(buf, sizeof(buf), "%s on the card is not", k.bad);
        l1 = buf;
        l2 = k.state == ota::Card::NotToybox ? "made for the Sticky." : "from a release for the Sticky.";
        note = "Nothing was changed.";
      }
      sdIcon(c, SCREEN_W / 2 - 24, 196);
      c.textTrackedCentered(SCREEN_W / 2, 282, lab, TS_SMALL, true, true, 4);
      c.textCentered(SCREEN_W / 2, 312, t, TS_LARGE, true, true);
      c.textCentered(SCREEN_W / 2, 372, l1, TS_MED, true);
      if (l2) c.textCentered(SCREEN_W / 2, 404, l2, TS_MED, true);
      chrome2::dottedRule(c, 16, 668, SCREEN_W - 32);
      c.textCentered(SCREEN_W / 2, 676, note, TS_SMALL, true);
      const TRect dn = TRect{16, 712, SCREEN_W - 32, 56};
      c.button(dn.x, dn.y, dn.w, dn.h, "Done", true, TS_LARGE);
      return;
    }
    sdIcon(c, SCREEN_W / 2 - 24, 72);
    c.textTrackedCentered(SCREEN_W / 2, 150, "ON THE CARD", TS_SMALL, true, true, 4);
    if (k.hasApp()) c.textCentered(SCREEN_W / 2, 178, k.version, TS_HUGE, true, true);
    else c.textCentered(SCREEN_W / 2, 188, "Language packs", TS_LARGE, true, true);
    snprintf(buf, sizeof(buf), "now: %s", d ? d->version() : "");
    c.textCentered(SCREEN_W / 2, 246, buf, TS_SMALL, true);
    c.textTracked(16, 286, "WILL INSTALL", TS_SMALL, true, false, 1);
    chrome2::dottedRule(c, 16, 308, SCREEN_W - 32);
    int y = 316;
    for (int i = 1; i <= ota::CARD_FILES; i++) {
      const ota::CardFile& f = k.files[i % ota::CARD_FILES];
      if (!f.found) continue;
      c.text(16, y + 4, f.title, TS_MED, true, true);
      c.text(16, y + 4 + c.textHeight(TS_MED), f.file, TS_SMALL, true);
      char sz[16];
      ota::sizeText(f.bytes, sz, sizeof(sz));
      c.text(SCREEN_W - 16 - c.textWidth(sz, TS_MED), y + 4, sz, TS_MED, true);
      y += 56;
      c.fillRect(16, y - 2, SCREEN_W - 32, 1, true);
    }
    chrome2::dottedRule(c, 16, 618, SCREEN_W - 32);
    c.textCentered(SCREEN_W / 2, 628, "About a minute. Notes, books and settings stay.", TS_SMALL, true);
    c.textCentered(SCREEN_W / 2, 654, "If it won't start, it goes back.", TS_SMALL, true);
    const TRect no = updCardNoRect(), go = updCardGoRect();
    c.button(no.x, no.y, no.w, no.h, "Not now", false, TS_MED);
    const int bat = host.batteryPercent();
    if (!host.charging() && bat >= 0 && bat < ota::DEFAULT_MIN_BATTERY) {
      for (int k2 = 0; k2 < go.w; k2 += 10) {
        c.fillRect(go.x + k2, go.y, 6, 2, true);
        c.fillRect(go.x + k2, go.y + go.h - 2, 6, 2, true);
      }
      for (int k2 = 0; k2 < go.h; k2 += 10) {
        c.fillRect(go.x, go.y + k2, 2, 6, true);
        c.fillRect(go.x + go.w - 2, go.y + k2, 2, 6, true);
      }
      snprintf(buf, sizeof(buf), "Battery %d%%: charge to", bat);
      c.textCentered(go.x + go.w / 2, go.y + 8, buf, TS_SMALL, true, true);
      snprintf(buf, sizeof(buf), "%d%% or plug in", ota::DEFAULT_MIN_BATTERY);
      c.textCentered(go.x + go.w / 2, go.y + 8 + c.textHeight(TS_SMALL) + 2, buf, TS_SMALL, true, true);
    } else {
      c.button(go.x, go.y, go.w, go.h, "Install", true, TS_MED);
    }
    return;
  }
  if (_upStage == 9) {
    const int n = _card.count(), at = cardStep(_card, _upPart);
    snprintf(buf, sizeof(buf), "FROM THE CARD \xc2\xb7 STEP %d OF %d", at, n);
    c.textTrackedCentered(SCREEN_W / 2, 120, buf, TS_SMALL, true, true, 3);
    c.textCentered(SCREEN_W / 2, 176, _card.hasApp() ? _card.version : "Language packs", TS_LARGE,
                   true, true);
    c.textCentered(SCREEN_W / 2, 296, _card.files[_upPart % ota::CARD_FILES].title, TS_MED, true);
    upBar(c, _upDone, _upTotal);
    upBytes(c, UPD_BAR_Y + UPD_BAR_H + 16, _upDone, _upTotal);
    c.textCentered(SCREEN_W / 2, 470, "Leave the card in.", TS_MED, true);
    c.textCentered(SCREEN_W / 2, 506, "notes and settings are not touched", TS_SMALL, true);
    return;
  }
  if (_upStage == 10) {
    if (_upErr == ota::Err::Ok) {
      if (_card.hasApp()) snprintf(buf, sizeof(buf), "into %s", _card.version);
      else snprintf(buf, sizeof(buf), "with the new packs");
      overPage(chrome2::BI_DOWNLOAD, "INSTALLED \xc2\xb7 RESTARTING", buf,
               "The files on the card are now .done.");
      return;
    }
    c.textCentered(SCREEN_W / 2, 120, "NOT UPDATED", TS_MED, true, true);
    c.textCentered(SCREEN_W / 2, 220, ota::describe(_upErr), TS_LARGE, true);
    c.textCentered(SCREEN_W / 2, 300,
                   _upErr == ota::Err::Download ? "is the card still in? try again" : upHint(_upErr),
                   TS_MED, true);
    c.textCentered(SCREEN_W / 2, 380, "this version keeps running", TS_SMALL, true);
    const TRect dn = updDoneRect();
    c.button(dn.x, dn.y, dn.w, dn.h, "Done", true, TS_LARGE);
    return;
  }

  if (_upStage == 5 || _upStage == 6) {
    const ota::Lan* l = d ? &d->lan() : nullptr;
    const TRect dn = updDoneRect();
    if (_upStage == 6 || !l || l->phase == ota::Lan::Joining) {
      c.textCentered(SCREEN_W / 2, 260, "CONNECTING", TS_MED, true, true);
      c.textCentered(SCREEN_W / 2, 320, _netName, TS_LARGE, true);
      c.textCentered(SCREEN_W / 2, 400, "joining the home Wi-Fi", TS_MED, true);
      return;
    }
    switch (l->phase) {
      case ota::Lan::Receiving:
      case ota::Lan::Verifying:
        c.textCentered(SCREEN_W / 2, 120,
                       l->phase == ota::Lan::Receiving ? "RECEIVING" : "CHECKING THE FILE", TS_MED,
                       true, true);
        c.textCentered(SCREEN_W / 2, 190, l->incoming[0] ? l->incoming : "from the computer",
                       TS_LARGE, true, true);
        upBar(c, l->done, l->total);
        upBytes(c, UPD_BAR_Y + UPD_BAR_H + 16, l->done, l->total);
        c.textCentered(SCREEN_W / 2, 470, "keep it near the router", TS_MED, true);
        return;
      case ota::Lan::Done:
        snprintf(buf, sizeof(buf), "into %s", l->incoming[0] ? l->incoming : "the new build");
        overPage(chrome2::BI_DOWNLOAD, "RESTARTING", buf, nullptr);
        return;
      case ota::Lan::Failed:
        if (l->err != ota::Err::Ok && !l->code[0]) {  // never got on the network
          c.textCentered(SCREEN_W / 2, 120, "NOT CONNECTED", TS_MED, true, true);
          c.textCentered(SCREEN_W / 2, 220, ota::describe(l->err), TS_LARGE, true);
          c.textCentered(SCREEN_W / 2, 300, upHint(l->err), TS_MED, true);
          c.button(dn.x, dn.y, dn.w, dn.h, "Done", true, TS_LARGE);
          return;
        }
        break;  // locked out: the code screen says so below
      default:
        break;
    }
    c.textCentered(SCREEN_W / 2, 64, "FROM A COMPUTER", TS_MED, true, true);
    c.textCentered(SCREEN_W / 2, 100, "on the same Wi-Fi, open", TS_SMALL, true);
    c.textCentered(SCREEN_W / 2, 132, "toybox.local", TS_LARGE, true, true);
    snprintf(buf, sizeof(buf), "or http://%s", l->ip);
    c.textCentered(SCREEN_W / 2, 176, buf, TS_SMALL, true);
    snprintf(buf, sizeof(buf), "http://%s", l->ip);
    fqr::draw(c, UPD_QR_X, UPD_QR_Y, UPD_QR, buf);
    c.textCentered(SCREEN_W / 2, 432, "then type this code", TS_SMALL, true);
    c.textTrackedCentered(SCREEN_W / 2, 466, l->code, TS_HUGE, true, true, 8);
    if (l->phase == ota::Lan::Failed) {
      c.textCentered(SCREEN_W / 2, 560, "too many wrong codes", TS_MED, true, true);
      c.textCentered(SCREEN_W / 2, 596, "press DONE and open the page again", TS_SMALL, true);
    } else if (l->err != ota::Err::Ok) {
      snprintf(buf, sizeof(buf), "last try: %s", ota::describe(l->err));
      c.textCentered(SCREEN_W / 2, 560, buf, TS_MED, true, true);
      c.textCentered(SCREEN_W / 2, 596, "the page can send again", TS_SMALL, true);
    }
    c.button(dn.x, dn.y, dn.w, dn.h, "Done", true, TS_LARGE);
    return;
  }

  // The page.
  c.textTracked(16, 64, "THIS STICKY", TS_SMALL, true, false, 1);
  c.fillRect(16, 86, SCREEN_W - 32, 1, true);
  c.text(16, 100, d ? d->version() : "", TS_LARGE, true, true);
  // d76 (owner): no slot line under the version -- the service screen keeps
  // that detail.
  if (!d) {
    c.text(16, 146, "no update slots on this install:", TS_SMALL, true);
    c.text(16, 172, "use UPDATE on the website once", TS_SMALL, true);
  }
  if (_upRolled[0]) {
    c.fillRect(16, 190, SCREEN_W - 32, 64, true);
    snprintf(buf, sizeof(buf), "%s did not start", _upRolled);
    c.textCentered(SCREEN_W / 2, 196, buf, TS_MED, false, true);
    c.textCentered(SCREEN_W / 2, 228, "so this version came back", TS_SMALL, false);
  }
  c.textTracked(16, 262, "UPDATE", TS_SMALL, true, false, 1);
  c.fillRect(16, 284 - 0, SCREEN_W - 32, 1, true);
  const bool wifi = homenet::haveWifi(host.prefs());
  if (d) {
    const TRect ck = updCheckRect(), ln = updLanRect();
    // d18: three buttons and nothing under them -- each one's own page says
    // what it does. Reset stats moved to Settings > DEVICE > Apps on the hub.
    (void)wifi;
    c.button(ck.x, ck.y, ck.w, ck.h, "Check for update", true, TS_MED);
    c.button(ln.x, ln.y, ln.w, ln.h, "From a computer", false, TS_MED);
    const TRect cd = updCardRect();
    c.button(cd.x, cd.y, cd.w, cd.h, "From SD card", false, TS_MED);
  }
  if (_note) c.textCentered(SCREEN_W / 2, 776, _note, TS_SMALL, true);
}

bool SettingsScreen::tapUpdate(ToolsHost& host, int x, int y) {
  using namespace setui;
  ota::Device* d = host.otaDevice();
  if (_upStage == 1 || _upStage == 3 || _upStage == 6) return false;  // busy
  if (_upStage == 2) {
    const bool offer = _upErr == ota::Err::Ok && (_upCheck.needApp || _upCheck.needBase);
    const int bat = host.batteryPercent();
    const bool low = !host.charging() && bat >= 0 && bat < _upCheck.remote.minBattery;
    if (offer && !low && d && updInstallRect().hit(x, y)) {
      host.beep(1);
      _upStage = 3;
      _upPart = _upCheck.needBase ? 1 : 0;
      _upDone = 0;
      _upTotal = _upPart ? _upCheck.remote.base.bytes : _upCheck.remote.app.bytes;
      _upPainted = 0;
      host.refresh(true);  // the next tick does the work, painting as it goes
      return false;
    }
    if (updDoneRect().hit(x, y)) {
      host.beep(1);
      _upStage = 0;
      host.refresh(true);
      return false;
    }
    return false;
  }
  if (_upStage == 4) {
    if (_upErr != ota::Err::Ok && updDoneRect().hit(x, y)) {
      host.beep(1);
      _upStage = 0;
      host.refresh(true);
    }
    return false;
  }
  if (_upStage == 7 || _upStage == 9) return false;  // busy with the card
  if (_upStage == 8) {
    if (_card.state != ota::Card::Found) {
      if (TRect{16, 712, SCREEN_W - 32, 56}.hit(x, y)) {
        host.beep(1);
        _upStage = 0;
        host.refresh(true);
      }
      return false;
    }
    if (updCardNoRect().hit(x, y)) {
      host.beep(1);
      _upStage = 0;
      host.refresh(true);
      return false;
    }
    const int bat = host.batteryPercent();
    const bool low = !host.charging() && bat >= 0 && bat < ota::DEFAULT_MIN_BATTERY;
    if (!low && d && updCardGoRect().hit(x, y)) {
      host.beep(1);
      _upStage = 9;
      for (int i = 1; i <= ota::CARD_FILES; i++)  // the first file it will write
        if (_card.files[i % ota::CARD_FILES].found) {
          _upPart = (uint8_t)(i % ota::CARD_FILES);
          break;
        }
      _upDone = 0;
      _upTotal = _card.files[_upPart].bytes;
      _upPainted = 0;
      host.refresh(true);
    }
    return false;
  }
  if (_upStage == 10) {
    if (_upErr != ota::Err::Ok && updDoneRect().hit(x, y)) {
      host.beep(1);
      _upStage = 0;
      host.refresh(true);
    }
    return false;
  }
  if (_upStage == 5) {
    const ota::Lan::Phase ph = d ? d->lan().phase : ota::Lan::Off;
    if (ph == ota::Lan::Receiving || ph == ota::Lan::Verifying || ph == ota::Lan::Done) return false;
    if (updDoneRect().hit(x, y)) {
      host.beep(1);
      leaveUpdate(&host);
      _upStage = 0;
      host.refresh(true);
    }
    return false;
  }

  // The page.
  const bool wasArmed = _armed;
  _armed = false;
  _note = nullptr;
  if (!d) return wasArmed;
  if (updCheckRect().hit(x, y)) {
    if (!homenet::haveWifi(host.prefs())) {
      host.beep(2);
      _note = "no home Wi-Fi: Settings > Home Wi-Fi";
      return true;
    }
    host.beep(1);
    homenet::wifiName(host.prefs(), _netName, sizeof(_netName));
    _upRolled[0] = 0;
    _upStage = 1;
    host.refresh(true);
    return false;
  }
  if (updCardRect().hit(x, y)) {
    host.beep(1);
    _upRolled[0] = 0;
    _card = ota::Card{};
    _upStage = 7;
    host.refresh(true);
    return false;
  }
  if (updLanRect().hit(x, y)) {
    if (!homenet::haveWifi(host.prefs())) {
      host.beep(2);
      _note = "no home Wi-Fi: Settings > Home Wi-Fi";
      return true;
    }
    host.beep(1);
    homenet::wifiName(host.prefs(), _netName, sizeof(_netName));
    _upRolled[0] = 0;
    _upStage = 6;
    _lanSeen = 0xFF;
    host.refresh(true);
    return false;
  }
  return wasArmed;
}

void SettingsScreen::onProgress(void* ctx, uint8_t stage, uint32_t done, uint32_t total) {
  SettingsScreen* s = (SettingsScreen*)ctx;
  ToolsHost* host = s->_upHost;
  s->_upPart = stage;
  s->_upDone = done;
  s->_upTotal = total;
  if (!host) return;
  // A partial refresh is 0.3 s; one every ~6 % keeps the bar honest without
  // the panel becoming the slow part of the download.
  const uint32_t step = total / 16 + 1;
  if (done == total || done >= s->_upPainted + step || done < s->_upPainted) {
    s->_upPainted = done;
    host->refresh(false);
  }
}

bool SettingsScreen::tickUpdate(ToolsHost& host) {
  _upHost = &host;
  ota::Device* d = host.otaDevice();
  if (!d) return false;
  if (_upStage == 1) {
    _upErr = d->check(_upCheck);
    if (homenet::g_joined[0]) snprintf(_netName, sizeof(_netName), "%s", homenet::g_joined);
    _upStage = 2;
    host.beep(_upErr == ota::Err::Ok ? 1 : 2);
    return true;
  }
  if (_upStage == 3) {
    _upErr = d->install(_upCheck, &SettingsScreen::onProgress, this);
    _upStage = 4;
    host.beep(_upErr == ota::Err::Ok ? 1 : 2);
    return true;
  }
  if (_upStage == 4) {
    if (_upErr == ota::Err::Ok) d->restart();  // "RESTARTING" is on the panel by now
    return false;
  }
  if (_upStage == 7) {
    d->cardScan(_card);
    _upStage = 8;
    host.beep(_card.state == ota::Card::Found ? 1 : 2);
    return true;  // the card let go of the bus: the repaint is a full one
  }
  if (_upStage == 9) {
    _upErr = d->cardInstall(_card, &SettingsScreen::onProgress, this);
    _upStage = 10;
    host.beep(_upErr == ota::Err::Ok ? 1 : 2);
    return true;
  }
  if (_upStage == 10) {
    if (_upErr == ota::Err::Ok) d->restart();
    return false;
  }
  if (_upStage == 6) {
    d->lanStart();
    _upStage = 5;
    _lanSeen = 0xFF;
    return true;
  }
  if (_upStage == 5) {
    d->lanLoop();
    const ota::Lan& l = d->lan();
    if (l.phase != _lanSeen) {
      _lanSeen = l.phase;
      _lanPainted = l.done;
      if (l.phase == ota::Lan::Done) host.beep(1);
      return true;
    }
    if (l.phase == ota::Lan::Receiving && l.done >= _lanPainted + (l.total / 16 + 1)) {
      _lanPainted = l.done;
      host.refresh(false);
    }
    return false;
  }
  return false;
}

void SettingsScreen::leaveUpdate(ToolsHost* host) {
  if (!host) return;
  if (ota::Device* d = host->otaDevice()) {
    if (_upStage == 5 || _upStage == 6) d->lanStop();
  }
}

// --- the setup steps (v2) -------------------------------------------------------
namespace {
// One big choice row: outlined, or filled with a tick when chosen. The sub
// line is optional.
void setupRowDraw(ToolsCanvas& c, const TRect& r, const char* label, const char* sub, bool on) {
  if (on) c.fillRect(r.x, r.y, r.w, r.h, true);
  else c.drawRect(r.x, r.y, r.w, r.h, 2, true);
  const int lh = c.textHeight(TS_MED), sh = c.textHeight(TS_SMALL);
  const int block = sub ? lh + 2 + sh : lh;
  const int ty = r.y + (r.h - block) / 2;
  c.text(r.x + 20, ty, label, TS_MED, !on, true);
  if (sub) c.text(r.x + 20, ty + lh + 2, sub, TS_SMALL, !on);
  if (on) {
    const int cx = r.x + r.w - 34, cy = r.y + r.h / 2;
    c.drawLine(cx - 10, cy, cx - 3, cy + 7, 3, false);
    c.drawLine(cx - 3, cy + 7, cx + 10, cy - 7, 3, false);
  }
}
// Setup's sleep rows, in the order they are offered, as lock::SLEEP_MINUTES
// indexes: 1, 5, 15, 30 minutes, then never.
constexpr uint8_t kSetupSleep[5] = {1, 2, 3, 4, 0};
// The built-in faces setup offers for the device's own words.
constexpr int kSetupFace[2] = {0, 1};  // Noto Sans, Prompt
}  // namespace

// The phone page's "Your Sticky" card: version, battery, font, home Wi-Fi.
void SettingsScreen::clockInfo(ToolsHost& host) {
  ota::Device* d = host.otaDevice();
  const char* font = host.fontFor(ToolsHost::FONT_DEVICE);
  char wifi[homenet::SSID_MAX] = {};
  if (homenet::haveWifi(host.prefs())) homenet::wifiName(host.prefs(), wifi, sizeof(wifi));
  _clock.setInfo(d ? d->version() : "", host.batteryPercent(), font && font[0] ? font : host.typefaceName(0),
                 wifi);
}

void SettingsScreen::startSetup(bool fromBoot) {
  _armed = false;
  _note = nullptr;
  _setupBoot = fromBoot;
  _setupLeft = false;
  _setupPhone = false;
  _clockStep = 0;
  _clockTried = false;
  _skipAsk = false;
  _syncOffChosen = false;
  _rsi.cancel();
  _lock = lock::config();
  // d30 (owner): the UI is English only, so setup opens on How.
  _page = 10 + setui::SETUP_FIRST;
}

namespace {
// A setup choice with a small drawn mark at its left: the How step's rows.
void setupChoiceDraw(ToolsCanvas& c, const TRect& r, int icon, const char* label, const char* sub, bool on) {
  if (on) c.fillRect(r.x, r.y, r.w, r.h, true);
  else c.drawRect(r.x, r.y, r.w, r.h, 2, true);
  const bool ink = !on;
  const int ix = r.x + 34, iy = r.y + r.h / 2;
  switch (icon) {
    case 0:  // a device
      c.drawRect(ix - 11, iy - 16, 22, 32, 2, ink);
      for (int k = 0; k < 3; k++) c.fillRect(ix - 6, iy - 8 + k * 6, 12, 2, ink);
      break;
    case 1:  // a code to scan
      c.drawRect(ix - 15, iy - 15, 12, 12, 2, ink);
      c.drawRect(ix + 3, iy - 15, 12, 12, 2, ink);
      c.drawRect(ix - 15, iy + 3, 12, 12, 2, ink);
      c.fillRect(ix + 4, iy + 4, 5, 5, ink);
      c.fillRect(ix + 10, iy + 10, 5, 5, ink);
      break;
    case 3:  // the tour: a card with a play mark
      c.drawRect(ix - 16, iy - 13, 32, 26, 2, ink);
      decor::triangle(c, ix - 5, iy - 7, ix - 5, iy + 7, ix + 7, iy, ink);
      break;
    default:  // an arrow on
      c.drawLine(ix - 14, iy, ix + 12, iy, 3, ink);
      c.drawLine(ix + 4, iy - 8, ix + 12, iy, 3, ink);
      c.drawLine(ix + 4, iy + 8, ix + 12, iy, 3, ink);
      break;
  }
  const int lh = c.textHeight(TS_MED), sh = c.textHeight(TS_SMALL);
  const int ty = r.y + (r.h - (lh + 2 + sh)) / 2;
  // Clipped to the box: a wider face must not push the words past its edge.
  c.textClipped(r.x + 70, ty, r.w - 84, label, TS_MED, ink, true);
  c.textClipped(r.x + 70, ty + lh + 2, r.w - 84, sub, TS_SMALL, ink);
}
}  // namespace

void SettingsScreen::renderSetup(ToolsHost& host, ToolsCanvas& c) {
  using namespace setui;
  const int step = _page - 10;
  char corner[12];
  snprintf(corner, sizeof(corner), "%d / %d", step - SETUP_FIRST + 1, SETUP_STEPS - SETUP_FIRST);
  drawTopBar(c, "SETUP", false, "", corner);
  if (step == SU_SYNC && _rsi.active()) {  // d59: Readest's code, under the setup's bar
    _rsi.render(c, host.prefs());
    return;
  }

  static const char* kTitle[SETUP_STEPS] = {"Language",    "How do you want to set up?", "Font",
                                            "Home screen", "Sleep after",                "Beep level",
                                            "Home Wi-Fi",  "Weather location",           "Reading sync"};
  static const char* kSub[SETUP_STEPS] = {
      "For menus and help. Books keep their own.",
      "You can change it all later.",
      "For menus. Books can have their own.",
      "What you see when it wakes.",
      "No taps for this long, it sleeps.",
      "Tap one to hear it.",
      "For the clock, sync and updates.",
      "For Climate's outdoor weather.",
      "Sync progress with Readest or KOReader."};
  const TSize tts = c.textWidth(kTitle[step], TS_LARGE, true) <= SCREEN_W - 32 ? TS_LARGE : TS_MED;
  c.text(16, SU_TITLE_Y, kTitle[step], tts, true, true);
  c.text(16, SU_TITLE_Y + c.textHeight(TS_LARGE) + 6, kSub[step], TS_SMALL, true);

  const char* hint = nullptr;
  if (step == SU_HOW) {
    setupChoiceDraw(c, setupRow(HOW_TOUR), 3, "Device tour", "How it works, in 4 pictures.", false);
    setupChoiceDraw(c, setupRow(HOW_DEVICE), 0, "Set up", "One step at a time. About a minute.", true);
    setupChoiceDraw(c, setupRow(HOW_SKIP), 2, "Skip", "Start with the defaults.", false);
    hint = "tap a choice";
  } else if (step == SU_FONT) {
    const char* cur = host.fontFor(ToolsHost::FONT_DEVICE);
    for (int i = 0; i < 2; i++) {
      const char* name = host.typefaceName(kSetupFace[i]);
      const bool on = i == 0 ? !cur[0] || strcmp(cur, name) == 0 : strcmp(cur, name) == 0;
      const TRect r = setupFontRect(i);
      // Each card is set in the face it names, so the choice is made by eye:
      // the name, big letters and figures, a sentence, Thai, and the small
      // size the menus use for their quiet lines.
      const int was = host.typeface();
      host.setTypeface(kSetupFace[i]);
      if (on) c.fillRect(r.x, r.y, r.w, r.h, true);
      else c.drawRect(r.x, r.y, r.w, r.h, 2, true);
      const bool ink = !on;
      int ty = r.y + 14;
      c.text(r.x + 20, ty, name, TS_MED, ink, true);
      if (on) {
        const int cx = r.x + r.w - 34, cy = ty + c.textHeight(TS_MED) / 2;
        c.drawLine(cx - 10, cy, cx - 3, cy + 7, 3, false);
        c.drawLine(cx - 3, cy + 7, cx + 10, cy - 7, 3, false);
      }
      ty += c.textHeight(TS_MED) + 8;
      c.text(r.x + 20, ty, "Aa Bb Cc 0123", TS_LARGE, ink, true);
      ty += c.textHeight(TS_LARGE) + 6;
      c.text(r.x + 20, ty, "The quick brown fox jumps", TS_MED, ink);
      ty += c.textHeight(TS_MED) + 2;
      c.text(r.x + 20, ty, "over the lazy dog.", TS_MED, ink);
      ty += c.textHeight(TS_MED) + 4;
      c.text(r.x + 20, ty, "\xE0\xB8\xAA\xE0\xB8\xA7\xE0\xB8\xB1\xE0\xB8\xAA\xE0\xB8\x94\xE0\xB8\xB5\xE0\xB8\x84\xE0\xB8\xA3\xE0\xB8\xB1\xE0\xB8\x9A\x20\xE0\xB8\xAD\xE0\xB9\x88\xE0\xB8\xB2\xE0\xB8\x99\xE0\xB8\x87\xE0\xB9\x88\xE0\xB8\xB2\xE0\xB8\xA2\x20\xE0\xB8\xAA\xE0\xB8\x9A\xE0\xB8\xB2\xE0\xB8\xA2\xE0\xB8\x95\xE0\xB8\xB2", TS_MED, ink);
      ty += c.textHeight(TS_MED) + 4;
      c.text(r.x + 20, ty, "Bold for titles and buttons", TS_MED, ink, true);
      ty += c.textHeight(TS_MED) + 6;
      c.text(r.x + 20, ty, "Small text \xC2\xB7 5 min \xC2\xB7 42%", TS_SMALL, ink);
      host.setTypeface(was);
    }
    hint = "More faces in Settings > LOOK > Font";
  } else if (step == SU_HOME) {
    const uint8_t cur = homestyle::get(host.prefs());
    for (int i = 0; i < homestyle::COUNT; i++) {
      const TRect t = setupHomeTile(i);
      const bool on = cur == i;
      if (on) c.fillRect(t.x, t.y, t.w, t.h, true);
      else c.drawRect(t.x, t.y, t.w, t.h, 2, true);
      const int tw = 86, th = 112;
      homestyle::thumb(c, (uint8_t)i, t.x + (t.w - tw) / 2, t.y + 12, tw, th, !on);
      c.textCentered(t.x + t.w / 2, t.y + t.h - 30, homestyle::NAMES[i], TS_SMALL, !on, true);
    }
    hint = "Or later: Settings > LOOK > Home screen";
  } else if (step == SU_SLEEP) {
    static const char* kLab[5] = {"1 min", "5 min", "15 min", "30 min", "Never"};
    static const char* kNote[5] = {"Longest battery", "Recommended", nullptr, nullptr,
                                   "Uses the most battery"};
    for (int i = 0; i < 5; i++)
      setupRowDraw(c, setupRow(i), kLab[i], kNote[i], _lock.sleepIdx == kSetupSleep[i]);
    hint = "The last screen stays on while it sleeps";
  } else if (step == SU_BEEP) {
    static const char* kLab[4] = {"Off", "Low", "Mid", "High"};
    static const char* kNote[4] = {"No beeps at all", nullptr, "Default", nullptr};
    const int lv = host.soundLevel();
    for (int i = 0; i < 4; i++) setupRowDraw(c, setupRow(i), kLab[i], kNote[i], lv == i);
    hint = "Timers and games use this too";
  } else if (step == SU_WIFI) {
    char name[homenet::SSID_MAX] = {};
    const bool have = homenet::haveWifi(host.prefs());
    if (have) homenet::wifiName(host.prefs(), name, sizeof(name));
    setupRowDraw(c, setupRow(0), have ? name : "No home Wi-Fi yet", have ? "saved" : nullptr,
                 have);
    setupRowDraw(c, setupRow(1), have ? "Change it with my phone" : "Add it with my phone",
                 "Scan a code, type it there", false);
    // d73 (owner): the clock, announced -- from the internet once the Wi-Fi
    // is saved -- with Change for when it is wrong.
    c.textTracked(16, SU_CLOCK_Y, "THE TIME", TS_SMALL, true, true, 2);
    c.fillRect(16, SU_CLOCK_Y + 24, SCREEN_W - 32, 2, true);
    const int ty = SU_CLOCK_Y + 34;
    if (_clockStep == 1) {
      char wifi[homenet::SSID_MAX], line[72];
      homenet::wifiName(host.prefs(), wifi, sizeof(wifi));
      snprintf(line, sizeof(line), "asking the internet through %s", wifi);
      c.text(16, ty, "Asking...", TS_LARGE, true, true);
      c.textClipped(16, ty + c.textHeight(TS_LARGE) + 4, SCREEN_W - 32, line, TS_SMALL, true);
    } else {
      char now[24], sub[64] = "";
      int hh = 0, mm = 0;
      const bool set = host.clockHHMM(hh, mm);
      if (set) snprintf(now, sizeof(now), "%02d:%02d", hh, mm);
      else snprintf(now, sizeof(now), "Not set");
      if (_clockStep == 2)
        snprintf(sub, sizeof(sub), "%s", _clockRes == homenet::Result::Ok ? "from the internet"
                                                                          : homenet::describe(_clockRes));
      else
        snprintf(sub, sizeof(sub), "%s", set ? "the time now" : have ? "not set yet" : "needs Wi-Fi or your phone");
      const TRect ch = setupClockChange();
      c.text(16, ty, now, TS_LARGE, true, true);
      c.textClipped(16, ty + c.textHeight(TS_LARGE) + 4, ch.x - 28, sub, TS_SMALL, true);
      c.button(ch.x, ch.y, ch.w, ch.h, set ? "Change" : "Set it", false, TS_MED);
    }
    hint = "Or later: Settings > CONNECT > Home Wi-Fi";
  } else if (step == SU_PLACE) {
    char city[48] = {};
    const bool have = wx::haveCity(host.prefs());
    if (have) wx::city(host.prefs(), city, sizeof(city));
    setupRowDraw(c, setupRow(0), have ? city : "No location yet", have ? "saved" : nullptr, have);
    setupRowDraw(c, setupRow(1), have ? "Change it with my phone" : "Set it with my phone",
                 "Scan a code, type the town there", false);
    hint = "Or later: in Climate";
  } else if (step == SU_SYNC) {
    Preferences& p = host.prefs();
    const kosync::Use use = kosync::use(p);
    char rd[kosync::USER_MAX] = "", ko[kosync::USER_MAX] = "";
    if (kosync::haveSaved(p, kosync::Use::Readest)) kosync::savedUser(p, kosync::Use::Readest, rd, sizeof(rd));
    if (kosync::haveSaved(p, kosync::Use::KOReader)) kosync::savedUser(p, kosync::Use::KOReader, ko, sizeof(ko));
    setupRowDraw(c, setupRow(0), "Readest",
                 rd[0] ? rd : homenet::haveWifi(p) ? "Sign in with a code" : "Needs the home Wi-Fi",
                 use == kosync::Use::Readest);
    setupRowDraw(c, setupRow(1), "KOReader sync", ko[0] ? ko : "Sign in with my phone",
                 use == kosync::Use::KOReader);
    setupRowDraw(c, setupRow(2), "Off", "No reading sync", use == kosync::Use::Off);
    hint = _note ? _note : "Or later: Settings > Reading sync";
  }
  if (hint) c.textCentered(SCREEN_W / 2, setupNext().y - 34, hint, TS_SMALL, true);
  const TRect n = setupNext();
  if (step == SU_WIFI && _clockStep == 1) {
    // nothing to press while it asks
  } else if (step >= SU_WIFI) {
    // d73 (owner): a connection step left empty says Skip, and asks first.
    const bool done = setupStepDone(host, step);
    c.button(n.x, n.y, n.w, n.h, !done ? "Skip" : step == SU_SYNC ? "Done" : "Next", done);
  } else if (step != SU_HOW) {
    c.button(n.x, n.y, n.w, n.h, "Next", true);
  }
  if (_skipAsk) renderSkipAsk(c, step);
}

// d73: whether a connection step has what it is for.
bool SettingsScreen::setupStepDone(ToolsHost& host, int step) {
  using namespace setui;
  Preferences& p = host.prefs();
  if (step == SU_WIFI) return homenet::haveWifi(p);
  if (step == SU_PLACE) return wx::haveCity(p);
  if (step == SU_SYNC) return kosync::use(p) != kosync::Use::Off || _syncOffChosen;
  return true;
}

// d73 (owner): Skip on a connection step says what will not work, over the
// faded step, with Back and Skip.
void SettingsScreen::renderSkipAsk(ToolsCanvas& c, int step) {
  using namespace setui;
  const char* title = step == SU_WIFI ? "Skip Home Wi-Fi?" : step == SU_PLACE ? "Skip weather location?"
                                                                               : "Skip reading sync?";
  const char* l1 = "These won't work without it:";
  const char* l2 = step == SU_WIFI    ? "the clock from the internet, reading"
                   : step == SU_PLACE ? "the outdoor weather in Climate"
                                      : "your progress synced with other readers";
  const char* l3 = step == SU_WIFI    ? "sync, the weather and updates."
                   : step == SU_PLACE ? "and on the charging dashboard."
                                      : "(Readest or KOReader).";
  c.fade();
  const int sh = c.textHeight(TS_SMALL);
  const int extra = 3 * (sh + 6) + 16 + 56;
  const int bottom = chrome2::banner(c, c.height() / 2, chrome2::BI_NONE, "SETUP", title, nullptr, extra);
  int y = bottom - 28 - extra + 6;
  for (const char* l : {l1, l2, l3}) {
    c.textClipped(28, y, c.width() - 56, l, TS_SMALL, true);
    y += sh + 6;
  }
  y += 10;
  const int bw = (c.width() - 56 - 16) / 2;
  g_skipBack = TRect{28, y, bw, 56};
  g_skipGo = TRect{28 + bw + 16, y, bw, 56};
  c.button(g_skipBack.x, g_skipBack.y, g_skipBack.w, g_skipBack.h, "Back", false, TS_MED);
  c.button(g_skipGo.x, g_skipGo.y, g_skipGo.w, g_skipGo.h, "Skip", true, TS_MED);
}

bool SettingsScreen::tapSetup(ToolsHost& host, int x, int y) {
  using namespace setui;
  const int step = _page - 10;
  auto finish = [&] {
    host.beep(1);
    if (_setupBoot) {
      _setupBoot = false;
      _setupLeft = true;  // the shell takes it from here, to the hub
      _page = 0;
      return true;
    }
    _page = 0;
    return true;
  };
  // Setup's phone steps use the Sticky's own Wi-Fi, by design.
  auto phone = [&](uint8_t mode) {
    openPhone(host, mode, (uint8_t)(10 + step), false);
    return false;
  };
  if (step == SU_SYNC && _rsi.active()) {
    bool changed = false;
    if (_rsi.tap(host, x, y, changed)) {
      host.refresh(true);
      return false;
    }
    return changed;
  }
  if (step == SU_WIFI && _clockStep == 1) return false;  // nothing to press while it asks
  // d73: the skip warning first -- Skip goes on, any other tap stays.
  if (_skipAsk) {
    _skipAsk = false;
    if (!g_skipGo.hit(x, y)) {
      host.beep(0);
      return true;
    }
    _note = nullptr;
    if (step == SU_SYNC) return finish();
    host.beep(1);
    _page++;
    return true;
  }
  if (step >= SU_WIFI && setupNext().hit(x, y)) {
    if (!setupStepDone(host, step)) {
      host.beep(1);
      _skipAsk = true;
      return true;
    }
    _note = nullptr;
    if (step == SU_SYNC) return finish();
    host.beep(1);
    _page++;
    return true;
  }
  if (step == SU_WIFI && setupClockChange().hit(x, y)) return phone(cweb::M_CLOCK);
  if (step == SU_SYNC) {
    Preferences& p = host.prefs();
    _note = nullptr;
    for (int i = 0; i < 3; i++) {
      if (!setupRow(i).hit(x, y)) continue;
      const kosync::Use u = i == 0 ? kosync::Use::Readest : i == 1 ? kosync::Use::KOReader : kosync::Use::Off;
      if (u == kosync::Use::Off && !_syncOffChosen) {  // d76: Off chosen is an answer -- Done, not Skip
        _syncOffChosen = true;
        if (u == kosync::use(p)) {
          host.beep(1);
          return true;
        }
      }
      if (u == kosync::use(p)) return false;
      if (u == kosync::Use::Off || kosync::haveSaved(p, u)) {
        kosync::select(p, u);
        host.beep(1);
        return true;
      }
      return wantSignIn(host, u == kosync::Use::Readest ? syncpg::WANT_READEST : syncpg::WANT_KOREADER,
                        (uint8_t)(10 + step));
    }
    return false;
  }
  if (step == SU_WIFI && setupRow(1).hit(x, y)) return phone(cweb::M_WIFI);
  if (step == SU_PLACE && setupRow(1).hit(x, y)) return phone(cweb::M_PLACE);
  if (step == SU_HOW) {
    if (setupRow(HOW_TOUR).hit(x, y)) {
      host.beep(1);
      _page = TOUR_PAGE0;
      host.refresh(true);  // four pictures: each a clean paint
      return false;
    }
    if (setupRow(HOW_DEVICE).hit(x, y)) {
      host.beep(1);
      _page++;
      return true;
    }
    if (setupRow(HOW_SKIP).hit(x, y)) return finish();
    return false;
  }
  if (setupNext().hit(x, y)) {
    host.beep(1);
    _page++;
    // d59 (owner): the clock comes from the Wi-Fi by itself, once per setup;
    // d73: on the Home Wi-Fi step, which now shows it.
    if (_page == 10 + SU_WIFI && !_clockTried && netReady(host)) {
      _clockTried = true;
      _clockStep = 1;
    }
    return true;
  }
  if (step == SU_FONT) {
    for (int i = 0; i < 2; i++) {
      if (!setupFontRect(i).hit(x, y)) continue;
      host.beep(0);
      host.fontSet(ToolsHost::FONT_DEVICE, i == 0 ? "" : host.typefaceName(kSetupFace[i]));
      host.refresh(true);  // every glyph on the panel just changed
      return false;
    }
  } else if (step == SU_HOME) {
    for (int i = 0; i < homestyle::COUNT; i++) {
      if (!setupHomeTile(i).hit(x, y)) continue;
      homestyle::set(host.prefs(), (uint8_t)i);
      host.beep(0);
      return true;
    }
  } else if (step == SU_SLEEP) {
    for (int i = 0; i < 5; i++) {
      if (!setupRow(i).hit(x, y)) continue;
      _lock.sleepIdx = kSetupSleep[i];
      lock::save(host.prefs(), _lock);
      lock::setConfig(_lock);
      host.beep(0);
      return true;
    }
  } else if (step == SU_BEEP) {
    for (int i = 0; i < 4; i++) {
      if (!setupRow(i).hit(x, y)) continue;
      const int n = host.soundLevels();
      host.setSoundLevel(i < n ? i : n - 1);
      host.beep(0);  // at the level just chosen
      return true;
    }
  }
  return false;
}

// --- Settings > LOOK > Home screen (v2) -------------------------------------------
void SettingsScreen::renderHomeStyle(ToolsHost& host, ToolsCanvas& c) {
  using namespace setui;
  drawTopBar(c, "HOME SCREEN");
  const uint8_t cur = homestyle::get(host.prefs());
  for (int i = 0; i < homestyle::COUNT; i++) {
    const TRect t = homeStyleTile(i);
    homestyle::thumb(c, (uint8_t)i, t.x, t.y, t.w, t.h, true);
    if (cur == i) c.drawRect(t.x - 4, t.y - 4, t.w + 8, t.h + 8, 3, true);
    const char* name = i == homestyle::BOOKS ? "Books" : homestyle::NAMES[i];
    const int ly = t.y + t.h + 12;
    if (cur == i) {
      const int lw = c.textWidth(name, TS_SMALL, true) + 30;
      c.fillRect(t.x + (t.w - lw) / 2, ly - 4, lw, c.textHeight(TS_SMALL) + 8, true);
      const int tx = t.x + (t.w - lw) / 2 + 8, cy = ly + c.textHeight(TS_SMALL) / 2;
      c.drawLine(tx, cy, tx + 4, cy + 4, 2, false);
      c.drawLine(tx + 4, cy + 4, tx + 11, cy - 4, 2, false);
      c.text(tx + 16, ly, name, TS_SMALL, false, true);
    } else {
      c.textCentered(t.x + t.w / 2, ly, name, TS_SMALL, true, true);
    }
  }
  {  // the dashed promise
    const TRect t = homeStyleTile(homestyle::COUNT);
    for (int k = 0; k < t.w; k += 10) {
      c.fillRect(t.x + k, t.y, 5, 2, true);
      c.fillRect(t.x + k, t.y + t.h - 2, 5, 2, true);
    }
    for (int k = 0; k < t.h; k += 10) {
      c.fillRect(t.x, t.y + k, 2, 5, true);
      c.fillRect(t.x + t.w - 2, t.y + k, 2, 5, true);
    }
    c.textCentered(t.x + t.w / 2, t.y + t.h / 2 - 30, "More styles", TS_SMALL, true);
    c.textCentered(t.x + t.w / 2, t.y + t.h / 2 - 8, "come with", TS_SMALL, true);
    c.textCentered(t.x + t.w / 2, t.y + t.h / 2 + 14, "updates", TS_SMALL, true);
  }
}

bool SettingsScreen::tapHomeStyle(ToolsHost& host, int x, int y) {
  using namespace setui;
  for (int i = 0; i < homestyle::COUNT; i++) {
    const TRect t = homeStyleTile(i);
    if (x >= t.x - 8 && x < t.x + t.w + 8 && y >= t.y - 8 && y < t.y + t.h + 40) {
      if (homestyle::get(host.prefs()) == i) return false;
      homestyle::set(host.prefs(), (uint8_t)i);
      host.beep(1);
      return true;
    }
  }
  return false;
}
