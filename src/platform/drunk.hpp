#pragma once
#include "shader.hpp"

// Drunkenness: the scene is drawn into a texture, then copied to the screen with waves,
// doubled and darkened at the edges.
class Drunk {
public:
    Drunk() = default;
    Drunk(const Drunk&) = delete;
    Drunk& operator=(const Drunk&) = delete;
    ~Drunk();

    bool begin(); // false if memory is short: draw straight to the screen instead
    void end(C3D_RenderTarget* screen, float level, float time, bool rightEye); // level: 0 to 1

private:
    static constexpr int kColumns = 25, kRows = 15, kVertices = kColumns * kRows * 6;
    C3D_Tex texture_{};
    C3D_RenderTarget* target_ = nullptr;
    ColorVertex* grid_ = nullptr; // one grid per eye
    bool failed_ = false;
};
