// The one list of what is on this device, and what each thing is for.
//
// The hub lays it out and the settings screen offers it as checkboxes; both
// read it from here. Kept in one place because two copies would drift, and a
// settings screen that disagrees with the hub about which app is which is
// worse than no settings screen at all.
#pragma once
#include <stdint.h>

namespace applist {

// Grouped by what an app is for, not by what it is built on -- Battleship is a
// game whether or not it happens to run on the tool shell.
struct Item {
  bool game;
  uint8_t idx;
};
struct Group {
  const char* name;
  // A drawer shows nine tiles to a page and turns pages past that
  // (hub.cpp walkFolder).
  Item items[16];
  uint8_t n;
};

inline constexpr Group GROUPS[] = {
    // C4 filled it to twelve; C5 (owner, 25 Nov) brought Coin and Dice over
    // from UTILITY, so fourteen: nine on the first page, five on the second.
    {"PLAY",
     {{true, 0}, {true, 1}, {true, 2}, {true, 3}, {false, 7}, {false, 8}, {false, 14},
      {false, 15}, {false, 16}, {false, 17}, {false, 18}, {false, 19}, {false, 0},
      {false, 1}},
     14},
    // The everyday instruments: picker, random, timer -- things you consult
    // and put down -- recipes, the calendar and focus, and C5's Level and
    // Climate (indexes 20, 21).
    {"UTILITY",
     {{false, 3}, {false, 4}, {false, 2}, {false, 11}, {false, 12}, {false, 13}, {false, 20},
      {false, 21}, {false, 22}},  // d38: World clock
     9},
    // The reader first: the drawer was drawn around "the thing you were
    // reading on top". (Index 9 was the .tbk manga reader, removed in v2;
    // the number is not reused.) Few apps on top keeps the bottom of the
    // drawer free for the recently-read covers.
    {"STUDY", {{false, 10}, {false, 5}, {false, 6}}, 3},
};
inline constexpr int NGROUPS = (int)(sizeof(GROUPS) / sizeof(GROUPS[0]));

}  // namespace applist
