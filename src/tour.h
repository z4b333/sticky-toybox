// The four GETTING STARTED cards, shown once per firmware version, right
// after the welcome screen's which-way-up check.
//
// The welcome screen earns its place by catching a mirrored panel; these four
// earn theirs by explaining the three things the new home screen no longer
// says out loud: the dock icons have no labels, the two side buttons do their
// work by being held, and the panel keeps a picture when the power goes. The
// marks drawn here are the same functions the home screen draws, so the tour
// can never teach a glyph the device does not use.
#pragma once
#include "chrome.h"
#include "hub_marks.h"
#include "tools/tool_icons.h"
#include "tools/decor.h"
#include "tools/tools_ui.h"

namespace tour {

// d31 (owner: "informative but not too wordy"): four cards, each a picture
// with callouts -- a bold word or two and, at most, one quiet line under it.
// Every mark is the one the device itself draws, and every claim matches the
// firmware: the hold times are SETTINGS_HOLD_MS / RESUME_HOLD_MS and the
// power-off hold in main.cpp; Add over Wi-Fi sits in Settings > CONNECT.
inline constexpr int CARDS = 4;
inline constexpr TRect NEXT_BTN{20, 716, 440, 60};

inline void header(ToolsCanvas& c, int n, const char* title) {
  const int W = c.width();
  c.textTrackedCentered(W / 2, 18, "HOW IT WORKS", TS_SMALL, true, true, 2);
  char buf[12];
  snprintf(buf, sizeof(buf), "%d / %d", n + 1, CARDS);
  c.text(W - 18 - c.textWidth(buf, TS_SMALL), 18, buf, TS_SMALL, true);
  c.fillRect(18, 50, W - 36, 2, true);
  c.textCentered(W / 2, 70, title, TS_LARGE, true, true);
}

inline void footer(ToolsCanvas& c, int n) {
  const int W = c.width();
  for (int i = 0; i < CARDS; i++) {
    const int cx = W / 2 - 36 + i * 24;
    if (i == n)
      c.fillCircle(cx, 690, 6, true);
    else
      c.drawCircle(cx, 690, 6, 2, true);
  }
  c.button(NEXT_BTN.x, NEXT_BTN.y, NEXT_BTN.w, NEXT_BTN.h, n < CARDS - 1 ? "Next" : "Start", true,
           TS_LARGE);
}

// A callout: a bold word or two at (x, y) and an optional quiet line under it.
inline void callout(ToolsCanvas& c, int x, int y, const char* bold, const char* quiet = nullptr,
                    const char* quiet2 = nullptr) {
  c.text(x, y, bold, TS_MED, true, true);
  const int th = c.textHeight(TS_MED), sh = c.textHeight(TS_SMALL);
  if (quiet) c.text(x, y + th + 2, quiet, TS_SMALL, true);
  if (quiet2) c.text(x, y + th + 4 + sh, quiet2, TS_SMALL, true);
}

// A leader: a line ending in a small dot on the thing it names.
inline void leader(ToolsCanvas& c, int x0, int y0, int x1, int y1) {
  c.drawLine(x0, y0, x1, y1, 2, true);
  c.fillCircle(x0, y0, 4, true);
}

// The back corner at any origin, `s` px square (chrome2::peel draws at 0,0).
inline void peelAt(ToolsCanvas& c, int x, int y, int s) {
  auto P = [s](int v) { return (v * s + 32) / 64; };
  decor::triangle(c, x, y, x + P(60), y, x, y + P(60), true);
  decor::triangle(c, x + P(60), y, x + P(45), y + P(38), x, y + P(60), false);
  decor::triangle(c, x + P(45), y + P(38), x + P(38), y + P(45), x, y + P(60), false);
  c.drawLine(x + P(60), y, x + P(45), y + P(38), 2, true);
  c.drawLine(x + P(45), y + P(38), x + P(38), y + P(45), 2, true);
  c.drawLine(x + P(38), y + P(45), x, y + P(60), 2, true);
  c.drawLine(x + P(21), y + P(9), x + P(10), y + P(20), 2, false);
  c.drawLine(x + P(10), y + P(20), x + P(21), y + P(31), 2, false);
  c.drawLine(x + P(10), y + P(20), x + P(32), y + P(20), 2, false);
}

// A numbered disc, white figure on black.
inline void badge(ToolsCanvas& c, int cx, int cy, int n) {
  c.fillCircle(cx, cy, 15, true);
  char b[4];
  snprintf(b, sizeof(b), "%d", n);
  c.textCentered(cx, cy - c.textHeight(TS_SMALL) / 2, b, TS_SMALL, false, true);
}

// Hills under a sun, in a box -- "a picture".
inline void hills(ToolsCanvas& c, int x, int y, int w, int h) {
  c.fillCircle(x + w * 72 / 100, y + h * 26 / 100, w / 9, true);
  c.drawLine(x + w * 6 / 100, y + h * 86 / 100, x + w * 42 / 100, y + h * 46 / 100, 3, true);
  c.drawLine(x + w * 42 / 100, y + h * 46 / 100, x + w * 64 / 100, y + h * 70 / 100, 3, true);
  c.drawLine(x + w * 64 / 100, y + h * 70 / 100, x + w * 78 / 100, y + h * 58 / 100, 3, true);
  c.drawLine(x + w * 78 / 100, y + h * 58 / 100, x + w * 94 / 100, y + h * 86 / 100, 3, true);
}

// Card 1: Home, small, with what its parts do; then the bar every app wears.
inline void card1(ToolsCanvas& c) {
  header(c, 0, "Home");
  // The home screen at about two fifths of its size.
  const int x = 28, y = 126, w = 192, h = 320;
  tdraw::roundRect(c, x - 6, y - 6, w + 12, h + 12, 12, 3, true);
  c.drawRect(x, y, w, h, 1, true);
  hills(c, x + 20, y + 70, w - 40, 150);
  c.text(x + 10, y + 8, "09:41", TS_MED, true, true);
  const int mx = x + w - 20, my = y + 20;  // the More disc
  c.drawCircle(mx, my, 13, 2, true);
  chrome2::moreDots(c, mx, my);
  const int dockY = y + h - 44;
  c.fillRect(x, dockY, w, 2, true);
  for (int i = 0; i < 3; i++) hubmarks::folder(c, i, x + w * (2 * i + 1) / 6, dockY + 22, 26, true);

  const int lx = 256;
  leader(c, mx + 18, my, lx - 8, my);
  callout(c, lx, my - 16, "Settings", "or hold UP");
  leader(c, x + w - 8, dockY + 22, lx - 8, dockY + 22);
  callout(c, lx, dockY + 6, "Your apps", "Play, Utility, Study");
  leader(c, x + w / 2 + 30, y + 170, lx - 8, y + 170);
  callout(c, lx, y + 154, "Your picture", "or a home style");

  // Every app: back top-left, its menu top-right.
  c.textTrackedCentered(c.width() / 2, 486, "IN EVERY APP", TS_SMALL, true, true, 2);
  const int bx = 28, by = 518, bw = c.width() - 56, bh = 64;
  c.drawRect(bx, by, bw, bh, 2, true);
  peelAt(c, bx, by, 56);
  c.textCentered(c.width() / 2, by + 18, "Timer", TS_MED, true, true);
  chrome2::moreDots(c, bx + bw - 30, by + 30);
  c.drawLine(bx + 20, by + bh + 4, bx + 20, by + bh + 18, 2, true);
  c.text(bx + 6, by + bh + 22, "back", TS_MED, true, true);
  c.drawLine(bx + bw - 30, by + bh + 4, bx + bw - 30, by + bh + 18, 2, true);
  const char* mn = "menu";
  c.text(bx + bw - 6 - c.textWidth(mn, TS_MED), by + bh + 22, mn, TS_MED, true, true);
}

// Card 2: the three buttons on the case, and what a held one does on Home.
inline void card2(ToolsCanvas& c) {
  header(c, 1, "Buttons");
  // d32 (owner's photos): the case as it is -- 65.5 x 106 mm, the glass
  // set in with a deeper chin, the three buttons together at the top of the
  // right edge (a short one, then two long), and the bottom edge shown below
  // the front with the USB-C port at its right and the charging light beside it.
  const int x = 20, y = 126, w = 198, h = 320;  // 3.02 px a mm
  tdraw::roundRect(c, x, y, w, h, 14, 3, true);
  c.drawRect(x + 18, y + 21, w - 36, h - 51, 2, true);  // the glass, 162 x 269
  // The bottom edge, seen from below: a band under the front.
  const int ey = y + h + 6, eh = 22;
  tdraw::roundRect(c, x + 4, ey, w - 8, eh, 8, 2, true);
  tdraw::roundRect(c, x + w - 52, ey + 6, 30, 10, 5, 2, true);  // USB-C
  const int ledX = x + w - 68, ledY = ey + eh / 2;
  c.fillCircle(ledX, ledY, 4, true);                          // the light
  c.drawRect(x + w - 92, ey + 8, 7, 7, 2, true);               // two slots
  c.drawRect(x + w - 108, ey + 8, 7, 7, 2, true);
  c.fillCircle(x + 70, ledY, 2, true);                          // two pinholes
  c.fillCircle(x + 46, ledY, 2, true);
  // The buttons, measured off the photo: centres at 10, 21 and 32 % down.
  struct Btn { int cy, len, ly; const char* bold; const char* q1; const char* q2; };
  static const Btn B[3] = {{y + 32, 15, y + 2, "Wake / sleep", "press to wake", "hold 2 s to sleep"},
                           {y + 193 - 126, 32, y + 110, "Settings", "hold 3 s on Home", nullptr},
                           {y + 230 - 126, 30, y + 210, "Quick open", "hold on Home:", "your book or an app"}};
  const int lx = 262;
  for (int i = 0; i < 3; i++) {
    const Btn& b = B[i];
    c.fillRect(x + w - 1, b.cy - b.len / 2, 7, b.len, true);
    leader(c, x + w + 10, b.cy, lx - 8, b.ly + 14);
    callout(c, lx, b.ly, b.bold, b.q1, b.q2);
  }
  // The charging light, named under the edge it sits on.
  c.drawLine(ledX, ledY + 8, ledX, ey + eh + 22, 2, true);
  callout(c, x, ey + eh + 26, "Charging light", "red: charging  \xC2\xB7  green: full or paused");
  // E-paper's one surprise: off is not blank.
  c.drawRect(20, 612, c.width() - 40, 50, 2, true);
  c.textCentered(c.width() / 2, 625, "Asleep, the screen keeps its picture.", TS_SMALL, true);
}

// Card 3: four home styles, each a miniature with a word on what it shows.
inline void card3(ToolsCanvas& c) {
  header(c, 2, "Make it yours");
  static const char* kName[4] = {"Wallpaper", "Books", "Calendar", "Today"};
  static const char* kWhat[4] = {"your picture", "what you read", "the month", "time and day"};
  for (int i = 0; i < 4; i++) {
    const int x = 30 + (i % 2) * 220, y = 124 + (i / 2) * 232, w = 200;
    const int px = x + 52, py = y, pw = 96, ph = 144;  // the little panel
    c.drawRect(px, py, pw, ph, 2, true);
    if (i == 0) {
      hills(c, px + 4, py + 20, pw - 8, ph - 30);
    } else if (i == 1) {  // a cover and its lines
      c.fillRect(px + 10, py + 14, 34, 52, true);
      for (int k = 0; k < 3; k++) c.fillRect(px + 52, py + 18 + k * 16, 34, 3, true);
      for (int k = 0; k < 3; k++) c.fillRect(px + 10, py + 88 + k * 16, 76, 3, true);
    } else if (i == 2) {  // a month
      for (int r = 0; r < 5; r++)
        for (int k = 0; k < 6; k++) c.drawRect(px + 7 + k * 14, py + 28 + r * 14, 12, 12, 1, true);
      c.fillRect(px + 7 + 3 * 14, py + 28 + 2 * 14, 12, 12, true);
    } else {  // the time and tiles
      c.text(px + 14, py + 10, "9:41", TS_MED, true, true);
      for (int k = 0; k < 4; k++) c.drawRect(px + 8 + (k % 2) * 42, py + 56 + (k / 2) * 40, 38, 34, 2, true);
    }
    c.textCentered(x + w / 2, py + ph + 8, kName[i], TS_MED, true, true);
    c.textCentered(x + w / 2, py + ph + 8 + c.textHeight(TS_MED) + 2, kWhat[i], TS_SMALL, true);
  }
  // Where to change it, with the gear the settings row wears.
  const char* where = "Settings > LOOK";
  const int ww = c.textWidth(where, TS_MED), gx = c.width() / 2 - (ww + 40) / 2;
  decor::gear(c, gx + 14, 606, 14, 8, true);
  c.text(gx + 40, 592, where, TS_MED, true, true);
  c.textCentered(c.width() / 2, 630, "also the sleep picture and font", TS_SMALL, true);
}

// Card 4: the phone, in three numbered steps.
inline void card4(ToolsCanvas& c) {
  header(c, 3, "Your phone");
  const int bx = 40, bw = 112, tx = 176;
  for (int s = 0; s < 3; s++) {
    const int y = 124 + s * 150;
    c.drawRect(bx, y, bw, bw, 2, true);
    if (s == 0) {  // four apps that show a code
      static const int kIcon[4] = {6, 11, 5, 10};  // notes, recipes, cards, books
      for (int k = 0; k < 4; k++) ticons::draw(c, kIcon[k], bx + 30 + (k % 2) * 52, y + 30 + (k / 2) * 52, 36);
    } else if (s == 1) {  // the code
      for (int r = 0; r < 7; r++)
        for (int k = 0; k < 7; k++)
          if (((r * 7 + k) * 37 + r) % 3 == 0 || r == 0 || k == 0 || r == 6 || k == 6)
            c.fillRect(bx + 14 + k * 12, y + 14 + r * 12, 11, 11, true);
    } else {  // phone, arrow, device
      tdraw::roundRect(c, bx + 10, y + 18, 34, 76, 6, 2, true);
      for (int k = 0; k < 3; k++) c.fillRect(bx + 16, y + 34 + k * 14, 22, 3, true);
      c.drawLine(bx + 50, y + 56, bx + 64, y + 56, 2, true);
      c.drawLine(bx + 64, y + 56, bx + 58, y + 50, 2, true);
      c.drawLine(bx + 64, y + 56, bx + 58, y + 62, 2, true);
      c.drawRect(bx + 70, y + 18, 34, 76, 2, true);
      for (int k = 0; k < 3; k++) c.fillRect(bx + 76, y + 34 + k * 14, 22, 3, true);
    }
    badge(c, bx, y, s + 1);
  }
  callout(c, tx, 150, "Open an app", "Notes, Recipes,", "Cards or Books");
  callout(c, tx, 300, "Scan its code", "with the phone camera");
  callout(c, tx, 460, "Type or send", "it shows up here");
  c.textCentered(c.width() / 2, 600, "Files and pictures:", TS_SMALL, true);
  c.textCentered(c.width() / 2, 626, "Settings > CONNECT", TS_SMALL, true, true);
}

inline void render(ToolsCanvas& c, int n) {
  switch (n) {
    case 0: card1(c); break;
    case 1: card2(c); break;
    case 2: card3(c); break;
    default: card4(c); break;
  }
  footer(c, n);
}

}  // namespace tour
