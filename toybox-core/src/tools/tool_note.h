// Notes: write or dictate on your phone, read and tick off on the fridge.
//
// Three screens — the note list, the rendered note (paged, with checkboxes you
// can tap), and the pairing screen that puts the editor on your phone.
#pragma once
#include "card_text.h"
#include "flash_qr.h"
#include "help.h"
#include "import_screen.h"
#include "lockscreen.h"
#include "note_md.h"
#include "note_store.h"
#include "note_web.h"
#include "reader_menu.h"
#include "tools_draw.h"

namespace nui {
// list
inline constexpr int LIST_X = 20, LIST_Y = 56, LIST_W = 440, ROW_H = 46;
inline constexpr int DEL_W = 34;
inline constexpr int PANEL_X = 20, PANEL_W = 440;
// Two ways in, side by side: the phone, and a file already on the card. WRITE
// keeps the wider half because it is the one most people use and the one the
// three steps below the rule are about.
// d19: at the foot (owner), the list above them.
inline constexpr TRect WRITE_BTN{PANEL_X, 672, 268, 72};
inline constexpr TRect CARD_BTN{PANEL_X + 280, 672, 160, 72};

// the card list: the same rows as the note list, under a line saying where
// they came from -- the folder is half the instruction, and a screen that just
// lists two file names does not say which folder they were found in.
inline constexpr int CARD_CAP_Y = 56, CARD_LIST_Y = 96;
inline constexpr TRect CARD_DONE{PANEL_X, 700, PANEL_W, 72};
inline TRect cardRow(int i) {
  return TRect{LIST_X, CARD_LIST_Y + i * ROW_H, LIST_W, ROW_H - 6};
}

// view
inline constexpr TRect BODY{20, 60, 440, 582};
inline constexpr TRect PREV_BTN{20, 654, 130, 50};
inline constexpr TRect NEXT_BTN{160, 654, 130, 50};
inline constexpr TRect PIN_BTN{20, 716, 150, 50};
inline constexpr TRect EDIT_BTN{190, 716, 150, 50};
// The text size, cycled in place: normal, large, largest. It lives here and
// not in settings because the note you are looking at is the only preview
// that means anything, and the change lands on it immediately.
inline constexpr TRect SIZE_BTN{360, 716, 100, 50};

// "what should happen to this note" prompt, shown once per arrival. Two
// choices and nothing else, so they are sized and spread like two cards; at 84
// and 72 px they huddled in the upper half and left 300 px of blank panel.
inline constexpr TRect PINNOW_BTN{60, 320, 360, 120};
inline constexpr TRect KEEP_BTN{60, 540, 360, 120};

// the "which way up" step, drawn over the note itself at whatever rotation is
// being tried. Anchored to the bottom-left and bottom-right of the *rotated*
// canvas rather than to fixed numbers, because the canvas is 480x800 at two of
// the four angles and 800x480 at the other two.
inline constexpr int ORIENT_H = 60, ORIENT_M = 20;
inline TRect turnRect(int w, int h) {
  return TRect{ORIENT_M, h - ORIENT_H - ORIENT_M, 200, ORIENT_H};
}
inline TRect keepRect(int w, int h) {
  return TRect{w - 200 - ORIENT_M, h - ORIENT_H - ORIENT_M, 200, ORIENT_H};
}
// The text size, adjustable right here: this screen shows the note exactly as
// the sleeping panel will wear it, which makes it the best place there is to
// decide how big the words should be. Top-right, clear of both bands.
inline TRect orientSizeRect(int w, int h) {
  (void)h;
  return TRect{w - 84, 16, 68, 56};
}

// pairing
inline constexpr int QR_X = 110, QR_Y = 140, QR_SIZE = 260;
// The way out sits in the bottom band on every screen that has one. White space
// above a bottom-anchored action reads as breathing room; the same white space
// below it reads as a screen that stopped early.
inline constexpr TRect ALT_BTN = importui::ALT_BTN;  // v2: the shared phone page (kit "NotesPair")
inline constexpr TRect DONE_BTN = importui::DONE_BTN;

// d30 (kit "Notes, list"): two lines a note -- its name, and how far along
// it is -- so the rows are taller than the card list's.
inline constexpr int NOTE_ROW_H = 72;
// d77: the hold menu's three buttons, stacked under the note's name.
inline constexpr int MENU_BTN_H = 56, MENU_GAP = 12;
inline constexpr int MENU_EXTRA = 3 * MENU_BTN_H + 2 * MENU_GAP + 8;
inline TRect menuRect(int bottom, int k) {
  return TRect{28, bottom - 28 - MENU_EXTRA + 8 + k * (MENU_BTN_H + MENU_GAP), 480 - 56, MENU_BTN_H};
}
inline TRect rowRect(int i) { return TRect{LIST_X, LIST_Y + i * NOTE_ROW_H, LIST_W, NOTE_ROW_H - 6}; }
inline TRect delRect(int i) {
  return TRect{LIST_X + LIST_W - DEL_W - 4, LIST_Y + i * NOTE_ROW_H + 12, DEL_W, NOTE_ROW_H - 30};
}
}  // namespace nui


// The two buttons on the live pinned screen. Bottom-left, out of the way of the
// note itself, which owns the rest of the panel.
//
// UNPIN is here because this is the screen you are looking at when you decide
// you are finished with a note. Sending someone to the notes list to find the
// note they are already reading, to press a button that says the opposite of
// what they want, is the kind of path that gets designed and never walked.
inline constexpr TRect PINNED_HUB{20, 748, 96, 44};
// d38 (owner): Unpin is a hold, so a stray tap on the lock screen cannot undo
// the pin; the button says so.
inline constexpr TRect PINNED_UNPIN{126, 748, 140, 44};
inline constexpr const char* PINNED_HINT = "tap: tick or cross";
inline constexpr const char* PINNED_LOCK = "power re-locks";

