#include "gfx.h"
#include <cstdlib>

#include <string.h>

#include "board_pins.h"
#include "tools/thai_shape.h"
#include "tools/tiny_fs.h"

#include <toybox_miniz.h>  // tinfl, for the compressed baked glyphs

#ifndef TOYBOX_HOST
#include <esp_heap_caps.h>
#include <esp_partition.h>
#include <spi_flash_mmap.h>
#endif

// The preview harness can swap in CrossPoint's four UI faces (23/24/29/51 px
// against the 12/16/24/32 these layouts were drawn for) to render every screen
// the way the reader port would. Same tables, same code path -- only the glyphs
// differ, which is exactly what makes the comparison worth anything.
#ifdef TOYBOX_CP_FONTS
#include "fonts_cp.h"
#else
#include "fonts_ui.h"
#endif

#ifdef TOYBOX_HOST
#include <cstdio>
#include <cstring>
// Host-only: every string that runs off the panel is recorded rather than
// silently clipped at the edge. On the device the clip is invisible, which is
// exactly why a caption that overflowed shipped unnoticed.
namespace gfx {
Overflow g_overflow[64];
int g_overflowCount = 0;
const char* g_overflowScreen = "";
char g_overflowScreens[64][40];
void noteOverflow(int x, int w, int scale, const char* s) {
  for (int i = 0; i < g_overflowCount; i++)
    if (strncmp(g_overflow[i].text, s, 63) == 0 && g_overflow[i].x == x) return;
  if (g_overflowCount >= 64) return;
  snprintf(g_overflow[g_overflowCount].text, 64, "%s", s);
  snprintf(g_overflowScreens[g_overflowCount], 40, "%s", g_overflowScreen);
  g_overflow[g_overflowCount].x = x;
  g_overflow[g_overflowCount].width = w;
  g_overflow[g_overflowCount].scale = scale;
  g_overflowCount++;
}
TextBox g_boxes[1024];
int g_boxN = 0;
void boxCover(int x, int y, int w, int h) {
  int k = 0;
  for (int i = 0; i < g_boxN; i++) {
    const TextBox& b = g_boxes[i];
    const int ix = (b.x + b.w < x + w ? b.x + b.w : x + w) - (b.x > x ? b.x : x);
    const int iy = (b.y + b.h < y + h ? b.y + b.h : y + h) - (b.y > y ? b.y : y);
    const bool hidden = ix > 0 && iy > 0 && ix * iy * 2 >= b.w * b.h;
    if (!hidden) g_boxes[k++] = b;
  }
  g_boxN = k;
}
}  // namespace gfx
#endif

#include "fonts_intl.h"
#include "fonts_script.h"
#include "tools/cpfont.h"
#include "tools/unicode.h"

