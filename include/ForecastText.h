#pragma once
#include <Adafruit_GFX.h>
#include "WeatherText.h"

// Original 7x7 pixel glyphs: 今, 明, 日. A full-width day title precedes
// every daily forecast value; the matching underline remains during the value.
namespace ForecastText {
constexpr uint8_t TODAY_GLYPH[7] = {0b0001000,0b0010100,0b0100010,0b1000001,0b0011100,0b0000100,0b0001000};
constexpr uint8_t TOMORROW_GLYPH[7] = {0b1110111,0b1010101,0b1110111,0b1010101,0b1110111,0b0000101,0b0001001};
constexpr uint8_t DAY_GLYPH[7] = {0b1111111,0b1000001,0b1000001,0b1111111,0b1000001,0b1000001,0b1111111};
inline void draw(Adafruit_GFX& target, bool tomorrow, int left, int width, int height, uint16_t color) {
  int available = width - left;
  if (available < 15) {
    if (available >= 11) WeatherText::draw(target, tomorrow ? "TMR" : "DAY", left + (available - 11) / 2, (height - 5) / 2, color, available);
    return;
  }
  int x = left + (available - 15) / 2, y = (height - 7) / 2;
  const uint8_t* first = tomorrow ? TOMORROW_GLYPH : TODAY_GLYPH;
  for (int row = 0; row < 7; ++row) for (int col = 0; col < 7; ++col) {
    if (first[row] & (1U << (6 - col))) target.drawPixel(x + col, y + row, color);
    if (DAY_GLYPH[row] & (1U << (6 - col))) target.drawPixel(x + 8 + col, y + row, color);
  }
}
}
