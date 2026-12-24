#pragma once
#include "shader.hpp"

#include <citro3d.h>
#include <string>
#include <vector>

// Settings shared by the 3D scenery. flags: 1 cutout, 4 glow added to the image, 8 light panel.
void setSurface(u32 flags, const C3D_Tex* texture, float glow);
void endScene(); // hands control back to citro2d

// The bar in 3D (gfx/bar.m3d, made by tools/decor.cpp).
class Bar {
public:
    enum Layer { Behind, Front }; // behind Fam, or in front of her

    Bar() = default;
    Bar(const Bar&) = delete;
    Bar& operator=(const Bar&) = delete;
    ~Bar();

    bool open(const std::string& data, std::string& error);
    size_t textureCount() const { return textures_.size(); }
    bool uses(size_t texture) const;
    bool setTexture(size_t index, const std::string& t3x, std::string& error);
    const C3D_Tex& texture(size_t index) const { return textures_[index]; }
    bool ready() const { return vertices_ != nullptr; }

    // Call between two 2D drawings on the top screen. eye: -1 left, 1 right, 0 without stereo.
    // time makes the glows flicker.
    void draw(Layer layer, float eye, float time) const;

    struct Flame { float x, y, z, sx, sz, offset; };
    struct Spot { float x, y, w, h; }; // in pixels, on the top screen
    const std::vector<Flame>& flames() const { return flames_; }
    Spot flameSpot(const Flame& flame, float eye) const;

private:
    struct Batch { u32 texture, flags, first, count; };
    struct Header { u32 magic, textures, batches, vertices, flames; float eye[3], fov, famY; };

    Header header_{};
    std::vector<Batch> batches_;
    std::vector<C3D_Tex> textures_;
    std::vector<Flame> flames_;
    ColorVertex* vertices_ = nullptr;
};
