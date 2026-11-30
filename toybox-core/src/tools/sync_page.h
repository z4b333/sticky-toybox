// The Reading sync page (D): the account, what to sync, and when it runs by
// itself. One page, drawn the same from Settings > CONNECT and from a book's
// settings (owner, 26 Nov: "Reading sync ›" in Book settings), so the two
// can never disagree about a switch.
#pragma once
#include "../chrome.h"
#include "flash_qr.h"
#include "home_net.h"
#include "kosync.h"
#include "readest_hl.h"
#include "tools_ui.h"

namespace syncpg {

inline constexpr int X = 16, W = SCREEN_W - 32;
inline constexpr int ACC_Y = TOPBAR_H + 40, ROW_H = 62, ROWS = 5;
// d59 (owner): which account syncs -- Readest, KOReader or none -- as three
// segments, the account's line under them, then the switches.
inline constexpr int SEG_H = 56, LINE_Y = ACC_Y + SEG_H + 14, LINE_H = 56;
inline TRect segRect(int i) {
  const int gap = 8, w = (W - 2 * gap) / 3;
  return TRect{X + i * (w + gap), ACC_Y, w, SEG_H};
}
inline int rowY(int i) { return LINE_Y + LINE_H + 46 + i * (ROW_H + 4) + (i >= 2 ? 34 : 0); }
inline TRect row(int i) { return TRect{X, rowY(i), W, ROW_H}; }
inline TRect signOutRect() { return TRect{SCREEN_W - 16 - 120, LINE_Y + 4, 120, 48}; }
// d60 (owner): switching from one service to another -- or to Off -- asks
// first, saying what happens to each server. The page draws it; its buttons
// are kept from the last paint for the tap that follows.
inline bool g_switchAsk = false;
inline kosync::Use g_switchTo = kosync::Use::Off;
inline TRect g_popNo{}, g_popGo{};
inline void resetPopup() { g_switchAsk = false; }
inline const char* useName(kosync::Use u) {
  return u == kosync::Use::Readest ? "Readest" : u == kosync::Use::KOReader ? "KOReader" : "Off";
}
inline void renderSwitch(ToolsCanvas& c, kosync::Use from) {
  const kosync::Use to = g_switchTo;
  char title[40], l1[64] = "", l2[64] = "", l3[64] = "";
  const char* go = "Switch";
  if (to == kosync::Use::Off) {
    snprintf(title, sizeof(title), "Turn sync off?");
    snprintf(l1, sizeof(l1), "Each server keeps its last progress");
    snprintf(l2, sizeof(l2), "Both accounts stay signed in");
    snprintf(l3, sizeof(l3), "Your reading stays on this Sticky");
    go = "Turn off";
  } else {
    snprintf(title, sizeof(title), "Sync with %s?", useName(to));
    if (from != kosync::Use::Off) snprintf(l1, sizeof(l1), "%s keeps its last progress, unchanged", useName(from));
    else snprintf(l1, sizeof(l1), "Nothing on either server changes now");
    snprintf(l2, sizeof(l2), "Your progress goes to %s from now on", useName(to));
    if (to == kosync::Use::KOReader) snprintf(l3, sizeof(l3), "Highlights stay with Readest");
    else snprintf(l3, sizeof(l3), "Further on there? You'll be asked");
  }
  c.fade();  // d61 (owner): the page behind must not distract
  const int sh = c.textHeight(TS_SMALL);
  const int extra = 3 * (sh + 6) + 16 + 56;
  const int bottom = chrome2::banner(c, c.height() / 2, chrome2::BI_NONE, "READING SYNC", title, nullptr, extra);
  int y = bottom - 28 - extra + 6;
  for (const char* l : {l1, l2, l3}) {
    c.text(28, y, l, TS_SMALL, true);
    y += sh + 6;
  }
  y += 10;
  const int bw = (c.width() - 56 - 16) / 2;
  g_popNo = TRect{28, y, bw, 56};
  g_popGo = TRect{28 + bw + 16, y, bw, 56};
  c.button(g_popNo.x, g_popNo.y, g_popNo.w, g_popNo.h, "Cancel", false, TS_MED);
  c.button(g_popGo.x, g_popGo.y, g_popGo.w, g_popGo.h, go, true, TS_MED);
}

// What a tap asked the caller to do: nothing more, or sign in to one.
enum Want : uint8_t { WANT_NONE = 0, WANT_READEST, WANT_KOREADER };
inline kosync::Use segUse(int i) {
  return i == 0 ? kosync::Use::Readest : i == 1 ? kosync::Use::KOReader : kosync::Use::Off;
}

// The kit's light switch (owner, 25 Nov): a rectangle with a rectangular
// slider. Off: white track, black slider left. On: black track, white
// slider right.
inline constexpr int SWITCH_W = 68, SWITCH_H = 34;
inline void lightSwitch(ToolsCanvas& c, int x, int y, bool on) {
  if (on) c.fillRect(x, y, SWITCH_W, SWITCH_H, true);
  else c.drawRect(x, y, SWITCH_W, SWITCH_H, 2, true);
  const int kw = 28, ky = y + 4, kh = SWITCH_H - 8;
  c.fillRect(on ? x + SWITCH_W - 4 - kw : x + 4, ky, kw, kh, !on);
}

struct Row {
  const char* key;
  const char* name;
  const char* sub;
};
inline constexpr Row kRows[ROWS] = {
    {rhl::K_POS, "Reading position", nullptr},
    {rhl::K_HL, "Highlights", "deleted on one side, gone on both"},
    {rhl::K_AUTO, "Auto sync", "off: only the Sync button"},
    {rhl::K_OPEN, "When a book opens", "gets your progress and new highlights"},
    {rhl::K_CLOSE, "When a book closes or it sleeps", "sends your progress and highlights"},
};

inline void head(ToolsCanvas& c, int y, const char* label, const char* right) {
  c.textTracked(X, y, label, TS_SMALL, true, false, 2);
  if (right) c.text(X + W - c.textWidth(right, TS_SMALL), y, right, TS_SMALL, true);
  chrome2::dottedRule(c, X, y + c.textHeight(TS_SMALL) + 6, W);
}

// Everything under the top bar. `armed`: Sign out asked once already.
inline void render(ToolsCanvas& c, Preferences& p, bool armed, const char* note) {
  const kosync::Use use = kosync::use(p);
  head(c, ACC_Y - 30, "SYNC WITH", nullptr);
  static const char* kSeg[3] = {"Readest", "KOReader", "Off"};
  for (int i = 0; i < 3; i++) {
    const TRect r = segRect(i);
    const bool on = segUse(i) == use;
    if (on) c.fillRect(r.x, r.y, r.w, r.h, true);
    else c.drawRect(r.x, r.y, r.w, r.h, 2, true);
    c.textInBox(r.x, r.y, r.w, r.h, kSeg[i], TS_MED, !on, true);
  }
  char name[kosync::USER_MAX] = "", line[96];
  const int ty = LINE_Y + 2, sy = ty + c.textHeight(TS_MED) + 2;
  if (use == kosync::Use::Off) {
    const bool rd = kosync::haveSaved(p, kosync::Use::Readest), ko = kosync::haveSaved(p, kosync::Use::KOReader);
    c.text(X, ty, "Sync is off", TS_MED, true, true);
    snprintf(line, sizeof(line), "%s", rd && ko ? "both accounts stay signed in"
                                       : rd     ? "Readest stays signed in"
                                       : ko     ? "KOReader stays signed in"
                                                : "tap Readest or KOReader to sign in");
    c.textClipped(X, sy, W, line, TS_SMALL, true);
  } else {
    kosync::user(p, name, sizeof(name));
    c.textClipped(X, ty, W - 140, name, TS_MED, true, true);
    if (use == kosync::Use::Readest) {
      snprintf(line, sizeof(line), "signed in with a code");
    } else {
      char u[kosync::URL_MAX];
      kosync::url(p, u, sizeof(u));
      const char* h = strstr(u, "://");
      snprintf(line, sizeof(line), "%s", h ? h + 3 : u);
    }
    c.textClipped(X, sy, W - 140, line, TS_SMALL, true);
    const TRect so = signOutRect();
    if (armed) c.fillRect(so.x, so.y, so.w, so.h, true);
    else c.drawRect(so.x, so.y, so.w, so.h, 2, true);
    c.textInBox(so.x, so.y, so.w, so.h, armed ? "Sure?" : "Sign out", TS_SMALL, !armed, true);
  }
  head(c, rowY(0) - 30, "WHAT TO SYNC", nullptr);
  head(c, rowY(2) - 30, "AUTO SYNC", "over the home Wi-Fi");
  const bool autoOn = p.getBool(rhl::K_AUTO, true);
  for (int i = 0; i < ROWS; i++) {
    const TRect r = row(i);
    const bool dim = i >= 3 && !autoOn;
    const bool on = p.getBool(kRows[i].key, true);
    const int nameY = r.y + (kRows[i].sub ? 8 : (r.h - c.textHeight(TS_MED)) / 2);
    c.text(r.x, nameY, kRows[i].name, TS_MED, true);
    // d60: KOReader's server keeps a place, not highlights -- the rows say so.
    const char* sub = kRows[i].sub;
    if (use == kosync::Use::KOReader) {
      if (i == 1) sub = "Readest only";
      else if (i == 3) sub = "gets your progress";
      else if (i == 4) sub = "sends your progress";
    }
    if (sub) c.text(r.x, nameY + c.textHeight(TS_MED) + 2, sub, TS_SMALL, true);
    const int sx = r.x + r.w - SWITCH_W - 4, sy = r.y + (r.h - SWITCH_H) / 2;
    lightSwitch(c, sx, sy, on && !dim);
    if (dim) {  // the timing switches stand down while auto sync is off: a light screen over them
      for (int yy = r.y; yy < r.y + r.h; yy += 2)
        for (int xx = r.x + (yy & 2 ? 1 : 0); xx < r.x + r.w; xx += 2) c.fillRect(xx, yy, 1, 1, false);
    }
    c.fillRect(r.x, r.y + r.h + 1, r.w, 1, true);
  }
  if (note) c.textCentered(SCREEN_W / 2, 776, note, TS_SMALL, true);
  if (g_switchAsk) renderSwitch(c, use);
}

// True when the page changed. `armed` and `note` are the caller's to keep;
// `want` says when a segment needs a sign-in the caller must run.
inline bool tap(ToolsHost& host, int x, int y, bool& armed, const char*& note, Want& want) {
  Preferences& p = host.prefs();
  const bool wasArmed = armed;
  armed = false;
  note = nullptr;
  want = WANT_NONE;
  const kosync::Use use = kosync::use(p);
  if (g_switchAsk) {  // the popup is up: its buttons, and any other tap takes it down
    g_switchAsk = false;
    if (g_popGo.hit(x, y)) {
      kosync::select(p, g_switchTo);
      note = g_switchTo == kosync::Use::Off ? "sync is off - accounts are kept"
             : g_switchTo == kosync::Use::Readest ? "Readest syncs now"
                                                  : "KOReader syncs now";
      host.beep(1);
    } else {
      host.beep(0);
    }
    return true;
  }
  for (int i = 0; i < 3; i++) {
    if (!segRect(i).hit(x, y)) continue;
    const kosync::Use u = segUse(i);
    if (u == use) return wasArmed;
    if (u != kosync::Use::Off && !kosync::haveSaved(p, u)) {
      want = u == kosync::Use::Readest ? WANT_READEST : WANT_KOREADER;
      host.beep(1);
      return true;
    }
    g_switchAsk = true;  // d60: asked first, in the popup
    g_switchTo = u;
    host.beep(0);
    return true;
  }
  if (use != kosync::Use::Off && signOutRect().hit(x, y)) {
    if (!wasArmed) {
      armed = true;  // two taps: signing out is not undone by a third
      host.beep(2);
    } else {
      kosync::forget(p, use);
      note = "signed out - sync is off";
      host.beep(1);
    }
    return true;
  }
  for (int i = 0; i < ROWS; i++) {
    if (!row(i).hit(x, y)) continue;
    if (i >= 3 && !p.getBool(rhl::K_AUTO, true)) {
      host.beep(2);
      note = "turn Auto sync on first";
      return true;
    }
    rhl::flip(p, kRows[i].key);
    host.beep(1);
    return true;
  }
  return wasArmed;
}

// --- Readest sign-in, for Settings and setup (d59) ---------------------------
// The code flow the reader has always had (tool_epub's own copy stays: it
// goes straight on to a sync), on a page of its own: ask for a code over the
// home Wi-Fi, show it, poll at the server's pace.
struct ReadestSignIn {
  enum : uint8_t { IDLE = 0, ASKING, SHOWN, FAILED, DONE };
  uint8_t stage = IDLE;
  kosync::DeviceCode code;
  uint32_t t0 = 0, lastPoll = 0;
  char why[64] = {};

