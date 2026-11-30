// Device settings: which apps the hub shows, sound, and two things you can put
// back the way they were.
#pragma once
#include "chrome.h"
#include "tools/sync_page.h"
#include "tools/clock_web.h"
#include "tools/files_web.h"
#include "tools/lockscreen.h"

// Geometry the preview harness aims at. Remembered coordinates go stale the
// moment a row moves; these do not.
namespace setui {
// The main page: grouped rows under small tracked headings, an icon on the
// left of each, and the CURRENT VALUE on the right -- the page answers at a
// glance instead of hiding every state behind a tap. Rows that open a page
// carry a chevron; rows that act in place do not. 60 px rows at a 68 px
// step, over the 7 mm a fingertip wants.
// ROOT_HEAD was 36 while there were seven rows. The eighth (the clock) needs
// the height back, and a heading's own ink is 28 px, so the four that came out
// of the four gaps are four the page was not using. The rows themselves keep
// their 60 over a 68 step -- the thing a thumb actually aims at is untouched.
inline constexpr int BTN_X = 16, BTN_W = SCREEN_W - 32, BTN_H = 60, BTN_STEP = 68;
inline constexpr int ROOT_Y0 = 64, ROOT_HEAD = 32;
enum Action : int {
  ACT_APPS,
  ACT_WALL,
  ACT_LOCK,
  ACT_FILES,
  ACT_SOUND,
  ACT_UPDATE,  // "Update & about": the version, updates over Wi-Fi, and reset stats
  ACT_CLOCK,
  ACT_FONT,
  ACT_VOLUME,  // v2: Low / Mid / High beside the Sound switch
  ACT_SETUP,   // v2: run the setup steps again
  ACT_CARE,    // C6: battery care, stop charging at 80 %
  ACT_DASH,    // C6: the charging dashboard on plug-in
  ACT_SYNC,    // D: Reading sync (Readest account, highlights, auto sync)
  ACT_HOME,    // v2: the home screen's style (kit "Settings > Home screen")
  ACT_SLEEP,   // d18: Sleep & wake, moved off the lock screen page
  ACT_DOWN,    // d32: what holding DOWN on Home opens (owner)
  ACT_WIFI,    // d59: Home Wi-Fi, its own row (the clock no longer carries it)
  ACT_AIR,     // d67: Airplane mode -- the home Wi-Fi is never tried while on
  ACT_COUNT
};
// Visual order groups the rows by what they are about (LOOK first -- the
// rows people come for); the enum order stays put so nothing that aims at a
// row by name has to care where it sits. The clock sits under Files over
// WiFi, because both are the same sentence to the person doing them: get the
// phone out; the font sits under the wallpaper and the lock screen, because
// all three are what the device looks like.
//
// The page holds eight rows and no more. "Show the how-to cards again" left
// it for the apps page, which is where the cards belong: it is a row about
// apps, and it was sitting in EXTRAS because that is where rows go when
// nobody asks where they belong.
// v2 (kit "Settings"): three tabs, LOOK / CONNECT / DEVICE, under the bar,
// and the rows of the open tab under them. The enum order stays put so a
// caller aiming at a row by name never has to care which tab it sits in.
inline constexpr int TAB_LOOK = 0, TAB_CONNECT = 1, TAB_DEVICE = 2, TAB_COUNT = 3;
// d18 (kit "Settings", regrouped): LOOK 5 -- the charging dashboard is what
// the device looks like on the cable; CONNECT 3; DEVICE 6 -- Sound and Volume
// are one row of Off / Low / Mid / High, and Sleep & wake has its own page.
// VOLUME is in no tab (-1): the Sound row's segments do its work.
// d32: DEVICE 7 -- Hold DOWN sits under Sleep & wake (both are about the buttons).
// d59: CONNECT -- Home Wi-Fi first, then the clock it feeds, sync, files.
// d67: Airplane mode above them all.
//                                      APPS WALL LOCK FILES SOUND UPDATE CLOCK FONT VOLUME SETUP CARE DASH SYNC HOME SLEEP DOWN WIFI AIR
inline constexpr int TAB_OF[ACT_COUNT] = {2,   0,   0,   1,    2,    2,     1,    0,   -1,    2,    2,   0,   1,   0,   2,    2,   1,   1};
inline constexpr int TAB_POS[ACT_COUNT] = {4,  1,   2,   4,    0,    6,     2,    3,   0,     5,    1,   4,   3,   0,   2,    3,   1,   0};
inline constexpr int TAB_Y = TOPBAR_H + 12, TAB_H = 48, TAB_GAP = 8;
inline constexpr int TAB_W = (SCREEN_W - 32 - 2 * TAB_GAP) / TAB_COUNT;
inline constexpr int TAB_ROWS_Y = TAB_Y + TAB_H + 14;
inline TRect tabRect(int t) { return TRect{16 + t * (TAB_W + TAB_GAP), TAB_Y, TAB_W, TAB_H}; }
inline int tabCount(int t) {
  int n = 0;
  for (int i = 0; i < ACT_COUNT; i++) n += TAB_OF[i] == t;
  return n;
}
inline TRect actionRect(int i) {
  return TRect{BTN_X, TAB_ROWS_Y + TAB_POS[i] * BTN_STEP, BTN_W, BTN_H};
}
// The Sound row's four segments, Off / Low / Mid / High, right-aligned.
inline constexpr int VOL_SEG_W = 62, VOL_SEG_H = 40;
inline TRect soundSeg(int k) {
  const TRect r = actionRect(ACT_SOUND);
  return TRect{r.x + r.w - 4 * VOL_SEG_W + k * VOL_SEG_W, r.y + (r.h - VOL_SEG_H) / 2, VOL_SEG_W,
               VOL_SEG_H};
}
// Low / Mid / High, as the old volume row named them.
inline TRect volSeg(int k) { return soundSeg(k + 1); }
// The version line at the foot of every tab (kit).
inline constexpr int ROOT_VER_Y = 744;

// C6 Dashboard page (kit "Settings > Charging dashboard"): the switch row,
// then four picture rows with a 48x80 thumbnail each.
inline constexpr int DASH_SW_Y = TOPBAR_H + 16, DASH_BRD_Y = DASH_SW_Y + 64;
inline constexpr int DASH_LABEL_Y = DASH_BRD_Y + 60 + 26;
inline constexpr int DASH_PIC_Y = DASH_LABEL_Y + 30, DASH_PIC_H = 96, DASH_PICS = 4;
inline TRect dashSwitchRow() { return TRect{BTN_X, DASH_SW_Y, BTN_W, 60}; }
inline TRect dashBorderRow() { return TRect{BTN_X, DASH_BRD_Y, BTN_W, 60}; }
// D: Settings > CONNECT > Reading sync. The account row, then five switches
// in two groups (WHAT TO SYNC, AUTO SYNC), 66 px apart.
// (Geometry and drawing live in tools/sync_page.h, shared with the reader.)
inline TRect syncRow(int i) { return syncpg::row(i); }
inline TRect syncSignOutRect() { return syncpg::signOutRect(); }
inline TRect dashPicRow(int i) { return TRect{BTN_X, DASH_PIC_Y + i * DASH_PIC_H, BTN_W, DASH_PIC_H}; }
// The kit's light switch: a 68x34 rectangle with a rectangular slider.
inline constexpr int SWITCH_W = syncpg::SWITCH_W, SWITCH_H = syncpg::SWITCH_H;

// The setup steps (v2, kit "Setup"): language, how, font, home screen,
// sleep, beep, Wi-Fi. Big outlined rows, the chosen one filled, and Next at
// the foot.
// d59 (owner): then the clock (from the Wi-Fi), the weather place and
// reading sync, each a step of its own after the Wi-Fi.
// d73 (owner): the clock is part of the Home Wi-Fi step -- it announces the
// time it got, with a Change button -- and the three connection steps say
// what will not work before they let themselves be skipped.
inline constexpr int SETUP_STEPS = 9;
enum : int { SU_LANG = 0, SU_HOW, SU_FONT, SU_HOME, SU_SLEEP, SU_BEEP, SU_WIFI, SU_PLACE, SU_SYNC };
// d30 (owner): English only -- there is no language step; setup starts here.
inline constexpr int SETUP_FIRST = SU_HOW;
// Home screen step: four tiles, two by two.
inline TRect setupHomeTile(int i) {
  const int w = (SCREEN_W - 32 - 12) / 2, h = 168;
  return TRect{16 + (i % 2) * (w + 12), 150 + (i / 2) * (h + 12), w, h};
}
// Settings > LOOK > Home screen: three to a row, the dashed "more" last.
inline TRect homeStyleTile(int i) {
  const int w = 138, h = 196;
  return TRect{16 + (i % 3) * (w + 17), 70 + (i / 3) * (h + 64), w, h};
}
inline constexpr int SU_TITLE_Y = TOPBAR_H + 22, SU_ROW_Y = 168, SU_ROW_H = 76, SU_ROW_STEP = 88;
inline TRect setupRow(int i) { return TRect{16, SU_ROW_Y + i * SU_ROW_STEP, SCREEN_W - 32, SU_ROW_H}; }
inline TRect setupNext() { return TRect{16, SCREEN_H - 84, SCREEN_W - 32, 64}; }
// d34 (owner): the How step's four rows -- the device tour first, so it can
// be taken before anything is set.
// d35 (owner): the font step's two faces as tall cards, each set in its own
// face with a fuller specimen: big letters, a sentence, Thai, small text.
inline TRect setupFontRect(int i) { return TRect{16, 162 + i * 254, SCREEN_W - 32, 240}; }
// d73 (owner): no "With my phone" -- it set only the connection, never the
// font or the home screen; the steps that need a phone offer it themselves.
inline constexpr int HOW_TOUR = 0, HOW_DEVICE = 1, HOW_SKIP = 2;
// d73: the Home Wi-Fi step's clock: a label, the time, and Change.
inline constexpr int SU_CLOCK_Y = 372;
inline TRect setupClockChange() { return TRect{SCREEN_W - 16 - 150, SU_CLOCK_Y + 34, 150, 56}; }
// d73: the skip warning's two buttons, placed when it is drawn.
inline TRect g_skipBack, g_skipGo;
// The tour's four cards, played inside settings from the How step.
inline constexpr int TOUR_PAGE0 = 30;
inline TRect setupLater() { return TRect{16, SCREEN_H - 84, (SCREEN_W - 40) / 2, 64}; }
inline TRect setupDone() {
  return TRect{24 + (SCREEN_W - 40) / 2, SCREEN_H - 84, (SCREEN_W - 40) / 2, 64};
}

// The files-over-wifi page. Two pairing steps, then a summary of what the
// phone did -- the file list itself lives on the phone, which is where the
// person is looking, and is the only place it can be shown while the card
// holds the display's bus.
inline constexpr int FILES_QR = 240, FILES_QR_X = (SCREEN_W - FILES_QR) / 2, FILES_QR_Y = 150;
inline TRect filesDoneRect() { return TRect{16, 700, SCREEN_W - 32, 60}; }

// The font page: the families the card offers, one per row, with the one in
// use wearing a tick. The first row is the firmware's own face, so "put it
// back" is a row rather than a separate button -- the same shape as choosing
// any other one.
// d29 (kit "Settings, Font"): one page. Tabs for whose text it is -- the
// device, Books, Notes, and More... for Flashcards and Recipes -- a preview in
// the chosen face, then the built-in faces (each with a line in itself) and
// the card's families.
inline constexpr int FONT_TAB_Y = 54, FONT_TAB_H = 40, FONT_TABS = 4;
inline TRect fontTabRect(int t) {
  static constexpr int X[FONT_TABS + 1] = {16, 140, 238, 336, 464};
  return TRect{X[t], FONT_TAB_Y, X[t + 1] - X[t] - 8, FONT_TAB_H};
}
// The tab a slot lives under: Flashcards and Recipes share More...
inline int fontTabOf(int slot) { return slot < 3 ? slot : 3; }
// Kept for the walk: "the row for this slot" is its tab now.
inline TRect fontWhoRect(int slot) { return fontTabRect(fontTabOf(slot)); }
inline constexpr TRect FONT_PREVIEW{16, 106, SCREEN_W - 37, 152};
inline constexpr int FONT_BI_HEAD = 276, FONT_BI_Y0 = 304, FONT_BI_STEP = 66, FONT_BI_MAX = 2;
inline constexpr int FONT_CARD_HEAD = FONT_BI_Y0 + FONT_BI_MAX * FONT_BI_STEP + 10;
inline constexpr int FONT_CARD_Y0 = FONT_CARD_HEAD + 28, FONT_CARD_STEP = 54, FONT_PER = 5;
inline constexpr int FONT_MAX = 24;
// Row i of the list: the built-in faces first, then this page of the card's.
inline TRect fontRect(int i, int builtIns = FONT_BI_MAX) {
  if (i < builtIns) return TRect{16, FONT_BI_Y0 + i * FONT_BI_STEP, SCREEN_W - 32, FONT_BI_STEP - 4};
  return TRect{16, FONT_CARD_Y0 + (i - builtIns) * FONT_CARD_STEP, SCREEN_W - 32, FONT_CARD_STEP - 4};
}
inline int fontPagerY() { return FONT_CARD_Y0 + FONT_PER * FONT_CARD_STEP + 4; }
inline TRect fontPagerPrev() { return TRect{16, fontPagerY(), 130, 44}; }
inline TRect fontPagerNext() { return TRect{SCREEN_W - 16 - 130, fontPagerY(), 130, 44}; }

// The how-to cards, on the apps page now.
// d18: two buttons side by side -- the cards, and Reset stats (from Update).
inline TRect appsCardsRect() { return TRect{16, 696, (SCREEN_W - 44) / 2, 56}; }
inline TRect appsResetRect() { return TRect{28 + (SCREEN_W - 44) / 2, 696, (SCREEN_W - 44) / 2, 56}; }
// C5: the app list is two pages; the turn sits above the cards button.
inline TRect appsPrevRect() { return TRect{16, 612, 150, 76}; }
inline TRect appsNextRect() { return TRect{SCREEN_W - 16 - 150, 612, 150, 76}; }
// Where app i of group g is listed (applist order), and on which page.
TRect appsItemRect(int group, int i);
int appsPageOf(int group);
// d32 Hold DOWN page: the two standing choices side by side under the bar,
// then the app list as the apps page lays it out, one row lower; the same
// page turn.
// d38: UTILITY is nine rows now -- the choices a little tighter, the list one
// row-step lower, and the page turn under it.
inline constexpr int DOWN_OPT_Y = 88, DOWN_OPT_H = 52, DOWN_LIST_SHIFT = 60;
inline TRect downPrevRect() { return TRect{16, 660, 150, 52}; }
inline TRect downNextRect() { return TRect{SCREEN_W - 16 - 150, 660, 150, 52}; }
inline TRect downOptRect(int k) {
  return TRect{16 + k * ((SCREEN_W - 44) / 2 + 12), DOWN_OPT_Y, (SCREEN_W - 44) / 2, DOWN_OPT_H};
}
inline TRect downItemRect(int group, int i) {
  TRect r = appsItemRect(group, i);
  r.y += DOWN_LIST_SHIFT;
  return r;
}

// The clock page: the same two pairing steps as the files page, at the same
// coordinates, because it is the same act. What differs is the end -- the
// phone sends one number by itself, and the device answers with the time it
// now believes, in digits big enough to check from arm's length.
inline constexpr int CLOCK_BIG_Y = 560;
// d29 (kit "Clock"): Done and From the internet side by side at the foot;
// Done takes the whole width when the internet is not an option.
inline TRect clockDoneRect() { return filesDoneRect(); }
inline TRect clockDoneHalf() { return TRect{SCREEN_W / 2 + 6, 700, SCREEN_W / 2 - 22, 60}; }
// Shown only once a home Wi-Fi and a time zone are saved: the clock without a
// phone. Above DONE, under the last line of the pairing text.
inline TRect clockNetRect() { return TRect{16, 700, SCREEN_W / 2 - 22, 60}; }
// d37: on the home Wi-Fi, the way back to the Sticky's own (Files beside the
// code, Clock under its lines), and the popup when home is not there.
inline TRect filesOwnRect() { return TRect{182, 180, SCREEN_W - 182 - 16, 40}; }
inline TRect clockOwnRect() { return TRect{60, 516, SCREEN_W - 120, 48}; }

// The update page (Settings > Update & about). The version at the top, two ways
// to update, then "reset stats" -- which moved here from the main page to make
// room, and is still two taps. Result and progress screens put their buttons
// where every other page in settings does: DONE at the bottom, the one thing to
// do above it.
inline TRect updCheckRect() { return TRect{16, 288, SCREEN_W - 32, 60}; }
inline TRect updLanRect() { return TRect{16, 380, SCREEN_W - 32, 60}; }
inline TRect updCardRect() { return TRect{16, 472, SCREEN_W - 32, 60}; }
// The SD screen's pair at the foot: NOT NOW, and INSTALL beside it.
inline TRect updCardNoRect() { return TRect{16, 700, (SCREEN_W - 32 - 12) / 2, 60}; }
inline TRect updCardGoRect() {
  return TRect{16 + (SCREEN_W - 32 - 12) / 2 + 12, 700, (SCREEN_W - 32 - 12) / 2, 60};
}
inline TRect updInstallRect() { return TRect{16, 620, SCREEN_W - 32, 60}; }
inline TRect updDoneRect() { return filesDoneRect(); }
inline constexpr int UPD_QR = 200, UPD_QR_X = (SCREEN_W - UPD_QR) / 2, UPD_QR_Y = 214;
inline constexpr int UPD_BAR_X = 48, UPD_BAR_Y = 340, UPD_BAR_W = SCREEN_W - 96, UPD_BAR_H = 28;

// The wallpaper and lock-picture pages: what is on the device now -- shown
// as the picture itself, a 1:5 miniature, beside its name and its REMOVE --
// then what the card offers, with the chosen row wearing a tick. The old
// layout answered "which one is it?" with nothing at all, and sat its
// remove button on top of the card list's heading.
// Up to 24 names remembered; six rows to a page on the wallpaper page, five
// on the lock page (the phone line needs its seat), with < PREV / NEXT >
// under the rows once there is more than one page.
inline constexpr int WALL_MAX = 24;
inline constexpr int WALL_PER = 6, LOCK_PER = 5;
inline constexpr int CUR_HEAD_Y = 56;                      // "CURRENT" + rule
inline constexpr int CUR_Y = 92;                           // the preview block
inline constexpr int CUR_PV_W = 96, CUR_PV_H = 160;        // 480x800 at 1:5
inline TRect wallPreviewRect() { return TRect{16, CUR_Y, CUR_PV_W, CUR_PV_H}; }
inline TRect wallRemoveRect() { return TRect{SCREEN_W - 16 - 140, CUR_Y + CUR_PV_H - 48, 140, 48}; }
// d47 (owner): "Greys on Home" Off / On, beside the preview, left of Remove.
// d77 (owner): Fit | Fill for a card picture, under its name.
inline TRect picFitChip(int k) { return TRect{16 + CUR_PV_W + 20 + k * 84, CUR_Y + 40, 84, 40}; }
inline TRect homeGreyChip(int k) { return TRect{16 + CUR_PV_W + 20 + k * 84, CUR_Y + CUR_PV_H - 48, 84, 48}; }
inline constexpr int WALL_Y0 = 316, WALL_ROW_H = 56, WALL_ROW_STEP = 62;
inline TRect wallRect(int i) { return TRect{16, WALL_Y0 + i * WALL_ROW_STEP, SCREEN_W - 32, WALL_ROW_H}; }
// The pager sits where the rows stop: after six on the wallpaper page, after
// five on the lock page.
inline int wallPagerY(bool lockPage) { return WALL_Y0 + (lockPage ? LOCK_PER : WALL_PER) * WALL_ROW_STEP + 6; }
// d30 (kit "Wallpaper"): the wallpaper page shows the card's pictures as a
// grid of miniatures, three across and two down, with < and > at its sides.
// The lock picture page keeps its list.
inline constexpr int THUMB_W = 112, THUMB_H = 186, THUMB_GAP = 16, THUMB_COLS = 3;
inline constexpr int THUMB_X0 = (SCREEN_W - THUMB_COLS * THUMB_W - (THUMB_COLS - 1) * THUMB_GAP) / 2;
inline constexpr int THUMB_Y0 = 318, THUMB_ROW = THUMB_H + 20;
inline constexpr int THUMB_STRIDE = (THUMB_W + 7) / 8, THUMB_BYTES = THUMB_STRIDE * THUMB_H;
inline TRect wallThumbRect(int i) {
  return TRect{THUMB_X0 + (i % THUMB_COLS) * (THUMB_W + THUMB_GAP), THUMB_Y0 + (i / THUMB_COLS) * THUMB_ROW,
               THUMB_W, THUMB_H};
}
inline TRect wallPagerPrev(bool lockPage) {
  if (!lockPage) return TRect{0, THUMB_Y0, THUMB_X0 - 4, 2 * THUMB_ROW - 20};
  return TRect{16, wallPagerY(lockPage), 130, 44};
}
inline TRect wallPagerNext(bool lockPage) {
  if (!lockPage) return TRect{SCREEN_W - THUMB_X0 + 4, THUMB_Y0, THUMB_X0 - 4, 2 * THUMB_ROW - 20};
  return TRect{SCREEN_W - 16 - 130, wallPagerY(lockPage), 130, 44};
}

// The lock screen page, in four sections a person can name -- WHEN IT
// SLEEPS, WHAT IT SHOWS, THE FOOTER LINE, WAKING -- instead of one column of
// eight unlike rows. Everything choice-of-N is a chip row with the current
// one filled (sleep timing and wake target included: a value that cycles on
// a tap hides its other options); everything on/off is a checkbox.
inline constexpr int LOCK_X = 16, LOCK_W = SCREEN_W - 32;
enum LockRow : int {
  LR_SLEEP,
  LR_EMPTY,
  LR_PICTURE,  // sits under the row that can ask for a picture
  LR_WAKE,
  LR_ROTATE,
  LR_TIME,
  LR_TEMP,
  LR_BATT,
  LR_COUNT
};
// Explicit positions, because the sections interleave the enum's order.
// v2 (kit "Lock screen"): the four faces as picture tiles, the picture's own
// row, SLEEP as one row of segments, WAKING as Wake to + Turn with the
// device. The footer toggles are gone -- no clock or temperature on a
// sleeping panel (they would go stale) -- so their rows sit off the glass.
// d18: SLEEP and WAKING moved to their own page (Settings > DEVICE > Sleep &
// wake), so their rows sit at the top of that page; the lock screen page keeps
// the faces and the picture.
// d39 (owner: "widen"): the six faces as tall, panel-shaped tiles filling the
// page, the picture's row under them.
// d40: seven faces, four to a row; the page-text row (for the two faces over
// the page) under them, then the picture's row.
// d41: five styles in one row; under them the picture's row (owner: first),
// then the Cover style's own rows (Size, what See-thru shows, Page text), then a note.
inline constexpr int LOCK_ROW_Y[LR_COUNT] = {96, 92, 290, 210, 282, 900, 900, 900};
inline constexpr int LOCK_ROW_H[LR_COUNT] = {56, 180, 56, 56, 62, 0, 0, 0};
// d47: Tones (black & white / 4 greys) under the picture, then the Cover rows.
inline constexpr int TONES_Y = 356;
inline constexpr int COVER_SIZE_Y = 416, INK_SRC_Y = 476, PAGE_TEXT_Y = 536, PAGE_TEXT_H = 56, PAGE_SEG_W = 76;
inline constexpr int LOCK_NOTE_Y = 552;
inline TRect pageTextChip(int k) {
  return TRect{LOCK_X + LOCK_W - 4 * PAGE_SEG_W + k * PAGE_SEG_W, PAGE_TEXT_Y + 6, PAGE_SEG_W, 44};
}
inline constexpr int SIZE_SEG_W = 100;
inline TRect coverSizeChip(int k) {  // Full, On page, See-thru
  return TRect{LOCK_X + LOCK_W - 3 * SIZE_SEG_W + k * SIZE_SEG_W, COVER_SIZE_Y + 6, SIZE_SEG_W, 44};
}
inline TRect toneChip(int k) {  // B & W, 4 greys
  return TRect{LOCK_X + LOCK_W - 2 * SIZE_SEG_W + k * SIZE_SEG_W, TONES_Y + 6, SIZE_SEG_W, 44};
}
inline TRect inkSrcChip(int k) {  // Cover, Picture
  return TRect{LOCK_X + LOCK_W - 2 * SIZE_SEG_W + k * SIZE_SEG_W, INK_SRC_Y + 6, SIZE_SEG_W, 44};
}
inline TRect lockRect(int i) { return TRect{LOCK_X, LOCK_ROW_Y[i], LOCK_W, LOCK_ROW_H[i]}; }

inline constexpr int CHIP_GAP = 6;
// The empty-panel tiles: two rows of three (v2, six faces).
inline constexpr int LOCK_TILE_COLS = 5, LOCK_TILE_H = 180, LOCK_TILE_GAP = 7;
inline TRect chipRect(int i) {
  const TRect r = lockRect(LR_EMPTY);
  const int w = (r.w - (LOCK_TILE_COLS - 1) * LOCK_TILE_GAP) / LOCK_TILE_COLS;
  return TRect{r.x + (i % LOCK_TILE_COLS) * (w + LOCK_TILE_GAP),
               r.y + (i / LOCK_TILE_COLS) * (LOCK_TILE_H + LOCK_TILE_GAP), w, LOCK_TILE_H};
}
// Sleep timing as one segmented control, right-aligned in its row, offered
// 1 / 5 / 15 / 30 / Never. Indexed by lock::SLEEP_MINUTES (0 = never), so
// "never" sits last on the glass and first in the table.
inline constexpr int SEG_H = 44, SEG_W = 52, SEG_NEVER_W = 84;
inline TRect sleepChipRect(int i) {
  const TRect r = lockRect(LR_SLEEP);
  const int x0 = r.x + r.w - (4 * SEG_W + SEG_NEVER_W);
  const int pos = i == 0 ? 4 : i - 1;
  return TRect{x0 + pos * SEG_W, r.y + (r.h - SEG_H) / 2, pos == 4 ? SEG_NEVER_W : SEG_W, SEG_H};
}
// Where the power button wakes to: the note, the last app (a reader: its book), or home.
inline constexpr int WAKE_SEG_W = 116;  // d38: two chips now, room for Prompt
inline TRect wakeChipRect(int i) {
  const TRect r = lockRect(LR_WAKE);
  const int x0 = r.x + r.w - 2 * WAKE_SEG_W;  // d38: Last app / Home (a pinned note always comes first)
  return TRect{x0 + i * WAKE_SEG_W, r.y + (r.h - SEG_H) / 2, WAKE_SEG_W, SEG_H};
}

// The picture row's actions, right-aligned: choose one from the card, and
// throw the stored one away. REMOVE only exists when there is something to
// remove.
inline constexpr int SEND_W = 190, ACT_H2 = 46, REM_W = 46;
inline TRect sendRect() {
  const TRect r = lockRect(LR_PICTURE);
  return TRect{r.x + r.w - SEND_W, r.y + (r.h - ACT_H2) / 2, SEND_W, ACT_H2};
}
inline TRect removeRect() {
  const TRect s = sendRect();
  return TRect{s.x - REM_W - 8, s.y, REM_W, ACT_H2};
}

// The lock picture page: the same list as the wallpaper page, writing to the
// other file. The phone route lives on as one small line at the foot of it --
// the only way in for a device with nothing in the card slot, and no louder
// than that case deserves.
inline TRect lockPhoneRect() { return TRect{16, 758, SCREEN_W - 32, 40}; }  // d71: under the grid's page line
}  // namespace setui