// Paints the pinned note edge to edge, with no app chrome — this is what stays
// on the panel after the device powers down, and also what you see the moment
// you wake it. `live` is the difference: awake, the footer says what the finger
// and the button will do and offers a way into the hub; asleep, it carries only
// what is still true an hour later. Returns false when nothing is pinned (or the
// pinned note has since been deleted), so the caller can fall back to its own
// goodbye screen.
inline bool drawPinnedFullScreen(ToolsCanvas& c, bool live = false) {
  char name[note::NAME_LEN + 1];
  if (!note::getPinned(name)) return false;
  String body;
  if (!note::load(name, body) || body.length() == 0) return false;

  // Runs once, on the way to power-off. A permanent block table would cost the
  // e-reader ~1.2 KB for every second it is not shutting down.
  nmd::Block* blocks = (nmd::Block*)malloc(sizeof(nmd::Block) * nmd::MAX_BLOCKS);
  if (!blocks) return false;
  const int n = nmd::parse(body.c_str(), blocks, nmd::MAX_BLOCKS);
  const TRect area{34, 26, c.width() - 68, c.height() - 76};
  nmd::render(c, body.c_str(), blocks, n, 0, area, nullptr, 0, nullptr);
  free(blocks);

  c.drawLine(34, c.height() - 58, c.width() - 34, c.height() - 58, 1, true);
  if (live) {
    // The note's own heading already names it, so the footer spends its width on
    // the two things a hand can do instead.
    c.button(PINNED_HUB.x, PINNED_HUB.y, PINNED_HUB.w, PINNED_HUB.h, "Hub", false, TS_MED);
    c.button(PINNED_UNPIN.x, PINNED_UNPIN.y, PINNED_UNPIN.w, PINNED_UNPIN.h, "Hold: unpin", false,
             TS_MED);
    // d38 (owner): the footer says what a tap on a line does -- tick a box,
    // cross out a line -- and that power locks it again. Right-aligned, and
    // clipped short of the buttons in any face.
    const int room = c.width() - 34 - (PINNED_UNPIN.x + PINNED_UNPIN.w + 10);
    for (int k = 0; k < 2; k++) {
      const char* t = k == 0 ? PINNED_HINT : PINNED_LOCK;
      const int tw = c.textWidth(t, TS_SMALL, k == 0);
      const int w = tw < room ? tw : room;
      c.textClipped(c.width() - 34 - w, c.height() - (k == 0 ? 48 : 26), w, t, TS_SMALL, true, k == 0);
    }
  } else {
    // The sleeping panel carries only what is still true hours later: how warm
    // the room is and how much charge is left. No clock -- see lock::footer --
    // and no note name either, because the note is right there above it and
    // almost every one opens with a heading that says the same thing. What is
    // left is a note, and one quiet line under it.
    char status[48];
    const int n = lock::footer(status, sizeof(status), lock::config(), lock::read(), false);
    if (n > 0)
      c.text(c.width() - 34 - c.textWidth(status, TS_SMALL), c.height() - 34, status,
             TS_SMALL, true);
  }
  return true;
}

// Applies a tap to the pinned note without any app being open -- this is what
// the lock screen calls when a finger wakes the device. Renders once to work
// out where the lines are, edits the note, and leaves the repaint to the
// caller. Returns false when the tap missed, so nothing needs redrawing.
inline bool tapPinnedFullScreen(ToolsCanvas& c, int x, int y) {
  char name[note::NAME_LEN + 1];
  if (!note::getPinned(name)) return false;
  String body;
  if (!note::load(name, body) || body.length() == 0) return false;

  nmd::Block* blocks = (nmd::Block*)malloc(sizeof(nmd::Block) * nmd::MAX_BLOCKS);
  if (!blocks) return false;
  nmd::CheckHit hits[24];
  int hitCount = 0;
  const int n = nmd::parse(body.c_str(), blocks, nmd::MAX_BLOCKS);
  const TRect area{34, 26, c.width() - 68, c.height() - 76};
  nmd::render(c, body.c_str(), blocks, n, 0, area, hits, 24, &hitCount);

  bool changed = false;
  for (int i = 0; i < hitCount && !changed; i++) {
    if (!hits[i].box.hit(x, y)) continue;
    // Heap, not static: this runs for a fraction of a second on the way out of
    // sleep, and 4 KB held for ever is exactly what the rest of the tool goes
    // to such lengths to avoid.
    char* buf = (char*)malloc(note::MAX_BYTES + 8);
    if (!buf) break;
    int len = (int)body.length();
    if (len > note::MAX_BYTES) len = note::MAX_BYTES;
    memcpy(buf, body.c_str(), len);
    buf[len] = 0;
    const int nl = nmd::applyTap(buf, len, note::MAX_BYTES, blocks[hits[i].block]);
    if (nl >= 0) {
      buf[nl] = 0;
      note::save(name, buf, nl);
      changed = true;
    }
    free(buf);
  }
  free(blocks);
  return changed;
}

class NoteTool : public ToolApp {
 public:
  int fontSlot() const override { return ToolsHost::FONT_NOTES; }
  const char* title() const override {
    switch (_screen) {
      case Screen::View: return _name;
      case Screen::Orient: return "WHICH WAY UP";
      case Screen::Card: return "FROM THE CARD";
      case Screen::Pair: return "NOTES";
      default: return "NOTES";
    }
  }

  void enter(ToolsHost& h) override {
    ToolApp::enter(h);
    tfs::begin();
    note::ensureSample();
    // Leaving straight for the hub from the card screen skips closeCard().
    free(_cardFiles);
    _cardFiles = nullptr;
    _cardCount = 0;
    _screen = Screen::List;
    // d18: the how-to that crowded the list's foot is a card now, shown the
    // first time and behind the "?" after that.
    _help = !help::suppressed(prefs(), "nt");
    refreshList();
  }

  // Two screens tick: pairing (the web server) and the which-way-up step,
  // which follows the accelerometer while its question is open.
  bool wantsTick() const override {
    return _screen == Screen::Pair || (_screen == Screen::Orient && _gyro);
  }

  // Settings sends people here for the lock screen picture: the phone's page
  // carries the uploader, and there is no reason for a second one.
  bool openPairing() override {
    openPair();
    return true;
  }

