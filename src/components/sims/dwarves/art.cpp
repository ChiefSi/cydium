#include "art.h"

#include <algorithm>
#include <cstring>

#include "terrain.h"

namespace dwarves::art
{
namespace
{

// Dwarf frames, facing right, 8 x 10. H hair, S skin, B clothes, D dark
// clothes, G tool grey, R rope, r dark rope, K charred, F and Y flames,
// A ash.
const char* const kWalk[4][kSpriteH] = {
    {"...HHH..", "..HHHHH.", "...HSS..", "....SS..", "...BBB..", "...BBBS.", "...BBB..", "...DDD..",
     "..D..D..", ".D....D."},
    {"...HHH..", "..HHHHH.", "...HSS..", "....SS..", "...BBB..", "...BBB..", "..SBBB..", "...DDD..",
     "...D.D..", "...D.D.."},
    {"...HHH..", "..HHHHH.", "...HSS..", "....SS..", "...BBB..", "..SBBB..", "...BBB..", "...DDD..",
     "...D.D..", "..D...D."},
    {"...HHH..", "..HHHHH.", "...HSS..", "....SS..", "...BBB..", "...BBB..", "...BBBS.", "...DDD..",
     "....D...", "....D..."},
};
// Climbing down a ladder, hand over hand.
const char* const kClimb[2][kSpriteH] = {
    {"..S.....", "..SHHH..", "..HHHHH.", "...HSS..", "...BBB..", "...BBBS.", "...BBB..", "...DDD..",
     "...D.D..", "....D.D."},
    {"......S.", "...HHHS.", "..HHHHH.", "...HSS..", "...BBB..", "..SBBB..", "...BBB..", "...DDD..",
     "...D.D..", "..D.D..."},
};
const char* const kDig[2][kSpriteH] = {
    {"........", "...HHH..", "..HHHHH.", "...HSS..", "...BBBS.", "..BBBB.S", "..BBBB.G", "...DDD.G",
     "...D.D.G", "...D.D.G"},
    {"........", "........", "...HHH..", "..HHHHH.", "...HSSS.", "..BBBB.S", "..BBBB.G", "...DDD.G",
     "...D.D.G", "..D...DG"},
};
const char* const kBuild[2][kSpriteH] = {
    {"...HHH..", "..HHHHH.", "...HSS..", "....SS..", "...BBB..", "...BBBSS", "...BBB..", "...DDD..",
     "...D.D..", "...D.D.."},
    {"........", "...HHH..", "..HHHHH.", "...HSS..", "....SS..", "...BBB..", "...BBB.S", "...DDDSS",
     "..D..D..", "..D..D.."},
};
// Bashing: punching forward, fists alternating.
const char* const kBash[2][kSpriteH] = {
    {"...HHH..", "..HHHHH.", "...HSS..", "....SS..", "...BBBSS", "...BBB.S", "...BBB..", "...DDD..",
     "..D..D..", ".D....D."},
    {"...HHH..", "..HHHHH.", "...HSS..", "....SS..", "...BBB..", "...BBBSS", "...BBB.S", "...DDD..",
     "...D.D..", "...D.D.."},
};
// Burning in lava, then collapsing into a heap of ash.
const char* const kBurn[4][kSpriteH] = {
    {"..F..Y..", ".FKKKF..", "..KKKKY.", "...KKK..", "..YKKKF.", "...KKK..", "..FKKK..", "...KKKY.",
     "...K.K..", "..K...K."},
    {".Y...F..", "..KKK.Y.", ".FKKKK..", "...KKKF.", "...KKK..", "..YKKK..", "...KKKF.", "..FKKK..",
     "...K.K..", "...K.K.."},
    {"........", "........", "........", "...FY...", "..KKKK..", "..KKKKK.", "...KKK..", "..KKKKF.",
     "..KAKK..", ".KKAKKK."},
    {"........", "........", "........", "........", "........", "........", "........", "...A....",
     "..AAAA..", ".AAAAAA."},
};
const char* const kShrug[kSpriteH] = {"........", "...HHH..", "..HHHHH.", ".S.HSS.S", "..S.SS.S",
                                      "...BBB..", "...BBB..", "...DDD..", "...D.D..", "...D.D.."};
const char* const kSplat[3][kSpriteH] = {
    {"........", "........", "........", "...HHH..", "..HHHHH.", "...SSS..", "..BBBBB.", "..BBBBB.",
     "..DDDDD.", ".D.....D"},
    {"........", "........", "........", "........", "........", "..HHHHH.", ".HHSSSHH", ".BBBBBBB",
     "DBBBBBBD", "DDDDDDDD"},
    {"........", "........", "........", "........", "........", "........", "........", "........",
     ".H.HHH.H", "BDBDBDBD"},
};
// The rope coil a ladder carrier wears on its back, 4 x 4.
const char* const kCoil[4] = {".RR.", "RrrR", "RrrR", ".RR."};

// Skill icons, 16 x 16. b brown, g grey, k black, r red, w white, y yellow,
// u blue, n green, s skin.
const char* const kIcons[kSkillCount][kIconSize] = {
    // Digger: a spade cutting into the ground.
    {"......gg........", ".....gggg.......", "......gg........", "......bb........",
     "......bb........", "......bb........", "......bb........", "......bb........",
     ".....gggg.......", ".....gggg.......", "bbbbb.gg.bbbbbbb", "bbbbbb..bbbbbbbb",
     "bbbbbbbbbbbbbbbb", "bbkbbbbbbbbkbbbb", "bbbbbbbkbbbbbbbb", "bbbbbbbbbbbbbbbb"},
    // Builder: a staircase of bricks.
    {"................", "................", "................", "................",
     "............yyyy", "............bbbb", "........yyyy....", "........bbbb....",
     "....yyyy........", "....bbbb........", "yyyy............", "bbbb............",
     "................", "nnnnnnnnnnnnnnnn", "bbbbbbbbbbbbbbbb", "bbbbbbbbbbbbbbbb"},
    // Basher: an arrow driving a tunnel through a dirt wall.
    {"..........bbbbbb", "..........bbbbbb", "..........bbkbbb", "..........bbbbbb",
     "..........bbbbbb", "........g.......", "........gg......", "ggggggggggg.....",
     "ggggggggggg.....", "........gg......", "........g.......", "..........bbbbbb",
     "..........bkbbbb", "..........bbbbbb", "nnnnnnnnnnnnnnnn", "bbbbbbbbbbbbbbbb"},
    // Exploder: a bomb with a lit fuse.
    {"..........y.y...", "...........r....", "..........yry...", ".........g......",
     "........g.......", ".....kkkkk......", "....kkkkkkk.....", "...kkwkkkkkk....",
     "...kwkkkkkkk....", "...kkkkkkkkk....", "...kkkkkkkkk....", "...kkkkkkkkk....",
     "....kkkkkkk.....", ".....kkkkk......", "................", "................"},
    // Wall builder: a brick wall.
    {"................", "................", "................", "..bbbbbbbbbbbb..",
     "..yyyyybyyyyyb..", "..yyyyybyyyyyb..", "..bbbbbbbbbbbb..", "..yybyyyyybyyy..",
     "..yybyyyyybyyy..", "..bbbbbbbbbbbb..", "..yyyyybyyyyyb..", "..yyyyybyyyyyb..",
     "..bbbbbbbbbbbb..", "................", "nnnnnnnnnnnnnnnn", "bbbbbbbbbbbbbbbb"},
    // Ladder: a rope coil with its ladder hanging down.
    {"................", "...yyyy.........", ".yybbbbyy.......", "yb.yyyy.by......",
     "yby....yby..b..b", "yby.yy.yby..bbbb", "yby....yby..b..b", "yb.yyyy.by..b..b",
     ".yybbbbyy...bbbb", "...yyyyb....b..b", "........bb..b..b", "..........bbbbbb",
     "............b..b", "............b..b", "............bbbb", "............b..b"},
};

// The hatch, 28 x 12: a wooden box with trapdoors underneath.
const char* const kHatch[12] = {
    "MMMMMMMMMMMMMMMMMMMMMMMMMMMM", "MLLLLLLLLLLLLLLLLLLLLLLLLLLM", "MLDDDDDDDDDDDDDDDDDDDDDDDDLM",
    "MLDLLLLLLLLLLLLLLLLLLLLLLDLM", "MLDLDDDDDDDDDDDDDDDDDDDDLDLM", "MLDLDKKKKKKKKKKKKKKKKKKDLDLM",
    "MLDLDKKKKKKKKKKKKKKKKKKDLDLM", "MLDLDKKKKKKKKKKKKKKKKKKDLDLM", "MLDLDKKKKKKKKKKKKKKKKKKDLDLM",
    "MLDDDDDDDDDDDDDDDDDDDDDDDDLM", "MLLLLLLLLLLLLLLLLLLLLLLLLLLM", "MMMMMMMMMMMMMMMMMMMMMMMMMMMM",
};

// The door, 16 x 20: a stone arch with a dark doorway.
const char* const kDoor[20] = {
    "......LLLL......", "....LLDDDDLL....", "...LDDDDDDDDL...", "..LDDLLLLLLDDL..",
    "..LDLKKKKKKLDL..", ".LDLKKKKKKKKLDL.", ".LDLKKKKKKKKLDL.", ".LDLKKKKKKKKLDL.",
    ".LDLKKKKKKKKLDL.", ".LDLKKKKKKKKLDL.", ".LDLKKKKKKKKLDL.", ".LDLKKKKKKKKLDL.",
    ".LDLKKKKKKKKLDL.", ".LDLKKKKKKKKLDL.", ".LDLKKKKKKKKLDL.", ".LDLKKKKKKKKLDL.",
    ".LDLKKKKKKKKLDL.", "LLDLKKKKKKKKLDLL", "LDDLKKKKKKKKLDDL", "LLLLKKKKKKKKLLLL",
};

const char* const kCursor[7] = {"X......", "XX.....", "XWX....", "XWWX...",
                                "XWWWX..", "XWXX...", "XX.X..."};

uint8_t dwarf_index(char ch, uint8_t hair)
{
  switch (ch)
  {
    case 'H':
      return static_cast<uint8_t>(ix::kHairFirst + hair);
    case 'S':
      return ix::kSkin;
    case 'B':
      return ix::kClothes;
    case 'D':
      return ix::kClothesDark;
    case 'G':
    case 'g':
      return ix::kHandle;
    case 'R':
      return ix::kRope;
    case 'r':
      return ix::kRopeDark;
    case 'K':
      return static_cast<uint8_t>(ix::kSparkFirst + 7);
    case 'A':
      return static_cast<uint8_t>(ix::kSparkFirst + 6);
    case 'F':
      return ix::kFlame;
    case 'Y':
      return static_cast<uint8_t>(ix::kFlame + 1);
    default:
      return 0;
  }
}

uint8_t icon_index(char ch)
{
  const char* map = "bgkrwyuns";
  const char* p = std::strchr(map, ch);
  return p && ch ? static_cast<uint8_t>(ix::kIconFirst + (p - map)) : 0;
}

uint8_t scenery_index(char ch, uint8_t dark, uint8_t light, uint8_t metal, uint8_t hole)
{
  switch (ch)
  {
    case 'D':
      return dark;
    case 'L':
      return light;
    case 'M':
      return metal;
    case 'K':
      return hole;
    default:
      return 0;
  }
}

// Draws text art; `map` turns a character into a palette index (0 = skip).
template <typename Map>
void draw_art(gfx::Canvas& c, const char* const* rows, int w, int h, int x, int y, bool flip,
              Map map)
{
  for (int r = 0; r < h; ++r)
    for (int col = 0; col < w; ++col)
    {
      const uint8_t v = map(rows[r][flip ? w - 1 - col : col]);
      if (v)
        c.pixel(x + col, y + r, v);
    }
}

void rgb(gfx::Palette& p, uint8_t i, int r, int g, int b)
{
  auto clamp = [](int v) { return static_cast<uint8_t>(v < 0 ? 0 : v > 255 ? 255 : v); };
  p.set(i, clamp(r), clamp(g), clamp(b));
}

}  // namespace

void set_granite(gfx::Palette& p, int contrast)
{
  // 4 shades from the surface down, each with two rock tones, a dark fleck
  // and a pale one. Contrast blends from a warm grey close to the dirt to a
  // strongly blue slate, and deepens the shading.
  static const int kSubtle[4][3] = {
      {134, 128, 124}, {114, 108, 106}, {52, 48, 48}, {192, 182, 176}};
  static const int kStrong[4][3] = {{92, 118, 176}, {66, 88, 146}, {22, 28, 52}, {200, 216, 244}};
  const int c = std::clamp(contrast, 0, kMaxContrast);
  for (int s = 0; s < 4; ++s)
    for (int k = 0; k < 4; ++k)
    {
      const int pct = 100 - s * (8 + 2 * c);
      int rgb_c[3];
      for (int i = 0; i < 3; ++i)
        rgb_c[i] =
            (kSubtle[k][i] * (kMaxContrast - c) + kStrong[k][i] * c) / kMaxContrast * pct / 100;
      rgb(p, static_cast<uint8_t>(pal::kGraniteFirst + s * 4 + k), rgb_c[0], rgb_c[1], rgb_c[2]);
    }
}

void setup_palette(gfx::Palette& p, int contrast)
{
  // The cave wall: dark warm grey, darker with depth; a crack, the rock and
  // a lighter patch per band, only a few shades apart so it stays subtle.
  for (int band = 0; band < pal::kBackdropBands; ++band)
  {
    const int base[3] = {38 - band * 4, 32 - band * 3, 32 - band * 3};
    const int pct[pal::kBackdropTones] = {72, 100, 126};
    for (int t = 0; t < pal::kBackdropTones; ++t)
      rgb(p, static_cast<uint8_t>(pal::kBackdropFirst + band * pal::kBackdropTones + t),
          base[0] * pct[t] / 100, base[1] * pct[t] / 100, base[2] * pct[t] / 100);
  }
  // Dirt: 5 shades from the crust down, 8 grains each.
  const int base[5][3] = {
      {196, 128, 72}, {170, 104, 58}, {150, 90, 50}, {132, 78, 44}, {116, 68, 40}};
  for (int s = 0; s < 5; ++s)
    for (int g = 0; g < 8; ++g)
    {
      const int d = (g * 37 % 9) - 4;  // grain: -4 .. +4
      rgb(p, pal::kDirtFirst + s * 8 + g, base[s][0] + d * 4, base[s][1] + d * 3,
          base[s][2] + d * 2);
    }
  for (int i = 0; i < pal::kBrickCount; ++i)
    rgb(p, pal::kBrickFirst + i, 214 - (i & 1) * 26 - (i >= 2) * 10, 170 - (i & 1) * 22,
        100 - (i & 1) * 16);
  set_granite(p, contrast);
  rgb(p, pal::kLadderFirst + 0, 214, 172, 104);  // near rail
  rgb(p, pal::kLadderFirst + 1, 176, 132, 76);   // rung
  rgb(p, pal::kLadderFirst + 2, 150, 108, 60);   // far rail
  cycle_lava(p, 0);

  rgb(p, ix::kHatchDark, 96, 60, 28);
  rgb(p, ix::kHatchLight, 150, 100, 52);
  rgb(p, ix::kHatchMetal, 150, 152, 164);
  rgb(p, ix::kHatchHole, 6, 6, 10);
  rgb(p, ix::kDoorDark, 92, 92, 104);
  rgb(p, ix::kDoorLight, 150, 150, 164);
  rgb(p, ix::kDoorInside, 24, 12, 4);
  rgb(p, ix::kDoorGlow, 255, 200, 80);
  rgb(p, ix::kBarBg, 20, 24, 36);
  rgb(p, ix::kBarBorder, 110, 130, 170);
  rgb(p, ix::kButtonBg, 36, 44, 64);
  rgb(p, ix::kButtonBorder, 80, 90, 120);
  rgb(p, ix::kButtonActive, 255, 196, 64);
  rgb(p, ix::kBarText, 236, 236, 244);
  rgb(p, ix::kBarMuted, 150, 160, 180);
  const int icon[9][3] = {{150, 92, 44},  {168, 168, 180}, {28, 28, 32},
                          {222, 52, 40},  {244, 244, 244}, {250, 212, 64},
                          {64, 112, 232}, {80, 200, 92},   {240, 190, 150}};
  for (int i = 0; i < 9; ++i)
    rgb(p, ix::kIconFirst + i, icon[i][0], icon[i][1], icon[i][2]);

  const int hair[kHairColours][3] = {{64, 210, 64},   {244, 142, 40}, {244, 222, 64},
                                     {226, 54, 54},   {176, 84, 228}, {64, 204, 226},
                                     {244, 124, 184}, {232, 232, 232}};
  for (int i = 0; i < kHairColours; ++i)
    rgb(p, ix::kHairFirst + i, hair[i][0], hair[i][1], hair[i][2]);
  rgb(p, ix::kSkin, 244, 194, 152);
  rgb(p, ix::kSkin + 1, 204, 144, 112);
  rgb(p, ix::kClothes, 64, 96, 228);
  rgb(p, ix::kClothesDark, 34, 52, 146);
  rgb(p, ix::kRope, 222, 180, 110);
  rgb(p, ix::kRopeDark, 150, 108, 60);
  rgb(p, ix::kHandle, 140, 140, 150);
  rgb(p, ix::kText, 244, 244, 250);
  rgb(p, ix::kPanel, 14, 14, 24);
  rgb(p, ix::kAccent, 255, 196, 64);
  rgb(p, ix::kRed, 236, 72, 64);
  rgb(p, ix::kGreen, 96, 220, 110);
  const int spark[8][3] = {{255, 255, 190}, {255, 232, 96}, {255, 184, 44}, {242, 124, 32},
                           {212, 64, 24},   {150, 44, 24},  {96, 92, 92},   {64, 62, 64}};
  for (int i = 0; i < 8; ++i)
    rgb(p, ix::kSparkFirst + i, spark[i][0], spark[i][1], spark[i][2]);
  rgb(p, ix::kCursor, 250, 250, 250);
  rgb(p, ix::kCursorEdge, 10, 10, 10);
  rgb(p, ix::kFlame, 255, 168, 40);
  rgb(p, ix::kFlame + 1, 255, 236, 120);
}

void cycle_lava(gfx::Palette& p, int phase)
{
  // Dark crust to a bright core and back, so the bands flow smoothly.
  static const uint8_t kLava[pal::kLavaCount][3] = {{150, 24, 8},   {200, 48, 8},   {240, 96, 16},
                                                    {255, 160, 32}, {255, 214, 80}, {255, 160, 32},
                                                    {240, 96, 16},  {200, 48, 8}};
  for (int i = 0; i < pal::kLavaCount; ++i)
  {
    const uint8_t* c = kLava[(i + phase) & (pal::kLavaCount - 1)];
    p.set(static_cast<uint8_t>(pal::kLavaFirst + i), c[0], c[1], c[2]);
  }
}

gfx::Rect draw_dwarf(gfx::Canvas& c, const Dwarf& w, uint32_t tick)
{
  const char* const* frame = kWalk[(w.x & 0x7FFF) / 2 % 4];
  switch (w.state)
  {
    case State::kFalling:
      frame = kWalk[1];
      break;
    case State::kUnrolling:
      frame = kBuild[(tick / 2) & 1];
      break;
    case State::kClimbing:
      frame = kClimb[(w.y / 4) & 1];
      break;
    case State::kDigging:
      frame = kDig[(tick / 2) & 1];
      break;
    case State::kBuilding:
      frame = kBuild[(tick / 2) & 1];
      break;
    case State::kShrugging:
    case State::kExiting:
      frame = kShrug;
      break;
    case State::kBashing:
      frame = kBash[(tick / 2) & 1];
      break;
    case State::kWalling:
      frame = kBuild[(tick / 2) & 1];
      break;
    case State::kBurning:
      frame = kBurn[w.timer < 12 ? (tick / 2) & 1 : w.timer < 20 ? 2 : 3];
      break;
    case State::kSplatting:
      frame = kSplat[std::min(2, w.timer / 4)];
      break;
    default:
      break;
  }
  const int x0 = w.x - kSpriteW / 2;
  const int y0 = w.y - kSpriteH + 1;
  const bool flip = w.dir < 0;
  if (w.rope && !w.doomed())  // the coil on its back, behind the body
    draw_art(c, kCoil, 4, 4, flip ? x0 + 4 : x0, y0 + 4, false,
             [&](char ch) { return dwarf_index(ch, w.hair); });
  if (w.state == State::kExiting)  // sinks into the doorway
  {
    const int rows = kSpriteH - std::min(kSpriteH, static_cast<int>(w.timer));
    draw_art(c, frame, kSpriteW, rows, x0, y0 + kSpriteH - rows, flip,
             [&](char ch) { return dwarf_index(ch, w.hair); });
  }
  else
  {
    draw_art(c, frame, kSpriteW, kSpriteH, x0, y0, flip,
             [&](char ch) { return dwarf_index(ch, w.hair); });
  }
  gfx::Rect r{x0, y0, kSpriteW, kSpriteH};
  if (w.fuse > 0 && !w.doomed())
  {
    const char digit[2] = {static_cast<char>('1' + (w.fuse - 1) / kTicksPerSecond), 0};
    c.text(w.x - 3, y0 - 9, digit, ix::kText);
    r = {r.x - 1, y0 - 9, r.w + 2, r.bottom() - (y0 - 9)};
  }
  return r;
}

void draw_icon(gfx::Canvas& c, Skill s, int x, int y)
{
  draw_art(c, kIcons[static_cast<int>(s)], kIconSize, kIconSize, x, y, false, icon_index);
}

gfx::Rect hatch_rect(int x, int y)
{
  return {x - 14, y - 12, 28, 12};
}

void draw_hatch(gfx::Canvas& c, int x, int y, bool open)
{
  const gfx::Rect r = hatch_rect(x, y);
  draw_art(c, kHatch, 28, 12, r.x, r.y, false,
           [](char ch)
           {
             return scenery_index(ch, ix::kHatchDark, ix::kHatchLight, ix::kHatchMetal,
                                  ix::kHatchHole);
           });
  // Trapdoors: closed across the bottom, or hanging open.
  if (open)
  {
    c.vline(r.x + 5, y, 6, ix::kHatchLight);
    c.vline(r.right() - 6, y, 6, ix::kHatchLight);
  }
  else
  {
    c.hline(r.x + 5, y - 1, 18, ix::kHatchLight);
  }
}

gfx::Rect door_rect(int x, int y)
{
  return {x - 8, y - 20, 16, 20};
}

void draw_door(gfx::Canvas& c, int x, int y)
{
  const gfx::Rect r = door_rect(x, y);
  draw_art(c, kDoor, 16, 20, r.x, r.y, false, [](char ch)
           { return scenery_index(ch, ix::kDoorDark, ix::kDoorLight, 0, ix::kDoorInside); });
}

gfx::Rect draw_cursor(gfx::Canvas& c, int x, int y)
{
  draw_art(c, kCursor, 7, 7, x, y, false, [](char ch)
           { return ch == 'X'   ? ix::kCursorEdge
                    : ch == 'W' ? ix::kCursor
                                : uint8_t{0}; });
  return {x, y, 7, 7};
}

}  // namespace dwarves::art
