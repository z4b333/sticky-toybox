// Two lock screens drawn from what the device already knows (d40, owner):
//
//   Reading card -- the book you are in: its cover, title, chapter, how far
//   through, and the reading streak. Everything on it stays true while the
//   panel sleeps; nothing on it is a clock.
//   Coming up    -- the calendar for today and the next six days, by day.
//   Dates go stale only at midnight, and the list is redrawn every sleep.
//
// Both return false when there is nothing to show (no book read yet, the
// clock not set), and the caller falls back to Goodbye.
#pragma once
#include <stdlib.h>

#include "home_style.h"
#include "tools/book_thumbs.h"
#include "tools/cal_store.h"
#include "tools/recents.h"
#include "tools/tools_ui.h"

namespace lockface {
// The Reading card's cover, where the grey sleep paint lays the grey one (d47).
inline constexpr int COVER_W = 288, COVER_H = 480, COVER_X = (480 - COVER_W) / 2, COVER_Y = 22;


// Up to `max` lines of `s` no wider than `w`, broken at spaces.
inline int wrap(ToolsCanvas& c, const char* s, TSize sz, bool bold, int w, char out[][64], int max) {
  int n = 0;
  const char* p = s;
  while (*p && n < max) {
    while (*p == ' ') p++;
    int take = 0, lastSpace = -1;
    char buf[64];
    while (p[take] && take < 63) {
      buf[take] = p[take];
      buf[take + 1] = 0;
      if (c.textWidth(buf, sz, bold) > w) break;
      if (p[take] == ' ') lastSpace = take;
      take++;
    }
    if (p[take] && lastSpace > 0 && n < max - 1) take = lastSpace;
    snprintf(out[n], 64, "%.*s", take, p);
    p += take;
    if (*p && n == max - 1) {  // the last line: an ellipsis if more was left
      const size_t l = strlen(out[n]);
      if (l > 3) snprintf(out[n] + l - 3, 4, "...");
    }
    n++;
  }
  return n;
}

inline bool reading(ToolsCanvas& c, ToolsHost& host) {
  recents::Entry* rec = (recents::Entry*)malloc(sizeof(recents::Entry) * recents::MAX);
  if (!rec) return false;
  const int n = recents::list(host.prefs(), rec);
  if (n <= 0) {
    free(rec);
    return false;
  }
  const recents::Entry& e = rec[0];
  const int W = c.width();
  // d40 (owner): the cover at the size On page uses -- 3/5 of the panel,
  // 288 x 480, the page's own shape -- from the lock copy of the full cover;
  // the Books home's 168 x 280 when that copy is not there.
  const int cw = COVER_W, ch = COVER_H, cx = COVER_X, cy = COVER_Y;
  // d70 (owner): no frame round the cover, only its shadow. d72 (owner): a
  // wide cover's white bands left off, the card as tall as the cover.
  // d76 (owner): and it sits on the title, the space going to the top --
  // the picture is drawn t rows lower, so its last row meets the box's foot.
  const int t = tbimg::have(bthumb::LOCK_PATH) ? bthumb::lockTrim(3, 5) : 0;
  c.fillRect(cx + 6, cy + 2 * t + 6, cw, ch - 2 * t, true);
  c.fillRect(cx, cy + 2 * t, cw, ch - 2 * t, false);
  if (!tbimg::drawScaled(c, bthumb::LOCK_PATH, cx, cy + t, 3, 5, t)) {
    bthumb::drawCover(c, bthumb::HOME_BIG, e.file, e.title, (W - 168) / 2, cy + (ch - 280) / 2);
  }
  char lines[2][64];
  int y = cy + ch + 18;
  const int tn = wrap(c, e.title, TS_LARGE, true, W - 48, lines, 2);
  for (int i = 0; i < tn; i++, y += c.textHeight(TS_LARGE) + 2) c.textCentered(W / 2, y, lines[i], TS_LARGE, true, true);
  if (e.chap[0]) {
    int chw = c.textWidth(e.chap, TS_SMALL);
    if (chw > W - 48) chw = W - 48;
    c.textClipped((W - chw) / 2, y + 2, chw, e.chap, TS_SMALL, true);
    y += c.textHeight(TS_SMALL) + 6;
  }
  if (e.pct >= 0) {
    char pc[16];
    snprintf(pc, sizeof(pc), "%d%%", e.pct);
    const int pw = c.textWidth(pc, TS_MED, true), bx = 24, by = y + 8, bw = W - 48 - pw - 14;
    c.drawRect(bx, by, bw, 16, 2, true);
    const int fill = (bw - 6) * e.pct / 100;
    c.fillRect(bx + 3, by + 3, fill > 0 ? fill : 2, 10, true);
    c.text(bx + bw + 14, by + 8 - c.textHeight(TS_MED) / 2, pc, TS_MED, true, true);
  }
  free(rec);
  // The streak, as the Books home wears it: a black band, white on it.
  int yy = 0, mo = 0, d = 0;
  if (host.clockDate(yy, mo, d) && yy >= 2020) {
    const int run = homestyle::streak(host.prefs(), yy, mo, d), best = homestyle::best(host.prefs());
    const int top = c.height() - 88;
    c.fillRect(0, top, W, 88, true);
    char s[48];
    snprintf(s, sizeof(s), "%d day%s", run, run == 1 ? "" : "s");
    c.textTrackedCentered(W / 2, top + 10, "READING STREAK", TS_SMALL, false, true, 2);
    snprintf(s, sizeof(s), run > 0 ? "%d day%s  \xc2\xb7  best %d" : "start one today", run, run == 1 ? "" : "s", best);
    c.textCentered(W / 2, top + 40, s, TS_LARGE, false, true);
  }
  return true;
}

inline bool comingUp(ToolsCanvas& c, ToolsHost& host) {
  int y0 = 0, m0 = 0, d0 = 0;
  if (!host.clockDate(y0, m0, d0) || y0 < 2020) return false;
  cal::Store* st = (cal::Store*)malloc(sizeof(cal::Store));
  if (!st) return false;
  st->n = 0;
  cal::load(*st);
  const int W = c.width(), H = c.height();
  static const char* WD[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
  static const char* MON[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  c.textTrackedCentered(W / 2, 30, "COMING UP", TS_SMALL, true, true, 3);
  c.fillRect(24, 62, W - 48, 2, true);
  // d41 (owner): today and the next six days; a day with nothing on it is
  // left out.
  int y = 80, shown = 0;
  const int32_t today = cal::dayNum(y0, m0, d0);
  const int lh = c.textHeight(TS_MED) + 8;
  for (int k = 0; k < 7; k++) {
    int yy, mm, dd;
    cal::fromDayNum(today + k, yy, mm, dd);
    int idx[12];
    int n = 0;
    for (int i = 0; i < st->n && n < 12; i++)
      if (cal::on(st->items[i], yy, mm, dd)) idx[n++] = i;
    for (int a2 = 1; a2 < n; a2++)  // by time, all-day first
      for (int b2 = a2; b2 > 0; b2--) {
        const cal::Item &p = st->items[idx[b2 - 1]], &q = st->items[idx[b2]];
        const int tp = p.allDay ? -1 : p.hour * 60 + p.minute, tq = q.allDay ? -1 : q.hour * 60 + q.minute;
        if (tp <= tq) break;
        const int t = idx[b2]; idx[b2] = idx[b2 - 1]; idx[b2 - 1] = t;
      }
    if (!n) continue;
    const int headH = c.textHeight(TS_LARGE) + 10;
    if (y + headH + lh > H - 16) break;
    char head[32];
    if (k == 0) snprintf(head, sizeof(head), "Today");
    else if (k == 1) snprintf(head, sizeof(head), "Tomorrow");
    else snprintf(head, sizeof(head), "%s %d %s", WD[cal::weekday(yy, mm, dd)], dd, MON[mm - 1]);
    c.text(24, y, head, TS_LARGE, true, true);
    y += c.textHeight(TS_LARGE) + 2;
    c.fillRect(24, y, W - 48, 1, true);
    y += 8;
    const int room = H - 16;
    int i = 0;
    for (; i < n && y + lh <= room; i++) {
      const cal::Item& it = st->items[idx[i]];
      char t[10];
      if (it.allDay) snprintf(t, sizeof(t), "all day");
      else snprintf(t, sizeof(t), "%02d:%02d", it.hour, it.minute);
      c.text(24, y + (it.allDay ? 4 : 0), t, it.allDay ? TS_SMALL : TS_MED, true, true);
      c.textClipped(120, y, W - 144, it.title, TS_MED, true);
      y += lh;
      shown++;
    }
    if (i < n) {
      char more[24];
      snprintf(more, sizeof(more), "+%d more", n - i);
      c.text(120, y - 4, more, TS_SMALL, true);
      y += c.textHeight(TS_SMALL);
    }
    y += 4;
  }
  free(st);
  if (!shown) {
    c.textCentered(W / 2, 320, "Nothing in the next 7 days", TS_LARGE, true, true);
    c.textCentered(W / 2, 370, "add things in Calendar", TS_MED, true);
  }
  return true;
}

}  // namespace lockface
