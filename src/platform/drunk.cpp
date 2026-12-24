#include "drunk.hpp"

#include <algorithm>
#include <citro2d.h>
#include <cmath>

Drunk::~Drunk() {
    if (target_) C3D_RenderTargetDelete(target_);
    if (texture_.data) C3D_TexDelete(&texture_);
    if (grid_) linearFree(grid_);
}

bool Drunk::begin() {
    if (failed_) return false;
    if (!target_) {
        failed_ = true;
        if (!C3D_TexInitVRAM(&texture_, 256, 512, GPU_RGBA8)) return false;
        C3D_TexSetFilter(&texture_, GPU_LINEAR, GPU_LINEAR);
        target_ = C3D_RenderTargetCreateFromTex(&texture_, GPU_TEXFACE_2D, 0, GPU_RB_DEPTH16);
        grid_ = static_cast<ColorVertex*>(linearAlloc(2 * kVertices * sizeof(ColorVertex)));
        if (!target_ || !grid_) return false;
        failed_ = false;
    }
    // Same layout as the real screen: 240x400, rotated a quarter turn.
    C2D_TargetClear(target_, C2D_Color32(24, 18, 32, 255));
    C2D_SceneBegin(target_);
    C2D_SceneSize(240, 400, true);
    C3D_SetViewport(0, 0, 240, 400);
    return true;
}

void Drunk::end(C3D_RenderTarget* screen, float level, float time, bool rightEye) {
    C2D_Flush();
    C3D_FrameDrawOn(screen);

    C3D_Mtx ortho;
    Mtx_OrthoTilt(&ortho, 0, 400, 240, 0, 1, -1, true);
    // Dark border that breathes, as in the game.
    const float breath = level * (0.55f + 0.2f * std::sin(time * 1.7f));
    ColorVertex* const grid = grid_ + (rightEye ? kVertices : 0);
    ColorVertex* out = grid;
    auto put = [&](int column, int row) {
        const float x = 400.f * column / kColumns, y = 240.f * row / kRows;
        const C3D_FVec clip = Mtx_MultiplyFVec4(&ortho, FVec4_New(x, y, 0, 1)); // point read in the texture
        const float zoom = 1 + 0.05f * level, amount = 7 * level;
        const float dx = (x - 200) / 200, dy = (y - 120) / 120;
        const float dark = std::clamp(1 - breath * (dx * dx + dy * dy) * 0.6f, 0.f, 1.f);
        *out++ = {200 + (x - 200) * zoom + amount * std::sin(y * 0.035f + time * 1.9f),
                  120 + (y - 120) * zoom + amount * 0.6f * std::sin(x * 0.026f + time * 1.4f),
                  0,
                  (clip.x + 1) / 2 * 240 / 256,
                  (clip.y + 1) / 2 * 400 / 512,
                  {u8(255 * (0.25f * level + (1 - 0.25f * level) * dark) * std::min(1.f, dark + 0.2f)), u8(255 * dark),
                   u8(255 * std::min(1.f, dark + 0.08f * level)), 255}};
    };
    for (int r = 0; r < kRows; ++r)
        for (int c = 0; c < kColumns; ++c) {
            put(c, r); put(c + 1, r); put(c, r + 1);
            put(c + 1, r); put(c + 1, r + 1); put(c, r + 1);
        }
    GSPGPU_FlushDataCache(grid, kVertices * sizeof(ColorVertex));

    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    for (int pass = 0; pass < 2; ++pass) { // the scene, then its transparent double
        C3D_Mtx move, full;
        Mtx_Identity(&move);
        if (pass) Mtx_Translate(&move, level * 12 * std::sin(time * 0.9f), level * 4 * std::cos(time * 1.1f), 0, true);
        Mtx_Multiply(&full, &ortho, &move);
        Shader::get().use(grid, full);
        C3D_TexBind(0, &texture_);
        C3D_TexEnv* env = C3D_GetTexEnv(0);
        C3D_TexEnvSrc(env, C3D_RGB, GPU_TEXTURE0, GPU_PRIMARY_COLOR);
        C3D_TexEnvFunc(env, C3D_RGB, GPU_MODULATE);
        C3D_TexEnvSrc(env, C3D_Alpha, GPU_CONSTANT);
        C3D_TexEnvFunc(env, C3D_Alpha, GPU_REPLACE);
        C3D_TexEnvColor(env, C2D_Color32(255, 255, 255, pass ? static_cast<u8>(110 * level) : 255));
        C3D_DrawArrays(GPU_TRIANGLES, 0, kVertices);
    }
    C2D_Prepare();
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C2D_SceneBegin(screen);
}
