#include "bar.hpp"
#include "../core/strings.hpp"

#include <algorithm>
#include <citro2d.h>
#include <cmath>
#include <cstring>
#include <tex3ds.h>

Bar::~Bar() {
    for (C3D_Tex& t : textures_) if (t.data) C3D_TexDelete(&t);
    if (vertices_) linearFree(vertices_);
}

bool Bar::open(const std::string& data, std::string& error) {
    error = tr(Str::DamagedFile, {"gfx/bar.m3d"});
    if (data.size() < sizeof header_) return false;
    std::memcpy(&header_, data.data(), sizeof header_);
    const Header& h = header_;
    if (h.magic != 0x3252414D || h.textures > 128 || h.batches > 512 || h.vertices > 200000 || h.flames > 64) return false;
    const size_t batchBytes = h.batches * sizeof(Batch), vertexBytes = h.vertices * sizeof(ColorVertex);
    const size_t flameBytes = h.flames * sizeof(Flame);
    if (data.size() != sizeof h + batchBytes + vertexBytes + flameBytes) return false;
    batches_.resize(h.batches);
    std::memcpy(batches_.data(), data.data() + sizeof h, batchBytes);
    for (const Batch& b : batches_)
        if (b.texture >= h.textures || b.count > h.vertices || b.first > h.vertices - b.count) return false;
    vertices_ = static_cast<ColorVertex*>(linearAlloc(vertexBytes));
    if (!vertices_) {
        error = tr(Str::NoMemory, {"gfx/bar.m3d"});
        return false;
    }
    std::memcpy(vertices_, data.data() + sizeof h + batchBytes, vertexBytes);
    GSPGPU_FlushDataCache(vertices_, vertexBytes);
    textures_.resize(h.textures);
    flames_.resize(h.flames);
    std::memcpy(flames_.data(), data.data() + sizeof h + batchBytes + vertexBytes, flameBytes);
    error.clear();
    return true;
}

bool Bar::uses(size_t texture) const {
    for (const Batch& b : batches_)
        if (b.texture == texture) return true;
    return false;
}

