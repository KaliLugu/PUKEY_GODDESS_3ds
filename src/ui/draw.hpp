#pragma once
#include "../core/battle.hpp"
#include "../core/strings.hpp"
#include "../platform/assets.hpp"

#include <citro2d.h>
#include <string>
#include <vector>

constexpr u32 kWhite = C2D_Color32(245, 240, 235, 255);
constexpr u32 kGrey = C2D_Color32(150, 145, 160, 255);
constexpr u32 kGold = C2D_Color32(240, 200, 90, 255);
constexpr u32 kRed = C2D_Color32(220, 70, 80, 255);
constexpr u32 kInk = C2D_Color32(24, 18, 32, 255);
constexpr u32 kPanel = C2D_Color32(58, 46, 78, 255);

struct Rect {
    float x, y, w, h;
    bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

struct GlassView {
    int drink = -1; // index into Content::drinks, -1: content unknown
    Who takenBy = Who::Nobody;
};

void initText();
void exitText();
void beginText(); // once per displayed frame

// flags: C2D_AlignCenter, C2D_AlignRight... wrap > 0: line wrapping.
void drawText(const std::string& s, float x, float y, float scale, u32 color, u32 flags = 0, float wrap = 0);
void drawFrame(const Animation& anim, float time, bool loop, const Rect& r);
void drawBox(const Rect& r, u32 color);
void drawImage(C2D_Image img, const Rect& r, float opacity = 1); // stretched into r
void drawImageFit(C2D_Image img, const Rect& r, float opacity = 1); // proportions kept, resting on the bottom
// View from the counter: bar, Fam in this pose, table and candles. Stereo: only the counter is level with the screen.
void drawCounter(const Assets& assets, const std::string& pose, float poseTime, bool loops, float eye, float time);
// The glasses on the counter, in front of Fam, level with the screen like the counter.
void drawGlasses(const Assets& assets, const std::vector<GlassView>& glasses);
// Where glass `index` out of `count` is offered, on the bottom screen.
Rect glassRect(int index, int count);
void drawButton(const Rect& r, const std::string& label, bool enabled = true);
