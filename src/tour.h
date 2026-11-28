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

// d30 (owner: "easy to understand without more words"): four cards, each a
// picture with a word or two -- the dock, the buttons, the home styles, the
// phone. Every mark is the one the device itself draws.
inline constexpr int CARDS = 4;
inline constexpr TRect NEXT_BTN{20, 716, 440, 60};

inline void header(ToolsCanvas& c, int n, const char* title) {
  const int W = c.width();
  c.textTrackedCentered(W / 2, 18, "HOW IT WORKS", TS_SMALL, true, true, 2);
  char buf[12];
  snprintf(buf, sizeof(buf), "%d / %d", n + 1, CARDS);
  c.text(W - 18 - c.textWidth(buf, TS_SMALL), 18, buf, TS_SMALL, true);
  c.fillRect(18, 50, W - 36, 2, true);
  c.textCentered(W / 2, 76, title, TS_LARGE, true, true);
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

// A word under a picture, centred.
inline void caption(ToolsCanvas& c, int cx, int y, const char* w, bool bold = true) {
  c.textCentered(cx, y, w, TS_MED, true, bold);
}

// Card 1: the dock -- three drawers, and the corner that goes back.
inline void card1(ToolsCanvas& c) {
  header(c, 0, "Home");
  static const char* kName[3] = {"Play", "Utility", "Study"};
  // The dock as it sits on the home screen, three times its size.
  c.drawRect(18, 150, c.width() - 36, 160, 2, true);
  for (int i = 0; i < 3; i++) {
    const int cx = 18 + (c.width() - 36) * (2 * i + 1) / 6;
    hubmarks::folder(c, i, cx, 210, 64, true);
    caption(c, cx, 262, kName[i]);
  }
  c.textCentered(c.width() / 2, 330, "tap one", TS_MED, true);
  // The corner every screen goes back from, drawn where it always is, and
  // named once beside it.
  chrome2::peel(c, 64);
  c.text(72, 4, "back", TS_SMALL, true, true);
}

// Card 2: the three buttons on the case.
inline void card2(ToolsCanvas& c) {
  header(c, 1, "Buttons");
  const int dx0 = 60, dy0 = 150, dw = 160, dh = 470;
  tdraw::roundRect(c, dx0, dy0, dw, dh, 16, 3, true);
  c.drawRect(dx0 + 14, dy0 + 14, dw - 28, dh - 28, 2, true);
  struct Row { int by; const char* top; const char* bottom; };
  static const Row R[3] = {{dy0 + 60, "press", "on / off"},
                           {dy0 + 200, "hold", "settings"},
                           {dy0 + 330, "hold", "carry on"}};
  for (int i = 0; i < 3; i++) {
    const int by = R[i].by;
    c.fillRect(dx0 + dw, by, 14, 56, true);
    c.drawLine(dx0 + dw + 20, by + 28, dx0 + dw + 44, by + 28, 3, true);
    const int ix = dx0 + dw + 70;
    if (i == 0)
      hubmarks::power(c, ix, by + 28, 18, true);
    else if (i == 1)
      decor::gear(c, ix, by + 28, 18, 8, true);
    else
      hubmarks::resume(c, ix, by + 28, 18, true);
    c.text(ix + 30, by, R[i].top, TS_MED, true);
    c.text(ix + 30, by + 28, R[i].bottom, TS_MED, true, true);
  }
}

// Card 3: four home styles, each a miniature.
inline void card3(ToolsCanvas& c) {
  header(c, 2, "Home styles");
  static const char* kName[4] = {"Wallpaper", "Books", "Calendar", "Today"};
  for (int i = 0; i < 4; i++) {
    const int x = 30 + (i % 2) * 220, y = 140 + (i / 2) * 260, w = 200, h = 210;
    c.drawRect(x, y, w, h, 2, true);
    const int px = x + 50, py = y + 16, pw = 100, ph = 150;  // the little panel
    c.drawRect(px, py, pw, ph, 2, true);
    if (i == 0) {  // a picture: hills under a sun
      c.fillCircle(px + 72, py + 40, 12, true);
      c.drawLine(px + 6, py + 130, px + 42, py + 70, 3, true);
      c.drawLine(px + 42, py + 70, px + 64, py + 104, 3, true);
      c.drawLine(px + 64, py + 104, px + 78, py + 88, 3, true);
      c.drawLine(px + 78, py + 88, px + 94, py + 130, 3, true);
    } else if (i == 1) {  // a cover and its lines
      c.fillRect(px + 10, py + 14, 36, 56, true);
      for (int k = 0; k < 3; k++) c.fillRect(px + 54, py + 18 + k * 16, 36, 3, true);
      for (int k = 0; k < 3; k++) c.fillRect(px + 10, py + 90 + k * 16, 80, 3, true);
    } else if (i == 2) {  // a month
      for (int r = 0; r < 5; r++)
        for (int k = 0; k < 6; k++)
          c.drawRect(px + 8 + k * 14, py + 30 + r * 14, 12, 12, 1, true);
      c.fillRect(px + 8 + 3 * 14, py + 30 + 2 * 14, 12, 12, true);
    } else {  // the time and tiles
      c.text(px + 14, py + 12, "9:41", TS_MED, true, true);
      for (int k = 0; k < 4; k++) c.drawRect(px + 8 + (k % 2) * 44, py + 60 + (k / 2) * 40, 40, 34, 2, true);
    }
    caption(c, x + w / 2, py + ph + 10, kName[i]);
  }
  c.textCentered(c.width() / 2, 670 - 24, "Settings > LOOK", TS_SMALL, true);
}

// Card 4: the phone -- an app's code, scanned, and the words arrive.
inline void card4(ToolsCanvas& c) {
  header(c, 3, "Your phone");
  // A phone with a code on it, an arrow, and the device.
  tdraw::roundRect(c, 40, 160, 150, 260, 18, 3, true);
  for (int r = 0; r < 7; r++)
    for (int k = 0; k < 7; k++)
      if (((r * 7 + k) * 37 + r) % 3 == 0 || r == 0 || k == 0 || r == 6 || k == 6)
        c.fillRect(64 + k * 15, 214 + r * 15, 13, 13, true);
  c.drawLine(210, 290, 270, 290, 3, true);
  c.drawLine(270, 290, 256, 276, 3, true);
  c.drawLine(270, 290, 256, 304, 3, true);
  tdraw::roundRect(c, 290, 160, 150, 260, 12, 3, true);
  for (int k = 0; k < 5; k++) c.fillRect(312, 200 + k * 30, 106 - (k % 2) * 30, 4, true);
  c.textCentered(c.width() / 2, 446, "scan the code an app shows", TS_MED, true);
  static const int kIcon[4] = {6, 11, 5, 10};  // notes, recipes, cards, books
  static const char* kName[4] = {"Notes", "Recipes", "Cards", "Books"};
  for (int i = 0; i < 4; i++) {
    const int cx = 66 + i * 116;
    ticons::draw(c, kIcon[i], cx, 540, 56);
    caption(c, cx, 584, kName[i], false);
  }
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
