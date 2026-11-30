// Shared UI seam for the utility apps (coin / dice / timer / random / picker).
//
// Everything device-specific lives behind ToolsCanvas / ToolsHost, so a tool
// app never includes a display header. The host is ESP32-Arduino, so
// Preferences, millis() and esp_random() are used directly.
//
// This seam was built so the apps could also compile into the CrossPoint
// Reader. That is no longer a goal (owner's decision, 19 August 2026) and no
// second firmware is being maintained -- but the seam stays, because the
// preview harness is the other host: every screen in this file is rendered on
// a PC through a ToolsCanvas that writes .pgm files, which is how a layout bug
// is caught before it reaches glass. (Card compatibility with CrossPoint ended
// in v2 too: positions live in each book's folder -- docs/PORTING.md.)
#pragma once
#include <Arduino.h>
#include <Preferences.h>

#include "ota_core.h"
#include "unicode.h"

// Text size buckets. Each host maps these onto whatever fonts it has.
enum TSize : uint8_t { TS_SMALL = 0, TS_MED = 1, TS_LARGE = 2, TS_HUGE = 3 };

// The smallest size a string is still readable at, given its script.
//
// Thai never sits at the smallest size: in an 18 px box its two storeys of
// marks above the letters and one below leave the letters themselves too
// small to read. Above that it stays where it was asked to be. (Up to v1.4 it
// went a step up at every size, because Loma, the Thai face then, drew a good
// deal smaller than the DejaVu beside it. The v2 faces are drawn as pairs --
// Noto Sans with Noto Sans Thai Looped, Prompt with its own Thai -- and a
// step up made the Thai the bigger of the two.)
//
// Han and hangul fill their box the way Latin does, so they only need the box
// not to be tiny -- which, since the scale moved up, TS_SMALL no longer is.
inline TSize scriptFloor(const char* s, TSize sz) {
  if (sz != TS_SMALL || !s) return sz;
  for (const char* p = s; *p;) {
    if (uni::thai(uni::next(p))) return TS_MED;
  }
  return sz;
}

#ifdef TOYBOX_HOST
// Host-only: told about every string textClipped had to shorten.
inline void (*g_clipHook)(const char* s, int maxW) = nullptr;
#endif

class ToolsCanvas {
 public:
  virtual ~ToolsCanvas() = default;

  virtual int width() const = 0;
  virtual int height() const = 0;

  virtual void clear() = 0;
  virtual void fillRect(int x, int y, int w, int h, bool black) = 0;
  virtual void drawRect(int x, int y, int w, int h, int thickness, bool black) = 0;
  virtual void drawLine(int x0, int y0, int x1, int y1, int thickness, bool black) = 0;
  virtual void fillCircle(int cx, int cy, int r, bool black) = 0;
  virtual void drawCircle(int cx, int cy, int r, int thickness, bool black) = 0;

  // A one-bit picture's ink, from the top-left corner: `w` x `h`, rows of
  // w/8 bytes, MSB first, 1 = white. Black pixels are drawn; white ones leave
  // the canvas as it was. The default goes pixel by pixel; the device writes
  // the framebuffer directly, which is what makes a cover, a picture page or
  // a lock-screen picture cost a few milliseconds instead of two hundred.
  // d61 (owner): the kit's fade behind a popup -- three quarters of the ink
  // taken off whatever is drawn so far, so the page stays a faint shape and
  // does not compete with the popup. The device does it on the framebuffer.
  virtual void fade() {}

  virtual void inkBits(const uint8_t* bits, int w, int h) {
    const int stride = w / 8;
    for (int y = 0; y < h; y++) {
      const uint8_t* row = bits + (size_t)y * stride;
      for (int xb = 0; xb < stride; xb++) {
        const uint8_t v = row[xb];
        if (v == 0xFF) continue;
        for (int k = 0; k < 8; k++)
          if (!(v & (0x80 >> k))) fillRect(xb * 8 + k, y, 1, 1, true);
      }
    }
  }

  // `ital` is the EPUB reader's alone: it is the only screen with a style run
  // inside a line. Measured and drawn through the same argument on purpose --
  // an italic is narrower than its roman, and a line measured in one face and
  // drawn in another runs off the edge of the panel.
  virtual void text(int x, int y, const char* s, TSize sz, bool black, bool bold = false,
                    bool ital = false) = 0;
  virtual int textWidth(const char* s, TSize sz, bool bold = false, bool ital = false) const = 0;
  virtual int textHeight(TSize sz) const = 0;
  // Where a line drawn THROUGH the words belongs, from the top of the line
  // box -- a strikethrough on a done task. Half the box is only the right
  // answer for a face whose glyphs are packed into it; one that hangs from a
  // baseline needs asking.
  virtual int textMidline(TSize sz) const { return textHeight(sz) / 2 - 1; }

