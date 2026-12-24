#include "room.hpp"
#include "../core/strings.hpp"

#include <cmath>
#include <cstring>

namespace {
constexpr u32 kSprites = 192;
constexpr float kScreen = 220, kSpread = 3; // stereo, see bar.cpp
constexpr float kNear = 8, kFar = 1600;
}

Room::~Room() {
    if (vertices_) linearFree(vertices_);
    if (sprites_) linearFree(sprites_);
}

bool Room::open(const std::string& data, size_t textures, std::string& error) {
    error = tr(Str::DamagedFile, {"gfx/room.m3d"});
    if (data.size() < sizeof header_) return false;
    std::memcpy(&header_, data.data(), sizeof header_);
    const Header& h = header_;
    if (h.magic != 0x314C4153 || h.batches > 2000 || h.vertices > 300000 || h.flames > 64 || h.cell < 1 || h.cell > 100 ||
        h.columns < 1 || h.columns > 256 || h.rows < 1 || h.rows > 256)
        return false;
    const size_t batchBytes = h.batches * sizeof(Batch), vertexBytes = h.vertices * sizeof(ColorVertex);
    const size_t flameBytes = h.flames * sizeof(Bar::Flame), cellBytes = h.columns * h.rows;
    if (data.size() != sizeof h + batchBytes + vertexBytes + flameBytes + cellBytes) return false;
    const char* p = data.data() + sizeof h;
    batches_.resize(h.batches);
    std::memcpy(batches_.data(), p, batchBytes);
    p += batchBytes;
    for (const Batch& b : batches_)
        if (b.texture >= textures || b.count > h.vertices || b.first > h.vertices - b.count) return false;
    vertices_ = static_cast<ColorVertex*>(linearAlloc(vertexBytes));
    sprites_ = static_cast<ColorVertex*>(linearAlloc(kSprites * 6 * sizeof(ColorVertex)));
    if (!vertices_ || !sprites_) {
        error = tr(Str::NoMemory, {"gfx/room.m3d"});
        return false;
    }
    std::memcpy(vertices_, p, vertexBytes);
    GSPGPU_FlushDataCache(vertices_, vertexBytes);
    p += vertexBytes;
    flames_.resize(h.flames);
    std::memcpy(flames_.data(), p, flameBytes);
    p += flameBytes;
    cells_.assign(p, p + cellBytes);
    error.clear();
    return true;
}

bool Room::uses(size_t texture) const {
    for (const Batch& b : batches_) if (b.texture == texture) return true;
    return false;
}

int Room::column(float x) const { return static_cast<int>(std::floor((x - header_.x0) / header_.cell)); }
int Room::row(float y) const { return static_cast<int>(std::floor((y - header_.y0) / header_.cell)); }

Room::Cell Room::cell(int column, int row) const {
    if (column < 0 || row < 0 || column >= header_.columns || row >= header_.rows) return Nothing;
    return static_cast<Cell>(cells_[row * header_.columns + column]);
}

void Room::begin(const Bar& bar, const Camera& c, float eye, float time) const {
    C2D_Flush();
    C3D_DepthMap(true, -1, 0);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);

    // Camera axes in the game's space (X right, -Y forward, Z up when yaw = 0).
    const float sy = std::sin(c.yaw), cy = std::cos(c.yaw), sp = std::sin(c.pitch), cp = std::cos(c.pitch);
    const float right[3] = {cy, sy, 0}, up[3] = {-sp * sy, sp * cy, cp}, ahead[3] = {cp * sy, -cp * cy, sp};
    auto along = [&](const float (&axis)[3]) { return axis[0] * c.x + axis[1] * c.y + axis[2] * c.z; };
    const float shift = kSpread * eye, lean = shift / kScreen;
    C3D_Mtx view, projection, full;
    view.r[0] = FVec4_New(right[0] + lean * ahead[0], right[1] + lean * ahead[1], lean * ahead[2], -along(right) - lean * along(ahead) - shift);
    view.r[1] = FVec4_New(up[0], up[1], up[2], -along(up));
    view.r[2] = FVec4_New(-ahead[0], -ahead[1], -ahead[2], along(ahead));
    view.r[3] = FVec4_New(0, 0, 0, 1);
    const float aspect = 400.f / 240, wide = std::tan(C3D_AngleFromDegrees(header_.fov) / 2), high = wide / aspect;
    Mtx_PerspTilt(&projection, 2 * std::atan(high), aspect, kNear, kFar, false);
    Mtx_Multiply(&full, &projection, &view);
    Shader::get().use(vertices_, full);
    yaw_ = c.yaw;

    // Only the batches whose sphere touches the field of view are drawn.
    const float sideNorm = std::sqrt(1 + wide * wide), highNorm = std::sqrt(1 + high * high);
    const float glow = 0.88f + 0.12f * std::sin(time * 1.3f);
    u32 flags = ~0u, texture = ~0u;
    for (const Batch& b : batches_) {
        const float d[3] = {b.x - c.x, b.y - c.y, b.z - c.z};
        auto on = [&](const float (&axis)[3]) { return axis[0] * d[0] + axis[1] * d[1] + axis[2] * d[2]; };
        const float depth = on(ahead), radius = b.radius + kSpread;
        if (depth < kNear - radius || std::fabs(on(right)) > depth * wide + radius * sideNorm ||
            std::fabs(on(up)) > depth * high + radius * highNorm)
            continue;
        if (b.flags != flags || b.texture != texture) setSurface(b.flags, &bar.texture(b.texture), glow);
        flags = b.flags;
        texture = b.texture;
        C3D_DrawArrays(GPU_TRIANGLES, b.first, b.count);
    }
    Shader::get().use(sprites_, full);
}

// Image that always faces the player.
void Room::sprite(C2D_Image image, float x, float y, float bottom, float width, float height) const {
    const float rx = std::cos(yaw_) * width / 2, ry = std::sin(yaw_) * width / 2;
    float uv[4][2];
    Tex3DS_SubTextureTopLeft(image.subtex, &uv[0][0], &uv[0][1]);
    Tex3DS_SubTextureTopRight(image.subtex, &uv[1][0], &uv[1][1]);
    Tex3DS_SubTextureBottomLeft(image.subtex, &uv[2][0], &uv[2][1]);
    Tex3DS_SubTextureBottomRight(image.subtex, &uv[3][0], &uv[3][1]);
    auto corner = [&](int i) {
        const float side = i % 2 ? 1 : -1;
        return ColorVertex{x + side * rx, y + side * ry, i < 2 ? bottom + height : bottom, uv[i][0], uv[i][1], {255, 255, 255, 0}};
    };
    const u32 first = nextSprite_ * 6;
    nextSprite_ = (nextSprite_ + 1) % kSprites;
    ColorVertex* v = sprites_ + first;
    const int corners[6] = {0, 1, 2, 2, 1, 3};
    for (int i = 0; i < 6; ++i) v[i] = corner(corners[i]);
    GSPGPU_FlushDataCache(v, 6 * sizeof(ColorVertex));
    setSurface(0, image.tex, 1);
    C3D_AlphaTest(true, GPU_GREATER, 40);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
    C3D_DrawArrays(GPU_TRIANGLES, first, 6);
}

void Room::end() const { endScene(); }
