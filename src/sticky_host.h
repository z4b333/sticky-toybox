// The standalone firmware's half of the seam: it draws with Epd + gfx, keeps
// its settings in its own NVS namespace, and beeps with the on-board buzzer.
// Everything above this file is the shared core (toybox-core).
#pragma once
#include <Preferences.h>

#include "board_pins.h"
#include "epd.h"

#include "buzzer.h"
#include "chrome.h"
#include "gfx.h"
#include "sdcard.h"
#include "sensors.h"
#include "touch.h"
#include "toybox.h"

class StickyCanvas : public ToolsCanvas {
 public:
  // Asked of the panel rather than fixed, so the pinned note reflows into the
  // full landscape when the device is turned on its side. Every app screen
  // runs at rotation 0, where these are the familiar 480x800.
  int width() const override { return epd.logicalW(); }
  int height() const override { return epd.logicalH(); }
  void clear() override { epd.clear(); }
  void fillRect(int x, int y, int w, int h, bool black) override {
    epd.fillRect(x, y, w, h, black ? 0 : 1);
  }
  void inkBits(const uint8_t* bits, int w, int h) override { epd.inkBits(bits, w, h); }
  void fade() override { epd.dim(3); }
  void drawRect(int x, int y, int w, int h, int t, bool black) override {
    epd.drawRect(x, y, w, h, black ? 0 : 1, t);
  }
  void drawLine(int x0, int y0, int x1, int y1, int t, bool black) override {
    epd.drawLine(x0, y0, x1, y1, black ? 0 : 1, t);
  }
  void fillCircle(int cx, int cy, int r, bool black) override {
    epd.fillCircle(cx, cy, r, black ? 0 : 1);
  }
  void drawCircle(int cx, int cy, int r, int t, bool black) override {
    epd.drawCircle(cx, cy, r, black ? 0 : 1, t);
  }
  // The italic flag is a gfx-level knob rather than an argument (see gfx.h),
  // so it is turned on for the call and off again -- never left set, or the
  // next thing to draw would inherit it.
  void text(int x, int y, const char* s, TSize sz, bool black, bool bold, bool ital) override {
    if (ital) gfx::setItalic(true);
    gfx::drawText(x, y, s, scaleOf(sz), black ? 0 : 1, bold);
    if (ital) gfx::setItalic(false);
  }
  int textWidth(const char* s, TSize sz, bool bold, bool ital) const override {
    if (ital) gfx::setItalic(true);
    const int w = gfx::textWidth(s, scaleOf(sz), bold);
    if (ital) gfx::setItalic(false);
    return w;
  }
  int textHeight(TSize sz) const override { return gfx::textHeight(scaleOf(sz)); }
  int textMidline(TSize sz) const override { return gfx::textMidline(scaleOf(sz)); }
  void textPad(const char* s, TSize sz, int& l, int& r, int& t, int& b) const override {
    gfx::textInk(s, scaleOf(sz), false, 0, l, r, t, b);
  }

 private:
  // The four buckets are pixel heights now, not multipliers.
  static int scaleOf(TSize sz) {
    switch (sz) {
      // 235 DPI, so these are millimetres as much as pixels: 1.9, 2.6, 3.4,
      // 4.8. The first set was 12/16/24/32, chosen by eye on a monitor, and on
      // the panel that put body text at 1.7 mm -- about five point. Everything
      // moved up one step the first time somebody actually held the device,
      // and the smallest moved again -- 16 to 18 -- when holding it closer
      // turned out to be how people were reading the sub-labels.
      case TS_SMALL: return 20;  // 18 -> 20, one weight heavier (owner, 28 Nov)
      case TS_LARGE: return 32;
      case TS_HUGE: return 44;
      default: return 24;
    }
  }
};