  void tick() override {
    if (_screen == Screen::Orient) return tickOrient();
    if (_screen != Screen::Pair) return;
    _net.loop();
    // The moment a phone is on the access point, step two is the useful screen
    // and step one is a picture of a thing already done. The device can see
    // this, so it should not be asking.
    if (!_altQr && !_got && !_net.home() && _net.hasClient()) {
      _altQr = true;
      host().beep(1);
      host().refresh(true);
      return;
    }
    if (_net.received()) {
      // A save landed: show it immediately, so the phone edit and the panel
      // stay in step without the user tapping anything.
      _net.clearReceived();
      _gotBytes = _net.lastBytes();
      strncpy(_gotName, _net.lastName(), note::NAME_LEN);
      _gotName[note::NAME_LEN] = 0;
      _got = true;
      _answered = false;
      _pinnedIt = false;
      if (_net.lastPin()) {
        // d77 (owner): "Pin on the Sticky" was ticked on the phone -- pinned
        // at the last way up, no question on the panel.
        note::setPinned(_gotName);
        _pinnedIt = true;
        _answered = true;
      }
      host().beep(3);
      host().refresh(true);
    }
  }

  void render(ToolsCanvas& c) override {
    // The orientation step owns the whole panel: it is showing the note the
    // size and shape it will be asleep, and a top bar in the app's own
    // orientation would be a lie sitting on top of it.
    if (_screen == Screen::Orient) return renderOrient(c);
    host().topBar(title(), _screen == Screen::List);
    if (_help && _screen == Screen::List) {
      static const help::Text t{{
                                    "Notes come from your phone.",
                                    "",
                                    "Tap WRITE and scan the code:",
                                    "the editor opens by itself.",
                                    "Type, or dictate with the",
                                    "phone's mic key.",
                                    "",
                                    "CARD reads .md and .txt in /notes.",
                                    "",
                                    "Tap a line to tick or cross it.",
                                    "A dot marks the pinned note.",
                                    "Hold a note to pin, edit, delete.",
                                },
                                false,
                                6};
      help::render(c, t, "NOTES");
      return;
    }
    switch (_screen) {
      case Screen::List: renderList(c); break;
      case Screen::View: renderView(c); break;
      case Screen::Card: renderCard(c); break;
      default: renderPair(c); break;
    }
  }

  void onTap(int x, int y) override {
    // No back button here: the only ways out are the two buttons on it, and
    // both leave the panel the right way up again.
    if (_screen == Screen::Orient) return tapOrient(x, y);
    if (_screen == Screen::List && _menu >= 0) return tapMenu(x, y);  // d77: the menu first
    if (_help && _screen == Screen::List && !host().isBackTap(x, y)) {
      const help::Tap t = help::hit(x, y);
      if (t == help::Tap::None) return;
      if (t == help::Tap::Toggle) {
        host().beep(0);
        host().refreshUi();
        return;
      }
      if (t == help::Tap::Never) help::suppress(prefs(), "nt");
      _help = false;
      host().beep(1);
      host().refreshUi();
      return;
    }
    if (host().isBackTap(x, y)) {
      if (_screen == Screen::View) {
        closeNote();
      } else if (_screen == Screen::Pair) {
        closePair();
      } else if (_screen == Screen::Card) {
        closeCard();
      } else {
        host().beep(1);
        host().goHub();
      }
      return;
    }
    switch (_screen) {
      case Screen::List: tapList(x, y); break;
      case Screen::View: tapView(x, y); break;
      case Screen::Card: tapCard(x, y); break;
      default: tapPair(x, y); break;
    }
  }

#ifdef TOYBOX_HOST
  bool hostNetHome() const { return _net.home(); }
  // d77: the phone's Send (with or without "Pin on the Sticky"), the hold
  // menu's buttons, and which note the phone page was asked to open on.
  void hostPhoneSave(const char* n, int bytes, bool pin) {
    _net.hostNoAutoNote();
    _net.fakeResult(n, bytes, pin);
  }
  const char* hostEditName() const { return _net.editName(); }
  TRect hostMenuRect(int k) const { return nui::menuRect(_menuBottom, k); }
  bool hostMenuUp() const { return _menu >= 0; }
  void hostRefreshList() { refreshList(); }
  int hostListIndex(const char* name) const {
    for (int i = 0; i < _count; i++)
      if (strcmp(_infos[i].name, name) == 0) return i;
    return -1;
  }
  bool hostNetUp() const { return _netOk; }
  // Where the preview harness should aim to hit a given kind of line. The tap
  // bands are laid out from the text metrics, so a harness that hard-codes a y
  // only tests the fonts it was written against -- and the CrossPoint pass
  // renders the same screens with faces twice as tall.
  int hostLineY(nmd::Type want) const {
    for (int i = 0; i < _hitCount; i++)
      if (_blocks[_hits[i].block].type == want) return _hits[i].box.y + _hits[i].box.h / 2;
    return -1;
  }
#endif

 private:
  enum class Screen : uint8_t { List, View, Pair, Orient, Card };

  // --- list --------------------------------------------------------------
  void refreshList() { _count = note::list(_infos, note::MAX_NOTES); }

  void renderList(ToolsCanvas& c) {
    using namespace nui;
    if (_count == 0) {
      c.textInBox(LIST_X, LIST_Y, LIST_W, 4 * ROW_H, "no notes yet", TS_MED, true);
    }
    char buf[40];
    for (int i = 0; i < _count; i++) {
      const TRect r = rowRect(i);
      const bool pinned = note::isPinned(_infos[i].name);
      // Hairlines between rows, not boxes around them -- the hub's language,
      // the same one the shelves and the settings pages speak now. The pinned
      // note keeps its dot and gains the thin side-rule the readers use for
      // "you are here", which is exactly what pinned means on this device.
      if (pinned) c.fillRect(r.x - 8, r.y + 6, 3, r.h - 12, true);
      if (i + 1 < _count) c.fillRect(r.x, r.y + r.h + 2, r.w, 1, true);
      int nameX = r.x + 10;
      if (pinned) {  // a filled dot marks the note left on the screen
        c.fillCircle(r.x + 16, r.y + r.h / 2, 6, true);
        nameX = r.x + 32;
      }
      const TSize nsz = scriptFloor(_infos[i].name, TS_MED);
      c.textClipped(nameX, r.y + 6, r.w - DEL_W - 24 - (nameX - r.x), _infos[i].name, nsz, true, true);

      // Under the name: how far along it is, and whether it is the pinned one.
      const int tasks = _infos[i].todo + _infos[i].done;
      if (tasks > 0)
        snprintf(buf, sizeof(buf), "%d of %d left%s", _infos[i].todo, tasks, pinned ? " \xc2\xb7 pinned" : "");
      else
        snprintf(buf, sizeof(buf), "%d chars%s", _infos[i].bytes, pinned ? " \xc2\xb7 pinned" : "");
      c.text(nameX, r.y + 40, buf, TS_SMALL, true);

      // The x stands alone. It is still the whole delRect to a finger; the
      // frame around it was decoration, and eight frames a page was a wall.
      const TRect d = delRect(i);
      c.textInBox(d.x, d.y, d.w, d.h, "x", TS_MED, true);
    }

    c.button(WRITE_BTN.x, WRITE_BTN.y, WRITE_BTN.w, WRITE_BTN.h, "Write", true, TS_LARGE);
    c.button(CARD_BTN.x, CARD_BTN.y, CARD_BTN.w, CARD_BTN.h, "Card", false, TS_LARGE);
    // d18: the how-to panel is the "?" card now; the count stays.
    snprintf(buf, sizeof(buf), "%d notes", _count);
    c.textCentered(c.width() / 2, WRITE_BTN.y + WRITE_BTN.h + 16, buf, TS_SMALL, true);
    if (_menu >= 0 && _menu < _count) renderMenu(c);
  }

