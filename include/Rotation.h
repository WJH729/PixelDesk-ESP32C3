#pragma once
#include <stdint.h>
#include <string.h>

namespace Rotation {
enum Item : uint8_t { Clock, Date, Temp, Forecast, Low, High, Humidity, Aqi, AirLevel, Pm25, Text, Art, Rainbow, Tomorrow, ClockFull, Count };
constexpr const char* KEYS[] = {"clock", "date", "temp", "forecast", "low", "high", "humidity", "aqi", "airlevel", "pm25", "text", "art", "rainbow", "tomorrow", "clockfull"};
static_assert(sizeof(KEYS) / sizeof(KEYS[0]) == Count, "Every rotation item needs an ID");
constexpr bool environment(int item) { return (item >= Temp && item <= Pm25) || item == Tomorrow; }
constexpr bool air(int item) { return item >= Aqi && item <= Pm25; }
constexpr uint32_t ENVIRONMENT_MS = 3000;
constexpr int slots(int item) { return item == Tomorrow ? 3 : environment(item) ? 1 : 0; }
constexpr uint32_t dwellMs(int item, int pageSeconds) {
  return item == Tomorrow ? 3 * ENVIRONMENT_MS : environment(item) ? ENVIRONMENT_MS : uint32_t(pageSeconds) * 1000;
}
inline int fromKey(const char* key) {
  if (key) for (int i = 0; i < Count; ++i) if (!strcmp(key, KEYS[i])) return i;
  return -1;
}
// Keep the live icon position stable across every environment card.
constexpr int iconX(int width) { return width >= 30 ? 2 : width > 28 ? width - 28 : 0; }
constexpr int dataLeft(int width) { return iconX(width) + 9; }
static_assert(Count == 15 && dataLeft(32) == 11 && iconX(8) == 0, "rotation / icon layout");
static_assert(environment(Tomorrow) && dwellMs(Tomorrow,10) == 9000 && !air(Tomorrow), "tomorrow forecast cycle");
static_assert(slots(Tomorrow) == 3 && slots(Humidity) == 1 && slots(Clock) == 0, "fixed weather slots");
static_assert(dwellMs(Clock, 10) == 10000 && dwellMs(Humidity, 10) == 3000 &&
              dwellMs(Rainbow, 180) == 180000, "rotation dwell times");
}