class SettingsScreen {
 public:
  void enter();  // called each time it is opened, to clear any armed button
  void render(ToolsHost& host, ToolsCanvas& c);
  // Returns true if the tap changed something and the screen needs repainting;
  // leaving is handled by the shell, which owns the back button.
  bool onTap(ToolsHost& host, int x, int y);
  // The shell offers the back tap here first. True means it was consumed going
  // up a page rather than out of settings altogether.
  bool back();
  // True while on the one page whose leaving can release the card's bus (and
  // with it re-initialise the panel). The shell asks before calling back(), so
  // it knows whether the repaint after it must be a full one.
  bool onBusPage() const { return _page == 4; }
  // Leaving settings altogether, however that happens: the files page owns a
  // running access point and a possibly-claimed SD bus, and neither may
  // outlive the screen that started them.
  void leave();

  // The files page runs a web server, so settings needs loop time -- the only
  // page here that does. Returns true when the screen wants repainting after
  // the tick (the card was let go and the summary has changed).
  bool wantsTick() const {
    return _page == 4 || _page == 6 || _page == 9 || _rsi.wantsTick() || _clockStep == 1;
  }

  // The setup steps, from the first boot of a new device (fromBoot: the last
  // step and the back corner on the first one lead to the hub) or from
  // Settings > DEVICE > Setup (they lead back to settings).
  void startSetup(bool fromBoot);
  // True once a boot-started setup has been finished or left: the shell
  // goes to the hub instead of the settings root.
  bool setupFinished() {
    const bool f = _setupLeft;
    _setupLeft = false;
    return f;
  }
  bool hostSkipAsk() const { return _skipAsk; }
  bool inSetup() const { return _page >= 10 && _page < 10 + setui::SETUP_STEPS; }
  bool hostWifiPrompt() const { return _wifiPromptTitle != nullptr; }
  bool inTour() const { return _page >= setui::TOUR_PAGE0 && _page < setui::TOUR_PAGE0 + 4; }
  bool tick(ToolsHost& host);

#ifdef TOYBOX_HOST
  void hostOpenLock() { _page = 1; }
  void hostOpenSleep() { _page = 23; }
  void hostOpenLockPic(ToolsHost& host) {
    enterWall(host);
    _page = 5;
  }
  int hostPage() const { return _page; }
  fweb::FilesServer& hostFiles() { return _files; }
  cweb::ClockServer& hostClock() { return _clock; }
  uint8_t hostNetStage() const { return _netStage; }
  uint8_t hostPhoneMode() const { return _phoneMode; }
  syncpg::ReadestSignIn& hostSignIn() { return _rsi; }
  uint8_t hostClockStep() const { return _clockStep; }
  uint8_t hostKoCheck() const { return _koCheck; }
  kosync::Result hostKoRes() const { return _koRes; }
  void hostWifiPromptClear() { _wifiPromptTitle = nullptr; }
  uint8_t hostUpStage() const { return _upStage; }
#endif

