// What holding DOWN on Home opens (owner, 28 Nov): the last book (the old
// "carry on reading", and still the default), the last app used, or one app
// picked in Settings > DEVICE > Quick open. Stored as one int so the shell and
// the settings page cannot disagree about what was chosen.
#pragma once
#include <Preferences.h>

namespace qopen {

inline constexpr const char* KEY = "dn_pick";
inline constexpr int BOOK = -2;  // the last book read, else the last app (default)
inline constexpr int LAST = -1;  // the last app used, whatever it was

inline int encode(bool game, int idx) { return (game ? 64 : 0) + idx; }
inline bool isApp(int v) { return v >= 0; }
inline bool gameOf(int v) { return v >= 64; }
inline int idxOf(int v) { return v & 63; }

inline int get(Preferences& p) {
  const int v = p.getInt(KEY, BOOK);
  return v < BOOK ? BOOK : v;
}
inline void set(Preferences& p, int v) {
  if (v == BOOK)
    p.remove(KEY);
  else
    p.putInt(KEY, v);
}

}  // namespace qopen
