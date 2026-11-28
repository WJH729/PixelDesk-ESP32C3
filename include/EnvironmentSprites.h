#pragma once
#include <Adafruit_GFX.h>
#include <stdint.h>

// Original 8x8, four-frame pixel art: a shimmering drop, wind/leaf, airborne
// particles and colored air-quality states. Read-only data, no waits or heap.
namespace EnvironmentSprites {
enum class Kind : uint8_t { Humidity, Excellent, Good, Light, Moderate, Heavy, Severe, Particles };
namespace Detail {
struct Ink { char symbol; uint32_t rgb; };
static constexpr Ink kPalette[] = {
  {'.', 0x000000}, {'w', 0xEDFAFF}, {'c', 0xA8EDFF}, {'a', 0x42D9FF},
  {'b', 0x459BFF}, {'n', 0x3665B8}, {'m', 0xA8FFD6}, {'g', 0x00E400},
  {'d', 0x1E9468}, {'y', 0xFFFF00}, {'o', 0xFF7E00}, {'r', 0xFF0000},
  {'v', 0x99004C}, {'p', 0x7E0023}, {'h', 0x4A0018}
};
struct Sprite { const char* label; uint16_t frameMs; char frames[4][8][9]; };
static constexpr Sprite kSprites[] = {
  {"HUMID", 180, {
    {"...a....", "..acb...", "..awcb..", ".awacbb.", ".abacbb.", ".abbnbb.", "..bbnb..", "...nn..."},
    {"...a....", "..aab...", "..awcb..", ".acwabb.", ".abacbb.", ".abbnbb.", "..bcnb..", "...nn..."},
    {"...a....", "..aab...", "..aacb..", ".acwabb.", ".abwcbb.", ".abbnbb.", "..bcnb..", "...nn..."},
    {"...a....", "..acb...", "..aacb..", ".awacbb.", ".abwcbb.", ".abbcbb.", "..bbnb..", "...nn..."}
  }},
  {"EXCEL", 220, {
    {".....mg.", "....mgg.", "...mgdg.", "....dd..", ".cc.....", "c..a.cc.", ".aaa....", "......w."},
    {"......mg", ".....mgg", "....mgdg", ".....dd.", "..cc....", ".c..a.cc", "..aaa...", "w......."},
    {".....mg.", "....mgg.", "...mgdg.", "....dd..", "...cc...", "c.c..a.c", "...aaa..", "..w....."},
    {"....mg..", "...mgg..", "..mgdg..", "...dd...", "cc......", "..a.cc.c", "aaa.....", "....w..."}
  }},
  {"GOOD", 220, {
    {".....wy.", "....wyy.", "...wyoy.", "....oo..", ".cc.....", "c..a.cc.", ".aaa....", "......y."},
    {"......wy", ".....wyy", "....wyoy", ".....oo.", "..cc....", ".c..a.cc", "..aaa...", "y......."},
    {".....wy.", "....wyy.", "...wyoy.", "....oo..", "...cc...", "c.c..a.c", "...aaa..", "..y....."},
    {"....wy..", "...wyy..", "..wyoy..", "...oo...", "cc......", "..a.cc.c", "aaa.....", "....y..."}
  }},
  {"LIGHT", 200, {
    {"..w.....", ".ooo..y.", "oyyoo...", ".ooo....", "....o...", ".cc...r.", "c..a.cc.", ".aaa...."},
    {"...w....", "..ooo...", ".oyyoo.y", "..ooo...", "r....o..", "..cc....", ".c..a.cc", "..aaa..."},
    {"....w...", "...ooo..", "y.oyyoo.", "...ooo..", "..r...o.", "...cc...", "c.c..a.c", "...aaa.."},
    {".w......", "ooo.y...", "yyoo....", "ooo.....", "...o.r..", "cc......", "..a.cc.c", "aaa....."}
  }},
  {"MODER", 180, {
    {"..o.....", ".rrr..r.", "roorr...", ".rrr....", "....r...", ".cc...o.", "c..a.cc.", ".aaa...."},
    {"...o....", "..rrr...", ".roorr.r", "..rrr...", "o....r..", "..cc....", ".c..a.cc", "..aaa..."},
    {"....o...", "...rrr..", "r.roorr.", "...rrr..", "..o...r.", "...cc...", "c.c..a.c", "...aaa.."},
    {".o......", "rrr.r...", "oorr....", "rrr.....", "...r.o..", "cc......", "..a.cc.c", "aaa....."}
  }},
  {"HEAVY", 180, {
    {"..w.....", ".vvv..p.", "vppvv...", ".vvv....", "....v...", ".cc...p.", "c..a.cc.", ".aaa...."},
    {"...w....", "..vvv...", ".vppvv.p", "..vvv...", "p....v..", "..cc....", ".c..a.cc", "..aaa..."},
    {"....w...", "...vvv..", "p.vppvv.", "...vvv..", "..p...v.", "...cc...", "c.c..a.c", "...aaa.."},
    {".w......", "vvv.p...", "ppvv....", "vvv.....", "...v.p..", "cc......", "..a.cc.c", "aaa....."}
  }},
  {"SEVRE", 180, {
    {"..w.....", ".hhh..r.", "hpphh...", ".hhh....", "....p...", ".cc...r.", "c..a.cc.", ".aaa...."},
    {"...w....", "..hhh...", ".hpphh.r", "..hhh...", "r....p..", "..cc....", ".c..a.cc", "..aaa..."},
    {"....w...", "...hhh..", "r.hpphh.", "...hhh..", "..r...p.", "...cc...", "c.c..a.c", "...aaa.."},
    {".w......", "hhh.r...", "pphh....", "hhh.....", "...p.r..", "cc......", "..a.cc.c", "aaa....."}
  }},
  {"PM25", 180, {
    {".v....c.", "vvv.....", ".v..a...", "...aaa..", "....a...", ".w....b.", "......bb", ".......b"},
    {"..v.....", ".vvv...c", "..v..a..", "....aaa.", ".....a..", "..w.....", "b......b", "bb......"},
    {"...v....", "..vvv...", "c..v..a.", ".....aaa", "......a.", "...w....", ".b......", "bbb....."},
    {"....v...", "...vvv..", "....v...", "a.....c.", "aa......", "a...w...", "..b.....", ".bbb...."}
  }}
};
inline uint16_t color(char symbol) {
  for (const Ink& ink : kPalette) if (ink.symbol == symbol)
    return uint16_t(((ink.rgb >> 8) & 0xF800) | ((ink.rgb >> 5) & 0x07E0) | ((ink.rgb >> 3) & 0x001F));
  return 0;
}
}
inline Kind airKind(uint8_t level) { return static_cast<Kind>(1 + (level > 5 ? 5 : level)); }
inline void draw(Adafruit_GFX& target, int x, int y, Kind kind, uint32_t now) {
  uint8_t index = static_cast<uint8_t>(kind);
  if (index > 7) index = 0;
  const Detail::Sprite& sprite = Detail::kSprites[index];
  const uint8_t frame = (now / sprite.frameMs) % 4;
  for (int row = 0; row < 8; ++row) for (int col = 0; col < 8; ++col)
    target.drawPixel(x + col, y + row, Detail::color(sprite.frames[frame][row][col]));
}
}
