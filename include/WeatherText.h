#pragma once
#include <Adafruit_GFX.h>
#include <stdint.h>
#include <stddef.h>

// Hand-drawn 3x5 glyphs keep signed temperatures and five-letter conditions
// readable inside the 23 columns beside an 8x8 weather icon.
namespace WeatherText {
constexpr uint16_t glyph(char c) {
  switch (c) {
    case '0': return 0b111101101101111;
    case '1': return 0b010110010010111;
    case '2': return 0b111001111100111;
    case '3': return 0b111001111001111;
    case '4': return 0b101101111001001;
    case '5': return 0b111100111001111;
    case '6': return 0b111100111101111;
    case '7': return 0b111001010010010;
    case '8': return 0b111101111101111;
    case '9': return 0b111101111001111;
    case 'A': return 0b010101111101101;
    case 'B': return 0b110101110101110;
    case 'C': return 0b111100100100111;
    case 'D': return 0b110101101101110;
    case 'E': return 0b111100110100111;
    case 'F': return 0b111100110100100;
    case 'G': return 0b111100101101111;
    case 'H': return 0b101101111101101;
    case 'I': return 0b111010010010111;
    case 'J': return 0b001001001101111;
    case 'K': return 0b101101110101101;
    case 'L': return 0b100100100100111;
    case 'M': return 0b101111111101101;
    case 'N': return 0b101111111111101;
    case 'O': return 0b111101101101111;
    case 'P': return 0b111101111100100;
    case 'Q': return 0b111101101111001;
    case 'R': return 0b110101110101101;
    case 'S': return 0b111100111001111;
    case 'T': return 0b111010010010010;
    case 'U': return 0b101101101101111;
    case 'V': return 0b101101101101010;
    case 'W': return 0b101101111111101;
    case 'X': return 0b101101010101101;
    case 'Y': return 0b101101010010010;
    case 'Z': return 0b111001010100111;
    case '-': return 0b000000111000000;
    case '%': return 0b101001010100101;
    case '.': return 0b000000000000010;
    case '?': return 0b111001010000010;
    default: return 0;
  }
}
inline int width(const char* text) {
  int n = 0; while (text[n]) ++n;
  return n ? n * 4 - 1 : 0;
}
inline void draw(Adafruit_GFX& target, const char* text, int x, int y,
                 uint16_t color, int available) {
  for (int i = 0; text[i] && i * 4 + 3 <= available; ++i) {
    uint16_t bits = glyph(text[i]);
    for (int row = 0; row < 5; ++row) for (int col = 0; col < 3; ++col)
      if (bits & (uint16_t(1) << (14 - row * 3 - col)))
        target.drawPixel(x + i * 4 + col, y + row, color);
  }
}
}