  // Blank space the glyphs leave inside textWidth/textHeight. A bitmap font
  // carries its advance as padding inside the cell -- usually all of it on one
  // side -- so centring on the reported box leaves the ink visibly off centre
  // at large sizes. A host that does not care can leave this at zero.
  virtual void textPad(const char* s, TSize sz, int& left, int& right, int& top,
                       int& bottom) const {
    (void)s;
    (void)sz;
    left = right = top = bottom = 0;
  }

  // --- convenience built on the primitives above ---------------------------
  void textCentered(int cx, int y, const char* s, TSize sz, bool black, bool bold = false) {
    int l, r, t, b;
    textPad(s, sz, l, r, t, b);
    text(cx - textWidth(s, sz, bold) / 2 + (r - l) / 2, y, s, sz, black, bold);
  }
  void textInBox(int x, int y, int w, int h, const char* s, TSize sz, bool black,
                 bool bold = false) {
    int l, r, t, b;
    textPad(s, sz, l, r, t, b);
    textCentered(x + w / 2, y + (h - textHeight(sz)) / 2 + (b - t) / 2, s, sz, black, bold);
  }
  // Filled = black background + white label (primary action).
  // A button is a hairline and a word. The border used to be two pixels, and
  // two pixels on a 235 DPI panel is a heavy black frame around everything --
  // eight of them on a screen and the screen is a grid of boxes rather than a
  // page with things on it. The hub never drew a box in its life and reads as
  // the calmest screen in the firmware; this brings the rest closer to it.
  //
  // `filled` stays for the one action on a screen that is THE action, and it
  // is worth using rarely: on e-paper a filled slab is the loudest mark
  // available and it flashes on every partial refresh.
  void button(int x, int y, int w, int h, const char* label, bool filled,
              TSize sz = TS_MED) {
    if (filled) {
      fillRect(x, y, w, h, true);
      textInBox(x, y, w, h, label, sz, false, true);
    } else {
      fillRect(x, y, w, h, false);
      drawRect(x, y, w, h, 1, true);
      textInBox(x, y, w, h, label, sz, true, false);
    }
  }
  // A row in a list of choices: the label, left-aligned, and a hairline under
  // it. No box. This is the hub's language -- dividers between things rather
  // than frames around them -- and it is what a stack of seven of these should
  // look like on a page that is mostly white.
  //
  // `armed` is for a row that is one tap from doing something irreversible: it
  // gets a hairline all the way round instead of a fill, because a black slab
  // on e-paper is a shout and this only needs to be a raised eyebrow.
  void listRow(int x, int y, int w, int h, const char* label, bool rule = true,
               bool armed = false, TSize sz = TS_MED) {
    if (armed) drawRect(x, y, w, h, 1, true);
    textClipped(x + 12, y + (h - textHeight(sz)) / 2, w - 24, label, sz, true, armed);
    if (rule && !armed) fillRect(x, y + h - 1, w, 1, true);
  }

  // Draws as much of `s` as fits in maxW, ending in "..." when it had to stop.
  //
  // Steps by codepoint, so a clipped Thai or CJK title never ends halfway
  // through a character -- and the ellipsis is three dots rather than U+2026,
  // because the generated faces do not all carry that glyph and a missing one
  // would be worse than no ellipsis at all.
  void textClipped(int x, int y, int maxW, const char* s, TSize sz, bool black,
                   bool bold = false) {
    if (maxW <= 0 || !s || !*s) return;
    if (textWidth(s, sz, bold) <= maxW) {
      text(x, y, s, sz, black, bold);
      return;
    }
#ifdef TOYBOX_HOST
    if (g_clipHook) g_clipHook(s, maxW);  // the harness lists every cut string
#endif
    const int dots = textWidth("...", sz, bold);
    char buf[192];
    int n = 0;
    for (const char* p = s; *p;) {
      const char* q = p;
      uni::next(q);
      const int add = (int)(q - p);
      if (n + add > (int)sizeof(buf) - 4) break;
      memcpy(buf + n, p, (size_t)add);
      buf[n + add] = 0;
      if (textWidth(buf, sz, bold) + dots > maxW) break;
      n += add;
      p = q;
    }
    buf[n] = 0;
    memcpy(buf + n, "...", 4);
    text(x, y, buf, sz, black, bold);
  }

  // One glyph, for grids that place characters themselves.
  void textChar(int x, int y, char ch, TSize sz, bool black, bool bold = false) {
    const char s[2] = {ch, 0};
    text(x, y, s, sz, black, bold);
  }