 private:
  void renderLock(ToolsHost& host, ToolsCanvas& c);
  bool tapLock(ToolsHost& host, int x, int y);
  void renderSleep(ToolsCanvas& c);
  bool tapSleep(ToolsHost& host, int x, int y);
  void renderWall(ToolsHost& host, ToolsCanvas& c);
  bool setupStepDone(ToolsHost& host, int step);
  void renderSkipAsk(ToolsCanvas& c, int step);
  void backFromPhone();
  void drawThumbGrid(ToolsHost& host, ToolsCanvas& c, const char* srcKey, bool have);
  bool tapWall(ToolsHost& host, int x, int y);
  void enterWall(ToolsHost& host);
  void renderLockPic(ToolsHost& host, ToolsCanvas& c);
  bool tapLockPic(ToolsHost& host, int x, int y);
  bool tapPicFit(ToolsHost& host, int x, int y, bool lock);  // d77: Fit | Fill
  bool _picFitDone = false;  // the chips already repainted in full
  void renderApps(ToolsHost& host, ToolsCanvas& c);
  bool tapApps(ToolsHost& host, int x, int y);
  void renderDash(ToolsHost& host, ToolsCanvas& c);
  void renderSync(ToolsHost& host, ToolsCanvas& c);
  bool tapSync(ToolsHost& host, int x, int y);
  bool wantSignIn(ToolsHost& host, syncpg::Want want, uint8_t back);
  bool tapDash(ToolsHost& host, int x, int y);
  void renderFiles(ToolsHost& host, ToolsCanvas& c);
  bool tapFiles(ToolsHost& host, int x, int y);
  void leaveFiles();
  void renderClock(ToolsHost& host, ToolsCanvas& c);
  bool tapClock(ToolsHost& host, int x, int y);
  bool netReady(ToolsHost& host);
  void leaveClock();
  void renderUpdate(ToolsHost& host, ToolsCanvas& c);
  bool tapUpdate(ToolsHost& host, int x, int y);
  bool tickUpdate(ToolsHost& host);
  void leaveUpdate(ToolsHost* host);
  static void onProgress(void* ctx, uint8_t stage, uint32_t done, uint32_t total);
  void renderFont(ToolsHost& host, ToolsCanvas& c);
  bool tapFont(ToolsHost& host, int x, int y);
  void enterFont(ToolsHost& host);
  void openFiles(ToolsHost& host);

