#pragma once
#include "td_logic.h"
#include "look.h"

static inline bool td_feed(int x, int y, int z, bool vibrating) {
  return !vibrating && look_feed(x,y,z) == LOOK_STARTED;
}
static inline bool td_look_allowed(int mode, bool quiet, bool sleeping, bool low, bool busy) {
  return mode != TD_LOOK_OFF && !quiet && !sleeping && !low && !busy;
}
static inline bool td_look_due(int64_t now, int64_t last) {
  return !last || now < last || now - last >= 8000;
}
static inline int td_sweep(int64_t elapsed) {
  return elapsed < 0 || elapsed >= 540 ? -1 : (int)elapsed / 30;
}