  bool active() const { return stage != IDLE; }
  void start() {
    stage = ASKING;
    why[0] = 0;
  }
  void cancel() {
    if (stage == SHOWN) homenet::off();
    stage = IDLE;
  }
  bool wantsTick() const { return stage == ASKING || stage == SHOWN; }
  static TRect leftBtn() { return TRect{16, SCREEN_H - 84, (SCREEN_W - 40) / 2, 64}; }
  static TRect rightBtn() { return TRect{SCREEN_W / 2 + 4, SCREEN_H - 84, (SCREEN_W - 40) / 2, 64}; }
  static TRect wideBtn() { return TRect{16, SCREEN_H - 84, SCREEN_W - 32, 64}; }

  // True when the screen must change.
  bool step(ToolsHost& host) {
    Preferences& p = host.prefs();
    if (stage == ASKING) {
      const homenet::Result j = homenet::connect(p);
      if (j != homenet::Result::Ok) {
        snprintf(why, sizeof(why), "%s", homenet::describe(j));
        stage = FAILED;
        return true;
      }
      const kosync::Result r = kosync::requestCode(code);
      if (r != kosync::Result::Ok) {
        homenet::off();
        kosync::whyAt(kosync::READEST_URL, r, why, sizeof(why));
        stage = FAILED;
        return true;
      }
      t0 = lastPoll = host.nowMs();
      stage = SHOWN;
      return true;
    }
    if (stage != SHOWN) return false;
    const uint32_t now = host.nowMs();
#ifndef TOYBOX_HOST
    if (now - lastPoll < code.intervalS * 1000u) return false;
#endif
    lastPoll = now;
    const kosync::Poll r = kosync::pollCode(p, code);
    if (r == kosync::Poll::Pending && now - t0 < code.expiresS * 1000u) return false;
    homenet::off();
    if (r == kosync::Poll::Approved) {
      stage = DONE;
      host.beep(1);
      return true;
    }
    snprintf(why, sizeof(why), "%s", r == kosync::Poll::Error ? "Readest refused the sign-in" : "the code expired");
    stage = FAILED;
    host.beep(2);
    return true;
  }