  // Letter-spaced text, for the few titles that want air between the glyphs.
  // Built on text() one character at a time rather than on a spacing argument,
  // so a host whose text engine has no notion of tracking still gets it right.
  // Steps by codepoint, and a combining mark travels with its base -- a Thai
  // deck name in the top bar must not have its tone marks spaced away.
  int textTrackedWidth(const char* s, TSize sz, bool bold, int spacing) const {
    int w = 0;
    char one[16];
    for (const char* p = s; *p;) {
      w += textWidth(cluster(p, one), sz, bold) + spacing;
    }
    return w > 0 ? w - spacing : 0;
  }
  void textTracked(int x, int y, const char* s, TSize sz, bool black, bool bold, int spacing) {
    char one[16];
    for (const char* p = s; *p;) {
      const char* c = cluster(p, one);
      text(x, y, c, sz, black, bold);
      x += textWidth(c, sz, bold) + spacing;
    }
  }
  void textTrackedCentered(int cx, int y, const char* s, TSize sz, bool black, bool bold,
                           int spacing) {
    int l, r, t, b;
    textPad(s, sz, l, r, t, b);
    textTracked(cx - textTrackedWidth(s, sz, bold, spacing) / 2 + (r - l) / 2, y, s, sz, black,
                bold, spacing);
  }

  // Small square stepper button ("-" / "+").
  void stepper(int x, int y, int size, const char* label, bool enabled) {
    drawRect(x, y, size, size, enabled ? 2 : 1, true);
    textInBox(x, y, size, size, label, TS_LARGE, true, enabled);
  }

 private:
  // Copies the next base character plus any combining marks riding it into
  // `out`, advances p, and returns out. 16 bytes holds a base and three marks.
  static const char* cluster(const char*& p, char out[16]) {
    int n = 0;
    const char* start = p;
    uni::next(p);
    while (*p) {
      const char* q = p;
      if (!uni::thaiMark(uni::next(q))) break;
      p = q;
    }
    while (start < p && n < 15) out[n++] = *start++;
    out[n] = 0;
    return out;
  }
};

// The two buttons down the side of the device, named for what is written on
// them rather than for what any one app does with them.
// Ok is the power button's short press. It reaches an app only as an offer,
// same as the other two: an app that ignores it leaves it meaning nothing.
enum class SideBtn : uint8_t { Up, Down, Ok };

