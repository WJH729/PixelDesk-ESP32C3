#pragma once
#include <stdint.h>

// QWeather cn-mee (AQI CN), HJ 633-2026. The API computes the AQI; these helpers
// only assign its Chinese category and LED caption. Never relabel a US index.
namespace AirQuality {
constexpr uint8_t level(int aqi) {
  return aqi <= 50 ? 0 : aqi <= 100 ? 1 : aqi <= 150 ? 2 :
         aqi <= 200 ? 3 : aqi <= 300 ? 4 : 5;
}
inline const char* label(int aqi) {
  static const char* const names[] = {"EXCEL", "GOOD", "LIGHT", "MODER", "HEAVY", "SEVRE"};
  return names[level(aqi)];
}
inline const char* description(int aqi) {
  static const char* const names[] = {
    "优", "良", "轻度污染", "中度污染", "重度污染", "严重污染"
  };
  return names[level(aqi)];
}
constexpr uint32_t color(int aqi) {
  return level(aqi) == 0 ? 0x00E400 : level(aqi) == 1 ? 0xFFFF00 :
         level(aqi) == 2 ? 0xFF7E00 : level(aqi) == 3 ? 0xFF0000 :
         level(aqi) == 4 ? 0x99004C : 0x7E0023;
}
static_assert(level(0) == 0 && level(50) == 0 && level(51) == 1 &&
              level(100) == 1 && level(101) == 2 && level(150) == 2 &&
              level(151) == 3 && level(200) == 3 && level(201) == 4 &&
              level(300) == 4 && level(301) == 5 && level(500) == 5,
              "Chinese AQI category boundaries must not overlap");
}
