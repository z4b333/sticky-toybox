// The screen a freshly flashed device shows before anything else.
//
// It exists for one reason that is worth more than the greeting: on a board
// nobody has checked, the display can come up mirrored or upside down, and a
// new owner has no way to know that is fixable. They would conclude the
// firmware is broken and stop. So the first thing the device ever says is what
// the screen should look like and which buttons to hold if it does not.
//
// The version is here for the same reason it is on the service screen and on
// the installer page: three places saying the same string is how you tell that
// the thing you flashed is the thing that is running. That is also why this
// comes back after every update rather than only once -- the boot after a flash
// is exactly the moment you want the build number, and a welcome that appears
// then is proof the write took.
#pragma once
#include <Preferences.h>

#include "tools/decor.h"
#include "tools/ota_core.h"
#include "tools/tools_ui.h"

namespace welcome {

// The build string, as the service screen and version.json spell it.
inline const char* version() {
#ifdef TB_VERSION
  return TB_VERSION;
#else
  return "development build";
#endif
}

inline const char* built() {
#ifdef TB_DATE
  return TB_DATE;
#else
  return __DATE__;
#endif
}

// Shown when the stored string is not the one this firmware carries: a new
// device has nothing stored, and an updated one has the version before it.
inline bool pending(Preferences& p) {
  // isKey first: reading a key that is not there logs an NVS error, and on the
  // one boot where this matters most -- the first -- it is guaranteed not to be
  // there. A red line that means "this device is new" is a bad red line.
  if (!p.isKey("welcome")) return true;
  char seen[40] = {};
  p.getString("welcome", seen, sizeof(seen));
  return strncmp(seen, version(), sizeof(seen) - 1) != 0;
}

inline void markSeen(Preferences& p) { p.putString("welcome", version()); }

// Dismissed by any tap or button; the rectangle stays for older callers.
inline constexpr TRect BEGIN_BTN{0, 0, 480, 800};

// The TB basket with its sparkles (kit "SysWelcome").
inline void logo(ToolsCanvas& c, int x, int y) {
  // the basket: a rim, then a body that narrows to the foot
  c.fillRect(x, y + 14, 56, 6, true);
  for (int r = 0; r < 34; r++) {
    const int in = 4 + r / 6;
    c.fillRect(x + in, y + 20 + r, 56 - 2 * in, 1, true);
  }
  c.text(x + 10, y + 24, "TB", TS_MED, false, true);
  auto star = [&](int cx, int cy, int s) {
    c.drawLine(cx - s, cy, cx + s, cy, 2, true);
    c.drawLine(cx, cy - s, cx, cy + s, 2, true);
  };
  star(x + 28, y - 2, 8);
  star(x + 12, y + 6, 5);
  star(x + 46, y + 6, 5);
}

// d36 (owner: "improve the update screen"): after an update the screen is no
// longer the orientation check -- the panel was already the right way up
// before the flash -- but what changed: the version before and now, a short
// list of what is new, and that nothing was lost; then Tour or Home.
// WHATS_NEW is written for each release.
// d69 (owner, v2.0.0): names only, no second line -- the screen is read once,
// standing up, and a list of names is what fits that.
inline constexpr const char* WHATS_NEW[] = {
    "Updates over Wi-Fi",
    "Readest and KOReader sync",
    "Set up with your phone",
    "New Today tiles",
    "Recipe step timers",
    "Airplane mode",
};
// d36 (owner): two ways on -- the tour, or straight Home. Both end at Home.
inline constexpr TRect TOUR_BTN{20, 716, 212, 60};
inline constexpr TRect HOME_BTN{248, 716, 212, 60};

inline void renderUpdated(ToolsCanvas& c, const char* was) {
  const int W = c.width();
  logo(c, 24, 34);
  c.textTracked(100, 30, "TOYBOX", TS_SMALL, true, true, 4);
  c.text(100, 52, "Updated", TS_LARGE, true, true);
  char buf[48];
  snprintf(buf, sizeof(buf), "build %s", built());
  c.text(100, 52 + c.textHeight(TS_LARGE) + 2, buf, TS_SMALL, true);

  // Before and now, side by side, with an arrow between.
  const int by = 150, bh = 76, bw = (W - 48 - 40) / 2;
  const TRect a{24, by, bw, bh}, b{W - 24 - bw, by, bw, bh};
  c.drawRect(a.x, a.y, a.w, a.h, 2, true);
  c.fillRect(b.x, b.y, b.w, b.h, true);
  c.textTracked(a.x + 12, a.y + 10, "BEFORE", TS_SMALL, true, false, 2);
  // Test builds carry git describe's long form; the boxes take the short one
  // Settings shows ("v1.4.4-123-g4d2fb88" -> "v1.4.4+123").
  char sv[48];
  ota::shortVersion(was && was[0] ? was : "earlier", sv, sizeof(sv));
  c.textClipped(a.x + 12, a.y + 38, a.w - 24, sv, TS_MED, true, true);
  c.textTracked(b.x + 12, b.y + 10, "NOW", TS_SMALL, false, false, 2);
  ota::shortVersion(version(), sv, sizeof(sv));
  c.textClipped(b.x + 12, b.y + 38, b.w - 24, sv, TS_MED, false, true);
  const int ax0 = a.x + a.w + 8, ax1 = b.x - 8, ay = by + bh / 2;
  c.drawLine(ax0, ay, ax1, ay, 3, true);
  c.drawLine(ax1, ay, ax1 - 9, ay - 9, 3, true);
  c.drawLine(ax1, ay, ax1 - 9, ay + 9, 3, true);

  // What is new: a mark and a bold name.
  c.textTracked(24, 262, "WHAT'S NEW", TS_SMALL, true, true, 2);
  c.fillRect(24, 286, W - 48, 2, true);
  int y = 304;
  for (const char* n : WHATS_NEW) {
    c.fillRect(26, y + 8, 10, 10, true);
    c.textClipped(50, y, W - 74, n, TS_MED, true, true);
    y += 52;
  }

  // What did not change, said once.
  c.fillRect(24, y + 6, W - 48, 1, true);
  c.textCentered(W / 2, y + 22, "Your books, notes and settings are kept.", TS_SMALL, true);

  c.textCentered(W / 2, TOUR_BTN.y - 34, "See how it works, or go straight Home", TS_SMALL, true);
  c.button(TOUR_BTN.x, TOUR_BTN.y, TOUR_BTN.w, TOUR_BTN.h, "Tour", false, TS_LARGE);
  c.button(HOME_BTN.x, HOME_BTN.y, HOME_BTN.w, HOME_BTN.h, "Home", true, TS_LARGE);
}

inline void render(ToolsCanvas& c, bool updated, const char* was = nullptr) {
  if (updated) {
    renderUpdated(c, was);
    return;
  }
  const int W = c.width();
  char buf[80];

  logo(c, 118, 34);
  c.textTracked(220, 30, "TOYBOX", TS_SMALL, true, true, 4);
  // "Hello" on a device that has been flashed twenty times reads as amnesia,
  // so it says which of the two things just happened.
  c.text(220, 52, updated ? "Updated" : "Hello", TS_LARGE, true, true);
  const int vy = 52 + c.textHeight(TS_LARGE) + 2;
  snprintf(buf, sizeof(buf), "%s \xc2\xb7 build %s", version(), built());
  if (c.textWidth(buf, TS_SMALL) <= W - 236) {
    c.text(220, vy, buf, TS_SMALL, true);
  } else {  // a long version name: two lines rather than off the edge
    c.textClipped(220, vy, W - 236, version(), TS_SMALL, true);
    snprintf(buf, sizeof(buf), "build %s", built());
    c.text(220, vy + c.textHeight(TS_SMALL) + 2, buf, TS_SMALL, true);
  }

  // The check: a drawn device the right way up, for the owner to compare.
  const int dx = 138, dy = 150, dw = 204, dh = 244;
  c.drawRect(dx, dy, dw, dh, 3, true);
  for (int k = 0; k < 3; k++) c.fillRect(dx + dw + 2, dy + 62 + k * 48, 12, 34, true);
  c.drawLine(dx + 16, dy + 20, dx + 23, dy + 27, 2, true);
  c.drawLine(dx + 16, dy + 20, dx + 22, dy + 20, 2, true);
  c.drawLine(dx + 16, dy + 20, dx + 16, dy + 26, 2, true);
  c.text(dx + 30, dy + 16, "this corner", TS_SMALL, true, true);
  c.textCentered(dx + dw / 2, dy + 96, "Aa", TS_HUGE, true, true);
  c.textCentered(dx + dw / 2, dy + 146, "reads left to right", TS_SMALL, true);

  c.textTracked(24, 426, "DOES IT LOOK LIKE THIS?", TS_SMALL, true, false, 2);
  for (int x = 24; x < W - 24; x += 4) c.fillRect(x, 446, 2, 2, true);
  c.text(24, 470, "Yes \xe2\x80\x94 tap anywhere", TS_MED, true);
  c.text(24, 470 + c.textHeight(TS_MED) + 2, "or press any button to start", TS_SMALL, true);
  c.fillRect(24, 520, W - 48, 1, true);
  c.text(24, 543, "Mirrored or upside down?", TS_MED, true);
  c.text(24, 543 + c.textHeight(TS_MED) + 2, "hold UP while switching on to fix it", TS_SMALL, true);
  c.fillRect(24, 593, W - 48, 1, true);

  for (int x = 0; x < W; x += 4) c.fillRect(x, 756, 2, 1, true);
  c.textCentered(W / 2, 770, "the version shows here after every update", TS_SMALL, true);
}

}  // namespace welcome
