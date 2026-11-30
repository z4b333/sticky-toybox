// Cover art, at two sizes, for two jobs, in two places.
//
// A book keeps a full panel-sized cover (480x800, one bit, dithered) for the
// loading screen it opens behind, and a small one (96x160, thresholded) for
// the hub's recently-read strip. Both are made once, on a book's first open,
// and both come out of a single pass over the decoded image.
//
// The full-size ones live ON THE CARD, beside the books they belong to: they
// are 48 KB each, the card has gigabytes where internal flash has four
// megabytes, and naming them from the book's path means moving the card to
// another Sticky brings the art along with the reading positions. The strip
// thumbnails stay in internal flash, and have to: the hub draws them with no
// card session open, and claiming the SD bus halfway through rendering a
// screen would re-initialise the panel underneath it.
//
// The pass is streamed, and that is the whole trick. Averaging every source
// pixel into its target cell needs a sum and a count PER CELL: at 96x160 that
// is 61 KB, and at panel size it would be 1.5 MB, which is why the loading
// screen used to be a 96x160 image blown up five times into blocks. But both
// image decoders hand their rows out in order, so only a BAND of output rows
// is ever live -- twenty is enough for the tallest JPEG block -- and each row
// can be dithered and written the moment the source has passed it by. The
// cost is constant and small whatever the output size.
//
// Two decisions worth keeping, both settled by looking at real covers:
//   - The full-size version is dithered and NOT contrast-stretched. Dithering
//     carries tone by itself, and the stretch that helps at 96 px crushes the
//     darks out of a face at 480.
//   - The small version is stretched and thresholded, NOT dithered. At 96 px
//     error diffusion turns mid-grey into speckle that swallows titles.
// And one that runs through everything here: shrinking a picture AVERAGES,
// never samples. The lock screen taught that once already.
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "book_store.h"
#include "lock_image.h"
#include "lockscreen.h"
#include "tiny_fs.h"
#include "tools_ui.h"

