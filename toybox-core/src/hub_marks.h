// The drawn marks the home screen and the first-boot tour share: the three
// folder icons, the two hold hints, and the power symbol. One copy, because
// the tour's whole job is to teach the exact glyphs the home screen uses, and
// two copies would drift apart the first time one of them was tuned.
#pragma once
#include <math.h>

#include "tools/decor.h"
#include "tools/tools_draw.h"
#include "tools/tools_ui.h"

namespace hubmarks {

// Everything drawn over the wallpaper is white with a black edge: the only
// treatment that survives both a bright sky and a black mountain, because it
// carries its own contrast either way. The edge is the same drawing repeated
// at twelve offsets in black, then once in white on top -- crude, but it runs
// once per visit beside a 1.7 s refresh, and it needs no plate.
template <typename F>
inline void haloed(F draw) {
  static constexpr int8_t OFF[][2] = {{-2, 0}, {2, 0}, {0, -2}, {0, 2},  {-2, -1}, {-2, 1},
                                      {2, -1}, {2, 1}, {-1, -2}, {1, -2}, {-1, 2},  {1, 2}};
  // WHITE outline, BLACK mark. It used to be the other way round -- a white
  // mark edged in black -- which is what a photograph wants and not what a
  // person reading a shelf of small marks wants: the light version reads as a
  // sticker sitting on top of the picture, and the dark one reads as part of
  // the interface. The halo is still what makes it survive a dark wallpaper;
  // only its polarity changed.
  for (const auto& o : OFF) draw(o[0], o[1], false);
  draw(0, 0, true);
}

// The dock marks follow the interface's "minimal pass": thin strokes, no
// filled bodies beyond a pip or a ball, the least ink that still names the
// folder.

// A joystick: ball, stick, flat base line.
inline void play(ToolsCanvas& c, int cx, int cy, int s, bool black) {
  c.fillCircle(cx, cy - (s * 26) / 100, (s * 17) / 100, black);
  c.drawLine(cx, cy - (s * 12) / 100, cx, cy + (s * 26) / 100, 3, black);
  c.drawLine(cx - (s * 30) / 100, cy + (s * 28) / 100, cx + (s * 30) / 100,
             cy + (s * 28) / 100, 3, black);
}

// A toolbox: the case, its lid seam, and a squared handle over the top --
// the least ink that says "the things you reach for". It replaced the die
// when the folder stopped being DECIDE and became UTILITY: a die names four
// of the six apps at best, a toolbox names the idea.
inline void utility(ToolsCanvas& c, int cx, int cy, int s, bool black) {
  const int w = (s * 42) / 100;        // half-width of the case
  const int top = cy - (s * 8) / 100;  // the case sits low; the handle needs air
  const int bot = cy + (s * 32) / 100;
  tdraw::roundRect(c, cx - w, top, 2 * w, bot - top, (s * 8) / 100, 2, black);
  c.drawLine(cx - w + 2, top + (s * 13) / 100, cx + w - 2, top + (s * 13) / 100, 2,
             black);  // the lid seam
  const int hw = (s * 14) / 100, ht = top - (s * 15) / 100;
  c.drawLine(cx - hw, top, cx - hw, ht, 3, black);
  c.drawLine(cx + hw, top, cx + hw, ht, 3, black);
  c.drawLine(cx - hw, ht, cx + hw, ht, 3, black);
}

// An open book: two thin pages either side of a spine gap, a line of text on
// each.
inline void study(ToolsCanvas& c, int cx, int cy, int s, bool black) {
  // The kit's open book (owner, 27 Nov): two pages bowing down to the spine,
  // no lines of text. Drawn from the kit's 44-unit path, the curves as short
  // segments.
  auto P = [&](float ux, float uy, int& x, int& y) {
    x = cx + (int)lroundf((ux - 22.0f) * (float)s / 34.0f);  // the path spans 30 of 44: fill the mark
    y = cy + (int)lroundf((uy - 23.0f) * (float)s / 34.0f);
  };
  auto cubic = [&](float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3) {
    int px = 0, py = 0;
    for (int i = 0; i <= 10; i++) {
      const float t = (float)i / 10.0f, u = 1.0f - t;
      const float bx = u * u * u * x0 + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t * x3;
      const float by = u * u * u * y0 + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t * y3;
      int x, y;
      P(bx, by, x, y);
      if (i) c.drawLine(px, py, x, y, 2, black);
      px = x;
      py = y;
    }
  };
  // d37 (owner): the pages are paper, not holes -- filled white on the ink
  // pass, so a wallpaper does not show through the book. Column by column
  // from the top edge down to the bottom edge (the halo pass draws round it).
  if (black) {
    auto bez = [](float a, float b, float c2, float d, float t) {
      const float u = 1.0f - t;
      return u * u * u * a + 3 * u * u * t * b + 3 * u * t * t * c2 + t * t * t * d;
    };
    for (int sgn = -1; sgn <= 1; sgn += 2) {
      const float m = (float)sgn;
      for (int i = 0; i <= 24; i++) {
        const float t = (float)i / 24.0f;
        // top: spine (22,14) -> outer (22-15m,10.5); bottom: outer (22-15m,32) -> spine (22,35.5)
        const float tx = bez(22, 22 + m * -4, 22 + m * -9, 22 + m * -15, t);
        const float ty = bez(14, 11, 10, 10.5f, t);
        const float by = bez(32, 31.5f, 32.5f, 35.5f, 1.0f - t);
        int x0, y0, x1, y1;
        P(tx, ty, x0, y0);
        P(tx, by, x1, y1);
        c.drawLine(x0, y0, x1, y1, 3, false);
      }
    }
  }
  for (int sgn = -1; sgn <= 1; sgn += 2) {
    const float m = (float)sgn;
    cubic(22, 14, 22 + m * -4, 11, 22 + m * -9, 10, 22 + m * -15, 10.5f);  // top edge
    int x0, y0, x1, y1;
    P(22 + m * -15, 10.5f, x0, y0);
    P(22 + m * -15, 32, x1, y1);
    c.drawLine(x0, y0, x1, y1, 2, black);  // outer edge
    cubic(22 + m * -15, 32, 22 + m * -9, 31.5f, 22 + m * -4, 32.5f, 22, 35.5f);  // bottom edge
  }
  int sx0, sy0, sx1, sy1;
  P(22, 14, sx0, sy0);
  P(22, 35.5f, sx1, sy1);
  c.drawLine(sx0, sy0, sx1, sy1, 2, black);  // the spine
}

inline void folder(ToolsCanvas& c, int f, int cx, int cy, int s, bool black) {
  switch (f) {
    case 0: play(c, cx, cy, s, black); break;
    case 1: utility(c, cx, cy, s, black); break;
    default: study(c, cx, cy, s, black); break;
  }
}

// An arrow doubling back on itself: go on with what you were doing. Nearly a
// full circle with the head on the open end, travelling backwards, which is
// the difference between this and a play triangle.
inline void resume(ToolsCanvas& c, int cx, int cy, int r, bool black) {
  constexpr float DEG = 6.2831853f / 360.0f;
  const float a0 = -40.0f * DEG, a1 = 250.0f * DEG;
  constexpr int STEPS = 18;
  int px = 0, py = 0;
  for (int i = 0; i <= STEPS; i++) {
    const float a = a0 + (a1 - a0) * (float)i / STEPS;
    const int x = cx + (int)lroundf(cosf(a) * (float)(r - 2));
    const int y = cy + (int)lroundf(sinf(a) * (float)(r - 2));
    if (i) c.drawLine(px, py, x, y, 3, black);
    px = x;
    py = y;
  }
  // The head sits on the open end, pointing along the direction of travel.
  const int hx = cx + (int)lroundf(cosf(a0) * (float)(r - 2));
  const int hy = cy + (int)lroundf(sinf(a0) * (float)(r - 2));
  const float dx = sinf(a0), dy = -cosf(a0);  // tangent, from a1 towards a0
  const float ex = -dy, ey = dx;              // perpendicular
  const float h = (float)r * 0.66f;
  decor::triangle(c, (int)lroundf(hx + dx * h), (int)lroundf(hy + dy * h),
                  (int)lroundf(hx + ex * h * 0.62f - dx * h * 0.25f),
                  (int)lroundf(hy + ey * h * 0.62f - dy * h * 0.25f),
                  (int)lroundf(hx - ex * h * 0.62f - dx * h * 0.25f),
                  (int)lroundf(hy - ey * h * 0.62f - dy * h * 0.25f), black);
}

// The universal power mark: a ring with a notch at the top and a bar through
// the notch. Drawn as segments so the notch is a real gap, not an erasure that
// would punch a hole in whatever sits behind it.
inline void power(ToolsCanvas& c, int cx, int cy, int r, bool black) {
  constexpr float DEG = 6.2831853f / 360.0f;
  const float a0 = -60.0f * DEG, a1 = 240.0f * DEG;
  constexpr int STEPS = 18;
  int px = 0, py = 0;
  for (int i = 0; i <= STEPS; i++) {
    const float a = a0 + (a1 - a0) * (float)i / STEPS;
    const int x = cx + (int)lroundf(cosf(a) * (float)(r - 2));
    const int y = cy + (int)lroundf(sinf(a) * (float)(r - 2));
    if (i) c.drawLine(px, py, x, y, 3, black);
    px = x;
    py = y;
  }
  c.drawLine(cx, cy - r - 2, cx, cy - r / 4, 3, black);
}

}  // namespace hubmarks