class StickyHost : public ToolsHost {
 public:
  ToolsCanvas& canvas() override { return _canvas; }
  Preferences& prefs() override;
  void refresh(bool full) override {
#ifdef TOYBOX_HOST
    _paints++;  // so a guard can count what a flow costs the panel
#endif
    const uint32_t t0 = millis();
    // d47 (owner): "Greys on Home" -- a full paint of Home itself shows the
    // wallpaper in four greys. Quick paints after it are 1-bit as ever (the
    // driver makes the first of them a full one, which clears the greys).
    if (full && greyHome()) {
      char line[48];
      snprintf(line, sizeof(line), "paint grey home %lu ms", (unsigned long)(millis() - t0));
      perfLog(line);
      return;
    }
    epd.clear();
    toybox.render(_canvas);
    const uint32_t t1 = millis();
    if (full)
      epd.displayFull();
    else
      epd.displayPartial();
    const uint32_t t2 = millis();
    char line[64];
    snprintf(line, sizeof(line), "paint %s render %lu ms, panel %lu ms", full ? "full" : "partial",
             (unsigned long)(t1 - t0), (unsigned long)(t2 - t1));
    perfLog(line);
  }
  bool greyHome();
  uint32_t nowMs() override { return millis(); }
  void perfLog(const char* line) override;
  // One full refresh every `cleanEvery` fast ones. The caller decides the
  // number -- it is a reading cadence and belongs to the reader, not here --
  // and the driver keeps its own backstop at forty partials, which is ghost
  // control for the whole firmware rather than a matter of taste.
  void refreshFast(int cleanEvery) override {
    // Every page, which is to say a full refresh. The counter is reset with it
    // so that turning the setting back down does not clean again immediately.
    if (cleanEvery <= 1) {
      _fastCount = 0;
      refresh(true);
      return;
    }
    if (++_fastCount >= cleanEvery) {
      _fastCount = 0;
      refresh(true);
      return;
    }
    refresh(false);
  }
  void resetFastCount() { _fastCount = 0; }
  void beep(uint8_t kind) override;
  void goHub() override { toybox.goHub(); }
  void setCanvasRotation(int r) override {
    epd.setRotation(r);
    touch.setRotation(r);
  }
  int canvasRotation() const override { return epd.rotation(); }
  // 0 is the default and what "" means; the order is stored nowhere (choices
  // are kept by name), so a face can be added without moving anyone's.
  // d24: two built in. Literata left the firmware (170 KB); a stored
  // "Literata" now names a card family, which the card may carry.
  int typefaceCount() const override { return 2; }
  void typefaceDraw(int n) override;
  bool sdPictureThumb(const char* name, uint8_t* out, int w, int h) override {
    return sdcard::thumbByName(name, out, w, h);
  }
  // d25: the second is Prompt, in IBM Plex Sans's place; a stored "IBM Plex
  // Sans" is read as Prompt (sticky_host.cpp).
  const char* typefaceName(int n) const override { return n == 1 ? "Prompt" : "Noto Sans"; }
  int typeface() const override { return gfx::typeface(); }
  void setTypeface(int n) override { gfx::setTypeface(n); }
  int deviceOrientation() override {
    return sensors::imuPresent() ? sensors::orientation() : -1;
  }
  bool accel3(int& x, int& y, int& z) override { return sensors::readAccel3(x, y, z); }
  bool climate(int& tDeciC, int& rh) override { return sensors::readClimate(tDeciC, rh); }
  bool batteryTemp(int& deciC) override { return sensors::batteryTemp(deciC); }
  void topBar(const char* t, bool withHelp, const char* backLabel, const char* corner) override {
    drawTopBar(_canvas, t, withHelp, backLabel, corner);
  }
  bool isHelpTap(int x, int y) const override { return tappedHelp(x, y, EPD_W); }
  bool isBackTap(int x, int y) const override { return tappedBack(x, y); }
  int contentTop() const override { return TOPBAR_H + 4; }
  int batteryPercent() const override { return sensors::batteryPercent(); }
  bool charging() const override { return sensors::charging(); }
  bool batteryCare() const override;
  void setBatteryCare(bool on) override;
  bool chargeDash() const override;
  void setChargeDash(bool on) override;
  int chargePic() const override;
  void setChargePic(int p) override;
  bool chargePicBorder() const override;
  void setChargePicBorder(bool on) override;
  ota::Device* otaDevice() override;
  bool soundOn() const override { return buzzer::enabled(); }
  void setSoundOn(bool on) override;
  int soundLevel() const override { return (int)buzzer::level(); }
  void setSoundLevel(int lv) override;
  int soundLevels() const override { return buzzer::LEVEL_COUNT; }

#ifndef TOYBOX_HOST
  uint32_t heapFree() const override { return ESP.getFreeHeap(); }
  uint32_t heapLargest() const override { return ESP.getMaxAllocHeap(); }
#endif

  bool clockHHMM(int& hour, int& minute) const override {
    sensors::Clock ck;
    if (!sensors::readClock(ck)) return false;
    hour = ck.hour;
    minute = ck.minute;
    return true;
  }
  void fadeBehind() override { epd.dim(3); }
  void showAsIs() override { epd.displayPartial(); }
  bool clockDate(int& year, int& month, int& day) const override {
    sensors::Clock ck;
    if (!sensors::readClock(ck)) return false;
    year = ck.year;
    month = ck.month;
    day = ck.day;
    return true;
  }