// Everything a tool app needs from the firmware it is embedded in.
class ToolsHost {
 public:
  virtual ~ToolsHost() = default;
  // Updates over Wi-Fi (ota_core.h). nullptr on a port, or a partition table,
  // without them: the settings page then shows the version and nothing to press.
  virtual ota::Device* otaDevice() { return nullptr; }
  virtual ToolsCanvas& canvas() = 0;
  virtual Preferences& prefs() = 0;
  // Re-render the active tool and push it to the panel. full=true forces an
  // absolute refresh (slower, clears ghosting) — use on screen changes.
  virtual void refresh(bool full = false) = 0;
  // A page turn's refresh: partial, so it costs 0.3 s instead of 1.7 s, with
  // the host promoting itself to a full clean every so often because ghosting
  // accumulates. Use this for anything cosmetic and frequent -- turning a
  // page, paging a list, moving through the panel. Use refresh(true) when the
  // panel MUST be clean: after the SD bus was released (the controller was
  // re-initialised), after a grey page, and on the way out of a book.
  //
  // `cleanEvery` is how many of these the caller wants between full refreshes;
  // 1 means every one of them, which is a full refresh and the honest way to
  // say "best quality" without a second entry point.
  //
  // The default is a plain partial, which is what a host with no ghosting
  // policy of its own should do.
  virtual void refreshFast(int cleanEvery) {
    if (cleanEvery <= 1) {
      refresh(true);
      return;
    }
    refresh(false);
  }
  // A screen change that is only cosmetically different: text on white
  // replacing text on white. Partial (0.3 s), promoted to a full clean every
  // eighth time by the host's shared counter, so ghosting stays bounded
  // without every list tap costing 1.7 s. NOT for: anything after the SD bus
  // was released, rotation changes, QR codes (a ghost line can break a
  // scan), grey pages, or ink over a photo wallpaper -- those use
  // refresh(true).
  void refreshUi() { refreshFast(8); }
  // Knock back what is on the panel, in place, so a banner can sit over it
  // (v2). A host without a readable framebuffer leaves it as it is.
  virtual void fadeBehind() {}
  // Push what is in the framebuffer as it stands, without re-rendering the
  // screen underneath -- for a banner laid over the last frame.
  virtual void showAsIs() {}
  virtual void beep(uint8_t kind) = 0;  // 0 tap, 1 confirm, 2 reject, 3 alarm, 4 focus chime, 5 slow focus chime
  // Timing, for finding out where a page turn's time goes before guessing.
  // A monotonic millisecond clock and one line to the serial console; the
  // defaults do nothing, so a host without a console pays nothing.
  virtual uint32_t nowMs() { return 0; }
  virtual void perfLog(const char* line) { (void)line; }
  virtual void goHub() = 0;
  // Opens the notes tool straight into its pairing screen, where the phone's
  // page carries the picture uploader. The settings screen uses this for the
  // lock screen picture rather than growing a second web server: the browser
  // has to do the cropping and dithering either way, and one pairing screen is
  // easier to keep honest than two. A host with no notes tool leaves this be.
  // Turn the whole canvas a quarter at a time, 0..3, the way the sleeping note
  // turns when the device is. An app that asks for this gets a canvas whose
  // width and height have swapped, and taps arrive in the same rotated space,
  // so a screen laid out against width()/height() keeps working. A host with a
  // fixed screen ignores it and reports 0.
  virtual void setCanvasRotation(int r) { (void)r; }
  virtual int canvasRotation() const { return 0; }
  // Reading typefaces, for the EPUB reader: how many families the host's
  // Latin tables carry (1 = just the UI face, no choice to offer) and which
  // one text draws with right now. The reader sets it around its own pages
  // and puts it back; a host with one face ignores both.
  virtual int typefaceCount() const { return 1; }
  // What to call each built-in face on a screen where they are listed beside
  // the card's families. A host with one face never has to answer.
  virtual const char* typefaceName(int n) const {
    (void)n;
    return "Built-in";
  }
  virtual int typeface() const { return 0; }
  virtual void setTypeface(int n) { (void)n; }
  // Which way up the device is being HELD, from the accelerometer, in the same
  // 0..3 space as canvasRotation. -1 means there is no way to know -- no IMU
  // on the board, or a host with no board at all -- and callers fall back to
  // asking with a button.
  virtual int deviceOrientation() { return -1; }
  // C5 (Level, Climate): the raw sensors. Accelerometer counts on three axes
  // at +/-2 g (16384 = 1 g), the SHT40's temperature (tenths of a degree C)
  // and humidity (%), the battery's own temperature. False when a chip did
  // not answer.
  virtual bool accel3(int& x, int& y, int& z) {
    (void)x, (void)y, (void)z;
    return false;
  }
  virtual bool climate(int& tDeciC, int& rh) {
    (void)tDeciC, (void)rh;
    return false;
  }
  virtual bool batteryTemp(int& deciC) {
    (void)deciC;
    return false;
  }
  // `corner` is a short string for the bar's right end -- the clock, so far,
  // and only on screens that are redrawn often enough for one to be true. It
  // shares the corner with the "?", which wins: a screen with rules keeps its
  // mark, because that corner is where people have learned to look for it.
  virtual void topBar(const char* title, bool withHelp = false, const char* backLabel = "HUB",
                      const char* corner = nullptr) = 0;
  // A tool with no rules card leaves this false and no "?" is drawn.
  virtual bool isHelpTap(int x, int y) const { return false; }
  virtual bool isBackTap(int x, int y) const = 0;
  // Is there anything above Toybox to go back to? The standalone firmware is
  // the whole device and answers no, so its hub is the root. Inside the reader
  // the hub is one activity deep, and the way out belongs in the same corner
  // every app already puts its back button.
  virtual bool canExit() const { return false; }
  virtual void exit() {}

  // Battery, as a percentage, or -1 when the host has no gauge (or none
  // answered on the bus). The hub is the only screen that shows it; every
  // other screen would rather spend the pixels on its own content.
  virtual int batteryPercent() const { return -1; }
  virtual bool charging() const { return false; }
  // C6 battery care: stop charging at 80 % while awake. On by default.
  virtual bool batteryCare() const { return false; }
  virtual void setBatteryCare(bool on) { (void)on; }
  // C6 charging dashboard on plug-in. On by default.
  virtual bool chargeDash() const { return false; }
  virtual void setChargeDash(bool on) { (void)on; }
  // Its picture beside the weather: 0 none, 1 home wallpaper, 2 lock-screen
  // picture, 3 recent book cover.
  virtual int chargePic() const { return 0; }
  virtual void setChargePic(int p) { (void)p; }
  // A rule around that picture. On by default.
  virtual bool chargePicBorder() const { return true; }
  virtual void setChargePicBorder(bool on) { (void)on; }

  // Whether the device beeps at all. It belongs to the host: the reader has its
  // own idea about sound, and the standalone firmware keeps it in its own NVS.
  virtual bool soundOn() const { return true; }
  virtual void setSoundOn(bool on) { (void)on; }
  // How loud, 0 = silent up to 3 = as loud as the hardware goes. A host that
  // only has a switch answers through the switch and loses nothing: the
  // settings screen offers whatever range it is given.
  virtual int soundLevel() const { return soundOn() ? 3 : 0; }
  virtual void setSoundLevel(int lv) { setSoundOn(lv > 0); }
  virtual int soundLevels() const { return 2; }

