#pragma once
// Times in a recipe step (owner, 29 Nov): "cook 25 to 30 minutes", "rest
// 10-minute", "1 hour 30 minutes", "an hour", "1½ hours". Each one found
// becomes a timer button on the step; a range takes its short end, so the
// cook checks early rather than late.
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace rtime {

inline constexpr int MAX = 2;  // buttons a step can carry
struct Found {
  uint32_t sec[MAX] = {};
  int n = 0;
};

inline bool letter(char ch) { return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'); }
inline bool alnum(char ch) { return letter(ch) || (ch >= '0' && ch <= '9'); }

// `w` (lower case) at p, as a whole word; its length, or 0.
inline int wordAt(const char* p, const char* w) {
  int i = 0;
  for (; w[i]; i++)
    if (!p[i] || tolower((unsigned char)p[i]) != w[i]) return 0;
  return letter(p[i]) ? 0 : i;
}

inline int unitAt(const char* p, uint32_t& mult) {
  static const struct {
    const char* w;
    uint32_t m;
  } U[] = {{"minutes", 60}, {"minute", 60}, {"mins", 60},     {"min", 60},
           {"hours", 3600}, {"hour", 3600}, {"hrs", 3600},    {"hr", 3600},
           {"seconds", 1},  {"second", 1},  {"secs", 1},      {"sec", 1}};
  for (const auto& u : U) {
    const int n = wordAt(p, u.w);
    if (n) {
      mult = u.m;
      return n;
    }
  }
  return 0;
}

// A vulgar fraction in UTF-8 (½ ¼ ¾), in quarters.
inline int fracAt(const char* p, int& q) {
  const unsigned char a = (unsigned char)p[0], b = (unsigned char)p[1];
  if (a != 0xC2) return 0;
  if (b == 0xBD) q = 2;
  else if (b == 0xBC) q = 1;
  else if (b == 0xBE) q = 3;
  else return 0;
  return 2;
}

// A number at p -- digits (with .5 / ½ after them), a lone fraction, or a
// word -- in quarters. Its length, or 0.
inline int numAt(const char* p, int& q) {
  const char* s = p;
  if (*s >= '0' && *s <= '9') {
    long n = 0;
    while (*s >= '0' && *s <= '9' && n < 100000) n = n * 10 + (*s++ - '0');
    q = (int)(n * 4);
    if (*s == '.' && s[1] >= '0' && s[1] <= '9') {
      q += ((s[1] - '0') * 4 + 5) / 10;
      s += 2;
      while (*s >= '0' && *s <= '9') s++;
    }
    int f = 0, k = fracAt(s, f);
    if (!k && *s == ' ') {
      k = fracAt(s + 1, f);
      if (k) k++;
    }
    q += f;
    return (int)(s - p) + k;
  }
  int f = 0;
  if (const int k = fracAt(s, f)) {
    q = f;
    return k;
  }
  static const struct {
    const char* w;
    int v;
  } W[] = {{"an", 1},     {"a", 1},      {"one", 1},     {"two", 2},      {"three", 3},
           {"four", 4},   {"five", 5},   {"six", 6},     {"seven", 7},    {"eight", 8},
           {"nine", 9},   {"ten", 10},   {"twelve", 12}, {"fifteen", 15}, {"twenty", 20},
           {"thirty", 30}, {"forty", 40}, {"sixty", 60}};
  for (const auto& w : W) {
    const int n = wordAt(p, w.w);
    if (n) {
      q = w.v * 4;
      return n;
    }
  }
  return 0;
}

inline const char* spaces(const char* p) {
  while (*p == ' ') p++;
  return p;
}

// After a number: "to 30", "-30", "–30", "or 30" -- the other end of a range,
// skipped. Where the reading goes on.
inline const char* rangeEnd(const char* p) {
  const char* s = spaces(p);
  int k = 0;
  if (*s == '-') k = 1;
  else if ((unsigned char)s[0] == 0xE2 && (unsigned char)s[1] == 0x80 && (unsigned char)s[2] == 0x93) k = 3;
  else k = wordAt(s, "to");
  if (!k) k = wordAt(s, "or");
  if (!k) return p;
  s = spaces(s + k);
  int q2 = 0;
  const int n = numAt(s, q2);
  return n ? s + n : p;
}

inline Found find(const char* text) {
  Found f;
  if (!text) return f;
  for (const char* p = text; *p && f.n < MAX;) {
    const bool start = p == text || (!alnum(p[-1]) && p[-1] != '.');
    int q = 0;
    const int n = start ? numAt(p, q) : 0;
    if (!n) {
      p++;
      continue;
    }
    const char* s = rangeEnd(p + n);
    s = spaces(s);
    if (*s == '-') s = spaces(s + 1);  // "10-minute"
    uint32_t mult = 0;
    const int u = unitAt(s, mult);
    if (!u) {
      p += n;
      continue;
    }
    uint32_t sec = (uint32_t)q * mult / 4;
    s += u;
    // "an hour and a half"
    {
      const char* t = spaces(s);
      int a = wordAt(t, "and");
      if (a) {
        t = spaces(t + a);
        a = wordAt(t, "a");
        if (a && wordAt(spaces(t + a), "half")) {
          sec += mult / 2;
          s = spaces(t + a) + 4;
        }
      }
    }
    // "1 hour 30 minutes", "1 hour and 30 minutes"
    {
      const char* t = spaces(s);
      if (const int a = wordAt(t, "and")) t = spaces(t + a);
      int q2 = 0;
      const int n2 = (*t >= '0' && *t <= '9') ? numAt(t, q2) : 0;
      uint32_t m2 = 0;
      const int u2 = n2 ? unitAt(spaces(t + n2), m2) : 0;
      if (u2 && m2 < mult) {
        sec += (uint32_t)q2 * m2 / 4;
        s = spaces(t + n2) + u2;
      }
    }
    if (sec >= 5 && sec <= 24u * 3600u) {
      bool dup = false;
      for (int i = 0; i < f.n; i++) dup |= f.sec[i] == sec;
      if (!dup) f.sec[f.n++] = sec;
    }
    p = s;
  }
  return f;
}

// "25 min", "1 h 30 min", "45 sec" -- a button's words.
inline void label(uint32_t sec, char* out, size_t n) {
  if (sec >= 3600) {
    const unsigned h = sec / 3600, m = (sec % 3600) / 60;
    if (m) snprintf(out, n, "%u h %u min", h, m);
    else snprintf(out, n, "%u h", h);
  } else if (sec >= 60) {
    const unsigned m = sec / 60, s = sec % 60;
    if (s && m < 10) snprintf(out, n, "%u min %u s", m, s);
    else snprintf(out, n, "%u min", m);
  } else {
    snprintf(out, n, "%u sec", (unsigned)sec);
  }
}

// What is left, as the step page shows it: whole minutes (rounded up) until
// the last one, then tens of seconds -- so the panel repaints once a minute,
// and six times in the last.
inline void left(uint32_t ms, char* out, size_t n) {
  if (ms >= 60000u) {
    const uint32_t m = (ms + 59999u) / 60000u;
    if (m >= 60) {
      if (m % 60) snprintf(out, n, "%u h %u min left", (unsigned)(m / 60), (unsigned)(m % 60));
      else snprintf(out, n, "%u h left", (unsigned)(m / 60));
    } else {
      snprintf(out, n, "%u min left", (unsigned)m);
    }
  } else {
    const uint32_t s = ((ms + 9999u) / 10000u) * 10u;
    snprintf(out, n, "%u sec left", (unsigned)(s ? s : 10));
  }
}

}  // namespace rtime
