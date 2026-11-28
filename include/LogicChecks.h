#pragma once
#include "Logic.h"

// These assertions execute during every Arduino compile, against the real logic.
namespace PanelChecks {
constexpr bool knobChecks() {
  int previous = 0;
  for (int raw = 0; raw <= 4095; ++raw) {
    int value = PanelLogic::knobBrightness(raw);
    if (value < previous || value < 0 || value > 128) return false;
    previous = value;
  }
  return PanelLogic::knobBrightness(0) == 0 && PanelLogic::knobBrightness(64) == 0 &&
    PanelLogic::knobBrightness(2048) == 64 && PanelLogic::knobBrightness(4031) == 128 &&
    PanelLogic::knobBrightness(4095) == 128;
}
static_assert(knobChecks(), "Potentiometer must be monotonic, bounded, and reach both endpoints");
static_assert(PanelLogic::slideRows(0, 400, 8) == 0 &&
              PanelLogic::slideRows(200, 400, 8) == 4 &&
              PanelLogic::slideRows(400, 400, 8) == 8 &&
              PanelLogic::slideRows(1000, 400, 8) == 8,
              "Vertical transition must reach exactly one full screen");
static_assert(PanelLogic::storageFits(0xE0000, 0xE0000), "Matching filesystem geometry");
static_assert(PanelLogic::storageFits(0x80000, 0xE0000), "Smaller filesystem remains usable without growing");
static_assert(!PanelLogic::storageFits(0x100000, 0xE0000), "Reject shrinking old filesystem before writable mount");
static_assert(!PanelLogic::storageFits(0, 0xE0000), "Reject unknown filesystem geometry");
constexpr bool mappingChecks() {
  for (int flags = 0; flags < 16; ++flags) {
    bool seen[256] = {};
    for (int y = 0; y < 8; ++y) for (int x = 0; x < 32; ++x) {
      int i = PanelLogic::pixelIndex(x, y, 32, 8, flags & 1, flags & 2, flags & 4, flags & 8);
      if (i < 0 || i >= 256 || seen[i]) return false;
      seen[i] = true;
    }
    for (bool b : seen) if (!b) return false;
  }
  return PanelLogic::pixelIndex(-1, 0, 32, 8, true, true, false, false) == -1 &&
         PanelLogic::pixelIndex(32, 0, 32, 8, true, true, false, false) == -1 &&
         PanelLogic::pixelIndex(1, 0, 32, 8, true, true, false, false) == 15;
}
constexpr bool scheduleChecks() {
  for (int m = 0; m < 1440; ++m) {
    if (PanelLogic::scheduledOn(m, 420, 1380) != (m >= 420 && m < 1380)) return false;
    if (PanelLogic::scheduledOn(m, 1080, 120) != (m >= 1080 || m < 120)) return false;
    if (!PanelLogic::scheduledOn(m, 420, 420)) return false;
  }
  return true;
}
constexpr bool timeChecks() {
  int m = -1;
  if (!PanelLogic::timeMinute("00:00", m) || m != 0) return false;
  if (!PanelLogic::timeMinute("23:59", m) || m != 1439) return false;
  if (!PanelLogic::timeMinute("07:00", m) || m != 420) return false;
  return !PanelLogic::timeMinute("", m) && !PanelLogic::timeMinute("0", m) &&
    !PanelLogic::timeMinute("24:00", m) && !PanelLogic::timeMinute("12:60", m) &&
    !PanelLogic::timeMinute("12:000", m) && !PanelLogic::timeMinute("aa:bb", m);
}
static_assert(mappingChecks(), "All matrix mappings must cover each LED exactly once");
static_assert(scheduleChecks(), "Daily, overnight, and equal-time schedules failed");
static_assert(timeChecks(), "HH:MM parsing and malformed inputs failed");
static_assert(PanelLogic::limitedBrightness(256 * 765, 256, 128, 1000) == 12,
              "Full white must be capped to the configured budget");
static_assert(PanelLogic::limitedBrightness(0, 256, 20, 1000) == 20, "Black frame limit");
static_assert(PanelLogic::limitedBrightness(765, 256, 20, 200) == 0, "Idle budget exhausted");
}