  // d77 (owner): hold a note in the list for Pin / Edit on phone / Delete.
  void onHold(int x, int y) override {
    if (_screen != Screen::List || _help || _menu >= 0) return;
    for (int i = 0; i < _count; i++)
      if (nui::rowRect(i).hit(x, y) && !nui::delRect(i).hit(x, y)) {
        _menu = (int8_t)i;
        host().beep(1);
        host().refresh(false);
        return;
      }
  }

  void renderMenu(ToolsCanvas& c) {
    using namespace nui;
    c.fade();
    const bool pinned = note::isPinned(_infos[_menu].name);
    const int bottom = chrome2::banner(c, c.height() / 2, chrome2::BI_NONE, "NOTE", _infos[_menu].name,
                                       nullptr, MENU_EXTRA);
    for (int k = 0; k < 3; k++) {
      const TRect r = menuRect(bottom, k);
      static const char* const L[3] = {nullptr, "Edit on phone", "Delete"};
      c.button(r.x, r.y, r.w, r.h, k == 0 ? (pinned ? "Unpin" : "Pin on the screen") : L[k], k == 0,
               TS_MED);
    }
    _menuBottom = bottom;
  }

  void tapMenu(int x, int y) {
    using namespace nui;
    const int i = _menu;
    _menu = -1;
    if (menuRect(_menuBottom, 0).hit(x, y)) {
      if (note::isPinned(_infos[i].name)) {
        note::setPinned("");
        host().beep(1);
        host().refreshUi();
        return;
      }
      note::setPinned(_infos[i].name);
      _returnTo = Screen::List;
      return openOrient();
    }
    if (menuRect(_menuBottom, 1).hit(x, y)) {
      char nm[note::NAME_LEN + 1];
      strncpy(nm, _infos[i].name, note::NAME_LEN);
      nm[note::NAME_LEN] = 0;
      return openPair(nm);
    }
    if (menuRect(_menuBottom, 2).hit(x, y)) {
      note::remove(_infos[i].name);
      refreshList();
      host().beep(2);
      host().refreshUi();
      return;
    }
    host().beep(0);  // anywhere else: the menu goes
    host().refreshUi();
  }

  void tapList(int x, int y) {
    using namespace nui;
    if (_menu >= 0) return tapMenu(x, y);
    if (host().isHelpTap(x, y)) {
      _help = true;
      host().beep(1);
      host().refreshUi();
      return;
    }
    for (int i = 0; i < _count; i++) {
      if (delRect(i).hit(x, y)) {
        note::remove(_infos[i].name);
        refreshList();
        host().beep(2);
        host().refreshUi();
        return;
      }
      if (rowRect(i).hit(x, y)) return openNote(i);
    }
    if (WRITE_BTN.hit(x, y)) return openPair();
    if (CARD_BTN.hit(x, y)) return openCard();
  }

  // --- from the card -----------------------------------------------------
  // A .md or .txt file in /notes on the card, brought in as a note. The phone
  // flow needs the device's wifi up and a phone in your hand; this one needs
  // neither, which is the whole point of it -- a note written on a laptop, or
  // on the project's own web page, arrives by carrying the card.
  void openCard() {
    if (!_cardFiles)
      _cardFiles = (char(*)[cardtext::NAME_LEN])malloc(cardtext::MAX_FILES *
                                                       cardtext::NAME_LEN);
    _cardCount = _cardFiles ? cardtext::list(host(), cardtext::NOTES_DIR, _cardFiles,
                                             cardtext::MAX_FILES)
                            : -1;
    _cardMsg = nullptr;
    _screen = Screen::Card;
    host().beep(_cardCount > 0 ? 1 : 2);
    // Listing borrows the SD bus, which resets the panel: the paint that
    // follows has to be a full one.
    host().refresh(true);
  }

  void closeCard() {
    free(_cardFiles);
    _cardFiles = nullptr;
    _cardCount = 0;
    _screen = Screen::List;
    refreshList();
    host().beep(1);
    host().refresh(true);
  }