namespace bthumb {

inline constexpr int W = 96, H = 160;                 // the strip thumbnail
inline constexpr int BYTES = W * H / 8;               // 1,920
inline constexpr int BIG_W = 480, BIG_H = 800;        // the loading screen
inline constexpr int BIG_BYTES = BIG_W * BIG_H / 8;   // 48,000
inline constexpr int SCALE = BIG_W / W;               // 5, both ways

inline uint32_t key(const char* file) {
  uint32_t h = 2166136261u;
  for (const char* p = file; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
  return h;
}

inline void path(const char* file, char* out, int cap) {
  snprintf(out, (size_t)cap, "/th_%08lx", (unsigned long)key(file));
}
// On the card, in the book's own folder (book_store.h). Hidden, so the
// phone's file list and the readers' book lists both walk straight past it.
inline void bigPath(const char* file, char* out, int cap) {
  bstore::file(file, "cover.tbc", out, cap);
}
// Where covers lived before the per-book folders: /.toybox/covers (the
// 1/8-scan decode) and /.toybox/covers2 (f8f3985 only). Not moved -- an old
// one may be the soft decode or CrossPoint's copy of it -- just removed once
// the book's new cover is written.
inline void sweepOldCovers(ToolsHost& h, uint32_t k) {
  char p[48];
  snprintf(p, sizeof(p), "/.toybox/covers/%08lx.tbc", (unsigned long)k);
  h.sdRemove(p);
  snprintf(p, sizeof(p), "/.toybox/covers2/%08lx.tbc", (unsigned long)k);
  h.sdRemove(p);
  h.sdRmdir("/.toybox/covers");  // empty folders only: the last book out turns off the light
  h.sdRmdir("/.toybox/covers2");
}
inline void sweepOldCovers(ToolsHost& h, const char* file) { sweepOldCovers(h, key(file)); }
// Where the full-size covers used to live, before they moved to the card.
// Swept as books are reopened rather than in a migration nobody would test.
inline void staleFlashPath(const char* file, char* out, int cap) {
  snprintf(out, (size_t)cap, "/cv_%08lx", (unsigned long)key(file));
}

// --- the lock screen's copy ---------------------------------------------------
// The sleeping panel can wear the cover of the book being read, and it must be
// able to do that with the card out: power-off is not a moment to be powering
// the SD up and re-initialising the panel. So the cover is copied into flash
// the moment a book opens, in the picture format the lock screen already
// knows (tbimg), and power-off is the same flash read it always was.
//
// One file, overwritten. Keeping a copy per book would be 48 KB each for
// covers only ever shown one at a time.
inline constexpr const char* LOCK_PATH = "/lockcover.tbi";
inline constexpr const char* LOCK_TMP = "/lockcover.tmp";
inline constexpr uint32_t BAND_BYTES = 4800;  // 80 rows of the big cover
inline constexpr int BAND_ROW_BYTES = BIG_W / 8;  // 60, one row of a 1-bit cover

inline bool haveLock() { return tbimg::have(LOCK_PATH); }
// d47: the grey cover, on the card beside the 1-bit one and in flash for the
// lock screen. Kept only while Tones is 4 greys; the flash copy always
// belongs to the same book as the 1-bit one, or is not there.
inline constexpr const char* LOCK_G2 = "/lockcover.g2";
inline constexpr const char* LOCK_G2_TMP = "/lockcover.gtmp";
inline void bigGreyPath(const char* file, char* out, int cap) { bstore::file(file, "cover.g2", out, cap); }
inline bool haveLockGrey() { return tbg2::have(LOCK_G2); }
inline bool haveBigGrey(ToolsHost& h, const char* file) {
  char p[bstore::PATH_CAP];
  bigGreyPath(file, p, sizeof(p));
  uint8_t probe[4];
  return h.sdReadSlice(p, tbg2::BITS - sizeof(probe), probe, sizeof(probe)) == (int)sizeof(probe);
}
inline bool stashGreyForLock(ToolsHost& h, const char* file) {
  char p[bstore::PATH_CAP];
  bigGreyPath(file, p, sizeof(p));
  uint8_t* buf = (uint8_t*)malloc(BAND_BYTES);
  bool ok = buf && tfs::appendOpen(LOCK_G2_TMP);
  if (ok) {
    const uint8_t hdr[tbg2::HEADER] = {'T', 'B', 'G', '1', (uint8_t)(tbg2::W & 255), (uint8_t)(tbg2::W >> 8),
                                       (uint8_t)(tbg2::H & 255), (uint8_t)(tbg2::H >> 8)};
    ok = tfs::appendChunk(hdr, sizeof(hdr));
    for (uint32_t off = 0; ok && off < tbg2::BITS; off += BAND_BYTES) {
      const uint32_t n = tbg2::BITS - off < BAND_BYTES ? tbg2::BITS - off : BAND_BYTES;
      ok = h.sdReadSlice(p, off, buf, n) == (int)n && tfs::appendChunk(buf, n);
    }
    tfs::appendClose();
  }
  free(buf);
  if (ok) ok = tfs::rename(LOCK_G2_TMP, LOCK_G2);
  if (!ok) {
    tfs::remove(LOCK_G2_TMP);
    tfs::remove(LOCK_G2);
  }
  return ok;
}

// d72: the rows of the lock cover's letterbox at num/den -- what the Reading
// card and On page leave off above and below.
inline int lockTrim(int num, int den) { return tbimg::bandRows(tbimg::blankBand(LOCK_PATH), num, den); }

// The two v2 covers laid over the (already faded) page the reader left on
// the panel. COVER_INK: the full cover's black only, its white leaving the
// page showing. COVER_ON_PAGE: three fifths of the cover, a little above
// centre, with a solid offset shadow so it reads as a card on the page (d70,
// owner: the frame round it went; the shadow stays).
inline bool drawOverPage(ToolsCanvas& c, uint8_t mode) {
  if (mode == lock::EMPTY_COVER_INK) return tbimg::draw(c, LOCK_PATH);
  const int ow = tbimg::W * 3 / 5, oh = tbimg::H * 3 / 5;
  const int x = (c.width() - ow) / 2, y = (c.height() - oh) / 2 - 20;
  // d72 (owner): a wide cover's white bands are left off, the card and its
  // shadow as tall as the cover itself.
  const int t = lockTrim(3, 5);
  c.fillRect(x + 8, y + t + 8, ow, oh - 2 * t, true);
  if (tbimg::drawScaled(c, LOCK_PATH, x, y, 3, 5, t)) return true;
  c.fillRect(x, y, ow, oh, false);
  return false;
}

// Copies this book's full-size cover off the card into that file. False when
// the book has no cover yet (the very first open, before the builder has run)
// or the card is gone -- and the lock screen falls back to GOODBYE, which is
// what it does for a picture that was never sent.
inline bool stashForLock(ToolsHost& h, const char* file) {
  char p[bstore::PATH_CAP];
  bigPath(file, p, sizeof(p));
  // 48,008 bytes, and not one of them in a buffer of its own. This used to
  // malloc the whole picture to hand to tfs::write, which is a transient
  // allocation the same size as the one that fragments this device's heap
  // into a state where books stop opening. Read a band, write a band.
  uint8_t* buf = (uint8_t*)malloc(BAND_BYTES);
  if (!buf) return false;
  // Into a temporary name, renamed over on success. Writing straight to the
  // real one truncates it the moment we start, so a copy that then failed --
  // a card pulled mid-read, say -- would take the perfectly good cover from
  // the last book with it, and the sleeping panel would fall back to GOODBYE
  // for no reason the owner could see.
  bool ok = tfs::appendOpen(LOCK_TMP);
  if (ok) {
    uint8_t hdr[tbimg::HEADER];
    hdr[0] = 'T'; hdr[1] = 'B'; hdr[2] = 'I'; hdr[3] = '1';
    hdr[4] = (uint8_t)(BIG_W & 255); hdr[5] = (uint8_t)(BIG_W >> 8);
    hdr[6] = (uint8_t)(BIG_H & 255); hdr[7] = (uint8_t)(BIG_H >> 8);
    ok = tfs::appendChunk(hdr, sizeof(hdr));
  }
  for (uint32_t off = 0; ok && off < (uint32_t)BIG_BYTES; off += BAND_BYTES) {
    const uint32_t n = (uint32_t)BIG_BYTES - off < BAND_BYTES ? (uint32_t)BIG_BYTES - off
                                                              : BAND_BYTES;
    ok = h.sdReadSlice(p, off, buf, n) == (int)n && tfs::appendChunk(buf, n);
  }
  tfs::appendClose();
  free(buf);
  if (ok)
    ok = tfs::rename(LOCK_TMP, LOCK_PATH);
  else
    tfs::remove(LOCK_TMP);  // half a picture is not a lock screen
  // d47: the grey cover follows, from the same book -- or none, never the
  // last book's.
  if (ok && lock::load(h.prefs()).grey && haveBigGrey(h, file)) stashGreyForLock(h, file);
  else tfs::remove(LOCK_G2);
  return ok;
}

// What a reader calls when it opens a book: nothing at all unless the sleeping
// panel is actually set to show covers, because 48 KB of flash written on
// every open would be a cost paid by everyone for a setting most people leave
// alone.
inline bool noteForLock(ToolsHost& h, const char* file) {
  if (!lock::usesCover(lock::load(h.prefs()).empty)) return false;
  return stashForLock(h, file);
}

inline bool have(const char* file) {
  char p[20];
  path(file, p, sizeof(p));
  return tfs::size(p) == (size_t)BYTES;
}
// A book's cover is only DONE when both halves are there: the strip
// thumbnail in flash and the full-size picture on the card. Asking only about
// the thumbnail is how a book covered by an older firmware -- back when the
// loading screen was the 96x160 blown up five times, and no full-size cover
// was kept at all -- kept showing that blocky enlargement for ever: the
// builder looked, saw a thumbnail, and skipped. It rebuilds now, once, on the
// next open.
inline bool haveBig(ToolsHost& h, const char* file);
inline bool complete(ToolsHost& h, const char* file) {
  return have(file) && haveBig(h, file);
}

inline bool haveBig(ToolsHost& h, const char* file) {
  char p[bstore::PATH_CAP];
  bigPath(file, p, sizeof(p));
  uint8_t probe[4];
  return h.sdReadWhole(p, probe, sizeof(probe)) == (int)sizeof(probe);
}

// Books whose cover would not decode get a marker instead of a retry on
// every open (papyrix's .thumb.failed idea, kept).
inline void markFailed(const char* file) {
  char p[24];
  path(file, p, sizeof(p));
  strncat(p, "f", sizeof(p) - strlen(p) - 1);
  tfs::write(p, "x", 1);
}
// Throws away every "this cover will not decode" marker.
//
// Called once when the firmware version changes, because a marker is only as
// trustworthy as the build that wrote it -- and builds of this firmware have
// marked covers permanently failed for reasons that were really a heap in
// pieces. A book whose cover was condemned by a bug should get its day back
// after the bug is fixed, and the cost of being wrong is one cover rebuilt.
inline int sweepFailed() {
  constexpr int MAX = 64, LEN = 24;
  static char names[MAX][LEN + 1];
  const int n = tfs::list("", "f", &names[0][0], LEN + 1, MAX, LEN);
  int gone = 0;
  for (int i = 0; i < n; i++) {
    // Only ours: "th_" + 8 hex + the "f" that list() stripped.
    if (strncmp(names[i], "th_", 3) != 0) continue;
    char p[32];
    snprintf(p, sizeof(p), "/%sf", names[i]);
    if (tfs::remove(p)) gone++;
  }
  return gone;
}

inline bool failed(const char* file) {
  char p[24];
  path(file, p, sizeof(p));
  strncat(p, "f", sizeof(p) - strlen(p) - 1);
  return tfs::exists(p);
}

// Fills `dst` (BYTES) from flash; false when no thumbnail is stored.
inline bool load(const char* file, uint8_t* dst) {
  char p[20];
  path(file, p, sizeof(p));
  size_t len = 0;
  char* buf = tfs::readAlloc(p, len);
  if (!buf) return false;
  const bool ok = len == (size_t)BYTES;
  if (ok) memcpy(dst, buf, BYTES);
  free(buf);
  return ok;
}

// This book's old flash cover, from before covers moved to the card. Swept
// on the open that is rebuilding the cover anyway, rather than in a
// migration pass nobody would test.
inline void sweepStale(const char* file) {
  char stale[20];
  staleFlashPath(file, stale, sizeof(stale));
  if (tfs::exists(stale)) tfs::remove(stale);
  if (tfs::exists("/cv_index")) tfs::remove("/cv_index");
}

// The strip thumbnail from its W x H grey: stretched and thresholded, because
// at 96 px a dither is speckle and a threshold is a woodcut.
inline bool saveSmallGrey(const uint8_t* small, const char* smallPath) {
  // Static, not local: 1 KB of histogram and 2 KB of output on the loop
  // task's stack is most of a crash, and only one cover is ever built at a
  // time. See SET_LOOP_TASK_STACK_SIZE in main.cpp for the other half.
  static uint32_t hist[256];
  memset(hist, 0, sizeof(hist));
  for (int i = 0; i < W * H; i++) hist[small[i]]++;
  const uint32_t clip = (uint32_t)(W * H) / 50;  // 2%
  int lo = 0, hi = 255;
  for (uint32_t acc = 0; lo < 255; lo++) {
    acc += hist[lo];
    if (acc > clip) break;
  }
  for (uint32_t acc = 0; hi > 0; hi--) {
    acc += hist[hi];
    if (acc > clip) break;
  }
  if (hi - lo < 32) {
    lo = 0;
    hi = 255;  // a flat image: leave it alone
  }
  const int cut = lo + (hi - lo) / 2;
  static uint8_t out[BYTES];
  memset(out, 0xFF, sizeof(out));
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++)
      if (small[(size_t)y * W + x] < cut) out[(size_t)y * (W / 8) + (x >> 3)] &= ~(0x80 >> (x & 7));
  return tfs::write(smallPath, (const char*)out, sizeof(out));
}

// --- the streaming builder ----------------------------------------------------
// Feed it the decoded image in whatever order the decoder produces, as long
// as blocks arrive top to bottom: rows for PNG and the progressive DC pass,
// 8- or 16-pixel-tall bands for baseline JPEG.
class Builder {
 public:
  // Twenty output rows: one JPEG block row is at most sixteen source rows,
  // and the fit never upscales, so it can never span more than that.
  static constexpr int BAND = 20;

