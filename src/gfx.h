// Text + widget drawing on top of the Epd framebuffer.
#pragma once
#include <Arduino.h>

#include "epd.h"

namespace gfx {

// Draw a single char at (x, y), scale = pixel multiplier. Color 0=black 1=white.
void drawChar(int x, int y, char c, int scale, uint8_t color);

// Draw a string; returns width in pixels. spacing: extra px between chars.
int drawText(int x, int y, const char* s, int scale, uint8_t color, bool bold = false,
             int spacing = 0);
int textWidth(const char* s, int scale, bool bold = false, int spacing = 0);

// The typeface the Latin tables answer with: 0 = Noto Sans (the default),
// 1 = Prompt (was IBM Plex Sans; Literata left in d24). Set from the slot that is drawing (the
// device's for firmware screens, an app's for its own words) and put back.
void setTypeface(int n);
int typeface();

// Italic, on the same terms: on for one run, off again. Ignored where bold is
// also asked for -- there is no bold-italic face -- and by the font packs,
// whose scripts have no italic to speak of.
void setItalic(bool on);
bool italic();
int textHeight(int scale);
// Where a line drawn through the words belongs, from the top of the line box.
// Not the middle of the box: a card face hangs from its own baseline, and half
// its line box can sit well below the lowercase.
int textMidline(int scale);

// Blank space left inside that width and height by the glyphs themselves, so
// callers can centre on the ink rather than on the box.
void textInk(const char* s, int scale, bool bold, int spacing, int& left, int& right,
             int& top, int& bottom);

// Centered helpers
void drawTextCentered(int cx, int y, const char* s, int scale, uint8_t color,
                      bool bold = false, int spacing = 0);

// A tappable rounded-ish button: filled or outlined, with centered label.
void drawButton(int x, int y, int w, int h, const char* label, int scale, bool filled);

// A reading face off the SD card, in CrossInk's .cpfont format: one file per
// line box (18 / 24 / 32 / 44), whichever of a family's sizes lands closest.
// `blob` must be a live allocation this takes ownership of, and nullptr clears
// that box. False means the bytes were not a font this can read, and whatever
// was there before is left alone.
//
// A card face answers before the baked tables for every codepoint it carries,
// and falls through for the ones it does not -- which is what keeps Thai
// drawing under a Latin-only font.
// There are two sets. The UNIVERSAL face is the firmware's own -- menus,
// labels, the hub, every screen that is Toybox talking. The CONTENT face
// belongs to whatever app is open and covers what the owner put there: the
// book, the note, the card, the recipe. `content` picks which set is meant.
//
// `owns` is false when a neighbouring box shares the same bytes, which happens
// whenever one file is the best answer for two boxes. Exactly one box frees
// them.
bool cardFaceSet(int px, uint8_t* blob, uint32_t len, bool content, bool owns);
void cardFaceClear(bool content);
bool cardFaceLive(bool content);
// The line box the loaded file was cut for, or 0. The chooser uses it to pick
// which of a family's sizes belongs in which box.
int cardFaceLine(int px, bool content);

// An app turns the content face on around the owner's words and off again.
// Off is the default and the state every firmware screen draws in.
void contentFace(bool on);
bool contentFaceOn();

// Loads every *.tfp font pack under /fonts into PSRAM and registers its faces
// behind the baked tables (full Chinese / Korean / Japanese coverage; see
// tools/make_font_pack.py). Safe to call again after an install; packs already
// loaded are kept. Returns how many faces are live.
int loadFontPacks();
// How many faces the last call found, for the service screen to report without
// mapping the partitions a second time.
int loadedFaceCount();

#ifdef TOYBOX_HOST
// Host-only text-overflow log, drained by the preview harness.
struct Overflow {
  char text[64];
  int x, width, scale;
};
extern Overflow g_overflow[64];
extern int g_overflowCount;
extern const char* g_overflowScreen;
extern char g_overflowScreens[64][40];
// Host-only layout audit (30 Nov): every string drawn since the frame was
// cleared or faded, so the harness can find two strings drawn over each other.
struct TextBox {
  int x, y, w, h;
  char s[48];
};
extern TextBox g_boxes[1024];
extern int g_boxN;
inline void boxReset() { g_boxN = 0; }
// A filled rectangle hides what it covers: those strings are no longer on show.
void boxCover(int x, int y, int w, int h);
#endif

}  // namespace gfx
