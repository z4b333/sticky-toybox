// The "from your phone" page shared by Recipes, Flashcards and Picker, laid
// out from the kit's "Add a recipe" / "Add a deck": a QR with a shadow, one
// bold line, the address in a dotted box, three numbered steps, Done.
//
// On the home Wi-Fi the QR is the page's address (toybox.local/...); on the
// Sticky's own access point it is the network to join, as before. A quiet
// button under the steps switches to the backup.
#pragma once
#include "flash_qr.h"
#include "home_net.h"
#include "tools_draw.h"
#include "../chrome.h"

namespace importui {
inline constexpr int QR_X = 110, QR_Y = 76, QR_SIZE = 260;
inline constexpr TRect ALT_BTN{24, 620, 432, 56};
inline constexpr TRect DONE_BTN{24, 700, 432, 72};

// d37 (owner): a popup when a phone page could not use the home Wi-Fi --
// none saved, or it did not connect -- so the person knows why the phone has
// to join the Sticky's own network. One page is open at a time, so one flag.
inline uint8_t g_wifiPopup = 0;  // 0 none, 1 no home Wi-Fi saved, 2 it did not connect
#ifdef TOYBOX_HOST
inline bool g_hostWifiPopups = false;  // the harness turns it on for the one test that shoots it
#endif
inline void setWifiPopup(Preferences& p, bool homeFailed) {
  g_wifiPopup = homenet::airplane(p) ? 3 : !homenet::haveWifi(p) ? 1 : homeFailed ? 2 : 0;
#ifdef TOYBOX_HOST
  if (!g_hostWifiPopups) g_wifiPopup = 0;
#endif
}
inline void drawWifiPopup(ToolsCanvas& c) {
  if (g_wifiPopup == 1)
    chrome2::wifiPopup(c, "No home Wi-Fi saved", "Using the Sticky's own Wi-Fi.",
                       "Save yours: Settings > Home Wi-Fi");
  else if (g_wifiPopup == 2)
    chrome2::wifiPopup(c, "Home Wi-Fi didn't connect", "Using the Sticky's own Wi-Fi.",
                       "Check the router, or try again later.");
  else if (g_wifiPopup == 3)  // d67
    chrome2::wifiPopup(c, "Airplane mode is on", "Using the Sticky's own Wi-Fi.",
                       "Turn it off: Settings > Airplane mode");
}
// True when the tap only took the popup down.
inline bool wifiPopupTap(ToolsHost& h) {
  if (!g_wifiPopup) return false;
  g_wifiPopup = 0;
  h.beep(0);
  h.refreshUi();
  return true;
}

struct Words {
  const char* scanHome;      // "Scan to paste a recipe"
  const char* steps[3];
};

// "Joining Home-2.4..." while the radio looks for the router.
inline void drawJoining(ToolsCanvas& c, const char* wifi) {
  c.textCentered(c.width() / 2, 300, "Joining", TS_MED, true);
  c.textCentered(c.width() / 2, 340, wifi, TS_LARGE, true, true);
  c.textCentered(c.width() / 2, 400, "the home Wi-Fi, up to 15 s", TS_MED, true);
}

inline void drawSteps(ToolsCanvas& c, int y0, const char* const steps[3]) {
  char n[4];
  for (int i = 0; i < 3; i++) {
    const int y = y0 + i * 44;
    c.drawCircle(38, y + 14, 14, 2, true);
    snprintf(n, sizeof(n), "%d", i + 1);
    c.textCentered(38, y + 2, n, TS_MED, true, true);
    c.textClipped(64, y, 456 - 64, steps[i], TS_MED, true);
  }
}

// The QR in a frame with a hard shadow, as the kit draws it.
inline void drawQr(ToolsCanvas& c, const char* payload) {
  const int fx = QR_X - 14, fy = QR_Y - 14, fs = QR_SIZE + 28;
  c.fillRect(fx + 6, fy + 6, fs, fs, true);
  c.fillRect(fx, fy, fs, fs, false);
  c.drawRect(fx, fy, fs, fs, 3, true);
  fqr::draw(c, QR_X, QR_Y, QR_SIZE, payload);
}

// The address in a dotted box, without "http://".
inline void drawAddress(ToolsCanvas& c, int cy, const char* url) {
  const char* shown = strncmp(url, "http://", 7) == 0 ? url + 7 : url;
  const int w = c.textWidth(shown, TS_MED) + 28, h = 40, x = c.width() / 2 - w / 2;
  for (int i = 0; i < w; i += 6) {
    c.fillRect(x + i, cy, 3, 2, true);
    c.fillRect(x + i, cy + h - 2, 3, 2, true);
  }
  for (int i = 0; i < h; i += 6) {
    c.fillRect(x, cy + i, 2, 3, true);
    c.fillRect(x + w - 2, cy + i, 2, 3, true);
  }
  c.textInBox(x, cy, w, h, shown, TS_MED, true);
}

// The whole page. `note` is a line about the backup ("the home Wi-Fi did not
// answer"), or null.
template <class Net>
inline void draw(ToolsCanvas& c, Net& net, bool altQr, const Words& w, const char* note) {
  if (net.home()) {
    drawQr(c, net.homeUrl());
    c.textCentered(c.width() / 2, QR_Y + QR_SIZE + 26, w.scanHome, TS_MED, true, true);
    drawAddress(c, QR_Y + QR_SIZE + 62, net.homeUrl());
    char ip[48];
    snprintf(ip, sizeof(ip), "or %s", strncmp(net.ipUrl(), "http://", 7) == 0 ? net.ipUrl() + 7 : net.ipUrl());
    c.textCentered(c.width() / 2, QR_Y + QR_SIZE + 108, ip, TS_MED, true);
    // d18: no steps here -- the page the phone opens says what to do.
    c.button(ALT_BTN.x, ALT_BTN.y, ALT_BTN.w, ALT_BTN.h, "Use the Sticky's own Wi-Fi", false, TS_MED);
  } else {
    char buf[64];
    if (altQr) {
      drawQr(c, net.url());
      c.textCentered(c.width() / 2, QR_Y + QR_SIZE + 26, "Open this on your phone", TS_MED, true, true);
      drawAddress(c, QR_Y + QR_SIZE + 62, net.url());
    } else {
      const String wifi = net.wifiPayload();
      drawQr(c, wifi.c_str());
      c.textCentered(c.width() / 2, QR_Y + QR_SIZE + 26, "Scan to join the Sticky's Wi-Fi", TS_MED, true, true);
      snprintf(buf, sizeof(buf), "%s   key %s", net.ssid(), net.password());
      c.textCentered(c.width() / 2, QR_Y + QR_SIZE + 70, buf, TS_MED, true);
    }
    if (note) c.textCentered(c.width() / 2, QR_Y + QR_SIZE + 108, note, TS_MED, true, true);
    // d18: the three steps live behind "Page didn't open?" -- the page for
    // someone who needs them; the first page is the code and nothing else.
    if (altQr) drawSteps(c, QR_Y + QR_SIZE + 150, w.steps);
    c.button(ALT_BTN.x, ALT_BTN.y, ALT_BTN.w, ALT_BTN.h, altQr ? "Back to the Wi-Fi code" : "Page didn't open?",
             false, TS_MED);
  }
  c.button(DONE_BTN.x, DONE_BTN.y, DONE_BTN.w, DONE_BTN.h, "Done", true, TS_LARGE);
  drawWifiPopup(c);
}
}  // namespace importui