  ~Builder() { freeAll(); }

  // `maxUp` is how much the picture may be enlarged to fill the panel. A
  // decoder that hands out whole rows can be enlarged freely, because one
  // source row is spread and then done with; one that hands out blocks
  // (baseline JPEG) must not be, because a sixteen-row block would then span
  // more output rows than the band holds. Real covers are bigger than the
  // panel anyway -- it is the progressive path, which only ever yields the
  // image at an eighth, that needs this.
  bool begin(ToolsHost& h, const char* file, int srcW, int srcH, int maxUp = 1) {
    freeAll();
    _host = &h;
    if (srcW < 1 || srcH < 1) return false;
    _srcW = srcW;
    _srcH = srcH;
    if ((int64_t)srcW * BIG_H >= (int64_t)srcH * BIG_W) {
      _outW = BIG_W;
      _outH = (int)(((int64_t)srcH * BIG_W + srcW / 2) / srcW);
    } else {
      _outH = BIG_H;
      _outW = (int)(((int64_t)srcW * BIG_H + srcH / 2) / srcH);
    }
    if (_outW > srcW * maxUp || _outH > srcH * maxUp) {
      _outW = srcW * maxUp;
      _outH = srcH * maxUp;
      if (_outW > BIG_W) _outW = BIG_W;
      if (_outH > BIG_H) _outH = BIG_H;
    }
    if (_outW < 1) _outW = 1;
    if (_outH < 1) _outH = 1;
    _up = _outH > srcH;
    _xOff = (BIG_W - _outW) / 2;
    _yOff = (BIG_H - _outH) / 2;

    _sum = (uint16_t*)calloc((size_t)BAND * BIG_W, sizeof(uint16_t));
    _cnt = (uint8_t*)calloc((size_t)BAND * BIG_W, 1);
    _err = (int16_t*)calloc(2 * (BIG_W + 2), sizeof(int16_t));
    _small = (uint8_t*)malloc((size_t)W * H);
    if (!_sum || !_cnt || !_err || !_small) {
      freeAll();
      return false;
    }
    memset(_small, 255, (size_t)W * H);
    bigPath(file, _bigPath, sizeof(_bigPath));
    _key = key(file);
    path(file, _smallPath, sizeof(_smallPath));
    sweepStale(file);
    // The card holds the picture, so this only works while something already
    // has the bus -- which, on a book's first open, something does.
    if (!_host->sdStreamOpen(_bigPath)) {
      freeAll();
      return false;
    }
    _nextOut = 0;
    _smallRow = 0;
    memset(_smallSum, 0, sizeof(_smallSum));
    memset(_smallCnt, 0, sizeof(_smallCnt));
    _live = true;
    return true;
  }