  // Under the caller's top bar.
  void render(ToolsCanvas& c, Preferences& p) const {
    const int W2 = SCREEN_W / 2;
    char buf[96];
    c.textCentered(W2, TOPBAR_H + 30, "SIGN IN WITH READEST", TS_MED, true, true);
    if (stage == ASKING) {
      char wifi[homenet::SSID_MAX];
      homenet::wifiName(p, wifi, sizeof(wifi));
      snprintf(buf, sizeof(buf), "joining %s", wifi);
      c.textCentered(W2, 300, buf, TS_MED, true);
      c.textCentered(W2, 340, "and asking Readest for a code", TS_MED, true);
      return;
    }
    if (stage == SHOWN) {
      fqr::draw(c, (SCREEN_W - 240) / 2, TOPBAR_H + 80, 240, code.uriFull);
      c.textCentered(W2, TOPBAR_H + 350, "scan with a phone signed in", TS_MED, true);
      c.textCentered(W2, TOPBAR_H + 382, "to Readest, and approve", TS_MED, true);
      snprintf(buf, sizeof(buf), "or open %s", code.uri);
      c.textCentered(W2, TOPBAR_H + 430, buf, TS_SMALL, true);
      c.textCentered(W2, TOPBAR_H + 466, code.user, TS_LARGE, true, true);
      c.textCentered(W2, TOPBAR_H + 540, "waiting for the approval...", TS_SMALL, true);
      const TRect b = wideBtn();
      c.button(b.x, b.y, b.w, b.h, "Cancel", false);
      return;
    }
    if (stage == FAILED) {
      c.textCentered(W2, 260, "NOT SIGNED IN", TS_LARGE, true, true);
      const TSize ts = c.textWidth(why, TS_MED) <= SCREEN_W - 32 ? TS_MED : TS_SMALL;
      c.textCentered(W2, 330, why, ts, true);
      const TRect l = leftBtn(), r = rightBtn();
      c.button(l.x, l.y, l.w, l.h, "Back", false);
      c.button(r.x, r.y, r.w, r.h, "Try again", true);
      return;
    }
    if (stage == DONE) {
      char name[kosync::USER_MAX];
      kosync::user(p, name, sizeof(name));
      c.textCentered(W2, 260, "SIGNED IN", TS_LARGE, true, true);
      c.textCentered(W2, 330, name, TS_MED, true);
      c.textCentered(W2, 370, "Readest syncs now", TS_MED, true);
      const TRect b = wideBtn();
      c.button(b.x, b.y, b.w, b.h, "Done", true);
    }
  }

  // True when finished with (back to the caller's page); false otherwise.
  // `changed` says the screen must be painted.
  bool tap(ToolsHost& host, int x, int y, bool& changed) {
    changed = false;
    if (stage == SHOWN && wideBtn().hit(x, y)) {
      cancel();
      host.beep(1);
      return true;
    }
    if (stage == FAILED) {
      if (leftBtn().hit(x, y)) {
        stage = IDLE;
        host.beep(1);
        return true;
      }
      if (rightBtn().hit(x, y)) {
        start();
        host.beep(1);
        changed = true;
      }
      return false;
    }
    if (stage == DONE && wideBtn().hit(x, y)) {
      stage = IDLE;
      host.beep(1);
      return true;
    }
    return false;
  }
};

}  // namespace syncpg