  // The wall clock, for the hub's corner. False when there is no RTC or it has
  // never been set -- the hub then simply draws no time, which is honest.
  virtual bool clockHHMM(int& hour, int& minute) const {
    (void)hour;
    (void)minute;
    return false;
  }
  // The date under home's clock. Same rule: false draws nothing.
  virtual bool clockDate(int& year, int& month, int& day) const {
    (void)year;
    (void)month;
    (void)day;
    return false;
  }

  // Font families on the SD card: CrossInk's .cpfont families, which this
  // firmware reads and draws from. -1 means no card answered, which is a
  // different thing from a card with no fonts on it.
  //
  // Core asks; the firmware owns the card, the bus and the memory the fonts
  // live in. Same seam as the wallpapers below.
  static constexpr int FONT_FAMILY_LEN = 32;
  virtual int fontFamilies(char names[][FONT_FAMILY_LEN], int max) {
    (void)names;
    (void)max;
    return -1;
  }

  // Five faces can be chosen: the one the firmware talks in, and one for each
  // app that shows the owner's own words. An app's face covers the book, the
  // note, the card, the recipe -- never the menus around them, which stay in
  // the device's face so that leaving an app never leaves the firmware
  // wearing its clothes.
  //
  // Anything not chosen is the built-in Noto Sans, which is also what every
  // face falls back to per character: the card packs are Latin, Cyrillic and
  // punctuation, so Thai and CJK come off the baked tables underneath
  // whatever is on top.
  enum FontSlot : uint8_t {
    FONT_DEVICE = 0,
    FONT_READER,
    FONT_NOTES,
    FONT_CARDS,
    FONT_RECIPES,
    FONT_SLOTS
  };
  virtual const char* fontFor(int slot) const {
    (void)slot;
    return "";
  }
  // "" puts the built-in face back. False means the card could not give it,
  // and whatever was working a moment ago is left alone.
  virtual bool fontSet(int slot, const char* family) {
    (void)slot;
    (void)family;
    return false;
  }
  // The shell calls these as an app opens and closes: load that app's face,
  // then let it go. Only one app's face is resident at a time -- they are
  // megabytes, and the app that opens next wants its own.
  // A face is named, not numbered: "" is the first built-in, another built-in
  // by its own name, and anything else is a family on the card. One vocabulary
  // for both, because to the person choosing there is no difference -- they
  // are picking what the words look like.
  virtual bool fontEnter(int slot) {
    (void)slot;
    return false;
  }
  virtual void fontLeave() {}
  // An app turns its face on around the owner's words and off again. Off is
  // the default and the state every screen the firmware draws for itself is
  // in.
  virtual void fontContent(bool on) { (void)on; }
  // Draw in built-in face n until fontContent(false) puts the device's face
  // back: the font page shows each built-in in itself.
  virtual void typefaceDraw(int n) { (void)n; }

  // The sizes the open app's card family ships, for an app that lets somebody
  // choose one -- a family is cut at eight or ten sizes and the firmware's own
  // four boxes only reach three of them, so a reader set in a card face was
  // choosing between "normal", "large" and "largest" out of ten real sizes.
  //
  // 0 when the app's face is a built-in, or when the family offers no choice
  // worth making: then the app keeps its own sizes, which is what it did
  // before any of this existed. Only meaningful between fontEnter and
  // fontLeave -- one family is resident at a time and these describe it.
  virtual int faceSizeCount() { return 0; }
  // The line each size draws on, in pixels, and the number its file is named
  // for -- their points at 150 DPI, which is what somebody who put the file on
  // the card knows it by. 0 when the name carried no number.
  virtual int faceSizeLine(int i) {
    (void)i;
    return 0;
  }
  virtual int faceSizePt(int i) {
    (void)i;
    return 0;
  }
  // Which one the app's words are set in, or -1 when there is no telling.
  virtual int faceSize() { return -1; }
  // Choose one. Reads the family again, so it costs what opening the app
  // costs; false leaves the face that was working alone.
  virtual bool faceSizeSet(int i) {
    (void)i;
    return false;
  }

