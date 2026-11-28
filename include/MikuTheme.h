#pragma once
#include <Adafruit_GFX.h>
#include <stdint.h>
#include "WeatherSprites.h"
#include "EnvironmentSprites.h"
#include "WeatherText.h"

// Original code-native artwork based on the approved head-only preview.
// All artwork is read-only; drawing uses no extra canvas, heap or delays.
namespace MikuTheme {
constexpr uint32_t CYAN = 0x7acdd0, BLUE = 0x49b8df, RED = 0xff645c, CREAM = 0xfff1e2;
constexpr int HEAD_X = 1, DATA_LEFT = 13, MINI_X = 14, VALUE_LEFT = 20;
constexpr bool supported(int width, int height) { return width >= 32 && height >= 8; }
constexpr int captionLeft(int width, int glyphWidth) {
  return glyphWidth <= width - VALUE_LEFT ? VALUE_LEFT : DATA_LEFT;
}
static constexpr char HEAD[8][13] = {
  "...HHHHHH...", "..RHhHHhHR..", ".BRHHbbHHRB.", ".BBsHsbHsBB.",
  ".BBsKsHKsBB.", ".BBsKssKsBB.", ".BbssssssbB.", "..b......b.."
};
constexpr uint32_t ink(char c) {
  return c == 'R' ? 0xf44743 : c == 'H' ? CYAN : c == 'h' ? 0x419fa7 :
    c == 'B' ? BLUE : c == 'b' ? 0x348dc0 : c == 's' ? 0xffe5ce : c == 'K' ? 0x11140f : 0;
}
constexpr uint16_t rgb(uint32_t c) { return ((c >> 8) & 0xf800) | ((c >> 5) & 0x7e0) | ((c >> 3) & 31); }
inline void drawHead(Adafruit_GFX& target, int top, uint32_t now) {
  bool blink = now % 4600 >= 4240 && now % 4600 < 4400;
  int sway = int(now / 600 % 4);
  for (int y = 0; y < 8; ++y) for (int x = 0; x < 12; ++x) {
    char c = HEAD[y][x];
    if (blink && y == 5 && (x == 4 || x == 7)) c = 's';
    int dx = x;
    // Only the lower tips move; the face, bangs and red clips stay anchored.
    if (y >= 6 && x <= 2 && sway == 1) --dx;
    if (y >= 6 && x >= 9 && sway == 3) ++dx;
    uint32_t color = ink(c);
    if (color) target.drawPixel(HEAD_X + dx, top + y, rgb(color));
  }
}

// Compact five-pixel weather icons leave room for the approved 12x8 head.
// Enum order is the same as WeatherSprites::Kind. Two hand-drawn frames each.
static constexpr char WEATHER[10][2][5][6] = {
  {{"..o..", ".yyy.", "oywyo", ".yyy.", "..o.."},
   {"o...o", ".yyy.", ".ywyo", ".yyy.", "o...o"}},
  {{".yo..", "yyy..", ".yww.", ".wwwc", "..cc."},
   {"oy...", "yyy..", ".yww.", "wwwwc", ".cc.."}},
  {{".....", "..cc.", ".cwwc", "cwwcc", ".bbb."},
   {".....", ".cc..", "cwwc.", "cwccc", ".bbb."}},
  {{".ccc.", "ccccc", ".....", "cc.cc", ".cc.."},
   {".ccc.", "ccccc", ".....", ".cc.c", "..cc."}},
  {{".ccc.", "ccccc", ".bbb.", "..a..", "....a"},
   {".ccc.", "ccccc", ".bbb.", "a....", "..a.."}},
  {{".ccc.", "ccccc", ".bbb.", ".a.a.", "a.a.."},
   {".ccc.", "ccccc", ".bbb.", "a.a..", ".a.a."}},
  {{".ccc.", "ccccc", ".bbb.", ".w.w.", "..w.."},
   {".ccc.", "ccccc", ".bbb.", "..w..", ".w.w."}},
  {{".bbb.", "bbbbb", "..y..", ".yy..", "..y.."},
   {".ccc.", "ccccc", "..o..", "..oo.", "..o.."}},
  {{".bbb.", "bbbbb", "..y..", "w.y.w", ".w.w."},
   {".ccc.", "ccccc", "..o..", ".wow.", "w...w"}},
  {{".ppp.", "...p.", "..p..", ".....", "..p.."},
   {".ccc.", "...c.", "..c..", ".....", "..c.."}}
};
constexpr uint32_t weatherInk(char c) {
  return c == 'y' ? 0xffdc6b : c == 'o' ? 0xd7862c : c == 'w' ? CREAM :
    c == 'c' ? 0xafeaf1 : c == 'b' ? BLUE : c == 'a' ? CYAN : c == 'p' ? RED : 0;
}
inline void drawWeather(Adafruit_GFX& target, int top, WeatherSprites::Kind kind, uint32_t now) {
  int index = int(kind);
  if (index < 0 || index >= 10) index = 9;
  const auto& frame = WEATHER[index][now / 280 % 2];
  for (int y = 0; y < 5; ++y) for (int x = 0; x < 5; ++x) {
    uint32_t color = weatherInk(frame[y][x]);
    if (color) target.drawPixel(MINI_X + x, top + 1 + y, rgb(color));
  }
}
inline void drawEnvironment(Adafruit_GFX& target, int top, EnvironmentSprites::Kind kind,
                            uint32_t now, uint32_t color) {
  int frame = int(now / 280 % 2);
  if (kind == EnvironmentSprites::Kind::Humidity) {
    static constexpr char DROP[2][5][6] = {
      {"..a..", ".aca.", ".awa.", "aabba", ".bbb."},
      {"..a..", ".aaa.", ".aca.", "awaba", ".bbb."}
    };
    for (int y = 0; y < 5; ++y) for (int x = 0; x < 5; ++x) {
      uint32_t c = weatherInk(DROP[frame][y][x]);
      if (c) target.drawPixel(MINI_X + x, top + y + 1, rgb(c));
    }
  } else {
    // Floating particles / a two-frame leaf and wind trail retain AQI colors.
    static constexpr char LEAF[2][5][6] = {
      {"...g.", "..gg.", ".gdg.", "..d..", "cc.c."},
      {"..g..", ".gg..", "gdg..", ".d...", ".cc.c"}
    };
    static constexpr uint8_t DUST[2][5] = {{17,4,18,1,10}, {4,18,1,10,17}};
    for (int y = 0; y < 5; ++y) for (int x = 0; x < 5; ++x) {
      if (kind == EnvironmentSprites::Kind::Particles) {
        if (DUST[frame][y] & (1U << (4 - x))) target.drawPixel(MINI_X + x, top + y + 1, rgb(color));
      } else {
        char ch = LEAF[frame][y][x];
        uint32_t c = ch == 'c' ? CYAN : ch == 'g' ? color :
          ch == 'd' ? (color == 0x00e400 ? 0x229f69 : color) : 0;
        if (c) target.drawPixel(MINI_X + x, top + y + 1, rgb(c));
      }
    }
  }
}
constexpr uint32_t tint(uint32_t color, int percent) {
  return (((color >> 16 & 255) * percent / 100) << 16) |
         (((color >> 8 & 255) * percent / 100) << 8) | ((color & 255) * percent / 100);
}
inline void drawAccents(Adafruit_GFX& target, int height, uint32_t now) {
  for (int x = 14; x <= 15; ++x) target.drawPixel(x, height - 1, rgb(tint(CYAN, 36)));
  for (int x = 18; x <= 19; ++x) target.drawPixel(x, height - 1, rgb(tint(BLUE, 36)));
  target.drawPixel(30, height - 1, rgb(tint(RED, 36)));
  target.drawPixel(24 + now / 350 % 5, height - 1, rgb(tint(CYAN, 45)));
}
enum class Caption : uint8_t { Plain, Temperature, Humidity, Aqi, Particles };
inline void drawCaption(Adafruit_GFX& target, const char* text, int left, int top,
                         uint16_t color, int available, Caption style) {
  for (int i = 0; text[i] && i * 4 + 3 <= available; ++i) {
    char ch[2] = {text[i], 0};
    uint16_t selected = color;
    if (style == Caption::Temperature) selected = rgb(text[i] == 'C' ? CYAN : CREAM);
    else if (style == Caption::Humidity) selected = rgb(text[i] == '%' ? BLUE : CYAN);
    else if ((style == Caption::Aqi || style == Caption::Particles) && i == 0) selected = rgb(BLUE);
    WeatherText::draw(target, ch, left + i * 4, top, selected, 3);
  }
}
inline void drawBeat(Adafruit_GFX& target, int width, int height, uint32_t now) {
  int phase = int(now % 2000);
  int pulse = phase < 1000 ? phase : 2000 - phase;
  uint32_t color = pulse > 450 ? BLUE : 0x225b6b;
  int bars = 1 + pulse * 3 / 1001;
  for (int y = height - bars; y < height; ++y) {
    target.drawPixel(0, y, rgb(color)); target.drawPixel(width - 1, y, rgb(color));
  }
  for (int x = 4, i = 0; x < width - 3; x += 4, ++i)
    target.drawPixel(x, height - 1, rgb(tint(i % 3 == 0 ? CYAN : i % 3 == 1 ? BLUE : RED, 30)));
}
static_assert(DATA_LEFT + 19 == 32 && VALUE_LEFT + 11 <= 32, "Theme captions fit 32 columns");
static_assert(captionLeft(32, 11) == 20 && captionLeft(32, 15) == 13 &&
              captionLeft(32, 19) == 13, "Short / signed / five-character values must fit");
static_assert(!supported(31, 8) && !supported(32, 7) && supported(32, 8), "Small panels use classic layout");
static_assert(int(WeatherSprites::Kind::Unknown) == 9, "Compact weather art follows the weather enum");
}