namespace gfx {

namespace {
// Every size is a real face baked at exactly that pixel height, with a real
// bold cut (see tools/make_fonts.py). The 8x8 pixel font this replaced was
// scaled 2x, 3x and 4x, which turned every large letter into a grid of squares
// -- and its bold was the same glyph smeared one pixel sideways.
// Which family answers: 0 is Noto Sans (the default), 1 Prompt (IBM Plex Sans
// until 28 Nov; its tables keep the PLX_ prefix).
// (d24: Literata left the firmware -- 170 KB -- and is a card font now.) A slot's choice (Settings -> Font) sets it while that
// slot draws -- the device's for every firmware screen, a book's for the page
// -- and puts it back. The CrossPoint pass has one stand-in family and ignores
// the knob, faithfully to that firmware.
#ifdef TOYBOX_HOST
// Host only: TOYBOX_FACE=1 draws every screen in the second built-in face, for
// an overflow sweep in Prompt (owner, 28 Nov). Choices are still recorded.
int forcedFace() {
  static const int f = getenv("TOYBOX_FACE") ? atoi(getenv("TOYBOX_FACE")) : -1;
  return f;
}
int g_typeface = forcedFace() >= 0 ? forcedFace() : 0;
#else
int g_typeface = 0;
#endif
int g_chosenFace = 0;

// Italic, set the same way and for the same reason as the typeface: the reader
// turns it on around one run of a line and off again. A signature-wide flag
// would have to be threaded through drawChar, textInk and the font-pack path
// as well, and every caller that never sets it would carry it.
//
// There is no bold-italic face. Bold wins where a book nests the two: it is
// the stronger of the two signals, and a run that is both is nearly always a
// heading or a name rather than a sentence.
bool g_italic = false;

const UiFont* faceFor(int px, bool bold) {
#ifdef UI_HAS_PLEX
  if (g_typeface == 1) {
    if (g_italic && !bold) {
      switch (px) {
        case 24: return &FONT_PLX_24_ITAL;
        case 32: return &FONT_PLX_32_ITAL;
        case 44: return &FONT_PLX_44_ITAL;
        default: return &FONT_PLX_20_ITAL;
      }
    }
    switch (px) {
      case 24: return bold ? &FONT_PLX_24_BOLD : &FONT_PLX_24_REG;
      case 32: return bold ? &FONT_PLX_32_BOLD : &FONT_PLX_32_REG;
      case 44: return bold ? &FONT_PLX_44_BOLD : &FONT_PLX_44_REG;
      default: return bold ? &FONT_PLX_20_BOLD : &FONT_PLX_20_REG;
    }
  }
#endif
#ifdef UI_HAS_ITALIC
  if (g_italic && !bold) {
    switch (px) {
      case 24: return &FONT_24_ITAL;
      case 32: return &FONT_32_ITAL;
      case 44: return &FONT_44_ITAL;
      default: return &FONT_20_ITAL;
    }
  }
#endif
  switch (px) {
    case 24: return bold ? &FONT_24_BOLD : &FONT_24_REG;
    case 32: return bold ? &FONT_32_BOLD : &FONT_32_REG;
    case 44: return bold ? &FONT_44_BOLD : &FONT_44_REG;
    default: return bold ? &FONT_20_BOLD : &FONT_20_REG;
  }
}

#ifndef UI_HAS_EXTRAS
// A stand-in face (the CrossPoint pass) carries only ASCII; accents fall
// through to the international tables, as they do on that firmware.
constexpr int UI_EXTRA_COUNT = 0;
const uint16_t UI_EXTRA_CPS[1] PROGMEM = {0};
#endif

// The baked faces carry ASCII at indices 0..94 and the extras after them, in
// UI_EXTRA_CPS order -- which the generator sorts, so this is a binary search.
// -1 means the face does not have it and the caller falls through to the
// international tables.
//
// It used to scan, behind a hand-written "is it roughly in the Latin range"
// guess. The first codepoints added outside that guess -- the vulgar fractions
// a recipe measures flour in -- were refused before the scan ever ran, and drew
// a box with the table sitting there holding them. A search that reads the
// table cannot disagree with the table.
int glyphIndex(uint32_t cp) {
  if (cp >= 32 && cp <= 126) return (int)cp - 32;
  int lo = 0, hi = UI_EXTRA_COUNT - 1;
  while (lo <= hi) {
    const int mid = (lo + hi) / 2;
    const uint32_t at = pgm_read_word(&UI_EXTRA_CPS[mid]);
    if (at == cp) return 95 + mid;
    if (at < cp) lo = mid + 1;
    else hi = mid - 1;
  }
  return -1;
}

FontGlyph glyphOf(const UiFont* f, uint32_t cp) {
  int idx = glyphIndex(cp);
  if (idx < 0) idx = (int)'?' - 32;
  const FontGlyph* src = &f->glyphs[idx];
  FontGlyph g;
  g.width = pgm_read_byte(&src->width);
  g.offset = pgm_read_word(&src->offset);
  return g;
}

void blit(const UiFont* f, const FontGlyph& g, int x, int y, uint8_t color) {
  const int stride = (g.width + 7) / 8;
  for (int row = 0; row < f->height; row++) {
    const uint8_t* line = &f->bits[g.offset + row * stride];
    for (int col = 0; col < g.width; col++)
      if (pgm_read_byte(&line[col >> 3]) & (0x80 >> (col & 7)))
        epd.drawPixel(x + col, y + row, color);
  }
}

// --- everything past ASCII ---------------------------------------------------
// The intl faces carry Thai, CJK, Korean, kana and accented Latin with signed
// bearings and real advances (see tools/make_fonts_intl.py). ASCII stays in the
// UiFont tables above; the split is invisible from outside this file.

// Three intl faces cover four sizes. There is no 44 px cut: at 8,290 code
// points a face costs about its height squared, and 44 px would add roughly
// 1.9 MB to a 4 MB app partition to make headlines bigger in Chinese. TS_HUGE
// borrows the 32 px face and centres it in the taller box, which is the same
// thing every typesetter does when the size they want is not in the drawer.
// The common CJK sets (GB2312-L1, JIS-L1 kanji, KS X 1001, kana) used to be
// baked into the app. They now live in the base_font partition as a TFP2 pack
// (tools/tfp2.py) so the app fits an OTA slot; registerPack() fills these three
// slots from it. Until it does -- or on a device whose base partition is blank --
// they are empty faces of the right box: lookups miss and draw the box glyph,
// and the language packs still match against the box.
IntlFace g_base[3] = {{16, 0, 0}, {24, 0, 0}, {32, 0, 0}};

const IntlFace* intlFor(int px, int& yAdjust) {
  yAdjust = 0;
  // Up to 20, not up to 16: the smallest Latin bucket moved to 18 px and the
  // non-Latin faces did not follow it. They are baked in threes (16/24/32),
  // and so are the font packs already installed on people's devices -- a new
  // size here would be a size those packs do not carry, and every Chinese
  // character in small text would fall back to nothing. A 16 px glyph inside
  // an 18 px line reads a shade small; a missing one reads as a hole.
  if (px <= 20) return &g_base[0];
  if (px <= 24) return &g_base[1];
  if (px <= 32) return &g_base[2];
  yAdjust = (px - 32) / 2;
  return &g_base[2];
}

const IntlGlyph* intlGlyph(const IntlFace* f, uint32_t cp) {
  if (cp > 0xFFFF || f->count == 0) return nullptr;
  uint32_t lo = 0, hi = f->count;
  while (lo < hi) {
    const uint32_t mid = (lo + hi) / 2;
    const uint16_t v = pgm_read_word(&f->cps[mid]);
    if (v == cp) return &f->glyphs[mid];
    if (v < cp)
      lo = mid + 1;
    else
      hi = mid;
  }
  return nullptr;
}

// Downloadable pack faces (see tools/make_font_pack.py): the full character
// sets, loaded whole into PSRAM from LittleFS. The baked tables answer first;
// these catch what they miss.
constexpr int MAX_PACK_FACES = 12;
IntlFace g_packFaces[MAX_PACK_FACES];
int g_packFaceCount = 0;

// The face+glyph pair a codepoint resolves to. The face matters as much as the
// glyph: the bitmap bytes live in whichever table owned the hit.
struct Hit {
  const IntlFace* f;
  const IntlGlyph* g;
};

// The family's own Latin-past-ASCII and Thai (fonts_script.cpp), at the UI's
// four sizes: the largest that is not taller than the line. Plex falls back to
// Noto for the few letters it does not draw.
const IntlFace* scriptFor(int px, bool plex) {
  static const IntlFace* const noto[4] = {&SCRIPT_NOTO_20, &SCRIPT_NOTO_24, &SCRIPT_NOTO_32,
                                          &SCRIPT_NOTO_44};
  static const IntlFace* const plx[4] = {&SCRIPT_PLX_20, &SCRIPT_PLX_24, &SCRIPT_PLX_32,
                                         &SCRIPT_PLX_44};
  const int i = px >= 44 ? 3 : px >= 32 ? 2 : px >= 24 ? 1 : 0;
  return plex ? plx[i] : noto[i];
}

Hit intlFind(int px, int& yAdjust, uint32_t cp) {
  yAdjust = 0;
  if (g_typeface == 1)
    if (const IntlGlyph* g = intlGlyph(scriptFor(px, true), cp)) return {scriptFor(px, true), g};
  if (const IntlGlyph* g = intlGlyph(scriptFor(px, false), cp)) return {scriptFor(px, false), g};
  const IntlFace* baked = intlFor(px, yAdjust);
  if (const IntlGlyph* g = intlGlyph(baked, cp)) return {baked, g};
  for (int i = 0; i < g_packFaceCount; i++) {
    if (g_packFaces[i].box != baked->box) continue;
    if (const IntlGlyph* g = intlGlyph(&g_packFaces[i], cp)) return {&g_packFaces[i], g};
  }
  return {baked, nullptr};
}

// --- compressed baked bitmaps ---------------------------------------------------
// The baked faces keep their bitmaps as raw-deflate blocks (tools/intl_zip.py):
// left raw they were 1.7 MB of a 4 MB app. A block is inflated into a PSRAM
// slot the first time one of its glyphs is drawn, and the least recently used
// slot is recycled. Blocks are cut at glyph boundaries, so a glyph's bytes are
// always whole inside one slot, and the pointer handed back stays good until
// the NEXT lookup -- blitIntl uses it and lets go before asking again.
// A page of Latin+Thai touches a handful of blocks; a dense page of CJK a few
// dozen, which is why the slot count is generous: an evicted block costs ~1 ms
// to inflate again, a missing slot costs nothing but that.
constexpr int Z_SLOTS = 64;  // 64 x 4.5 KB = 288 KB of PSRAM, taken on first use
struct ZSlot {
  const IntlFace* f = nullptr;
  uint32_t block = 0;
  uint32_t used = 0;  // LRU stamp; 0 = empty
};
ZSlot g_zSlot[Z_SLOTS];
uint8_t* g_zMem = nullptr;
uint32_t g_zClock = 0;
uint32_t g_zInflates = 0;

const uint8_t* zBlockFor(const IntlFace* f, uint32_t off, uint32_t& base) {
  // The block holding `off`: the last zRaw[] start not past it.
  uint32_t lo = 0, hi = f->zBlocks;
  while (hi - lo > 1) {
    const uint32_t mid = (lo + hi) / 2;
    if (pgm_read_dword(&f->zRaw[mid]) <= off)
      lo = mid;
    else
      hi = mid;
  }
  const uint32_t block = lo;
  base = pgm_read_dword(&f->zRaw[block]);
  if (!g_zMem) {
#ifdef TOYBOX_HOST
    g_zMem = (uint8_t*)malloc((size_t)Z_SLOTS * INTL_ZBLOCK_MAX);
#else
    g_zMem = (uint8_t*)heap_caps_malloc((size_t)Z_SLOTS * INTL_ZBLOCK_MAX, MALLOC_CAP_SPIRAM);
#endif
    if (!g_zMem) return nullptr;
  }
  int victim = 0;
  for (int i = 0; i < Z_SLOTS; i++) {
    if (g_zSlot[i].used && g_zSlot[i].f == f && g_zSlot[i].block == block) {
      g_zSlot[i].used = ++g_zClock;
      return g_zMem + (size_t)i * INTL_ZBLOCK_MAX;
    }
    if (g_zSlot[i].used < g_zSlot[victim].used) victim = i;
  }
  uint8_t* dst = g_zMem + (size_t)victim * INTL_ZBLOCK_MAX;
  const uint32_t rawLen = pgm_read_dword(&f->zRaw[block + 1]) - base;
  const uint32_t z0 = pgm_read_dword(&f->zOff[block]);
  const uint32_t zLen = pgm_read_dword(&f->zOff[block + 1]) - z0;
  // flags 0 = raw deflate, no zlib header -- what intl_zip.py writes.
  const size_t got = tinfl_decompress_mem_to_mem(dst, INTL_ZBLOCK_MAX, f->z + z0, zLen, 0);
  g_zSlot[victim].used = 0;
  if (got != rawLen) return nullptr;
  g_zSlot[victim] = {f, block, ++g_zClock};
  g_zInflates++;
  return dst;
}

// The bytes of one glyph, wherever its face keeps them. nullptr only if a
// block fails to inflate (or PSRAM is gone), and then the glyph is skipped.
const uint8_t* intlBits(const IntlFace* f, uint32_t off) {
  if (f->bits) return f->bits + off;
  uint32_t base = 0;
  const uint8_t* blk = zBlockFor(f, off, base);
  return blk ? blk + (off - base) : nullptr;
}

void blitIntl(const IntlFace* f, const IntlGlyph* g, int x, int y, uint8_t color) {
  const uint8_t w = pgm_read_byte(&g->w), h = pgm_read_byte(&g->h);
  const uint32_t off = pgm_read_dword(&g->off);
  const int stride = (w + 7) / 8;
  const uint8_t* bits = intlBits(f, off);
  if (!bits) return;
  for (int row = 0; row < h; row++) {
    const uint8_t* line = &bits[(uint32_t)row * stride];
    for (int col = 0; col < w; col++)
      if (pgm_read_byte(&line[col >> 3]) & (0x80 >> (col & 7)))
        epd.drawPixel(x + col, y + row, color);
  }
}

// --- a face off the card ------------------------------------------------------
// CrossInk's .cpfont families, chosen by the owner and read straight from the
// SD card (see cardfonts.h). One file per line box: their sizes are points at
// 150 DPI, ours are pixel boxes, so the loader picks whichever of a family's
// files lands closest to each of 18 / 24 / 32 / 44 and hands the bytes here.
//
// A card face answers FIRST, for every codepoint it carries -- it is the face
// the owner asked for, and a face that only got the letters the baked tables
// happened to miss would be no face at all. What it does not carry falls
// through unchanged, which is the whole reason Thai still draws under a
// Latin-only font.
struct CardFace {
  cpfont::Font font;
  uint8_t* blob = nullptr;  // freed when the face is replaced, if owned
  bool owns = false;        // false when a neighbouring box shares these bytes
  int box = 0;              // the Toybox line box this file serves
  bool live = false;
};
constexpr int CARD_BOXES = 4;
constexpr int CARD_BOX_PX[CARD_BOXES] = {20, 24, 32, 44};

// Two sets, because the device has two kinds of text. The UNIVERSAL face is
// the firmware's own -- menus, labels, the hub, every screen that is Toybox
// talking. The CONTENT face belongs to whatever app is open and covers what
// the owner put there: the book, the note, the card, the recipe.
//
// Keeping them apart is what lets somebody read a novel in a serif without
// their settings page changing clothes, and it is why an app can be given a
// face of its own at all. Content wins while an app has it turned on; the
// moment it is off -- which is every screen the firmware draws for itself --
// the universal face answers.
CardFace g_ui[CARD_BOXES];
CardFace g_content[CARD_BOXES];
bool g_contentOn = false;

int cardSlot(int px) {
  for (int i = 0; i < CARD_BOXES; i++)
    if (CARD_BOX_PX[i] == px) return i;
  // Anything between the named sizes takes the largest box that still fits, so
  // an odd request never silently jumps a size.
  int best = 0;
  for (int i = 0; i < CARD_BOXES; i++)
    if (CARD_BOX_PX[i] <= px) best = i;
  return best;
}

// Where the baked faces put their baseline, measured from their own glyphs
// rather than declared. Mixed lines are the point: a card font with no Thai
// draws its Latin and the baked tables draw the Thai, and the two have to sit
// on one baseline or the line visibly staggers. Measured once per face.
struct BaselineCache {
  const UiFont* f = nullptr;
  int baseline = 0;
};
BaselineCache g_baselines[8];

int bakedBaseline(const UiFont* f) {
  for (auto& c : g_baselines)
    if (c.f == f) return c.baseline;
  // The bottom row of ink in a capital H IS the baseline, for every Latin face
  // ever cut: no overshoot, no descender.
  const FontGlyph g = glyphOf(f, 'H');
  const int stride = (g.width + 7) / 8;
  int bottom = -1;
  for (int row = 0; row < f->height; row++) {
    const uint8_t* line = &f->bits[g.offset + row * stride];
    for (int col = 0; col < g.width; col++)
      if (pgm_read_byte(&line[col >> 3]) & (0x80 >> (col & 7))) {
        bottom = row;
        break;
      }
  }
  const int baseline = bottom >= 0 ? bottom + 1 : (f->height * 3) / 4;
  for (auto& c : g_baselines)
    if (!c.f) {
      c.f = f;
      c.baseline = baseline;
      break;
    }
  return baseline;
}

// The cut a run wants, and what to do when the file has not got it. Bold and
// italic both fall back to regular rather than to nothing; bold then gets the
// same double-strike the intl tables get, and italic simply reads upright,
// which is what every e-reader does with a single-cut font.
int cardCut(const cpfont::Font& f, bool bold, bool italic) {
  const uint8_t want = bold ? (italic ? cpfont::BOLD_ITALIC : cpfont::BOLD)
                            : (italic ? cpfont::ITALIC : cpfont::REGULAR);
  int i = f.find(want);
  if (i >= 0) return i;
  if (bold && italic) {
    i = f.find(cpfont::BOLD);
    if (i < 0) i = f.find(cpfont::ITALIC);
    if (i >= 0) return i;
  }
  return f.find(cpfont::REGULAR);
}

struct CardHit {
  const CardFace* face = nullptr;
  const cpfont::Style* style = nullptr;
  cpfont::Glyph glyph;
};

// The face a box would draw from, or nullptr for the baked tables. Same rule
// as cardFind: content wins while an app has its face on.
const CardFace* cardFaceAt(int px) {
  const int slot = cardSlot(px);
  const CardFace& c = (g_contentOn && g_content[slot].live) ? g_content[slot] : g_ui[slot];
  return c.live ? &c : nullptr;
}

// Where the baseline sits inside the line box. A card face states it -- the
// ascender is the distance from the top of the line to the baseline -- and the
// baked faces are measured. This is the number every glyph on the line is
// placed against, whichever set it comes from, because a line with two
// baselines in it visibly staggers.
int baselineIn(int px, const UiFont* f) {
  if (const CardFace* c = cardFaceAt(px)) {
    const int cut = c->font.find(cpfont::REGULAR);
    const cpfont::Style& st = c->font.style(cut < 0 ? 0 : cut);
    if (st.ascender > 0) return st.ascender;
  }
  return bakedBaseline(f);
}

bool cardFind(int px, bool bold, bool italic, uint32_t cp, CardHit& out) {
  const int slot = cardSlot(px);
  const CardFace& c = (g_contentOn && g_content[slot].live) ? g_content[slot] : g_ui[slot];
  if (!c.live) return false;
  const int idx = cardCut(c.font, bold, italic);
  if (idx < 0) return false;
  const cpfont::Style& st = c.font.style(idx);
  if (!c.font.glyph(st, cp, out.glyph)) return false;
  out.face = &c;
  out.style = &st;
  return true;
}

void blitCard(const CardHit& h, int x, int baselineY, uint8_t color) {
  const cpfont::Glyph& g = h.glyph;
  for (int row = 0; row < g.h; row++)
    for (int col = 0; col < g.w; col++)
      if (h.face->font.on(*h.style, g, col, row))
        epd.drawPixel(x + g.left + col, baselineY - g.top + row, color);
}

// The card glyphs one codepoint draws as: the shifted Thai form thai_shape
// picks when the face carries it, otherwise the plain codepoint. Returns how
// many (sara am on a tall consonant is two), or 0 when the face has neither
// and the baked tables answer. Called for every codepoint of a line, card or
// not, so the Thai state never stacks a mark on an earlier word's consonant.
int cardGlyphs(int px, bool bold, uint32_t cp, uint32_t next, thaishape::State& ts,
               CardHit out[2]) {
  uint32_t f[2];
  const int n = thaishape::forms(ts, cp, next, f);
  bool all = true;
  for (int i = 0; i < n && all; i++) all = cardFind(px, bold, g_italic, f[i], out[i]);
  if (all) return n;
  return cardFind(px, bold, g_italic, cp, out[0]) ? 1 : 0;
}

// Advance of one codepoint past ASCII, packs included.
int intlAdvance(int px, uint32_t cp) {
  int yAdj;
  const Hit h = intlFind(px, yAdj, cp);
  if (h.g) return pgm_read_byte(&h.g->adv);
  return (h.f->box * 3) / 5 + 4;  // the missing-glyph box
}
}  // namespace

// --- the card face, from outside ----------------------------------------------
// gfx does no file work: the card, its directories and its bus belong to the
// layer that owns them (cardfonts.h), which reads a file whole and hands the
// bytes over. Ownership passes here -- the bytes must outlive every glyph
// drawn from them, and a face replaced frees the one it replaced.
bool cardFaceSet(int px, uint8_t* blob, uint32_t len, bool content, bool owns) {
  const int slot = cardSlot(px);
  CardFace& c = (content ? g_content : g_ui)[slot];
  cpfont::Font parsed;
  if (blob && !parsed.open(blob, len)) return false;  // the old face stays put
  if (c.blob && c.owns) free(c.blob);
  c.blob = blob;
  c.owns = owns;
  c.box = CARD_BOX_PX[slot];
  if (!blob) {
    c.live = false;
    c.font = cpfont::Font();
    return true;
  }
  c.font = parsed;
  c.live = true;
  return true;
}

void cardFaceClear(bool content) {
  for (int i = 0; i < CARD_BOXES; i++) cardFaceSet(CARD_BOX_PX[i], nullptr, 0, content, false);
}

bool cardFaceLive(bool content) {
  for (const CardFace& c : (content ? g_content : g_ui))
    if (c.live) return true;
  return false;
}

int cardFaceLine(int px, bool content) {
  const CardFace& c = (content ? g_content : g_ui)[cardSlot(px)];
  return c.live ? c.font.style(0).advanceY : 0;
}

void contentFace(bool on) { g_contentOn = on; }
bool contentFaceOn() { return g_contentOn; }

void setTypeface(int n) {
  g_typeface = (n < 0 || n > 1) ? 0 : n;
  g_chosenFace = g_typeface;
#ifdef TOYBOX_HOST
  if (forcedFace() >= 0) g_typeface = forcedFace();
#endif
}
// What was asked for (the forced host sweep draws in another face).
int typeface() { return g_chosenFace; }
void setItalic(bool on) { g_italic = on; }
bool italic() { return g_italic; }

void drawChar(int x, int y, char c, int px, uint8_t color) {
  const UiFont* f = faceFor(px, false);
  blit(f, glyphOf(f, c), x, y, color);
}

int drawText(int x, int y, const char* s, int scale, uint8_t color, bool bold, int spacing) {
#ifdef TOYBOX_HOST
  {
    const int w = textWidth(s, scale, bold, spacing);
    // Against the live panel width, not the portrait constant: the pinned note
    // rotates, and text that fits an 800 px landscape is not an overflow.
    if (s[0] && (x < 0 || x + w > epd.logicalW())) noteOverflow(x, w, scale, s);
    if (s[0] && w > 0 && g_boxN < 1024) {
      TextBox& b = g_boxes[g_boxN++];
      b.x = x;
      b.y = y;
      b.w = w;
      b.h = textHeight(scale);
      snprintf(b.s, sizeof(b.s), "%s", s);
    }
  }
#endif
  const UiFont* f = faceFor(scale, bold);
  const int baseline = y + baselineIn(scale, f);
  // Where a baked glyph's BOX has to start for its own baseline to land on the
  // line's. Before this, a card face was drawn against the baked face's
  // baseline: fine while a card file was a near-enough stand-in for the box it
  // sat in, and badly wrong the moment somebody set a book in a face half
  // again as tall -- a 50 px face hung twenty pixels above its own line.
  const int yb = baseline - bakedBaseline(f);
  int cx = x;
  uint32_t prev = 0;
  thaishape::State ts;
  for (const char* p = s; *p;) {
    const uint32_t cp = uni::next(p);
    const char* q = p;
    const uint32_t nx = *q ? uni::next(q) : 0;
    CardHit card[2];
    if (const int nc = cardGlyphs(scale, bold, cp, nx, ts, card)) {
      for (int i = 0; i < nc; i++) {
        blitCard(card[i], cx, baseline, color);
        // Bold with no bold cut: the same double-strike the intl tables use.
        if (bold && card[i].style->cut != cpfont::BOLD &&
            card[i].style->cut != cpfont::BOLD_ITALIC)
          blitCard(card[i], cx + 1, baseline, color);
        const int adv = card[i].glyph.advance();
        cx += adv + (adv > 0 ? spacing : 0);
      }
      prev = cp;
      continue;
    }
    if (glyphIndex(cp) >= 0) {
      const FontGlyph g = glyphOf(f, cp);
      blit(f, g, cx, yb, color);
      cx += g.width + spacing;
      prev = cp;
      continue;
    }
    int yAdj;
    const Hit hit = intlFind(scale, yAdj, cp);
    if (!hit.g) {
      // A hollow box the size of a typical glyph: honest about the gap without
      // derailing the line.
      const int bw = intlAdvance(scale, cp) - 4;
      epd.drawRect(cx + 1, yb + 2, bw, scale - 4, color, 1);
      cx += bw + 4 + spacing;
      prev = cp;
      continue;
    }
    const IntlFace* F = hit.f;
    const IntlGlyph* g = hit.g;
    int gy = yb + yAdj;
    // Thai marks, placed by three numbers each face measured against its own
    // shaping (tools/make_fonts_script.py): a tone mark comes DOWN over a bare
    // consonant (faces that bake it high, like Loma), goes UP over an upper
    // vowel or sara am's ring (faces that bake it low, like Noto and Plex), and
    // any mark over a tall consonant (ป ฝ ฟ ฬ) moves LEFT, clear of its tail.
    const uint16_t td = F->toneDrop;
    if (uni::thaiTone(cp)) {
      const bool high = uni::thaiUpper(prev) || nx == 0x0E33;
      gy += high ? -((td >> 5) & 31) : (td & 31);
    }
    int gx = cx + (int8_t)pgm_read_byte(&g->left);
    if ((td >> 10) && thaishape::tall(ts.base) && (uni::thaiUpper(cp) || uni::thaiTone(cp)))
      gx -= td >> 10;
    const int gt = gy + (int8_t)pgm_read_byte(&g->top);
    blitIntl(F, g, gx, gt, color);
    // Bold has no second cut past ASCII (it would double the tables); a one
    // pixel double-strike is the classic fallback and reads fine at 235 DPI.
    if (bold) blitIntl(F, g, gx + 1, gt, color);
    const int adv = pgm_read_byte(&g->adv);
    cx += adv + (adv > 0 ? spacing : 0);  // marks take no advance and no tracking
    prev = cp;
  }
  return cx - x;
}

int textWidth(const char* s, int scale, bool bold, int spacing) {
  const UiFont* f = faceFor(scale, bold);
  int w = 0;
  thaishape::State ts;
  for (const char* p = s; *p;) {
    const uint32_t cp = uni::next(p);
    // Measured through the same door it will be drawn through. A width that
    // consults the baked tables while the drawing consults the card font is
    // how centred text drifts and how a page turn loses its last word.
    const char* q = p;
    const uint32_t nx = *q ? uni::next(q) : 0;
    CardHit card[2];
    if (const int nc = cardGlyphs(scale, bold, cp, nx, ts, card)) {
      for (int i = 0; i < nc; i++) {
        const int adv = card[i].glyph.advance();
        w += adv + (adv > 0 ? spacing : 0);
      }
      continue;
    }
    if (glyphIndex(cp) >= 0) {
      w += glyphOf(f, cp).width + spacing;
      continue;
    }
    const int adv = intlAdvance(scale, cp);
    w += adv + (adv > 0 ? spacing : 0);
  }
  if (w > 0) w -= spacing;
  return w < 0 ? 0 : w;
}

int textHeight(int px) {
  // A card face has its own line height, and while an app is drawing the
  // owner's words in one, that is the height its lines have to step by --
  // otherwise a 30 px face is laid out on 24 px lines and every line lands on
  // the one below it.
  //
  // Only while the content face is on. The firmware's own screens keep the
  // baked metrics they were laid out against, so choosing a face for a book
  // cannot move the buttons on a settings page.
  if (g_contentOn) {
    const int slot = cardSlot(px);
    if (g_content[slot].live) return g_content[slot].font.style(0).advanceY;
  }
  return faceFor(px, false)->height;
}

// Where a line drawn THROUGH the words belongs, measured from the top of the
// line box: a strikethrough on a done task, and anything else that has to sit
// in the middle of the letters rather than in the middle of their box.
//
// The two are the same thing only for the baked faces, whose glyphs are packed
// into their box. A card face hangs from a baseline and brings its own
// ascender and x-height, so half the line box can be well below the lowercase
// -- which is what put the strike under the words instead of through them the
// moment somebody set a note in a card font.
int textMidline(int px) {
  if (const CardFace* c = cardFaceAt(px)) {
    const int cut = c->font.find(cpfont::REGULAR);
    const cpfont::Style& st = c->font.style(cut < 0 ? 0 : cut);
    // Halfway up the lowercase, which is where a strike reads as struck. The
    // x-height is asked of the letter x itself; a face without one falls back
    // to a quarter of the ascender, which is about where an x-height lands.
    cpfont::Glyph g;
    const int xh = c->font.glyph(st, 'x', g) && g.top > 0 ? g.top : st.ascender / 2;
    return st.ascender - xh / 2;
  }
  return faceFor(px, false)->height / 2 - 1;
}

// Blank space a string leaves inside the box textWidth/textHeight report.
// Centring on that box alone parks the ink off centre -- most visibly on a
// single big letter, like the H on the coin.
void textInk(const char* s, int scale, bool bold, int spacing, int& left, int& right,
             int& top, int& bottom) {
  left = right = top = bottom = 0;
  if (!s || !s[0]) return;
  // Ink centring exists for big lone ASCII glyphs (the H on the coin). Past
  // ASCII the intl glyphs already fill their boxes, and walking their bitmaps
  // here would cost more than the pixel it would move anything.
  for (const char* p = s; *p; p++)
    if ((uint8_t)*p >= 0x80) return;
  // A card face's glyphs are positioned from a baseline rather than packed
  // into a box, so the box-relative measurement below does not describe them.
  // Reporting no slack is the honest answer: centring falls back to the box,
  // which is where it started before this refinement existed.
  {
    const int slot = cardSlot(scale);
    if ((g_contentOn && g_content[slot].live) || g_ui[slot].live) return;
  }
  const UiFont* f = faceFor(scale, bold);
  const int h = f->height;

  int inkL = 0, inkR = 0, inkT = h, inkB = -1;
  bool any = false;
  int x = 0;
  for (const char* p = s; *p;) {
    const uint32_t cp = uni::next(p);
    if (glyphIndex(cp) < 0) continue;  // intl glyphs fill their boxes anyway
    const FontGlyph g = glyphOf(f, cp);
    const int adv = g.width;
    const int stride = (adv + 7) / 8;
    int gl = adv, gr = -1, gt = h, gb = -1;
    for (int row = 0; row < h; row++) {
      const uint8_t* line = &f->bits[g.offset + row * stride];
      for (int col = 0; col < adv; col++) {
        if (!(pgm_read_byte(&line[col >> 3]) & (0x80 >> (col & 7)))) continue;
        if (col < gl) gl = col;
        if (col > gr) gr = col;
        if (row < gt) gt = row;
        if (row > gb) gb = row;
      }
    }
    if (gr >= 0) {
      if (!any || x + gl < inkL) inkL = x + gl;
      if (!any || x + gr + 1 > inkR) inkR = x + gr + 1;
      if (gt < inkT) inkT = gt;
      if (gb > inkB) inkB = gb;
      any = true;
    }
    x += adv + spacing;
  }
  if (!any) return;
  left = inkL;
  right = textWidth(s, scale, bold, spacing) - inkR;
  top = inkT;
  bottom = h - 1 - inkB;
}

void drawTextCentered(int cx, int y, const char* s, int scale, uint8_t color, bool bold,
                      int spacing) {
  int l, r, t, b;
  textInk(s, scale, bold, spacing, l, r, t, b);
  drawText(cx - textWidth(s, scale, bold, spacing) / 2 + (r - l) / 2, y, s, scale, color, bold,
           spacing);
}

// --- font packs --------------------------------------------------------------

namespace {
constexpr int MAX_PACKS = 4;
char* g_packBlobs[MAX_PACKS];
char g_packNames[MAX_PACKS][24];

uint32_t rd32(const char* p) {
  uint32_t v;
  memcpy(&v, p, 4);
  return v;
}

// Registers the faces inside one loaded blob. The blob stays allocated (or
// mapped) for the life of the process; faces point straight into it.
//   TFP1: raw bitmaps -- the packs installed by v1.x installers.
//   TFP2: raw-deflate blocks, inflated on demand like the baked faces were.
//         Flag bit 0 marks the base pack, which fills g_base by box instead
//         of taking pack slots.
bool registerPack(char* blob, size_t len) {
  if (len < 8) return false;
  const bool v2 = memcmp(blob, "TFP2", 4) == 0;
  if (!v2 && memcmp(blob, "TFP1", 4) != 0) return false;
  const uint32_t faces = rd32(blob + 4);
  const uint32_t flags = v2 && len >= 12 ? rd32(blob + 8) : 0;
  const bool base = flags & 1;
  size_t at = v2 ? 12 : 8;
  IntlFace parsed[MAX_PACK_FACES];
  if (faces == 0 || faces > MAX_PACK_FACES) return false;
  for (uint32_t i = 0; i < faces; i++) {
    const size_t head = v2 ? 20 : 16;
    if (at + head > len) return false;
    IntlFace f{};
    f.box = (uint16_t)rd32(blob + at);
    f.toneDrop = (uint16_t)rd32(blob + at + 4);
    f.count = rd32(blob + at + 8);
    const uint32_t n3 = rd32(blob + at + 12);  // TFP1: bits length; TFP2: block count
    const uint32_t zLen = v2 ? rd32(blob + at + 16) : 0;
    at += head;
    if (f.count > 0x10000) return false;
    f.cps = (const uint16_t*)(blob + at);
    at += (size_t)f.count * 2;
    at = (at + 3) & ~(size_t)3;
    f.glyphs = (const IntlGlyph*)(blob + at);
    at += (size_t)f.count * sizeof(IntlGlyph);
    if (v2) {
      if (n3 > 0x10000) return false;
      f.zBlocks = n3;
      f.zRaw = (const uint32_t*)(blob + at);
      at += ((size_t)n3 + 1) * 4;
      f.zOff = (const uint32_t*)(blob + at);
      at += ((size_t)n3 + 1) * 4;
      f.z = (const uint8_t*)(blob + at);
      at += zLen;
      if (at > len) return false;
      // Every block must fit one inflate slot, and the stream offsets must be
      // inside the blob: a pack is data from a flash partition or a card.
      for (uint32_t k = 0; k < n3; k++) {
        uint32_t r0, r1, z0, z1;
        memcpy(&r0, &f.zRaw[k], 4); memcpy(&r1, &f.zRaw[k + 1], 4);
        memcpy(&z0, &f.zOff[k], 4); memcpy(&z1, &f.zOff[k + 1], 4);
        if (r1 < r0 || r1 - r0 > INTL_ZBLOCK_MAX || z1 < z0 || z1 > zLen) return false;
      }
    } else {
      f.bits = (const uint8_t*)(blob + at);
      at += n3;
    }
    at = (at + 3) & ~(size_t)3;
    if (at > len) return false;
    parsed[i] = f;
  }
  for (uint32_t i = 0; i < faces; i++) {
    if (base) {
      for (IntlFace& slot : g_base)
        if (slot.box == parsed[i].box) slot = parsed[i];
    } else {
      if (g_packFaceCount >= MAX_PACK_FACES) return false;
      g_packFaces[g_packFaceCount++] = parsed[i];
    }
  }
  return true;
}
}  // namespace

namespace {
int g_loadedFaces = 0;
}
int loadedFaceCount() { return g_loadedFaces; }

int loadFontPacks() {
#ifndef TOYBOX_HOST
  // Raw pack partitions, written directly by the web installer. Memory-mapped,
  // so a pack costs no RAM at all -- the glyph tables read from flash exactly
  // like the baked ones. An empty partition is all 0xFF and fails the magic
  // check, which is the whole "is it installed" protocol.
  static bool partitionsDone = false;
  if (!partitionsDone) {
    partitionsDone = true;
    const char* parts[4] = {"base_font", "zh_font", "ko_font", "ja_font"};
    for (int i = 0; i < 4; i++) {
      const esp_partition_t* p =
          esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, parts[i]);
      if (!p) continue;
      const void* mapped = nullptr;
      esp_partition_mmap_handle_t h;
      if (esp_partition_mmap(p, 0, p->size, ESP_PARTITION_MMAP_DATA, &mapped, &h) != ESP_OK)
        continue;
      // The handle is deliberately kept for the life of the firmware.
      if (!registerPack((char*)mapped, p->size)) esp_partition_munmap(h);
    }
  }
#endif
  char names[MAX_PACKS][24];
  const int n = tfs::list("/fonts", ".tfp", &names[0][0], sizeof(names[0]), MAX_PACKS, 23);
  for (int i = 0; i < n; i++) {
    bool have = false;
    for (int j = 0; j < MAX_PACKS; j++)
      if (g_packBlobs[j] && strcmp(g_packNames[j], names[i]) == 0) have = true;
    if (have) continue;
    int slot = -1;
    for (int j = 0; j < MAX_PACKS; j++)
      if (!g_packBlobs[j]) { slot = j; break; }
    if (slot < 0) break;

    char path[48];
    snprintf(path, sizeof(path), "/fonts/%s.tfp", names[i]);
    size_t len = 0;
    char* blob = tfs::readAlloc(path, len);
    if (!blob) continue;
    const int before = g_packFaceCount;
    if (registerPack(blob, len)) {
      g_packBlobs[slot] = blob;
      snprintf(g_packNames[slot], sizeof(g_packNames[slot]), "%s", names[i]);
    } else {
      g_packFaceCount = before;  // half-registered faces would point into freed memory
      free(blob);
    }
  }
  g_loadedFaces = g_packFaceCount;
  return g_packFaceCount;
}

void drawButton(int x, int y, int w, int h, const char* label, int scale, bool filled) {
  int l, r, t, b;
  textInk(label, scale, filled, 0, l, r, t, b);
  const int ty = y + (h - textHeight(scale)) / 2 + (b - t) / 2;
  if (filled) {
    epd.fillRect(x, y, w, h, 0);
    drawTextCentered(x + w / 2, ty, label, scale, 1, true);
  } else {
    epd.drawRect(x, y, w, h, 0, 2);
    drawTextCentered(x + w / 2, ty, label, scale, 0, false);
  }
}

}  // namespace gfx