  // Wallpapers on the SD card, for the settings page. Fills names (bare file
  // names, NUL-terminated, truncated to fit) and returns how many were found;
  // -1 means no card answered. A host with no card slot keeps the default and
  // the settings row explains itself.
  static constexpr int SD_NAME_LEN = 40;
  virtual int sdWallpapers(char names[][SD_NAME_LEN], int max) {
    (void)names;
    (void)max;
    return -1;
  }
  // Copy the named wallpaper from the card into the device, so it survives the
  // card being removed. True when the file arrived whole and valid.
  virtual bool sdWallpaperTake(const char* name) {
    (void)name;
    return false;
  }
  // The same copy, into the lock screen's picture instead. One list feeds both
  // -- a .tbi is a .tbi -- so only the destination differs.
  virtual bool sdLockTake(const char* name) {
    (void)name;
    return false;
  }
  // d30: a w x h 1-bit miniature of a card picture for the wallpaper grid
  // (rows MSB first, a set bit black). False when it could not be read.
  virtual bool sdPictureThumb(const char* name, uint8_t* out, int w, int h) {
    (void)name;
    (void)out;
    (void)w;
    (void)h;
    return false;
  }

  // Recipe files on the SD card: bare names of the .json files in /recipes
  // (schema.org Recipe JSON-LD, saved from a website). -1 when no card
  // answered. Read one back with sdReadWhole("/recipes/<name>").
  static constexpr int RECIPE_NAME_LEN = 64;
  virtual int sdRecipes(char names[][RECIPE_NAME_LEN], int max) {
    (void)names;
    (void)max;
    return -1;
  }

  // Text files a person typed and dropped in a folder on the card: notes as
  // .md or .txt in /notes, decks as .tsv, .csv or .txt in /decks. -1 when no
  // card answered, 0 when the folder holds nothing of the kind. Read one back
  // with sdReadWhole("<dir>/<name>").
  //
  // One call for both apps rather than two named ones, because the difference
  // between a note and a deck is the folder it was put in, not anything this
  // layer can see. A host without a card slot keeps the default and the two
  // import screens say the card is not there.
  virtual int sdTextFiles(const char* dir, char names[][RECIPE_NAME_LEN], int max) {
    (void)dir;
    (void)names;
    (void)max;
    return -1;
  }

  // A cover the owner put beside the book as a plain .bmp --
  // "<stem>.cover.bmp" -- parsed and filed as this book's cover art. The
  // one-format story: everything a person makes for this device is a BMP.
  // Used when no cover exists yet; a .cover.tbi (the legacy prepared form)
  // still wins because it carries its own freshness check.
  virtual bool coverFromBmp(const char* file) {
    (void)file;
    return false;
  }

  // A series folder under /books, and how many books of one kind it holds,
  // so the shelf never offers a door onto an empty room.
  struct ShelfFolder {
    char name[64];
    uint16_t count = 0;
  };
  // `ext` is ".epub", lowercase with the dot.
  virtual int shelfFolders(ShelfFolder* out, int max, const char* ext) {
    (void)out;
    (void)max;
    (void)ext;
    return 0;  // a host with no folders simply has a flat shelf
  }
  // What the allocator has, so a message about memory can say how much was
  // wanted and how much there was. A number in a failure is the difference
  // between a report somebody can act on and one more round trip. Zero from a
  // host that cannot tell.
  virtual uint32_t heapFree() const { return 0; }
  virtual uint32_t heapLargest() const { return 0; }

  // Show a 2-bit page in true four-level grey, bypassing the canvas: grey is
  // a hardware waveform, not a drawing primitive. False means the host cannot
  // (guest hosts, the preview harness), and the reader dithers the page down
  // to 1-bit instead -- readable everywhere, grey where the glass allows it.
  virtual bool bookShowGrey(const uint8_t* packed2bpp) {
    (void)packed2bpp;
    return false;
  }

  // EPUBs. The same session shape as .tbk books -- an open EPUB holds the SD
  // bus until epubClose(), which re-initialises the panel -- but the host
  // only moves bytes; the parsing lives in epubc (tools/epub/epubcore.h).
  // file is the ABSOLUTE card path, because CrossPoint hashes that exact
  // string to find its progress directory.
  // A chapter name, cut to something a shelf row can hold: at 18 px the row
  // has about 40 characters before it needs clipping anyway, and 32 books of
  // this field is a kilobyte of RAM that has to come from somewhere.
  static constexpr int PLACE_LEN = 40;