  // Erasing every score on the device deserves a second tap, not a second
  // screen: the button asks, and any other tap takes the question away.
  bool _armed = false;
  const char* _note = nullptr;
  // The PAGE chip's note is composed rather than picked from a table: it
  // states how far back the page goes, which the chip itself cannot say.
  char _pageNote[96] = {};
  char _coverNote[96] = {};
  // 0 = settings, 1 = lock, 2 = wallpaper, 3 = apps, 4 = files,
  // 5 = the lock screen's picture, off the card, 6 = the clock,
  // 7 = which text to dress, 8 = the families to dress it in,
  // 9 = update & about, 10..16 = the setup steps, 20 = charging dashboard,
  // 21 = reading sync, 22 = home screen style, 23 = sleep & wake
  uint8_t _page = 0;
  uint8_t _tab = 0;  // which settings tab is open (v2)
  bool _setupBoot = false;  // the setup steps were started by a new device
  bool _setupLeft = false;  // ...and have just been left: go to the hub
  bool _setupPhone = false; // ...as "With my phone": leaving it goes on to Reading sync
  bool _skipAsk = false;    // d73: a connection step's Skip is asking first
  bool _syncOffChosen = false;  // d76: Off tapped on setup's Reading sync: that is done
  // d59: the phone page's cards (cweb::M_*) and the page it goes back to.
  uint8_t _phoneMode = 0;
  uint8_t _phoneBack = 0;
  // d62 (owner): a KOReader account from the phone is checked with its server
  // before it counts -- 0 none, 1 checking (the next tick asks), 2 answered.
  uint8_t _koCheck = 0;
  kosync::Result _koRes = kosync::Result::Ok;
  kosync::Use _koPrev = kosync::Use::Off;
  void openPhone(ToolsHost& host, uint8_t mode, uint8_t back, bool tryHome);
  void leavePhone(ToolsHost& host);
  bool phoneDone() const;
  const char* scanLine() const;
  // Readest's code sign-in, on the sync page and the setup's sync step.
  syncpg::ReadestSignIn _rsi;
  // The setup's clock step: 0 idle, 1 asking the internet (the next tick
  // blocks on it), 2 answered (_clockRes). Tried by itself once per setup.
  uint8_t _clockStep = 0;
  bool _clockTried = false;
  homenet::Result _clockRes = homenet::Result::Ok;
  void renderHomeStyle(ToolsHost& host, ToolsCanvas& c);
  void renderDown(ToolsHost& host, ToolsCanvas& c);
  bool tapDown(ToolsHost& host, int x, int y);
  void clockInfo(ToolsHost& host);
  bool tapHomeStyle(ToolsHost& host, int x, int y);
  void renderSetup(ToolsHost& host, ToolsCanvas& c);
  bool tapSetup(ToolsHost& host, int x, int y);
  lock::Config _lock;
  // The card's offerings, read once on entering the page: the card is powered
  // per call, and re-listing on every repaint would strobe it. Pages 2 and 5
  // are never open at the same time, so they share the one buffer.
  int8_t _wallN = -1;
  int8_t _wallPage = 0;  // which page of card pictures is up
  // d30: the wallpaper grid's miniatures for the page that is up, read from
  // the card on entering the page and on turning it (never while drawing).
  uint8_t* _thumbs = nullptr;
  uint8_t _thumbOk = 0;  // a bit per cell
  void loadThumbs(ToolsHost& host);
  char _wallNames[setui::WALL_MAX][ToolsHost::SD_NAME_LEN] = {};
  // The files page's access point. Held by value, started on entering the
  // page and stopped on every way out of it.
  fweb::FilesServer _files;
  bool _filesOk = false;
  // d37: the Wi-Fi popup (no home Wi-Fi saved / it did not connect); any tap
  // takes it down.
  const char* _wifiPromptTitle = nullptr;
  const char* _wifiPromptSub = nullptr;
  void wifiPrompt(ToolsHost& host, bool homeFailed, bool clockPage);
  void drawWifiPrompt(ToolsCanvas& c);
  bool _filesSawClient = false;
  // The clock page's access point, on the same terms. Two access points are
  // never up at once: both pages are reached from the root and every way out
  // of one goes through its own stop().
  // The card's font families, read once on entering the page: reading them
  // claims the card's bus and takes the panel with it, and doing that on every
  // repaint would strobe the screen.
  char _fontNames[setui::FONT_MAX][32] = {};
  int8_t _fontN = -1;
  int8_t _fontPage = 0;
  // Which of the five faces the list is choosing for.
  int8_t _fontSlot = 0;
  cweb::ClockServer _clock;
  bool _clockOk = false;
  bool _clockSawClient = false;
  bool _clockSawSet = false;
  // The clock from the internet: 0 = not asked, 1 = asked (the "connecting"
  // screen is up; the next tick does the blocking work), 2 = answered.
  uint8_t _netStage = 0;
  homenet::Result _netResult = homenet::Result::Ok;
  char _netName[homenet::SSID_MAX] = {};
  // The update page: 0 = the page, 1 = checking (the next tick does the
  // blocking work), 2 = what the check found, 3 = installing (the tick blocks,
  // repainting the bar as bytes land), 4 = installed or not, 5 = the computer
  // page, 6 = joining the home Wi-Fi for it (the next tick), 7 = reading the
  // card (the next tick), 8 = what the card holds, 9 = installing from it
  // (the tick blocks), 10 = installed from the card or not.
  uint8_t _upStage = 0;
  ota::Card _card;
  ota::Err _upErr = ota::Err::Ok;
  ota::Check _upCheck;
  uint8_t _upPart = 0;  // which file the bar is filling: 0 app, 1 fonts
  uint32_t _upDone = 0, _upTotal = 0, _upPainted = 0;
  uint8_t _lanSeen = 0xFF;  // the computer page's phase at the last repaint
  uint32_t _lanPainted = 0;
  char _upRolled[ota::VER_MAX] = {};  // a version that would not start, once
  ToolsHost* _upHost = nullptr;       // for the progress callback
  ToolsHost* _fontHost = nullptr;     // the font page's preview face, let go on back()
};
