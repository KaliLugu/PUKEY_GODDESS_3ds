#pragma once
#include "bar.hpp"

#include <citro2d.h>

struct Camera { float x = 0, y = 0, z = 155, yaw = 0, pitch = 0; }; // yaw 0: towards Fam (-Y); positive: to the right

// Room to walk in (gfx/room.m3d, made by tools/room.cpp). Its textures are the bar's.
class Room {
public:
    Room() = default;
    Room(const Room&) = delete;
    Room& operator=(const Room&) = delete;
    ~Room();

    bool open(const std::string& data, size_t textures, std::string& error);
    bool ready() const { return vertices_ != nullptr; }
    bool uses(size_t texture) const;

    // Drawing: begin, then images standing in the room, then end. eye: -1 left, 1 right, 0 without stereo.
    void begin(const Bar& bar, const Camera& camera, float eye, float time) const;
    void sprite(C2D_Image image, float x, float y, float bottom, float width, float height) const;
    void end() const;

    // Floor map
    enum Cell : u8 { Nothing, Free, Furniture };
    int columns() const { return header_.columns; }
    int rows() const { return header_.rows; }
    Cell cell(int column, int row) const;
    int column(float x) const;
    int row(float y) const;
    bool free(float x, float y) const { return cell(column(x), row(y)) == Free; }
    float famX() const { return header_.famX; }
    float famY() const { return header_.famY; }
    float eyeHeight() const { return header_.eyeHeight; }
    const std::vector<Bar::Flame>& flames() const { return flames_; }

private:
    struct Batch { u32 texture, flags, first, count; float x, y, z, radius; };
    struct Header { u32 magic, batches, vertices, flames, cell; s32 x0, y0, columns, rows; float famX, famY, eyeHeight, fov; };

    Header header_{};
    std::vector<Batch> batches_;
    std::vector<Bar::Flame> flames_;
    std::vector<u8> cells_;
    ColorVertex* vertices_ = nullptr;
    ColorVertex* sprites_ = nullptr; // ring: the console is still reading the previous frame
    mutable u32 nextSprite_ = 0;
    mutable float yaw_ = 0;
};