  struct EpubInfo {
    char file[128];  // absolute card path; real release filenames run long
    char title[61];  // 60 characters (owner, 27 Nov; was 40)
    bool cont = false;  // a reading position already exists on the card
    bool synced = false;  // its position has synced with Readest at least once
    // Where that position is, in the book's own words: the name of the chapter
    // as its contents row spells it, out of the sidecar the reader writes when
    // it closes a book. Empty means no sidecar, and the shelf says nothing --
    // see sdcard.h for why a number could not be used instead.
    char place[PLACE_LEN + 1] = {};
    uint16_t page = 0;       // 1-based page within that chapter
    uint16_t pageCount = 0;  // 0 when unknown
  };
  virtual int epubList(EpubInfo* out, int max, const char* dir) {
    (void)out;
    (void)max;
    (void)dir;
    return -1;
  }
  virtual bool epubOpen(const char* path) {
    (void)path;
    return false;
  }
  virtual int epubRead(uint32_t pos, void* dst, uint32_t n) {
    (void)pos;
    (void)dst;
    (void)n;
    return -1;
  }
  virtual uint32_t epubSize() { return 0; }
  virtual void epubClose() {}
  // Small files the reader keeps about a book (its position, its chapter
  // note, bookmarks). Only valid while an EPUB session holds the bus.
  virtual int sdReadFile(const char* path, void* dst, int max) {
    (void)path;
    (void)dst;
    (void)max;
    return -1;
  }
  virtual bool sdWriteFileAtomic(const char* path, const void* data, int n) {
    (void)path;
    (void)data;
    (void)n;
    return false;
  }

  // Managing the card from a phone. A session claims the SD bus and holds it
  // across a burst of activity, so nothing may repaint the panel between
  // sdMgrOpen() and sdMgrClose() -- and the paint after the close must be a
  // full one, because closing re-initialises the controller.
  struct SdFile {
    char path[128];
    uint32_t size = 0;
  };
  // A shelf session: the card held powered while a list of books is on
  // screen, so moving between folders costs a partial refresh rather than the
  // full one that follows every release. Opened when a reader's list appears
  // and closed when it leaves; a book opened from that list borrows the same
  // session rather than claiming another.
  virtual bool sdBrowseOpen() { return false; }
  virtual void sdBrowseClose() {}

  virtual bool sdMgrOpen() { return false; }
  virtual void sdMgrClose() {}
  virtual int sdMgrList(SdFile* out, int max) {
    (void)out;
    (void)max;
    return -1;
  }
  // d52: one folder ("/books", "/" for the root), and how many files it has.
  virtual int sdMgrListIn(const char* dir, SdFile* out, int max) {
    (void)dir;
    (void)out;
    (void)max;
    return -1;
  }
  virtual int sdMgrCount(const char* dir) {
    (void)dir;
    return -1;
  }
  virtual bool sdMgrDelete(const char* path) {
    (void)path;
    return false;
  }
  virtual bool sdMgrRename(const char* path, const char* bareName) {
    (void)path;
    (void)bareName;
    return false;
  }
  virtual bool sdMgrWriteOpen(const char* dir, const char* bareName) {
    (void)dir;
    (void)bareName;
    return false;
  }
  virtual bool sdMgrWriteChunk(const uint8_t* data, uint32_t n) {
    (void)data;
    (void)n;
    return false;
  }
  virtual bool sdMgrWriteClose(bool keep) {
    (void)keep;
    return false;
  }
  virtual uint32_t sdMgrFreeMb() { return 0; }
  virtual bool sdMgrExists(const char* path) {
    (void)path;
    return false;
  }

  // Files on the card addressed by path, for things the device makes rather
  // than the owner: cover art. Writing streams, because a panel-sized cover
  // is 48 KB and the heap it would have to be assembled in is already
  // carrying a zip window and an image decoder.
  virtual bool sdStreamOpen(const char* path) {
    (void)path;
    return false;
  }
  virtual bool sdStreamWrite(const uint8_t* data, uint32_t n) {
    (void)data;
    (void)n;
    return false;
  }
  virtual bool sdStreamClose(bool keep) {
    (void)keep;
    return false;
  }
  // Reads a whole file, borrowing the bus if nothing else holds it -- in
  // which case the panel is re-initialised and the next paint must be full.
  // Part of a file, from an offset. Same bus discipline as sdReadWhole -- it
  // borrows the bus when nobody holds it -- but it lets a caller work through
  // something large without a buffer the size of the whole thing.
  virtual int sdReadSlice(const char* path, uint32_t off, void* dst, int n) {
    (void)path;
    (void)off;
    (void)dst;
    (void)n;
    return -1;
  }
  virtual int sdReadWhole(const char* path, void* dst, int max) {
    (void)path;
    (void)dst;
    (void)max;
    return -1;
  }
  // Moving and removing the device's own files (book_store.h's move into one
  // folder per book). Same rule as the stream: only while something already
  // holds the bus. sdMove makes the destination's folders and replaces a
  // file already there; sdRmdir removes an EMPTY folder only.
  virtual bool sdMove(const char* from, const char* to) {
    (void)from;
    (void)to;
    return false;
  }
  virtual bool sdRemove(const char* path) {
    (void)path;
    return false;
  }
  virtual bool sdRmdir(const char* path) {
    (void)path;
    return false;
  }

  // Y coordinate where a tool's own content may start (below the top bar).
  virtual int contentTop() const = 0;
};