  // The reading face, off the card. Declared out of line for the same reason
  // as the rest of the card calls below.
  int fontFamilies(char names[][FONT_FAMILY_LEN], int max) override;
  const char* fontFor(int slot) const override;
  bool fontSet(int slot, const char* family) override;
  bool fontEnter(int slot) override;
  void fontLeave() override;
  void fontContent(bool on) override;
  int faceSizeCount() override;
  int faceSizeLine(int i) override;
  int faceSizePt(int i) override;
  int faceSize() override;
  bool faceSizeSet(int i) override;
  int fontSizeWanted(int slot);

  // All of these go to the card. Declared out of line because sdcard.h and
  // this header meet awkwardly in the harness build.
  int sdWallpapers(char names[][SD_NAME_LEN], int max) override;
  bool sdWallpaperTake(const char* name) override;
  bool sdLockTake(const char* name) override;
  int sdRecipes(char names[][RECIPE_NAME_LEN], int max) override;
  int sdTextFiles(const char* dir, char names[][RECIPE_NAME_LEN], int max) override;
  bool coverFromBmp(const char* file) override;
  int shelfFolders(ShelfFolder* out, int max, const char* ext) override;
  bool bookShowGrey(const uint8_t* packed2bpp) override { return epd.displayGrey2bpp(packed2bpp); }
  int epubList(EpubInfo* out, int max, const char* dir) override;
  bool epubOpen(const char* path) override;
  int epubRead(uint32_t pos, void* dst, uint32_t n) override;
  uint32_t epubSize() override;
  void epubClose() override;
  int sdReadFile(const char* path, void* dst, int max) override;
  bool sdWriteFileAtomic(const char* path, const void* data, int n) override;
  bool sdBrowseOpen() override { return sdcard::browseOpen(); }
  void sdBrowseClose() override { sdcard::browseClose(); }
  bool sdMgrOpen() override { return sdcard::mgrOpen(); }
  void sdMgrClose() override { sdcard::mgrClose(); }
  int sdMgrList(SdFile* out, int max) override;
  int sdMgrListIn(const char* dir, SdFile* out, int max) override;
  int sdMgrCount(const char* dir) override { return sdcard::mgrCount(dir); }
  bool sdMgrDelete(const char* path) override { return sdcard::mgrDelete(path); }
  bool sdMgrRename(const char* path, const char* bare) override {
    return sdcard::mgrRename(path, bare);
  }
  bool sdMgrWriteOpen(const char* dir, const char* bare) override {
    return sdcard::mgrWriteOpen(dir, bare);
  }
  bool sdMgrWriteChunk(const uint8_t* d, uint32_t n) override {
    return sdcard::mgrWriteChunk(d, n);
  }
  bool sdMgrWriteClose(bool keep) override { return sdcard::mgrWriteClose(keep); }
  uint32_t sdMgrFreeMb() override { return sdcard::mgrFreeMb(); }
  bool sdMgrExists(const char* path) override { return sdcard::mgrExists(path); }
  bool sdStreamOpen(const char* path) override { return sdcard::streamOpen(path); }
  bool sdStreamWrite(const uint8_t* d, uint32_t n) override { return sdcard::streamWrite(d, n); }
  bool sdStreamClose(bool keep) override { return sdcard::streamClose(keep); }
  int sdReadSlice(const char* path, uint32_t off, void* dst, int n) override {
    return sdcard::readSlice(path, off, dst, n);
  }
  int sdReadWhole(const char* path, void* dst, int max) override {
    return sdcard::readWhole(path, dst, max);
  }
  bool sdMove(const char* from, const char* to) override { return sdcard::moveFile(from, to); }
  bool sdRemove(const char* path) override { return sdcard::removeFile(path); }
  bool sdRmdir(const char* path) override { return sdcard::removeDir(path); }

  ToolsCanvas& sharedCanvas() { return _canvas; }
  int _fastCount = 0;

#ifdef TOYBOX_HOST
  // Paint accounting, for guards that assert a flow's cost in refreshes --
  // e.g. that a recents cover goes straight to the loading face rather than
  // showing the shelf for one refresh first.
  int hostPaints() const { return _paints; }
  void hostResetPaints() { _paints = 0; }

  // The standalone firmware is the whole device, so it never offers a way out.
  // The preview flips this to render the hub as it will look inside the reader.
  bool canExit() const override { return _canExit; }
  void exit() override { _exited = true; }
  void hostSetCanExit(bool on) { _canExit = on; }
  bool hostExited() const { return _exited; }
  void hostClearExited() { _exited = false; }
#endif

 private:
  StickyCanvas _canvas;
#ifdef TOYBOX_HOST
  bool _canExit = false, _exited = false;
  int _paints = 0;
#endif
};

extern StickyHost stickyHost;