  void renderCard(ToolsCanvas& c) {
    using namespace nui;
    c.text(LIST_X, CARD_CAP_Y, "/notes on the card", TS_MED, true);
    c.drawLine(LIST_X, CARD_LIST_Y - 12, LIST_X + LIST_W, CARD_LIST_Y - 12, 1, true);
    if (_cardCount < 0) {
      c.textInBox(LIST_X, CARD_LIST_Y, LIST_W, 200, "no card", TS_LARGE, true, true);
      c.textInBox(LIST_X, CARD_LIST_Y + 120, LIST_W, 80, "put a FAT32 card in the slot",
                  TS_MED, true);
    } else if (_cardCount == 0) {
      c.textInBox(LIST_X, CARD_LIST_Y, LIST_W, 200, "no files here", TS_LARGE, true, true);
      c.textInBox(LIST_X, CARD_LIST_Y + 120, LIST_W, 80, "notes are .md or .txt files",
                  TS_MED, true);
    }
    for (int i = 0; i < _cardCount; i++) {
      const TRect r = cardRow(i);
      if (i + 1 < _cardCount) c.fillRect(r.x, r.y + r.h + 2, r.w, 1, true);
      const TSize nsz = scriptFloor(_cardFiles[i], TS_MED);
      c.text(r.x + 10, r.y + (r.h - c.textHeight(nsz)) / 2, _cardFiles[i], nsz, true);
    }

    // What just happened, if anything did. It sits above the way out rather
    // than over the list, because the list is what you tap next.
    if (_cardMsg) c.textInBox(PANEL_X, CARD_DONE.y - 88, nui::PANEL_W, 40, _cardMsg, TS_MED, true);
    c.text(PANEL_X, CARD_DONE.y - 40, "tap a file to bring it in", TS_MED, true);
    c.button(CARD_DONE.x, CARD_DONE.y, CARD_DONE.w, CARD_DONE.h, "Done", true, TS_LARGE);
  }

  void tapCard(int x, int y) {
    using namespace nui;
    if (CARD_DONE.hit(x, y)) return closeCard();
    for (int i = 0; i < _cardCount; i++)
      if (cardRow(i).hit(x, y)) return importFromCard(i);
  }

  void importFromCard(int idx) {
    char name[note::NAME_LEN + 1];
    char raw[cardtext::NAME_LEN];
    cardtext::stem(_cardFiles[idx], raw, sizeof(raw));
    note::sanitizeName(raw, name);

    // Eight is the whole shelf. A ninth note would be written and then never
    // listed, which looks exactly like the import having failed silently --
    // so it is refused out loud instead. Overwriting a note of the same name
    // is allowed: that is a person updating a note they already have.
    if (!noteExists(name) && _count >= note::MAX_NOTES) {
      _cardMsg = "no room -- delete a note first";
      host().beep(2);
      host().refreshUi();
      return;
    }

    char* buf = (char*)malloc(note::MAX_BYTES + 1);
    if (!buf) {
      _cardMsg = "not enough memory";
      host().beep(2);
      host().refreshUi();
      return;
    }
    const int n = cardtext::read(host(), cardtext::NOTES_DIR, _cardFiles[idx], buf,
                                 note::MAX_BYTES);
    if (n <= 0) {
      free(buf);
      _cardMsg = "could not read that file";
      host().beep(2);
      host().refresh(true);  // the read borrowed the bus even when it failed
      return;
    }
    const bool ok = note::save(name, buf, (size_t)n);
    free(buf);
    if (!ok) {
      _cardMsg = "could not save it";
      host().beep(2);
      host().refresh(true);
      return;
    }
    refreshList();
    snprintf(_cardMsgBuf, sizeof(_cardMsgBuf), "%s -- %d characters", name, n);
    _cardMsg = _cardMsgBuf;
    host().beep(3);
    host().refresh(true);
  }

  static bool noteExists(const char* name) {
    char p[64];
    note::path(p, sizeof(p), name);
    return tfs::exists(p);
  }

  // --- view --------------------------------------------------------------
  void openNote(int idx) {
    strncpy(_name, _infos[idx].name, note::NAME_LEN);
    _name[note::NAME_LEN] = 0;
    if (!loadBody()) {
      host().beep(2);
      return;
    }
    _pageDepth = 0;
    _pageStack[0] = 0;
    _screen = Screen::View;
    host().beep(1);
    host().refreshUi();
  }

  bool loadBody() {
    if (!_buf) _buf = (char*)malloc(note::MAX_BYTES + 1);
    if (!_buf) return false;
    String body;
    if (!note::load(_name, body)) {
      free(_buf);
      _buf = nullptr;
      return false;
    }
    size_t n = body.length();
    if (n > note::MAX_BYTES) n = note::MAX_BYTES;
    memcpy(_buf, body.c_str(), n);
    _buf[n] = 0;
    _len = (int)n;
    _blockCount = nmd::parse(_buf, _blocks, nmd::MAX_BLOCKS);
    return true;
  }

  void closeNote() {
    free(_buf);
    _buf = nullptr;
    _screen = Screen::List;
    refreshList();
    host().beep(1);
    host().refreshUi();
  }

  void renderView(ToolsCanvas& c) {
    using namespace nui;
    if (!_buf) return;
    // The note is the owner's words, so it gets the face they chose for
    // notes. The pager and the chrome around it are the firmware's.
    ContentFace cf(host());
    _next = nmd::render(c, _buf, _blocks, _blockCount, _pageStack[_pageDepth], BODY, _hits,
                        kMaxHits, &_hitCount);

    const bool hasNext = _next < _blockCount;
    const bool hasPrev = _pageDepth > 0;
    if (hasPrev || hasNext) {
      c.button(PREV_BTN.x, PREV_BTN.y, PREV_BTN.w, PREV_BTN.h, "< Back", false, TS_MED);
      c.button(NEXT_BTN.x, NEXT_BTN.y, NEXT_BTN.w, NEXT_BTN.h, "More >", hasNext, TS_MED);
      char buf[24];
      snprintf(buf, sizeof(buf), "page %d", _pageDepth + 1);
      c.text(NEXT_BTN.x + NEXT_BTN.w + 24, PREV_BTN.y + 16, buf, TS_MED, true);
    }
    const bool pinned = note::isPinned(_name);
    c.button(PIN_BTN.x, PIN_BTN.y, PIN_BTN.w, PIN_BTN.h, pinned ? "Unpin" : "Pin",
             pinned, TS_MED);
    c.button(EDIT_BTN.x, EDIT_BTN.y, EDIT_BTN.w, EDIT_BTN.h, "Edit", false, TS_MED);
    // The label is the state: one A at each size the body can be.
    sizeButton(c, SIZE_BTN);
  }