// The owner's words, drawn in the face the owner chose for this app, with the
// firmware's own face restored whatever happens on the way out. Scoped for the
// same reason FaceScope is: a flag left on would put the next screen -- the
// menus, the shelf, the settings page -- in a book's clothes.
struct ContentFace {
  explicit ContentFace(ToolsHost& h) : _h(h) { _h.fontContent(true); }
  ~ContentFace() { off(); }
  ContentFace(const ContentFace&) = delete;
  ContentFace& operator=(const ContentFace&) = delete;
  // Ends the face before the scope does, for a function that draws the owner's
  // words and then something of the firmware's own beneath them -- a page and
  // the footer under it. Calling it twice is harmless.
  void off() {
    if (!_on) return;
    _on = false;
    _h.fontContent(false);
  }

 private:
  ToolsHost& _h;
  bool _on = true;
};

class ToolApp {
 public:
  virtual ~ToolApp() = default;
  virtual const char* title() const = 0;
  // Called every time the tool is opened from the hub.
  virtual void enter(ToolsHost& h) { _host = &h; }
  // Does enter() borrow the SD bus? Borrowing re-initialises the panel, so
  // the shell's paint after entry must be a full refresh rather than a
  // partial diff against controller RAM that was just reset. The readers say
  // yes (their shelves list the card); everything else enters from flash and
  // RAM and gets the cheap paint.
  virtual bool enterTouchesCard() const { return false; }
  virtual void render(ToolsCanvas& c) = 0;
  virtual void onTap(int x, int y) = 0;
  virtual void onSwipe(int dx, int dy) { (void)dx; (void)dy; }
  // A finger held still for about 1.5 s (v2): the focus timer's way out.
  virtual void onHold(int x, int y) { (void)x; (void)y; }
  // How long that hold takes in this app, in ms; 0 is the device's default
  // (1.5 s, long enough never to fire by accident). Mines flags on a hold, and
  // a flag that takes a second and a half is a game nobody finishes.
  virtual uint16_t holdMs() const { return 0; }
  // Both side buttons held together for two seconds.
  virtual void onBothHeld() {}
  virtual void tick() {}                       // ~50 Hz, for running timers
  virtual bool wantsTick() const { return false; }
  // True when the app only needs its ticks to keep time -- nothing on a
  // network, nothing streaming -- so the host may light-sleep between them
  // (v2: a running timer used to hold the chip fully awake).
  virtual bool napsOk() const { return false; }
  // Write out anything the app is holding back in RAM. The reader saves its
  // place a moment AFTER a page turn rather than during it (the three small
  // files cost ~420 ms, a third of a turn); the shell calls this before the
  // app is deleted and before the device powers off, so a held-back place
  // is never lost to either.
  virtual void flush() {}
  // The device is about to power off (D: the reader sends its place to
  // Readest first). Called before flush(); may block for a network round.
  virtual void beforeSleep() {}
  // The two side buttons, for an app that has something for them to do. Only
  // flashcards does: a hand holding the device can grade a card without the
  // other hand coming up to the panel. Everything else leaves these alone, and
  // an app that does not answer true lets the button mean nothing rather than
  // something it did not intend.
  virtual bool onButton(SideBtn b) {
    (void)b;
    return false;
  }
  // Open somewhere other than the front page. Only the notes tool answers, and
  // only for pairing; everything else opens where it always does.
  virtual bool openPairing() { return false; }
  // Open straight into a named item -- the readers use this for the hub's
  // recently-read covers. Called after enter(); false means the item was not
  // found (card gone, file renamed) and the app stays on its list.
  virtual bool openDirect(const char* file) {
    (void)file;
    return false;
  }
  // Which face this app shows the owner's words in, or -1 for an app whose
  // screens are all the firmware talking -- the games, the dice, the timer.
  // The shell loads it on the way in and drops it on the way out.
  virtual int fontSlot() const { return -1; }

  // True when what is on the panel right now is the owner's own page -- a book
  // open AT a page, not its shelf, not a menu over it. The lock screen asks
  // before it decides to keep the panel as it is: "leave the page you were
  // reading" only means something when there is one, and leaving a shelf or a
  // half-open options panel on the fridge for eight hours is not the feature.
  virtual bool showingOwnPage() const { return false; }

 protected:
  ToolsHost* _host = nullptr;
  ToolsHost& host() { return *_host; }
  ToolsCanvas& canvas() { return _host->canvas(); }
  Preferences& prefs() { return _host->prefs(); }
};

// Rect hit-test shared by every tool.
inline bool tHit(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}

struct TRect {
  int x, y, w, h;
  bool hit(int px, int py) const { return tHit(px, py, x, y, w, h); }
};