  // A block of decoded grayscale, `w` wide and `h` tall, starting at source
  // pixel (x0, y0), row-major.
  void block(int x0, int y0, int w, int h, const uint8_t* gray) {
    if (!_live) return;
    // Every output row above this block's first is finished: blocks only ever
    // move down the image, so nothing can add to them again.
    const int firstOut = _up ? upLo(y0, _outH, _srcH, _yOff) : mapY(y0);
    while (_nextOut < firstOut && _nextOut < BIG_H) emitRow(_nextOut++);
    for (int r = 0; r < h; r++) {
      const int sy = y0 + r;
      if (sy >= _srcH) break;
      // Shrinking, a source row lands on one output row and is averaged in
      // with its neighbours. Growing, it is spread across the several output
      // rows it covers -- forward mapping alone would leave white gaps
      // between them.
      const int tFirst = _up ? upLo(sy, _outH, _srcH, _yOff) : mapY(sy);
      const int tLast = _up ? upHi(sy, _outH, _srcH, _yOff) : tFirst;
      const uint8_t* src = gray + (size_t)r * w;
      for (int ty = tFirst; ty <= tLast; ty++) {
        if (ty < _nextOut || ty >= _nextOut + BAND || ty >= BIG_H) continue;
        uint16_t* sum = _sum + (size_t)(ty % BAND) * BIG_W;
        uint8_t* cnt = _cnt + (size_t)(ty % BAND) * BIG_W;
        for (int i = 0; i < w; i++) {
          const int sx = x0 + i;
          if (sx >= _srcW) break;
          const int xFirst = _up ? upLo(sx, _outW, _srcW, _xOff)
                                 : _xOff + (int)((int64_t)sx * _outW / _srcW);
          const int xLast = _up ? upHi(sx, _outW, _srcW, _xOff) : xFirst;
          for (int tx = xFirst; tx <= xLast; tx++) {
            if (tx < 0 || tx >= BIG_W) continue;
            if (cnt[tx] < 255) {
              sum[tx] = (uint16_t)(sum[tx] + src[i]);
              cnt[tx]++;
            }
          }
        }
      }
    }
  }

  void row(int y, const uint8_t* gray, int w) { block(0, y, w, 1, gray); }

  // Writes both pictures and records the big one in the keep list.
  bool finish() {
    if (!_live) return false;
    while (_nextOut < BIG_H) emitRow(_nextOut++);
    const bool ok = _host->sdStreamClose(true);
    if (ok) {
      saveSmall();
      sweepOldCovers(*_host, _key);
    }
    _live = false;
    freeAll();
    return ok;
  }

  void abort() {
    if (!_live) return;
    _host->sdStreamClose(false);
    _live = false;
    freeAll();
  }

 private:
  int mapY(int sy) const {
    if (sy < 0) sy = 0;
    if (sy >= _srcH) sy = _srcH - 1;
    return _yOff + (int)((int64_t)sy * _outH / _srcH);
  }
  // The span of output rows (or columns) that source line `s` covers when the
  // picture is being enlarged: the inverse of the shrinking map.
  static int upLo(int s, int out, int src, int off) {
    return off + (int)(((int64_t)s * out + src - 1) / src);
  }
  static int upHi(int s, int out, int src, int off) {
    return off + (int)((((int64_t)(s + 1) * out + src - 1) / src)) - 1;
  }

  // One finished output row: averaged, dithered into the big picture, and
  // folded into the small one on the way past.
  void emitRow(int t) {
    uint8_t line[BIG_W];
    if (t >= _yOff && t < _yOff + _outH) {
      const uint16_t* sum = _sum + (size_t)(t % BAND) * BIG_W;
      const uint8_t* cnt = _cnt + (size_t)(t % BAND) * BIG_W;
      for (int x = 0; x < BIG_W; x++) line[x] = cnt[x] ? (uint8_t)(sum[x] / cnt[x]) : 255;
    } else {
      memset(line, 255, sizeof(line));  // the letterbox
    }

    // The small picture wants the grey, before any dithering.
    for (int x = 0; x < BIG_W; x++) {
      _smallSum[x / SCALE] += line[x];
      _smallCnt[x / SCALE]++;
    }
    if ((t % SCALE) == SCALE - 1 && _smallRow < H) {
      uint8_t* dst = _small + (size_t)_smallRow * W;
      for (int x = 0; x < W; x++) dst[x] = _smallCnt[x] ? (uint8_t)(_smallSum[x] / _smallCnt[x]) : 255;
      memset(_smallSum, 0, sizeof(_smallSum));
      memset(_smallCnt, 0, sizeof(_smallCnt));
      _smallRow++;
    }

    // Floyd-Steinberg, one row of carry. No contrast stretch: at this size
    // the dither keeps the tone, and stretching only crushes the darks.
    int16_t* cur = _err + (size_t)(t & 1) * (BIG_W + 2);
    int16_t* nxt = _err + (size_t)((t + 1) & 1) * (BIG_W + 2);
    memset(nxt, 0, sizeof(int16_t) * (BIG_W + 2));
    uint8_t packed[BIG_W / 8];
    memset(packed, 0xFF, sizeof(packed));
    for (int x = 0; x < BIG_W; x++) {
      const int v = line[x] + cur[x + 1];
      const int on = v >= 128 ? 255 : 0;
      if (!on) packed[x >> 3] &= ~(0x80 >> (x & 7));
      const int e = v - on;
      cur[x + 2] += (int16_t)((e * 7) / 16);
      nxt[x] += (int16_t)((e * 3) / 16);
      nxt[x + 1] += (int16_t)((e * 5) / 16);
      nxt[x + 2] += (int16_t)(e / 16);
    }
    _host->sdStreamWrite(packed, sizeof(packed));

    memset(_sum + (size_t)(t % BAND) * BIG_W, 0, sizeof(uint16_t) * BIG_W);
    memset(_cnt + (size_t)(t % BAND) * BIG_W, 0, BIG_W);
  }

  void saveSmall() { saveSmallGrey(_small, _smallPath); }

  void freeAll() {
    free(_sum);
    free(_cnt);
    free(_err);
    free(_small);
    _sum = nullptr;
    _cnt = nullptr;
    _err = nullptr;
    _small = nullptr;
  }

