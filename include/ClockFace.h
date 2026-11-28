#pragma once
#include <Adafruit_GFX.h>
#include <stdint.h>
#include "WeatherText.h"
#include "Logic.h"

// Reference-style 3x5 pixel digits, with a narrower gap around each colon.
// HH:MM:SS occupies 27x5 pixels, centered with a 2/3-column border on 32x8.
namespace ClockFace {
constexpr int DIGIT_X[6] = {0, 4, 10, 14, 20, 24};
constexpr int COLON_X[2] = {8, 18};
constexpr uint32_t DIGIT_SLIDE_MS = 180;
class Renderer {
 public:
  void reset() { initialized = false; }
  void draw(Adafruit_GFX& target, int width, int height, int hour, int minute, int second,
            bool valid, uint32_t now, uint16_t color, int digitCount = 0,
            int originX = 0, uint16_t colonColor = 0, uint16_t secondsColor = 0,
            uint16_t hoursColor = 0) {
    int digits[6] = {hour / 10, hour % 10, minute / 10, minute % 10, second / 10, second % 10};
    int count = digitCount ? digitCount : width >= 27 ? 6 : width >= 17 ? 4 : 2;
    int faceWidth = count == 6 ? 27 : count == 4 ? 17 : 7;
    int left = originX + (width - faceWidth) / 2, top = (height - 5) / 2;
    for (int i = 0; i < 6; ++i) {
      uint16_t next = WeatherText::glyph(valid ? char('0' + digits[i]) : '-');
      if (!initialized) { current[i] = previous[i] = next; started[i] = now - DIGIT_SLIDE_MS; }
      else if (current[i] != next) {
        previous[i] = current[i]; current[i] = next; started[i] = now;
      }
      if (i >= count) continue;
      int shift = PanelLogic::slideRows(now - started[i], DIGIT_SLIDE_MS, 5);
      for (int row = 0; row < 5; ++row) {
        int sourceRow = row + shift;
        uint16_t glyph = sourceRow < 5 ? previous[i] : current[i];
        if (sourceRow >= 5) sourceRow -= 5;
        for (int col = 0; col < 3; ++col)
          if (glyph & (uint16_t(1) << (14 - sourceRow * 3 - col)))
            target.drawPixel(left + DIGIT_X[i] + col, top + row,
                             i < 2 && hoursColor ? hoursColor : i >= 4 && secondsColor ? secondsColor : color);
      }
    }
    for (int i = 0; i < count / 2 - 1; ++i) {
      target.drawPixel(left + COLON_X[i], top + 1, colonColor ? colonColor : color);
      target.drawPixel(left + COLON_X[i], top + 3, colonColor ? colonColor : color);
    }
    initialized = true;
  }
 private:
  bool initialized = false;
  uint16_t current[6] = {}, previous[6] = {};
  uint32_t started[6] = {};
};
}