  void tapView(int x, int y) {
    using namespace nui;
    if (PIN_BTN.hit(x, y)) {
      // Unpinning is just unpinning. Pinning asks which way up, the same way
      // the phone's prompt does -- it is the same decision and it deserves the
      // same screen rather than a different answer depending on which door you
      // came through.
      if (note::isPinned(_name)) {
        note::setPinned("");
        host().beep(1);
        host().refresh(false);
        return;
      }
      note::setPinned(_name);
      _returnTo = Screen::View;
      return openOrient();
    }
    if (EDIT_BTN.hit(x, y)) {
      free(_buf);
      _buf = nullptr;
      return openPair(_name);
    }
    if (SIZE_BTN.hit(x, y)) {
      const TSize next = nmd::g_body == TS_MED    ? TS_LARGE
                         : nmd::g_body == TS_LARGE ? TS_HUGE
                                                   : TS_MED;
      nmd::setBody(next);
      prefs().putUInt("nt_size", (uint32_t)(next - TS_MED));
      // Bigger lines hold fewer blocks, so the page boundaries just moved;
      // page one is the only page whose start is still true.
      _pageDepth = 0;
      _pageStack[0] = 0;
      host().beep(0);
      host().refresh(false);
      return;
    }
    const bool hasNext = _next < _blockCount;
    if (NEXT_BTN.hit(x, y) && hasNext) {
      if (_pageDepth + 1 < kMaxPages) {
        _pageStack[++_pageDepth] = _next;
        host().beep(0);
        host().refreshUi();
      }
      return;
    }
    if (PREV_BTN.hit(x, y) && _pageDepth > 0) {
      _pageDepth--;
      host().beep(0);
      host().refreshUi();
      return;
    }
    // Tapping any line acts on it: a checkbox flips, anything else is crossed
    // out. Both are written straight back into the note's own Markdown.
    for (int i = 0; i < _hitCount; i++) {
      if (!_hits[i].box.hit(x, y)) continue;
      const int n = nmd::applyTap(_buf, _len, note::MAX_BYTES, _blocks[_hits[i].block]);
      if (n < 0) {
        host().beep(2);
        return;
      }
      _len = n;
      _buf[_len] = 0;
      note::save(_name, _buf, _len);
      _blockCount = nmd::parse(_buf, _blocks, nmd::MAX_BLOCKS);
      host().beep(1);
      host().refreshUi();
      return;
    }
  }

  // --- pairing -----------------------------------------------------------
  // d77: edit names the note the phone page opens on ("Edit on phone").
  void openPair(const char* edit = nullptr) {
    _net.setEdit(edit);
    _screen = Screen::Pair;
    _altQr = false;
    _got = false;
    _answered = false;
    // The home Wi-Fi first when one is saved (owner, as the Picker): the
    // phone keeps its own network. The Sticky's own access point is the backup.
    _netNote = nullptr;
    _netOk = false;
    _net.stop();  // one network at a time: whatever ran before goes first
    if (homenet::canJoin(prefs())) {  // d67: not in Airplane mode
      homenet::wifiName(prefs(), _joinName, sizeof(_joinName));
      _joining = true;
      host().refresh(false);  // "Joining ..." while the radio looks
      _netOk = _net.startHome(prefs(), "/write");
      _joining = false;
      if (!_netOk) {
        _netNote = "the home Wi-Fi did not answer";
        _net.stop();
      }
    }
    if (!_netOk) _netOk = _net.start();
    importui::setWifiPopup(prefs(), _netNote != nullptr);
    host().beep(_netOk ? 1 : 2);
    host().refresh(true);
  }

  void closePair() {
    _net.stop();
    _screen = Screen::List;
    refreshList();
    host().beep(1);
    host().refreshUi();
  }

  void renderPair(ToolsCanvas& c) {
    using namespace nui;
    // "Joining ..." first: while the radio looks for the home Wi-Fi nothing is
    // up yet, and the failure screen drawn then was the owner's 27 Nov report
    // (buttons dead for the wait, then the QR).
    if (_joining) return importui::drawJoining(c, _joinName);
    if (!_netOk) {
      c.textCentered(c.width() / 2, 280, "Could not start Wi-Fi", TS_LARGE, true, true);
      if (_netNote) c.textCentered(c.width() / 2, 330, _netNote, TS_MED, true);
      c.textCentered(c.width() / 2, 370,
                     _netNote ? "and the Sticky's own Wi-Fi did not start" : "the Sticky's own Wi-Fi did not start",
                     TS_MED, true);
      c.button(ALT_BTN.x, ALT_BTN.y, ALT_BTN.w, ALT_BTN.h, "Try again", false, TS_MED);
      c.button(DONE_BTN.x, DONE_BTN.y, DONE_BTN.w, DONE_BTN.h, "Back", true, TS_LARGE);
      return;
    }
    if (_got) return renderPairDone(c);
    if (_net.home()) {
      if (_net.editName()[0]) {
        static const importui::Words E{"Scan to edit on your phone",
                                       {"The note opens on the phone.", "Tap Send - it lands here.",
                                        "Phone edits replace this copy."}};
        return importui::draw(c, _net, false, E, nullptr);
      }
      static const importui::Words W{"Scan to write on your phone",
                                     {"Type or dictate on the phone.", "Tap Send - it lands here.",
                                      "Phone edits replace this copy."}};
      return importui::draw(c, _net, false, W, nullptr);
    }

    // Two steps, and the device moves between them itself when a phone joins
    // its access point: the Wi-Fi code first, then the page's own address
    // (kit "NotesPair": the QR in its shadowed frame, three numbered steps,
    // the dark Done).
    using importui::QR_SIZE;
    using importui::QR_Y;
    static const char* const kSteps[3] = {"Type or dictate on the phone.", "Tap Send - it lands here.",
                                          "Phone edits replace this copy."};
    char buf[64];
    if (_altQr) {
      importui::drawQr(c, _net.url());
      c.textCentered(c.width() / 2, QR_Y + QR_SIZE + 26, "Scan to write on your phone", TS_MED, true, true);
      importui::drawAddress(c, QR_Y + QR_SIZE + 62, _net.url());
      importui::drawSteps(c, QR_Y + QR_SIZE + 150, kSteps);
      c.button(ALT_BTN.x, ALT_BTN.y, ALT_BTN.w, ALT_BTN.h, "Back to the Wi-Fi code", false, TS_MED);
    } else {
      const String wifi = _net.wifiPayload();
      importui::drawQr(c, wifi.c_str());
      c.textCentered(c.width() / 2, QR_Y + QR_SIZE + 26, "Scan to join the Sticky's Wi-Fi", TS_MED, true, true);
      snprintf(buf, sizeof(buf), "%s   key %s", _net.ssid(), _net.password());
      c.textCentered(c.width() / 2, QR_Y + QR_SIZE + 70, buf, TS_MED, true);
      c.textCentered(c.width() / 2, QR_Y + QR_SIZE + 108,
                     _netNote ? _netNote : "the page opens once the phone joins", _netNote ? TS_MED : TS_SMALL,
                     true, _netNote != nullptr);
      // d18: the steps are behind "Show the link", with the link itself.
      c.button(ALT_BTN.x, ALT_BTN.y, ALT_BTN.w, ALT_BTN.h, "Show the link", false, TS_MED);
    }
    c.button(DONE_BTN.x, DONE_BTN.y, DONE_BTN.w, DONE_BTN.h, "Done", true, TS_LARGE);
    importui::drawWifiPopup(c);
  }

