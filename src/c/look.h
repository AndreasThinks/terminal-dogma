// Notices when the wearer looks at the watch. Plain C without Pebble calls, so it can be tested on a computer. MIT, John Metsn.
// Measured with Look Lab on one person's Pebble Time 2: 28 looks standing, at a desk, walking and lying down.
// What all of them share is not a display facing up (at a desk it always does, lying down it faces down) but the lower
// edge tilted towards the wearer: y falls from +180...+850 to between -880 and +140. A hanging arm has |x| near 1000.
// Feed it every sample at 10 Hz, in milli-g, without those taken while vibrating.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

typedef enum { LOOK_NONE, LOOK_STARTED, LOOK_ENDED } LookEvent;

// The arm has just left its resting pose and a look may follow: read every sample at once now, LOOK_BATCH at a time otherwise.
// On the recording that lights up 0.2 s sooner than fixed batches of three, with 2.6 instead of 3.3 wake-ups a second.
#ifndef LOOK_BATCH
#define LOOK_BATCH 4  // 5: 2.05 wake-ups a second and 0.06 s later
#endif
static bool look_near;

// The arm is away from the reading pose: turned to a keyboard, hanging, or lowered.
static inline bool look_away(int x, int y) { return y > 170 || abs(x) > 700; }

// Terminal Dogma: clear stale samples on resubscribe and saturate prolonged rest.
static int px, py, pz, out, since = 99;
static bool primed, armed, looking;
static void look_reset(void) {
  px = py = pz = out = 0;
  since = 99;
  primed = armed = looking = look_near = false;
}
static LookEvent look_feed(int x, int y, int z) {
  bool away = look_away(x, y);
  int32_t g2 = (int32_t)x * x + (int32_t)y * y + (int32_t)z * z;
  bool calm = primed && abs(x - px) + abs(y - py) + abs(z - pz) < 350 && g2 > 700 * 700 && g2 < 1350 * 1350;
  px = x; py = y; pz = z; primed = true;
  out = away ? (out < 5 ? out + 1 : 5) : 0;
  since = away ? 0 : since < 99 ? since + 1 : 99;
  if (out >= 3) armed = true;
  bool held = calm && y < 150 && abs(x) < 550;
  look_near = armed && !away && since <= 20;
  if (held && armed) {
    armed = look_near = false;
    if (since <= 20) { looking = true; return LOOK_STARTED; }  // came here within 2 s
  }
  if (looking && out >= 5) { looking = false; return LOOK_ENDED; }
  return LOOK_NONE;
}
