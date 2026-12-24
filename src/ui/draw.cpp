#include "draw.hpp"

#include <algorithm>

static C2D_TextBuf textBuf;

void initText() { textBuf = C2D_TextBufNew(4096); }
void exitText() { C2D_TextBufDelete(textBuf); }
void beginText() { C2D_TextBufClear(textBuf); }

void drawText(const std::string& s, float x, float y, float scale, u32 color, u32 flags, float wrap) {
    C2D_Text text;
    C2D_TextParse(&text, textBuf, s.c_str());
    C2D_TextOptimize(&text);
    flags |= C2D_WithColor;
    if (wrap > 0) C2D_DrawText(&text, flags | C2D_WordWrap, x, y, 0, scale, scale, color, wrap);
    else C2D_DrawText(&text, flags, x, y, 0, scale, scale, color);
}

void drawFrame(const Animation& anim, float time, bool loop, const Rect& r) {
    const size_t count = anim.frames.size(), frame = static_cast<size_t>(time * anim.fps);
    drawImageFit(anim.frames[loop ? frame % count : std::min(frame, count - 1)], r);
}

void drawBox(const Rect& r, u32 color) { C2D_DrawRectSolid(r.x, r.y, 0, r.w, r.h, color); }

void drawImage(C2D_Image img, const Rect& r, float opacity) {
    C2D_ImageTint tint;
    C2D_AlphaImageTint(&tint, opacity);
    C2D_DrawImageAt(img, r.x, r.y, 0, &tint, r.w / img.subtex->width, r.h / img.subtex->height);
}

void drawImageFit(C2D_Image img, const Rect& r, float opacity) {
    const float w = img.subtex->width, h = img.subtex->height;
    const float scale = r.w / w < r.h / h ? r.w / w : r.h / h;
    drawImage(img, {r.x + (r.w - w * scale) / 2, r.y + r.h - h * scale, w * scale, h * scale}, opacity);
}

void drawButton(const Rect& r, const std::string& label, bool enabled) {
    drawBox(r, enabled ? kGold : kPanel);
    drawText(label, r.x + r.w / 2, r.y + r.h / 2 - 9, 0.6f, enabled ? kInk : kGrey, C2D_AlignCenter);
}

void drawCounter(const Assets& assets, const std::string& pose, float poseTime, bool loops, float eye, float time) {
    const Bar* bar = assets.bar();
    if (bar) bar->draw(Bar::Behind, eye, time);
    else drawImage(assets.image("background"), {-8 + eye * 6, -5, 416, 250});
    const Rect fam{80 + eye * 3, -2, 240, 200};
    if (const Animation* a = assets.animation(pose)) drawFrame(*a, poseTime, loops, fam);
    else drawImageFit(assets.image(assets.hasImage(pose) ? pose : "fam_idle"), fam);
    if (bar) bar->draw(Bar::Front, eye, time);
    else drawImage(assets.image("table"), {-4, 164, 408, 80});

    const Animation* flame = assets.animation("flame");
    if (!bar || !flame) return;
    for (const Bar::Flame& f : bar->flames()) {
        const Bar::Spot s = bar->flameSpot(f, eye);
        const size_t frame = static_cast<size_t>((time + f.offset) * flame->fps) % flame->frames.size();
        drawImage(flame->frames[frame], {s.x, s.y, s.w, s.h});
    }
}