  void renderPairDone(ToolsCanvas& c) {
    using namespace nui;
    char buf[80];
    c.textCentered(c.width() / 2, 70, "SAVED", TS_LARGE, true, true);
    c.textCentered(c.width() / 2, 110, _gotName, TS_HUGE, true, true);

    if (!_answered) {
      c.textCentered(c.width() / 2, 210, "Leave this on the screen", TS_MED, true);
      c.textCentered(c.width() / 2, 236, "when the device sleeps?", TS_MED, true);
      c.button(PINNOW_BTN.x, PINNOW_BTN.y, PINNOW_BTN.w, PINNOW_BTN.h, "Show on screen", true,
               TS_LARGE);
      c.textCentered(PINNOW_BTN.x + PINNOW_BTN.w / 2, PINNOW_BTN.y + PINNOW_BTN.h + 12,
                     "stays on with the power off", TS_MED, true);
      c.button(KEEP_BTN.x, KEEP_BTN.y, KEEP_BTN.w, KEEP_BTN.h, "Just save", false, TS_LARGE);
      c.textCentered(KEEP_BTN.x + KEEP_BTN.w / 2, KEEP_BTN.y + KEEP_BTN.h + 12,
                     "keep it in the notes list", TS_MED, true);
      return;
    }

    if (_pinnedIt) {
      c.textCentered(c.width() / 2, 220, "Pinned to screen", TS_LARGE, true, true);
      c.textCentered(c.width() / 2, 274, "Hold the power button and it", TS_MED, true);
      c.textCentered(c.width() / 2, 300, "will stay on the panel until", TS_MED, true);
      c.textCentered(c.width() / 2, 326, "you change it.", TS_MED, true);
    } else {
      snprintf(buf, sizeof(buf), "Saved to the notes list");
      c.textCentered(c.width() / 2, 230, buf, TS_MED, true);
      snprintf(buf, sizeof(buf), "(%d characters).", _gotBytes);
      c.textCentered(c.width() / 2, 256, buf, TS_MED, true);
      c.textCentered(c.width() / 2, 300, "You can pin it later from", TS_MED, true);
      c.textCentered(c.width() / 2, 326, "the note itself.", TS_MED, true);
    }
    c.textCentered(c.width() / 2, 420, "keep editing on your phone", TS_MED, true);
    c.textCentered(c.width() / 2, 446, "and send again, or tap DONE", TS_MED, true);
    c.textCentered(c.width() / 2, 472, "to read it here", TS_MED, true);
    c.button(DONE_BTN.x, DONE_BTN.y, DONE_BTN.w, DONE_BTN.h, "Done", true, TS_LARGE);
  }

  // --- which way up ------------------------------------------------------
  // Shown once, at the moment of pinning, because that is the only moment the
  // question has an obvious answer: the note is in front of you and the magnet
  // is about to go somewhere. Asking it from a settings row later would mean
  // choosing an angle for a note you cannot see.
  void openOrient() {
    _screen = Screen::Orient;
    _wasScreen = _returnTo;
    // With an accelerometer, the answer to "which way up" is the way the
    // device is already being held: the hand doing the pinning turned it the
    // right way round before the screen could ask. The step opens at that
    // angle and follows the device live; the button only confirms. Without
    // one, the TURN button carries on asking the old way.
    const int held = host().deviceOrientation();
    _gyro = held >= 0;
    _orient = _gyro ? held : (lock::config().pinRotation & 3);
    _tickDiv = 0;
    host().setCanvasRotation(_orient);
    host().beep(1);
    host().refresh(true);
  }

  void tickOrient() {
    if (!_gyro) return;
    // ~6 Hz is plenty: the sensor itself updates at 26 Hz and a person
    // turning a device is slower than either.
    if (++_tickDiv < 8) return;
    _tickDiv = 0;
    const int held = host().deviceOrientation();
    if (held < 0 || held == _orient) return;
    _orient = held;
    host().setCanvasRotation(_orient);
    // A quarter turn changes every pixel, so this cannot be a partial update.
    host().refresh(true);
  }

  void closeOrient(bool save) {
    if (save) lock::setPinRotation(prefs(), (uint8_t)_orient);
    host().setCanvasRotation(0);  // apps are portrait; put the panel back
    _screen = _wasScreen;
    _returnTo = Screen::Pair;
    _answered = true;
    host().beep(1);
    host().refresh(true);
  }

  // The text-size button: an A at the size the body is, and (d37, owner) an
  // up-and-down arrow beside it, so it reads as "size" before it is pressed.
  static void sizeButton(ToolsCanvas& c, const TRect& r) {
    const TSize sz = nmd::g_body == TS_MED ? TS_SMALL : nmd::g_body == TS_LARGE ? TS_MED : TS_LARGE;
    c.button(r.x, r.y, r.w, r.h, "", false, sz);
    const int aw = c.textWidth("A", sz), gap = 10, arw = 12;
    const int x0 = r.x + (r.w - (aw + gap + arw)) / 2;
    c.text(x0, r.y + (r.h - c.textHeight(sz)) / 2, "A", sz, true);
    const int ax = x0 + aw + gap + arw / 2, top = r.y + 12, bot = r.y + r.h - 12;
    c.drawLine(ax, top, ax, bot, 2, true);
    c.drawLine(ax, top, ax - 5, top + 6, 2, true);
    c.drawLine(ax, top, ax + 5, top + 6, 2, true);
    c.drawLine(ax, bot, ax - 5, bot - 6, 2, true);
    c.drawLine(ax, bot, ax + 5, bot - 6, 2, true);
  }

