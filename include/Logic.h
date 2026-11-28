#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// Pure functions shared by firmware and native tests.
namespace PanelLogic {
constexpr int knobBrightness(int raw) {
  // Reserve endpoint dead zones so a real potentiometer reliably reaches off/max.
  return raw <= 64 ? 0 : raw >= 4031 ? 128 : ((raw - 64) * 128 + 1983) / 3967;
}
constexpr int slideRows(uint32_t elapsed, uint32_t duration, int height) {
  return !duration || elapsed >= duration ? height : int(uint64_t(elapsed) * height / duration);
}
constexpr bool storageFits(uint64_t filesystemBytes, uint64_t partitionBytes) {
  return filesystemBytes > 0 && filesystemBytes <= partitionBytes;
}
constexpr bool scheduledOn(int minute, int on, int off) {
  if (on == off) return true;  // Explicitly defined as 24 hours on.
  return on < off ? minute >= on && minute < off : minute >= on || minute < off;
}
constexpr int pixelIndex(int x, int y, int w, int h, bool columns,
                      bool serpentine, bool flipX, bool flipY) {
  if (x < 0 || y < 0 || x >= w || y >= h) return -1;
  if (flipX) x = w - 1 - x;
  if (flipY) y = h - 1 - y;
  int major = columns ? x : y;
  int minor = columns ? y : x;
  int span = columns ? h : w;
  if (serpentine && (major & 1)) minor = span - 1 - minor;
  return major * span + minor;
}
constexpr uint8_t limitedBrightness(uint32_t sumChannels, int leds, int requested, int maxMA) {
  // Budget 1 mA per LED at idle and up to 20 mA per fully-on color channel.
  // This is only a conservative software estimate, not hardware current regulation.
  int available = maxMA - leds;
  if (available <= 0) return 0;
  if (!sumChannels) return requested;
  uint64_t cap = uint64_t(available) * 255 * 255 / (uint64_t(sumChannels) * 20);
  return uint8_t(cap < uint64_t(requested) ? cap : requested);
}
constexpr bool timeMinute(const char* s, int& value) {
  if (!s) return false;
  for (int i = 0; i < 5; ++i) if (!s[i]) return false;
  if (s[5] || s[0] < '0' || s[0] > '2' || s[1] < '0' || s[1] > '9' ||
      s[2] != ':' || s[3] < '0' || s[3] > '5' || s[4] < '0' || s[4] > '9' || s[5]) return false;
  int h = (s[0] - '0') * 10 + s[1] - '0';
  if (h > 23) return false;
  value = h * 60 + (s[3] - '0') * 10 + s[4] - '0';
  return true;
}
}