  ToolsHost* _host = nullptr;
  uint16_t* _sum = nullptr;
  uint8_t* _cnt = nullptr;
  int16_t* _err = nullptr;
  uint8_t* _small = nullptr;
  uint32_t _smallSum[W] = {};
  uint16_t _smallCnt[W] = {};
  int _srcW = 0, _srcH = 0, _outW = 0, _outH = 0, _xOff = 0, _yOff = 0;
  int _nextOut = 0, _smallRow = 0;
  bool _up = false;
  uint32_t _key = 0;
  char _bigPath[bstore::PATH_CAP] = {}, _smallPath[20] = {};
  bool _live = false;
};

// --- a cover the owner supplied ----------------------------------------------
// "<book stem>.cover.tbi", beside the book on the card, in the same 480x800
// one-bit format as a wallpaper or a lock screen picture.
//
// This beats everything else, for both kinds of book. A desktop has the whole
// image, a real dithering library and no 150 KB ceiling; the device has a
// streaming decoder and a band of RAM. Line art in particular comes out badly
// here -- Floyd-Steinberg is a photographic algorithm and it turns a flat grey
// background into a field of worms -- and no amount of cleverness on this chip
// beats somebody choosing the treatment on a monitor.
//
// It also makes a book open faster, because there is nothing to decode.
inline bool sidecarPath(const char* file, char* out, int cap) {
  const char* dot = strrchr(file, '.');
  const char* slash = strrchr(file, '/');
  if (!dot || (slash && dot < slash)) return false;
  const int stem = (int)(dot - file);
  return snprintf(out, (size_t)cap, "%.*s.cover.tbi", stem, file) < cap;
}

// Builds the cover from the sidecar when there is one and the stored copy is
// not already it. False means no sidecar -- decode the book's own cover
// instead. True means the cover is now current, whether it was rebuilt or was
// already right.
//
// The freshness check is 64 bytes from each: replacing the .tbi on the card
// should show up on the device, and re-reading two small chunks per open is
// cheaper than either rebuilding blindly or never noticing.
// Forty rows of the sidecar at a time -- eight thumbnail rows exactly, so an
// output row never straddles two reads. Static, not a local: this runs inside
// openBook on the loop task's 8 KB stack, and a 2,400-byte array there is how
// the first version of this function crashed the device.
inline uint8_t g_scBand[BAND_ROW_BYTES * 40];
inline constexpr int SC_ROWS = 40;

// One row of the strip thumbnail from one band: each output pixel is the mean
// of a 5x5 block of the sidecar's bits, which is the same "average, never
// sample" rule the builder follows when it shrinks a decoded cover.
inline void scSmallRow(const uint8_t* band, int r0, uint8_t* out96) {
  for (int x = 0; x < W; x++) {
    int sum = 0;
    for (int dy = 0; dy < SCALE; dy++) {
      const uint8_t* src = band + (size_t)(r0 + dy) * BAND_ROW_BYTES;
      for (int dx = 0; dx < SCALE; dx++) {
        const int sx = x * SCALE + dx;
        if (src[sx >> 3] & (0x80 >> (sx & 7))) sum += 255;  // 1 = white
      }
    }
    out96[x] = (uint8_t)(sum / (SCALE * SCALE));
  }
}

inline bool coverFromSidecar(ToolsHost& h, const char* file) {
  char sc[160];
  if (!sidecarPath(file, sc, sizeof(sc))) return false;
  uint8_t head[64];
  if (h.sdReadSlice(sc, tbimg::HEADER, head, sizeof(head)) != (int)sizeof(head)) return false;

  // Is the cover on the card already this picture? Sampled at four places
  // rather than one, and none of them the top: almost every cover starts with
  // a band of white margin, so two completely different covers agree on their
  // first 64 bytes far more often than not -- which made "replace the .tbi and
  // reopen" quietly do nothing. These four are a fifth, a half, three quarters
  // and near the end of the picture, where the ink is.
  char big[bstore::PATH_CAP];
  bigPath(file, big, sizeof(big));
  {
    static const uint32_t kProbe[4] = {9600, 24000, 36000, 45600};
    bool same = have(file);
    for (int i = 0; same && i < 4; i++) {
      uint8_t a[64], b[64];
      same = h.sdReadSlice(sc, tbimg::HEADER + kProbe[i], a, sizeof(a)) == (int)sizeof(a) &&
             h.sdReadSlice(big, kProbe[i], b, sizeof(b)) == (int)sizeof(b) &&
             memcmp(a, b, sizeof(a)) == 0;
    }
    if (same) return true;  // already the cover on the card
  }

  // The builder is deliberately NOT used here. A sidecar is already the
  // finished picture -- 480x800, one bit, the framebuffer's own convention --
  // so there is nothing to scale and nothing to dither, and running it through
  // the builder meant 46 KB of heap, a re-dither of an image the owner already
  // dithered on a real machine, and a stack frame that overflowed the task.
  // Copy the pixels; average the thumbnail out of them on the way past.
  {
    // This book's cover from before covers lived on the card, swept on the
    // open that was rebuilding it anyway.
    char stale[20];
    staleFlashPath(file, stale, sizeof(stale));
    if (tfs::exists(stale)) tfs::remove(stale);
  }
  if (!h.sdStreamOpen(big)) return true;  // a bad moment, not a bad cover
  uint8_t row96[W];
  static uint32_t hist[256];
  memset(hist, 0, sizeof(hist));
  for (int y0 = 0; y0 < BIG_H; y0 += SC_ROWS) {
    const uint32_t n = (uint32_t)SC_ROWS * BAND_ROW_BYTES;
    if (h.sdReadSlice(sc, tbimg::HEADER + (uint32_t)y0 * BAND_ROW_BYTES, g_scBand, (int)n) !=
            (int)n ||
        !h.sdStreamWrite(g_scBand, n)) {
      h.sdStreamClose(false);
      return true;  // a short or unreadable sidecar: try again next open
    }
    for (int r = 0; r < SC_ROWS; r += SCALE) {
      scSmallRow(g_scBand, r, row96);
      for (int x = 0; x < W; x++) hist[row96[x]]++;
    }
  }
  if (!h.sdStreamClose(true)) return true;
  sweepOldCovers(h, file);

  // The strip thumbnail: stretched and thresholded, not dithered, exactly as
  // the builder does it -- at 96 px a dither is speckle and a threshold is a
  // woodcut. The cut needs the whole picture's histogram, which is why the
  // bands are read a second time rather than kept: 48 KB of card beats 15 KB
  // of RAM held for the life of the firmware.
  const uint32_t clip = (uint32_t)(W * H) / 50;  // 2%
  int lo = 0, hi = 255;
  for (uint32_t acc = 0; lo < 255; lo++) {
    acc += hist[lo];
    if (acc > clip) break;
  }
  for (uint32_t acc = 0; hi > 0; hi--) {
    acc += hist[hi];
    if (acc > clip) break;
  }
  if (hi - lo < 32) {
    lo = 0;
    hi = 255;  // a flat picture: leave it alone
  }
  const int cut = lo + (hi - lo) / 2;

  static uint8_t out[BYTES];
  memset(out, 0xFF, sizeof(out));
  int sy = 0;
  for (int y0 = 0; y0 < BIG_H; y0 += SC_ROWS) {
    const uint32_t n = (uint32_t)SC_ROWS * BAND_ROW_BYTES;
    if (h.sdReadSlice(sc, tbimg::HEADER + (uint32_t)y0 * BAND_ROW_BYTES, g_scBand, (int)n) !=
        (int)n)
      return true;  // the big one is written; the strip can wait for next open
    for (int r = 0; r < SC_ROWS && sy < H; r += SCALE, sy++) {
      scSmallRow(g_scBand, r, row96);
      for (int x = 0; x < W; x++)
        if (row96[x] < cut) out[(size_t)sy * (W / 8) + (x >> 3)] &= (uint8_t)~(0x80 >> (x & 7));
    }
  }
  char smallPath[20];
  path(file, smallPath, sizeof(smallPath));
  tfs::write(smallPath, (const char*)out, sizeof(out));
  return true;
}

// Breaks `s` into lines that fit `maxW`, whole words wherever it can, and
// says whether it ran out of lines before it ran out of text. Measuring is
// the canvas's job, so this works for any face the caller has set.
inline int wrapLines(ToolsCanvas& c, const char* s, TSize sz, bool bold, int maxW,
                     char out[][64], int maxLines, bool* truncated) {
  *truncated = false;
  int n = 0;
  while (*s && n < maxLines) {
    if (c.textWidth(s, sz, bold) <= maxW) {  // the rest fits on this line
      snprintf(out[n++], 64, "%s", s);
      return n;
    }
    char buf[64];
    int fit = 0, brk = 0;
    for (int i = 0; s[i] && i < (int)sizeof(buf) - 1; i++) {
      buf[i] = s[i];
      buf[i + 1] = 0;
      if (c.textWidth(buf, sz, bold) > maxW) break;
      fit = i + 1;
      if (s[i] == ' ') brk = i;
    }
    const int take = brk > 0 ? brk : (fit > 0 ? fit : 1);  // a huge word breaks mid-word
    memcpy(out[n], s, (size_t)take);
    out[n][take] = 0;
    n++;
    s += take;
    while (*s == ' ') s++;
  }
  *truncated = (*s != 0);
  return n;
}

// The plate a first open shows. Nothing but the book's name, as large as the
// name allows, and one line saying what the wait is for.
//
// It used to draw an empty frame here -- a picture-shaped hole where the
// cover was about to go. On glass that read as a screen that had failed to
// load, which is the opposite of what it was for: this is the slowest open a
// book ever has (the cover is being decoded out of the file) and the screen's
// whole job is to say so calmly. The cover arrives full-bleed a moment later,
// with a beep; see the readers' openBook.
//
// "opening the book" is the wording for a book whose cover will never come
// (the decode was tried once and marked failed): promising an unwrapping that
// cannot happen would be a lie the second time round.
inline void drawPlate(ToolsCanvas& c, const char* file, const char* title) {
  const int maxW = c.width() - 48;
  // The whole name, from the file: the shelf keeps only 40 bytes of it, and
  // a series' volume number is usually what got cut ("...Reincarnation Vo").
  char cap[96];
  const char* slash = file ? strrchr(file, '/') : nullptr;
  if (slash && slash[1]) {
    snprintf(cap, sizeof(cap), "%s", slash + 1);
    char* dot = strrchr(cap, '.');
    if (dot && dot != cap) *dot = 0;
  } else {
    snprintf(cap, sizeof(cap), "%s", title ? title : "");
  }

  // As large as it fits: the biggest face if the name lands in two lines,
  // one step down if it needs more. A name is what the person is waiting to
  // see confirmed, so it gets the room.
  char lines[4][64];
  bool over = false;
  TSize sz = TS_HUGE;
  int n = wrapLines(c, cap, sz, true, maxW, lines, 2, &over);
  if (over) {
    sz = TS_LARGE;
    n = wrapLines(c, cap, sz, true, maxW, lines, 4, &over);
  }

  // The block sits a little above the middle, where a title belongs on a
  // portrait page -- optically centred rather than arithmetically.
  const int step = c.textHeight(sz) + 14;
  const int subH = c.textHeight(TS_SMALL);
  const int blockH = n * step + 22 + subH;
  int y = 360 - blockH / 2;
  if (y < 120) y = 120;
  for (int i = 0; i < n; i++, y += step) {
    if (i == n - 1 && over)  // only a name too long for four lines is cut
      c.textClipped(24, y, maxW, lines[i], sz, true, true);
    else
      c.textCentered(c.width() / 2, y, lines[i], sz, true, true);
  }
  c.textCentered(c.width() / 2, y + 22,
                 failed(file) ? "opening the book" : "unwrapping the new book", TS_SMALL, true);
}

// The loading screen a book opens behind. Best available: the full-size
// cover blitted straight to the panel, the small one blown up if the big has
// been dropped to make room, and the titled plate above for a book being
// opened for the very first time -- the one open where the cover does not
// exist yet, because this is when it gets made.
inline void drawLoading(ToolsHost& h, ToolsCanvas& c, const char* file, const char* title) {
  // Off the card, borrowing the bus for the read if the reader has not taken
  // it yet. That costs about 150 ms and leaves the panel re-initialised,
  // which is free here: this is drawn as part of a full refresh anyway.
  char p[bstore::PATH_CAP];
  bigPath(file, p, sizeof(p));
  if (uint8_t* buf = (uint8_t*)malloc(BIG_BYTES)) {
    const bool got = h.sdReadWhole(p, buf, BIG_BYTES) == BIG_BYTES;
    if (got) {
      c.inkBits(buf, BIG_W, BIG_H);
      free(buf);
      return;
    }
    free(buf);
  }

  static uint8_t small[BYTES];
  if (load(file, small)) {
    for (int y = 0; y < H; y++) {
      const uint8_t* row = small + (size_t)y * (W / 8);
      for (int x = 0; x < W; x++)
        if (!(row[x >> 3] & (0x80 >> (x & 7)))) c.fillRect(x * SCALE, y * SCALE, SCALE, SCALE, true);
    }
    return;
  }

  drawPlate(c, file, title);
}

// --- the homes' covers (v2, owner 27 Nov; sizes from the kit's final boards) ---
// Made from the full-size cover on the card when a book opens: averaged down
// (every source pixel counted, never sampled) and dithered again, so faces and
// lettering survive. Three sizes, each its own file in flash:
//   BIG   168x280, the Books home's "reading now" (5,880 bytes), kept for 2;
//   LARGE 216x360, the two books read last in the Books app (9,720), kept for 3;
//   MID   132x220, every other cover: also reading, the Today block, the
//         Study drawer, the Books app's second row (3,740), kept for 6.
struct Size {
  int w, h, stride;
  char tag;           // the file name's letter: "/bc...", "/lc...", "/mc..."
  const char* keys;   // the prefs key holding the kept books, newest first
  int keep;
};
inline constexpr Size HOME_BIG{168, 280, 21, 'b', "bc_keep", 2};
inline constexpr Size HOME_LARGE{216, 360, 27, 'l', "lc_keep", 3};
inline constexpr Size HOME_MID{132, 220, 17, 'm', "mc_keep", 6};
inline constexpr int bytesOf(const Size& z) { return z.stride * z.h; }
static_assert(HOME_BIG.stride * 8 >= HOME_BIG.w && HOME_LARGE.stride * 8 >= HOME_LARGE.w &&
                  HOME_MID.stride * 8 >= HOME_MID.w, "a cover row must fit its stride");
// d-test11..15 made 198x330 ('h') and 104x174 ('s'): those files go, once.
struct OldSize { char tag; const char* keys; };
inline constexpr OldSize OLD_SIZES[2] = {{'h', "hc_keep"}, {'s', "sc_keep"}};

inline void coverPath(const Size& z, uint32_t k, char* out, int cap) {
  snprintf(out, cap, "/%cc%08lx.b", z.tag, (unsigned long)k);
}
inline bool haveCover(const Size& z, const char* file) {
  char p[20];
  coverPath(z, key(file), p, sizeof(p));
  return tfs::size(p) == (size_t)bytesOf(z);
}
// Fills `dst` (bytesOf(z)); false when there is none.
inline bool loadCover(const Size& z, const char* file, uint8_t* dst) {
  char p[20];
  coverPath(z, key(file), p, sizeof(p));
  size_t len = 0;
  char* buf = tfs::readAlloc(p, len);
  if (!buf) return false;
  const bool ok = len == (size_t)bytesOf(z);
  if (ok) memcpy(dst, buf, (size_t)bytesOf(z));
  free(buf);
  return ok;
}
inline bool haveHome(const char* file) { return haveCover(HOME_BIG, file); }

// Reads the big cover a band at a time (as the lock-screen copy does).
inline bool makeCover(ToolsHost& h, const Size& z, const char* file) {
  if (haveCover(z, file)) return true;
  char src[bstore::PATH_CAP];
  bigPath(file, src, sizeof(src));
  const int OW = z.w, OH = z.h, OS = z.stride;
  uint8_t* band = (uint8_t*)malloc(BAND_BYTES);
  uint8_t* out = (uint8_t*)malloc((size_t)bytesOf(z));
  uint16_t* sum = (uint16_t*)calloc((size_t)OW, sizeof(uint16_t));
  int16_t* err = (int16_t*)calloc((size_t)2 * (OW + 2), sizeof(int16_t));
  bool ok = band && out && sum && err;
  if (ok) memset(out, 0xFF, (size_t)bytesOf(z));  // 1 = white
  int curTy = 0, rowsIn = 0;
  auto flush = [&](int ty) {
    // One output row: the white share of its box, then Floyd-Steinberg.
    int16_t* e0 = err + (ty & 1) * (OW + 2) + 1;
    int16_t* e1 = err + ((ty + 1) & 1) * (OW + 2) + 1;
    for (int x = -1; x <= OW; x++) e1[x] = 0;
    uint8_t* row = out + (size_t)ty * OS;
    for (int tx = 0; tx < OW; tx++) {
      const int sx0 = tx * BIG_W / OW, sx1 = (tx + 1) * BIG_W / OW;
      const int n = (sx1 - sx0) * (rowsIn ? rowsIn : 1);
      int v = n ? (int)sum[tx] * 255 / n : 255;
      v += e0[tx];
      const int q = v >= 128 ? 255 : 0;
      const int d = v - q;
      e0[tx + 1] += d * 7 / 16;
      e1[tx - 1] += d * 3 / 16;
      e1[tx] += d * 5 / 16;
      e1[tx + 1] += d / 16;
      if (!q) row[tx >> 3] &= (uint8_t) ~(0x80 >> (tx & 7));
      sum[tx] = 0;
    }
    rowsIn = 0;
  };
  for (uint32_t off = 0; ok && off < (uint32_t)BIG_BYTES; off += BAND_BYTES) {
    const uint32_t n = (uint32_t)BIG_BYTES - off < BAND_BYTES ? (uint32_t)BIG_BYTES - off : BAND_BYTES;
    if (h.sdReadSlice(src, off, band, (int)n) != (int)n) {
      ok = false;
      break;
    }
    for (uint32_t r = 0; r < n / BAND_ROW_BYTES; r++) {
      const int sy = (int)(off / BAND_ROW_BYTES + r);
      const int ty = sy * OH / BIG_H;
      if (ty != curTy) {
        flush(curTy);
        curTy = ty;
      }
      const uint8_t* srow = band + r * BAND_ROW_BYTES;
      for (int tx = 0; tx < OW; tx++) {
        const int sx0 = tx * BIG_W / OW, sx1 = (tx + 1) * BIG_W / OW;
        uint16_t w = 0;
        for (int sx = sx0; sx < sx1; sx++) w += (srow[sx >> 3] >> (7 - (sx & 7))) & 1;
        sum[tx] += w;
      }
      rowsIn++;
    }
  }
  if (ok) flush(curTy);
  char p[20];
  coverPath(z, key(file), p, sizeof(p));
  if (ok) ok = tfs::write(p, (const char*)out, (size_t)bytesOf(z));
  free(band);
  free(out);
  free(sum);
  free(err);
  if (!ok) return false;
  // Kept for the newest `keep` books; the one pushed out goes.
  Preferences& pr = h.prefs();
  uint32_t kept[8] = {};
  const int had = pr.isKey(z.keys) ? (int)(pr.getBytes(z.keys, kept, sizeof(kept)) / 4) : 0;
  const uint32_t k = key(file);
  uint32_t now[8] = {k};
  int w = 1;
  for (int i = 0; i < had; i++) {
    if (kept[i] == k) continue;
    if (w < z.keep) {
      now[w++] = kept[i];
    } else {
      char old[20];
      coverPath(z, kept[i], old, sizeof(old));
      tfs::remove(old);
    }
  }
  pr.putBytes(z.keys, now, (size_t)w * 4);
  return true;
}
// The files of the earlier sizes, and their lists, go the first time.
inline void dropOldSizes(Preferences& pr) {
  for (const OldSize& o : OLD_SIZES) {
    if (!pr.isKey(o.keys)) continue;
    uint32_t kept[8] = {};
    const int had = (int)(pr.getBytes(o.keys, kept, sizeof(kept)) / 4);
    for (int i = 0; i < had; i++) {
      char old[20];
      snprintf(old, sizeof(old), "/%cc%08lx.b", o.tag, (unsigned long)kept[i]);
      tfs::remove(old);
    }
    pr.remove(o.keys);
  }
}
inline bool makeHome(ToolsHost& h, const char* file) {
  dropOldSizes(h.prefs());
  const bool a = makeCover(h, HOME_BIG, file);
  const bool b = makeCover(h, HOME_LARGE, file);
  const bool m = makeCover(h, HOME_MID, file);
  return a && b && m;
}

// Draws a cover file at its own size, top-left at (x, y).
inline void inkCover(ToolsCanvas& c, const Size& z, const uint8_t* bits, int x, int y) {
  for (int ty = 0; ty < z.h; ty++) {
    const uint8_t* row = bits + (size_t)ty * z.stride;
    int run = -1;
    for (int tx = 0; tx <= z.w; tx++) {
      const bool ink = tx < z.w && !(row[tx >> 3] & (0x80 >> (tx & 7)));
      if (ink && run < 0) run = tx;
      if (!ink && run >= 0) {
        c.fillRect(x + run, y + ty, tx - run, 1, true);
        run = -1;
      }
    }
  }
}

// A book's cover at (x, y) at size z: the sharp one when made, else the strip
// thumbnail fitted in, else an outlined stand-in with the title.
inline void drawCover(ToolsCanvas& c, const Size& z, const char* file, const char* title, int x, int y) {
  if (uint8_t* bits = (uint8_t*)malloc((size_t)bytesOf(z))) {
    const bool got = loadCover(z, file, bits);
    if (got) inkCover(c, z, bits, x, y);
    free(bits);
    if (got) return;
  }
  static uint8_t small[BYTES];
  if (load(file, small)) {
    int dh = z.h, dw = z.h * W / H;
    if (dw > z.w) { dw = z.w; dh = z.w * H / W; }
    const int ox = x + (z.w - dw) / 2, oy = y + (z.h - dh) / 2;
    for (int ty = 0; ty < dh; ty++) {
      const uint8_t* row = small + (size_t)(ty * H / dh) * (W / 8);
      int run = -1;
      for (int tx = 0; tx <= dw; tx++) {
        const int sx = tx * W / (dw ? dw : 1);
        const bool ink = tx < dw && !(row[sx >> 3] & (0x80 >> (sx & 7)));
        if (ink && run < 0) run = tx;
        if (!ink && run >= 0) {
          c.fillRect(ox + run, oy + ty, tx - run, 1, true);
          run = -1;
        }
      }
    }
    return;
  }
  c.drawRect(x, y, z.w, z.h, 2, true);
  for (int k = 8; k < z.w + z.h; k += 14) {  // light hatching
    int x0 = x + k, y0 = y;
    if (x0 > x + z.w - 1) { y0 += x0 - (x + z.w - 1); x0 = x + z.w - 1; }
    int len = x0 - x;
    if (len > y + z.h - 1 - y0) len = y + z.h - 1 - y0;
    if (len > 0) c.drawLine(x0, y0, x0 - len, y0 + len, 1, true);
  }
  // The title on a white plate in the middle, as the kit draws a cover.
  const int pw = z.w * 2 / 3, ph = z.h / 5, px = x + (z.w - pw) / 2, py = y + (z.h - ph) / 2;
  c.fillRect(px, py, pw, ph, false);
  c.drawRect(px, py, pw, ph, 2, true);
  c.textClipped(px + 4, py + 4, pw - 8, title ? title : "", TS_SMALL, true, true);
}

// How far through, as the kit draws it on a cover's foot: a white strip with
// an outlined bar inside (owner, 27 Nov: bars, not percentages).
inline void coverBar(ToolsCanvas& c, int x, int y, int w, int h, int pct) {
  if (pct < 0) return;
  if (pct > 100) pct = 100;
  const int sy = y + h - 18;
  c.fillRect(x, sy, w, 18, false);
  c.drawRect(x + 4, sy + 4, w - 8, 10, 2, true);
  const int fill = (w - 12) * pct / 100;
  c.fillRect(x + 6, sy + 6, fill > 0 ? fill : 2, 6, true);
}

// An empty place: a dashed outline and "open a book".
inline void openABook(ToolsCanvas& c, int x, int y, int w, int h) {
  for (int k = 0; k < w; k += 10) {
    c.fillRect(x + k, y, 5, 2, true);
    c.fillRect(x + k, y + h - 2, 5, 2, true);
  }
  for (int k = 0; k < h; k += 10) {
    c.fillRect(x, y + k, 2, 5, true);
    c.fillRect(x + w - 2, y + k, 2, 5, true);
  }
  c.textCentered(x + w / 2, y + h / 2 - 20, "open a", TS_SMALL, true);
  c.textCentered(x + w / 2, y + h / 2 + 2, "book", TS_SMALL, true);
}

}  // namespace bthumb
