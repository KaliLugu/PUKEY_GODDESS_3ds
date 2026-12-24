// Draws the project's placeholder images: placeholder <data> <folder>
// None comes from the game. tex3ds then converts them to .t3x.
#include "../src/core/content.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>

struct Rgba { uint8_t r, g, b, a; };
constexpr Rgba kClear{0, 0, 0, 0};

struct Image {
    int w, h;
    std::vector<Rgba> px;
    Image(int w, int h, Rgba c = kClear) : w(w), h(h), px(w * h, c) {}

    void fill(Rgba c, const std::function<bool(float, float)>& inside) {
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                if (inside(x + .5f, y + .5f)) px[y * w + x] = c;
    }
    void rect(float x, float y, float rw, float rh, Rgba c) {
        fill(c, [=](float a, float b) { return a >= x && a < x + rw && b >= y && b < y + rh; });
    }
    void ellipse(float cx, float cy, float rx, float ry, Rgba c) {
        fill(c, [=](float a, float b) { return std::hypot((a - cx) / rx, (b - cy) / ry) <= 1; });
    }
    // Trapezoid centered on cx, w0 wide at the top and w1 at the bottom.
    void taper(float cx, float y0, float y1, float w0, float w1, Rgba c) {
        fill(c, [=](float a, float b) {
            if (b < y0 || b >= y1) return false;
            return std::fabs(a - cx) * 2 <= w0 + (w1 - w0) * (b - y0) / (y1 - y0);
        });
    }
    void saveTga(const std::string& path) const {
        const uint8_t head[18] = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, uint8_t(w), uint8_t(w >> 8),
                                  uint8_t(h), uint8_t(h >> 8), 32, 0x28};
        std::ofstream f(path, std::ios::binary);
        f.write(reinterpret_cast<const char*>(head), sizeof head);
        for (Rgba p : px) {
            const char bgra[4] = {char(p.b), char(p.g), char(p.r), char(p.a)};
            f.write(bgra, 4);
        }
        if (!f) std::cerr << "cannot write: " << path << "\n", std::exit(1);
    }
};

static Rgba hue(int n) {
    auto wave = [n](float phase) { return uint8_t(150 + 90 * std::sin(n * 2.4f + phase)); };
    return {wave(0), wave(2.1f), wave(4.2f), 255};
}

static Image background() {
    Image i(400, 240, {38, 26, 48, 255});
    for (int shelf = 0; shelf < 3; ++shelf) {
        const float y = 62 + shelf * 52;
        for (int b = 0; b < 16; ++b) {
            Rgba c = hue(b * 3 + shelf * 7);
            c = {uint8_t(c.r / 2), uint8_t(c.g / 2), uint8_t(c.b / 2), 255};
            const float h = 22 + (b * 5 + shelf * 3) % 12;
            i.rect(12 + b * 24, y - h, 13, h, c);
            i.rect(16 + b * 24, y - h - 7, 5, 7, c);
        }
        i.rect(0, y, 400, 6, {84, 54, 44, 255});
    }
    return i;
}

static Image table() {
    Image i(400, 80, {112, 66, 44, 255});
    i.rect(0, 0, 400, 5, {168, 108, 70, 255});
    for (int y = 20; y < 80; y += 18) i.rect(0, y, 400, 2, {92, 52, 36, 255});
    return i;
}

enum class Pose { Idle, Drink, Win, Lose };

static Image bartender(Pose pose) {
    const Rgba skin{236, 200, 180, 255}, hair{70, 60, 110, 255}, dark{40, 30, 50, 255},
        suit{52, 46, 66, 255}, shirt{230, 230, 236, 255}, red{200, 60, 80, 255};
    Image i(160, 200);
    i.ellipse(80, 62, 48, 54, hair);
    i.taper(80, 112, 200, 84, 130, suit);
    i.taper(80, 112, 165, 34, 8, shirt);
    i.rect(70, 100, 20, 18, skin);
    i.ellipse(80, 68, 34, 40, skin);
    i.fill(hair, [](float x, float y) {
        return y < 52 && std::hypot((x - 80) / 40, (y - 60) / 46) <= 1;
    });
    i.ellipse(80, 122, 9, 5, red);
    for (float x : {66.f, 94.f}) {
        if (pose == Pose::Lose) i.rect(x - 7, 70, 14, 3, dark);
        else if (pose == Pose::Win) i.taper(x, 64, 71, 2, 14, dark);
        else i.ellipse(x, 69, 4, 6, dark);
    }
    if (pose == Pose::Win) i.taper(80, 86, 96, 22, 6, red);
    else if (pose == Pose::Lose) i.ellipse(80, 92, 6, 7, dark);
    else i.rect(73, 90, 14, 3, red);
    if (pose == Pose::Lose) i.ellipse(56, 82, 8, 4, red), i.ellipse(104, 82, 8, 4, red);
    if (pose == Pose::Drink) {
        i.taper(80, 82, 108, 32, 20, {190, 215, 235, 255});
        i.ellipse(98, 104, 12, 9, skin);
    }
    return i;
}

static Image glass(Rgba liquid) {
    Image i(48, 64);
    i.taper(24, 4, 60, 44, 30, {205, 225, 240, 255});
    i.taper(24, 8, 54, 38, 26, {70, 64, 90, 255});
    i.taper(24, 20, 54, 35, 26, liquid);
    return i;
}

static Image card(const Card& c) {
    Image i(64, 88, {226, 206, 160, 255});
    i.rect(3, 3, 58, 82, {60, 40, 70, 255});
    const Rgba ink = hue(c.id);
    if (c.op == CardOp::RevealGlass) {
        i.ellipse(32, 44, 24, 14, ink);
        i.ellipse(32, 44, 9, 9, {250, 250, 250, 255});
        i.ellipse(32, 44, 4, 4, {20, 20, 30, 255});
    } else if (c.op == CardOp::ExtraPick) {
        i.taper(20, 30, 60, 20, 13, ink);
        i.taper(44, 30, 60, 20, 13, ink);
    } else {
        i.rect(27, 22, 10, 28, ink);
        i.taper(32, 50, 68, 34, 2, ink);
    }
    return i;
}

int main(int argc, char** argv) {
    if (argc != 3) return std::cerr << "usage: placeholder <data> <folder>\n", 2;
    std::ifstream file(argv[1]);
    std::stringstream text;
    text << file.rdbuf();
    Content content;
    std::string error;
    if (!parseContent(text.str(), content, error)) return std::cerr << error << "\n", 1;

    const std::string dir = std::string(argv[2]) + "/";
    auto numbered = [&](const char* prefix, int id) {
        char name[32];
        std::snprintf(name, sizeof name, "%s_%03d.tga", prefix, id);
        return dir + name;
    };
    background().saveTga(dir + "background.tga");
    table().saveTga(dir + "table.tga");
    bartender(Pose::Idle).saveTga(dir + "fam_idle.tga");
    bartender(Pose::Drink).saveTga(dir + "fam_drink.tga");
    bartender(Pose::Win).saveTga(dir + "fam_win.tga");
    bartender(Pose::Lose).saveTga(dir + "fam_lose.tga");
    glass({110, 104, 130, 255}).saveTga(dir + "glass_hidden.tga");
    for (const Drink& d : content.drinks)
        glass(d.alcohol < 0 ? Rgba{90, 180, 240, 255} : hue(d.id)).saveTga(numbered("drink", d.id));
    for (const Card& c : content.cards) card(c).saveTga(numbered("card", c.id));
}
