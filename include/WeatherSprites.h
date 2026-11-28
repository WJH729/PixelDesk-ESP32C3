#pragma once

#include <Adafruit_GFX.h>
#include <stdint.h>

// Hand-drawn 8 x 8 pixel art. All frames and colors stay in read-only storage.
// Animation uses the caller's clock; drawing never waits or allocates memory.
namespace WeatherSprites {

enum class Kind : uint8_t {
  Sun, PartlyCloudy, Cloud, Fog, Drizzle, Rain, Snow, Storm, Hail, Unknown
};

constexpr Kind fromCode(int code) {
  switch (code) {
    case 0: return Kind::Sun;
    case 1: case 2: return Kind::PartlyCloudy;
    case 3: return Kind::Cloud;
    case 45: case 48: return Kind::Fog;
    case 51: case 53: case 55: case 56: case 57: return Kind::Drizzle;
    case 61: case 63: case 65: case 66: case 67:
    case 80: case 81: case 82: return Kind::Rain;
    case 71: case 73: case 75: case 77: case 85: case 86: return Kind::Snow;
    case 95: case 97: return Kind::Storm;
    case 96: case 99: return Kind::Hail;
    default: return Kind::Unknown;
  }
}

namespace Detail {
struct Ink { char symbol; uint32_t rgb; };
static constexpr Ink kPalette[] = {
  {'.', 0x000000}, {'w', 0xF0FAFF}, {'c', 0xA8E8FF},
  {'a', 0x42D9FF}, {'b', 0x459BFF}, {'n', 0x3665B8},
  {'g', 0x91ABCE}, {'d', 0x596D9E}, {'v', 0xBC93FF},
  {'y', 0xFFEA58}, {'o', 0xFFB028}, {'r', 0xFF713C}
};

struct Sprite {
  const char* label;
  uint16_t frameMs;
  char frames[4][8][9];
};

// Dots are black. A different cloud outline on alternate frames gives the
// cloud a one-pixel drift while rain, snow and hail move below it.
static constexpr Sprite kSprites[] = {
  {"SUN", 220, {
    {"...o....", ".r...r..", "..oyyo..", "o.ywyy.o", "..yyyo..", "..oyyo..", ".r...r..", "....o..."},
    {"....r...", "..o.....", "..oyyo.r", "..ywyy..", "o.yyyo..", "..oyyo..", ".....o..", "...r...."},
    {"....o...", ".o...o..", "..oyyo..", "..yyyy..", "o.ywyo.o", "..oyyo..", ".r...r..", "...o...."},
    {"...r....", ".....o..", "r.oyyo..", "..yyyy.o", "..ywyo..", "..oyyo..", "..o.....", "....r..."}
  }},
  {"FAIR", 360, {
    {"..o.....", "o.yo....", ".ywy.o..", "o.oo....", "...ww...", ".wwwww..", "wwcwccw.", ".cbbbc.."},
    {".o..o...", "..yo....", "oywy....", "..oo.o..", "....ww..", "..wwwww.", ".wwcwccw", "..cbbbc."},
    {"..o.....", "o.yy.o..", ".ywy....", "..oo....", "....ww..", "..wwwww.", ".wwcwccw", "..cbbbc."},
    {".o..o...", "..yy....", ".ywy.o..", "o.oo....", "...ww...", ".wwwww..", "wwcwccw.", ".cbbbc.."}
  }},
  {"CLOUD", 430, {
    {"........", "...gg...", "..gccg..", ".ggcccgn", "..nnnnn.", "..ww....", ".wwcww..", "ccbbbc.."},
    {"........", "..gg....", ".gccg...", "ggcccgn.", ".nnnnn..", "...ww...", "..wwcww.", ".ccbbbc."},
    {"........", "..gg....", ".gccg...", "ggcccgn.", ".nnnnn..", "....ww..", "...wwcww", "..ccbbbc"},
    {"........", "...gg...", "..gccg..", ".ggcccgn", "..nnnnn.", "...ww...", "..wwcww.", ".ccbbbc."}
  }},
  {"FOG", 350, {
    {"...ww...", ".wwcww..", "gcccccgn", "........", ".cc..gg.", "........", "gg..cc..", "........"},
    {"...ww...", ".wwcww..", "gcccccgn", "........", "..cc..gg", "........", ".gg..cc.", "........"},
    {"....ww..", "..wwcww.", ".gcccccg", "........", "g..cc..g", "........", "..gg..cc", "........"},
    {"....ww..", "..wwcww.", ".gcccccg", "........", "gg..cc..", "........", "c..gg..c", "........"}
  }},
  {"DRIZL", 230, {
    {"..ww....", ".wwcww..", "gccccccg", ".bbbbbn.", "..a.....", "........", ".....b..", "........"},
    {"..ww....", ".wwcww..", "gccccccg", ".bbbbbn.", "........", "..a.....", "........", ".....b.."},
    {"...ww...", "..wwcww.", ".gcccccg", "..bbbbn.", ".....a..", "........", "..b.....", "........"},
    {"...ww...", "..wwcww.", ".gcccccg", "..bbbbn.", "........", ".....a..", "........", "..b....."}
  }},
  {"RAIN", 130, {
    {"..cc....", ".cggcc..", "ggddddgn", ".nnnnnn.", "..a..c..", ".b..a...", "...b..a.", "..n..b.."},
    {"..cc....", ".cggcc..", "ggddddgn", ".nnnnnn.", "...a..c.", "..b..a..", ".b..b...", "...n..b."},
    {"...cc...", "..cggcc.", ".ggddddn", "..nnnnn.", ".c..a...", "...b..a.", "..b..b..", ".n..n..."},
    {"...cc...", "..cggcc.", ".ggddddn", "..nnnnn.", "..c..a..", ".a..b...", "...b..b.", "..n..n.."}
  }},
  {"SNOW", 300, {
    {"..ww....", ".wwcww..", "gcccccwg", ".bbbbbn.", "..w...v.", ".cwc....", "..c..w..", "........"},
    {"..ww....", ".wwcww..", "gcccccwg", ".bbbbbn.", "........", "...w..c.", "..cwc...", "...c..v."},
    {"...ww...", "..wwcww.", ".gcccccw", "..bbbbn.", ".v..w...", "....c...", "..w.....", ".cwc..c."},
    {"...ww...", "..wwcww.", ".gcccccw", "..bbbbn.", "....c...", "..v..w..", "....cwc.", "..w..c.."}
  }},
  {"STORM", 220, {
    {"..gg....", ".gddgg..", "ddnnddgn", ".nnnnnn.", ".a...b..", "....a...", "..b...a.", "........"},
    {"..cc....", ".cggcc..", "ggddddgn", ".nnnynn.", ".a.yy...", "..yyo.b.", "...o....", "..r...a."},
    {"...ww...", "..wcww..", ".ccggccg", "..bbyyb.", "...yy.a.", ".b.yyo..", "...yo...", "..r..b.."},
    {"...gg...", "..gddgg.", ".ddnnddg", "..nnnnn.", "...a..b.", ".b......", "....a...", "..b...a."}
  }},
  {"HAIL", 240, {
    {"..cg....", ".cddgg..", "ddnnddgn", ".nnnnnn.", ".wc...v.", ".cv.....", "....wc..", "....cv.."},
    {"..cg....", ".cddgg..", "ddnnddgn", ".nnnnnn.", ".....wc.", "..wc.cv.", "..cv....", ".v......"},
    {"...cc...", "..cggcc.", ".ggddddn", "..nnyyn.", ".wc.y...", ".cvy....", "....wc..", "....cv.."},
    {"...cg...", "..cddgg.", ".ddnnddg", "..nnnnn.", "..v.....", ".....wc.", "..wc.cv.", "..cv...."}
  }},
  {"WAIT", 300, {
    {"........", "..ccw...", ".b...c..", ".....c..", "...ab...", "...n....", "........", "...v...."},
    {"........", "..ccc...", ".a...w..", ".....c..", "...bb...", "...n....", "........", "...c...."},
    {"........", "..ccc...", ".b...c..", ".....w..", "...ab...", "...n....", "........", "...v...."},
    {"........", "..ccc...", ".b...c..", ".....c..", "...wa...", "...n....", "........", "...c...."}
  }}
};

constexpr uint8_t index(Kind kind) {
  return static_cast<uint8_t>(kind) <= static_cast<uint8_t>(Kind::Unknown)
    ? static_cast<uint8_t>(kind) : static_cast<uint8_t>(Kind::Unknown);
}

constexpr uint16_t rgb565(uint32_t rgb) {
  return static_cast<uint16_t>(((rgb >> 8) & 0xF800) |
                               ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F));
}

inline uint16_t color(char symbol) {
  for (const Ink& ink : kPalette) {
    if (ink.symbol == symbol) return rgb565(ink.rgb);
  }
  return 0;
}
}  // namespace Detail

inline const char* label(Kind kind) {
  return Detail::kSprites[Detail::index(kind)].label;
}

inline void draw(Adafruit_GFX& target, int x, int y, Kind kind, uint32_t now) {
  const Detail::Sprite& sprite = Detail::kSprites[Detail::index(kind)];
  const uint8_t frame = static_cast<uint8_t>((now / sprite.frameMs) % 4);
  // Paint black as well as colored pixels so each new frame clears old trails.
  for (int row = 0; row < 8; ++row) {
    for (int col = 0; col < 8; ++col) {
      target.drawPixel(x + col, y + row, Detail::color(sprite.frames[frame][row][col]));
    }
  }
}
}  // namespace WeatherSprites
