// The lock screen in four greys (d47, owner: "Tones" on the Lock screen page).
//
// The panel's grey path paints a whole page from a 2-bit picture, so a face
// that mixes a grey picture with 1-bit things -- the Reading card's text, the
// page under On page -- is built here as one page: everything the canvas drew,
// black and white, with the grey picture pasted into its rectangle. Then one
// grey paint, and the panel keeps it through the sleep.
//
// Kept out of main.cpp so the preview harness can build and look at it.
#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "bmp_gray.h"
#include "epd.h"
#include "sdcard.h"
#include "tools/book_thumbs.h"
#include "tools/charge_dash.h"
#include "tools/lock_image.h"
#include "tools/lockscreen.h"

namespace sgrey {

inline constexpr int W = tbg2::W, H = tbg2::H;

inline uint8_t* big(size_t n) {
#ifdef TOYBOX_HOST
  return (uint8_t*)malloc(n);
#else
  return (uint8_t*)ps_malloc(n);
#endif
}

// What the canvas holds now, as levels: white 3, black 0. Read in the panel's
// own frame through the same mapping the drawing went through, upright.
inline void fromCanvas(Epd& e, uint8_t* packed) {
  memset(packed, 0, tbg2::BITS);
  const uint8_t* fb = e.fb();
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      int px, py;
      epdMapPixel(0, e.panelFlipX(), e.panelFlipY(), x, y, px, py);
      if (fb[(uint32_t)py * EPD_WB + (px >> 3)] & (0x80 >> (px & 7)))
        packed[(size_t)y * (W / 4) + (x >> 2)] |= (uint8_t)(3 << (6 - 2 * (x & 3)));
    }
}

// A grey picture file pasted at (x,y), num/den of its size. Full size is a
// straight copy; smaller, each pixel is the average of the levels it covers
// and the result is dithered back to four levels (Floyd-Steinberg), so a
// shrunk photo stays a photo rather than a speckle.
inline bool paste(uint8_t* packed, const char* path, int x0, int y0, int num, int den, int trim = 0) {
  size_t len = 0;
  char* buf = tfs::readAlloc(path, len);
  if (!buf) return false;
  if (len != tbg2::FILE_SIZE) {
    free(buf);
    return false;
  }
  const uint8_t* src = (const uint8_t*)buf + tbg2::HEADER;
  auto lv = [&](int x, int y) { return (src[(size_t)y * (W / 4) + (x >> 2)] >> (6 - 2 * (x & 3))) & 3; };
  const int ow = W * num / den, oh = H * num / den;
  // `trim` leaves out that many rows at the top and at the bottom: a wide
  // cover's letterbox (d72), so the page under it stays showing.
  auto put = [&](int x, int y, int v) {
    if (y - y0 < trim || y - y0 >= oh - trim) return;
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    uint8_t& b = packed[(size_t)y * (W / 4) + (x >> 2)];
    const int s = 6 - 2 * (x & 3);
    b = (uint8_t)((b & ~(3 << s)) | (v << s));
  };
  if (num == den) {
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) put(x0 + x, y0 + y, lv(x, y));
    free(buf);
    return true;
  }
  // Two rows of carried error, in 1/16ths of a level step of 85.
  int* err = (int*)calloc((size_t)(ow + 2) * 2, sizeof(int));
  if (!err) {
    free(buf);
    return false;
  }
  for (int y = 0; y < oh; y++) {
    int* cur = err + (y & 1) * (ow + 2);
    int* nxt = err + ((y + 1) & 1) * (ow + 2);
    memset(nxt, 0, sizeof(int) * (ow + 2));
    const int sy0 = y * den / num, sy1 = ((y + 1) * den + num - 1) / num;
    for (int x = 0; x < ow; x++) {
      const int sx0 = x * den / num, sx1 = ((x + 1) * den + num - 1) / num;
      int sum = 0, n = 0;
      for (int sy = sy0; sy < sy1 && sy < H; sy++)
        for (int sx = sx0; sx < sx1 && sx < W; sx++) {
          sum += lv(sx, sy) * 85;
          n++;
        }
      int v = (n ? sum / n : 255) + cur[x + 1] / 16;
      int q = (v + 42) / 85;
      if (q < 0) q = 0;
      if (q > 3) q = 3;
      const int e = v - q * 85;
      cur[x + 2] += e * 7;
      nxt[x] += e * 3;
      nxt[x + 1] += e * 5;
      nxt[x + 2] += e;
      put(x0 + x, y0 + y, q);
    }
  }
  free(err);
  free(buf);
  return true;
}

// The canvas, with a grey picture laid into it, painted through the grey path.
inline bool paintWith(Epd& e, const char* path, int x, int y, int num, int den, int trim = 0) {
  uint8_t* packed = big(tbg2::BITS);
  if (!packed) return false;
  fromCanvas(e, packed);
  bool ok = paste(packed, path, x, y, num, den, trim) && e.displayGrey2bpp(packed);
  free(packed);
  return ok;
}

// A grey picture alone, full screen.
inline bool paintFile(Epd& e, const char* path) {
  if (!tbg2::have(path)) return false;
  size_t len = 0;
  char* buf = tfs::readAlloc(path, len);
  if (!buf) return false;
  const bool ok = len == tbg2::FILE_SIZE && e.displayGrey2bpp((const uint8_t*)buf + tbg2::HEADER);
  free(buf);
  return ok;
}

// The lock picture in black and white, whichever file it is in: a grey one
// goes through the same Atkinson dither a card .bmp gets for one bit, so a
// picture looks the same whichever way it arrived.
inline bool picture1(ToolsCanvas& c) {
  if (lockimg::draw(c)) return true;
  if (!lockimg::haveG2()) return false;
  size_t len = 0;
  char* buf = tfs::readAlloc(lockimg::G2_PATH, len);
  uint8_t* g = big((size_t)W * H);
  bool ok = buf && g && len == tbg2::FILE_SIZE;
  if (ok) {
    const uint8_t* src = (const uint8_t*)buf + tbg2::HEADER;
    for (int i = 0; i < W * H; i++) g[i] = (uint8_t)(((src[i >> 2] >> (6 - 2 * (i & 3))) & 3) * 85);
    bmpg::atkinson(g, 2);
    for (int y = 0; y < H; y++) {
      int run = -1;
      for (int x = 0; x <= W; x++) {
        const bool ink = x < W && g[(size_t)y * W + x] == 0;  // atkinson leaves 0 or 1
        if (ink && run < 0) run = x;
        if (!ink && run >= 0) {
          c.fillRect(run, y, x - run, 1, true);
          run = -1;
        }
      }
    }
  }
  free(g);
  free(buf);
  return ok;
}

// Card sleep art first (matcha's /sleep.bmp, /.sleep, /sleep), then the grey
// lock picture. False: nothing grey to show.
inline bool pictureGrey(Epd& e) {
  bool done = false;
  uint8_t* gray = big((size_t)bmpg::OUT_W * bmpg::OUT_H);
  uint8_t* packed = big(tbg2::BITS);
  if (gray && packed && sdcard::sleepArtGray(gray)) {
    bmpg::atkinson(gray, 4);
    bmpg::pack2(gray, packed);
    done = e.displayGrey2bpp(packed);
  }
  free(gray);
  free(packed);
  return done || paintFile(e, lockimg::G2_PATH);
}

}  // namespace sgrey