bool Bar::setTexture(size_t index, const std::string& t3x, std::string& error) {
    C3D_Tex& tex = textures_[index];
    Tex3DS_Texture info = Tex3DS_TextureImport(t3x.data(), t3x.size(), &tex, nullptr, false);
    if (!info) {
        error = tr(Str::BadImage, {"gfx/bar_" + std::to_string(index) + ".t3x"});
        return false;
    }
    Tex3DS_TextureFree(info);
    C3D_TexSetFilter(&tex, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetFilterMipmap(&tex, GPU_LINEAR);
    C3D_TexSetWrap(&tex, GPU_REPEAT, GPU_REPEAT);
    return true;
}

namespace {
constexpr float kScreen = 130; // distance of the screen: the glasses are level with it
constexpr float kSpread = 4;   // offset of each eye, in centimeters

u32 gray(float k) {
    const u32 v = static_cast<u32>(255 * std::clamp(k, 0.f, 1.f));
    return v | v << 8 | v << 16 | 0xFF000000;
}
} // namespace

void setSurface(u32 flags, const C3D_Tex* texture, float glow) {
    C3D_TexEnv* paint = C3D_GetTexEnv(0);
    C3D_TexEnv* fog = C3D_GetTexEnv(1);
    C3D_TexEnvInit(paint);
    C3D_TexEnvInit(fog);
    if (flags & 4) {
        C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
        C3D_AlphaTest(false, GPU_ALWAYS, 0);
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ONE, GPU_ZERO, GPU_ONE);
        C3D_TexEnvSrc(paint, C3D_Both, GPU_PRIMARY_COLOR, GPU_CONSTANT);
        C3D_TexEnvFunc(paint, C3D_Both, GPU_MODULATE);
        C3D_TexEnvColor(paint, gray(glow));
        return;
    }
    C3D_AlphaTest((flags & 1) != 0, GPU_GREATER, 110);
    C3D_TexBind(0, const_cast<C3D_Tex*>(texture));
    C3D_TexEnvSrc(paint, C3D_RGB, GPU_TEXTURE0, GPU_PRIMARY_COLOR);
    C3D_TexEnvFunc(paint, C3D_RGB, GPU_MODULATE);
    C3D_TexEnvSrc(paint, C3D_Alpha, GPU_TEXTURE0);
    if (flags & 8) { // panel: varying intensity
        C3D_TexEnvColor(fog, gray(glow));
        C3D_TexEnvSrc(fog, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT);
        C3D_TexEnvFunc(fog, C3D_RGB, GPU_MODULATE);
    } else { // fog: the vertex alpha blends in the fog color
        C3D_TexEnvColor(fog, C2D_Color32(200, 160, 188, 255));
        C3D_TexEnvSrc(fog, C3D_RGB, GPU_CONSTANT, GPU_PREVIOUS, GPU_PRIMARY_COLOR);
        C3D_TexEnvOpRgb(fog, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
        C3D_TexEnvFunc(fog, C3D_RGB, GPU_INTERPOLATE);
    }
}

// citro2d stacks its images in drawing order, without depth.
void endScene() {
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
    C3D_DepthMap(true, -1, 0);
    C2D_Prepare();
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
}

Bar::Spot Bar::flameSpot(const Flame& l, float eye) const {
    const float focal = 200 / std::tan(C3D_AngleFromDegrees(header_.fov) / 2);
    const float d = header_.eye[1] - l.y, k = focal / d, shift = kSpread * eye;
    const float x = l.x - header_.eye[0] - shift + d * shift / kScreen;
    const float bottom = l.z - 324 * l.sz; // the drawing spans 24 to 324 units below its center
    return {200 + (x - 32 * l.sx) * k, 120 - (bottom + 300 * l.sz - header_.eye[2]) * k, 64 * l.sx * k, 300 * l.sz * k};
}

void Bar::draw(Layer layer, float eye, float time) const {
    C2D_Flush();
    // Each layer has its own slice of the depth buffer and its own limits, to stay precise.
    const float near = layer == Behind ? 100 : 12, far = layer == Behind ? 1200 : 400;
    C3D_DepthMap(true, layer == Behind ? -0.25f : -0.5f, layer == Behind ? 0 : 0.5f);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);

    // From the game's axes (X right, -Y forward, Z up) to the console's (-Z forward).
    const float shift = kSpread * eye;
    C3D_Mtx view, projection, full;
    Mtx_Zeros(&view);
    view.r[0] = FVec4_New(1, -shift / kScreen, 0, -header_.eye[0] - shift + header_.eye[1] * shift / kScreen);
    view.r[1] = FVec4_New(0, 0, 1, -header_.eye[2]);
    view.r[2] = FVec4_New(0, 1, 0, -header_.eye[1]);
    view.r[3] = FVec4_New(0, 0, 0, 1);
    const float aspect = 400.f / 240;
    const float vertical = 2 * std::atan(std::tan(C3D_AngleFromDegrees(header_.fov) / 2) / aspect);
    Mtx_PerspTilt(&projection, vertical, aspect, near, far, false);
    Mtx_Multiply(&full, &projection, &view);
    Shader::get().use(vertices_, full);

    int index = 0;
    for (const Batch& b : batches_) {
        ++index;
        if (((b.flags & 2) != 0) != (layer == Front)) continue;
        const float slow = std::sin(time * 1.3f);
        const float glow = b.flags & 8 ? 0.88f + 0.12f * slow
                         : b.flags & 2 ? 0.8f + 0.13f * std::sin(time * 11 + index) + 0.07f * std::sin(time * 23.7f)
                                       : 0.75f + 0.25f * slow;
        setSurface(b.flags, &textures_[b.texture], glow);
        C3D_DrawArrays(GPU_TRIANGLES, b.first, b.count);
    }
    endScene();
}