  void renderOrient(ToolsCanvas& c) {
    using namespace nui;
    // The note itself, edge to edge, exactly as it will be with the power off.
    // A thumbnail would answer a different question.
    if (!drawPinnedFullScreen(c)) {
      c.textCentered(c.width() / 2, c.height() / 2, "nothing pinned", TS_LARGE, true);
    }
    if (_gyro) {
      // Owner, 27 Nov: the reader's way. The note turns with the device by
      // itself; a black plate at the top says turn it, then tap to lock, and a
      // tap anywhere keeps the angle it is at. d37 (owner): no size button
      // here -- nothing on the note but the plate. d75: at the foot, off the
      // note's title.
      rmenu::drawLockPlate(c, true);
      return;
    }
    const TRect a = orientSizeRect(c.width(), c.height());
    c.fillRect(a.x - 4, a.y - 4, a.w + 8, a.h + 8, false);
    sizeButton(c, a);
    const TRect t = turnRect(c.width(), c.height());
    const TRect k = keepRect(c.width(), c.height());
    // Painted over the note rather than beside it: there is no beside. White
    // boxes first, so a dense note does not swallow its own way out.
    c.fillRect(t.x - 6, t.y - 6, (k.x + k.w) - (t.x - 6) + 6, t.h + 12, false);
    if (_gyro) {
      // No TURN button: turning the device IS the control. Two short lines in
      // its place say so, and the confirm stays where a thumb knows it.
      c.text(t.x + 4, t.y + 2, "turn the device -", TS_SMALL, true);
      c.text(t.x + 4, t.y + 26, "the note follows", TS_SMALL, true);
    } else {
      c.button(t.x, t.y, t.w, t.h, "Turn", false, TS_LARGE);
    }
    c.button(k.x, k.y, k.w, k.h, "This way up", true, TS_LARGE);
  }

  void tapOrient(int x, int y) {
    using namespace nui;
    if (_gyro) return closeOrient(true);  // TAP TO LOCK: anywhere on the note
    if (orientSizeRect(canvas().width(), canvas().height()).hit(x, y)) {
      const TSize next = nmd::g_body == TS_MED    ? TS_LARGE
                         : nmd::g_body == TS_LARGE ? TS_HUGE
                                                   : TS_MED;
      nmd::setBody(next);
      prefs().putUInt("nt_size", (uint32_t)(next - TS_MED));
      host().beep(0);
      host().refreshUi();  // the note reflows; every pixel may change
      return;
    }
    if (turnRect(canvas().width(), canvas().height()).hit(x, y)) {
      _orient = (_orient + 1) & 3;
      host().setCanvasRotation(_orient);
      host().beep(0);
      // A quarter turn changes every pixel, so this cannot be a partial update.
      host().refresh(true);
      return;
    }
    if (keepRect(canvas().width(), canvas().height()).hit(x, y)) closeOrient(true);
  }

  void tapPair(int x, int y) {
    if (importui::wifiPopupTap(host())) return;
    using namespace nui;
    if (_got && !_answered) {  // the prompt owns the screen until it is answered
      if (PINNOW_BTN.hit(x, y)) {
        note::setPinned(_gotName);
        _pinnedIt = true;
        return openOrient();
      }
      if (KEEP_BTN.hit(x, y)) {
        _pinnedIt = false;
        _answered = true;
        host().beep(1);
        host().refreshUi();
      }
      return;
    }
    if (DONE_BTN.hit(x, y)) return closePair();
    if (!_netOk && nui::ALT_BTN.hit(x, y)) {  // the radio refused: once more
      _net.stop();
      return openPair();
    }
    if (!_got && _netOk && nui::ALT_BTN.hit(x, y)) {
      if (_net.home()) {  // the backup: the Sticky's own access point
        _net.stop();
        _netNote = nullptr;
        _altQr = false;
        _netOk = _net.start();
        host().beep(_netOk ? 1 : 2);
        host().refresh(true);
        return;
      }
      _altQr = !_altQr;
      host().beep(0);
      host().refresh(true);
    }
  }

  // --- state -------------------------------------------------------------
  int _orient = 0;      // the angle being tried on the which-way-up step
  bool _gyro = false;   // that angle follows the device rather than a button
  uint8_t _tickDiv = 0;
  // Which screen the which-way-up step came from, and so where it goes back to:
  // the phone prompt, or the note you were reading when you pinned it.
  Screen _returnTo = Screen::Pair;
  Screen _wasScreen = Screen::Pair;
  static constexpr int kMaxHits = 24;
  static constexpr int kMaxPages = 12;

  Screen _screen = Screen::List;
  bool _help = false;
  int8_t _menu = -1;     // d77: the note held in the list, its menu up
  int _menuBottom = 0;
  note::Info _infos[note::MAX_NOTES] = {};
  int _count = 0;

  // The card's own /notes folder. A kilobyte of names, held only while that
  // screen is open -- the same rule the open note and the WiFi stack follow,
  // and the reason an idle Toybox costs the CrossPoint port almost nothing.
  char (*_cardFiles)[cardtext::NAME_LEN] = nullptr;
  int _cardCount = 0;
  const char* _cardMsg = nullptr;
  char _cardMsgBuf[64] = {};

  char _name[note::NAME_LEN + 1] = {};
  // Held only while a note is open, so the WiFi stack has the heap to itself.
  char* _buf = nullptr;
  int _len = 0;
  nmd::Block _blocks[nmd::MAX_BLOCKS] = {};
  int _blockCount = 0, _next = 0;
  nmd::CheckHit _hits[kMaxHits] = {};
  int _hitCount = 0;
  int _pageStack[kMaxPages] = {};
  int _pageDepth = 0;

  nweb::NoteServer _net;
  bool _netOk = false, _altQr = false, _got = false;
  bool _joining = false;
  const char* _netNote = nullptr;
  char _joinName[34] = {};
  bool _answered = false, _pinnedIt = false;
  char _gotName[note::NAME_LEN + 1] = {};
  int _gotBytes = 0;
};
