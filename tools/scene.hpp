#pragma once
// Shared by decor.cpp (battle view) and room.cpp (room to walk in).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <tuple>
#include <vector>

struct Vec { float x = 0, y = 0, z = 0; };
inline Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec operator*(Vec a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(Vec a) { return std::sqrt(dot(a, a)); }
inline Vec unit(Vec a) { const float l = length(a); return l > 0 ? a * (1 / l) : a; }

struct Vertex { Vec p; float u, v; Vec light; };
struct Triangle { std::array<Vertex, 3> v; uint32_t texture; bool cutout, panel; };
struct Flame { float x, y, z, sx, sz, offset; };
struct Texture { Vec tint; std::vector<uint8_t> rgba; };
struct Mesh { std::vector<Vec> p; std::vector<std::array<float, 2>> uv; std::vector<uint32_t> index; };

// Battle camera: looks towards -Y, X right, Z up (the game's axes, in centimeters).
const Vec kEye{0, -18, 155};
const float kFov = 70;               // horizontal
const float kFamY = -250;            // Fam's plane: what is in front of it is drawn after her
const int W = 1200, H = 720;
const float kFocal = W / 2 / std::tan(kFov / 2 * float(M_PI) / 180);

template <class T> void get(FILE* f, T* out, size_t n) {
    if (std::fread(out, sizeof(T), n, f) != n) { std::fprintf(stderr, "unreadable scene\n"); std::exit(1); }
}

// Calls paint(x, y, inverse depth, b0, b1, b2) on each pixel; the b are perspective-correct.
template <class F> void raster(const Triangle& t, Vec eye, F paint, int W = ::W, int H = ::H) {
    const float kFocal = W / 2 / std::tan(kFov / 2 * float(M_PI) / 180);
    std::vector<Vertex> poly;
    const float near = 5;
    std::vector<std::array<float, 3>> bary;
    const std::array<std::array<float, 3>, 3> id{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    auto depth = [&](int i) { return eye.y - t.v[i].p.y; };
    for (int i = 0; i < 3; ++i) { // clips in front of the camera
        const int j = (i + 1) % 3;
        const float a = depth(i), b = depth(j);
        if (a >= near) bary.push_back(id[i]);
        if ((a >= near) != (b >= near)) {
            const float k = (near - a) / (b - a);
            bary.push_back({id[i][0] + (id[j][0] - id[i][0]) * k, id[i][1] + (id[j][1] - id[i][1]) * k,
                            id[i][2] + (id[j][2] - id[i][2]) * k});
        }
    }
    for (size_t k = 1; k + 1 < bary.size(); ++k) {
        const std::array<float, 3> c[3] = {bary[0], bary[k], bary[k + 1]};
        float sx[3], sy[3], iz[3];
        for (int i = 0; i < 3; ++i) {
            const Vec p = t.v[0].p * c[i][0] + t.v[1].p * c[i][1] + t.v[2].p * c[i][2] - eye;
            iz[i] = 1 / -p.y;
            sx[i] = W / 2 + p.x * kFocal * iz[i];
            sy[i] = H / 2 - p.z * kFocal * iz[i];
        }
        const float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
        if (std::fabs(area) < 1e-6f) continue;
        const int x0 = std::max(0.f, std::floor(std::min({sx[0], sx[1], sx[2]}))), x1 = std::min(W - 1.f, std::max({sx[0], sx[1], sx[2]}));
        const int y0 = std::max(0.f, std::floor(std::min({sy[0], sy[1], sy[2]}))), y1 = std::min(H - 1.f, std::max({sy[0], sy[1], sy[2]}));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const float px = x + 0.5f, py = y + 0.5f;
                const float w1 = ((px - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (py - sy[0])) / area;
                const float w2 = ((sx[1] - sx[0]) * (py - sy[0]) - (px - sx[0]) * (sy[1] - sy[0])) / area;
                const float w0 = 1 - w1 - w2;
                if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                const float z = w0 * iz[0] + w1 * iz[1] + w2 * iz[2];
                const float a = w0 * iz[0] / z, b = w1 * iz[1] / z, d = w2 * iz[2] / z;
                paint(x, y, z, c[0][0] * a + c[1][0] * b + c[2][0] * d, c[0][1] * a + c[1][1] * b + c[2][1] * d,
                      c[0][2] * a + c[1][2] * b + c[2][2] * d);
            }
    }
}

inline const uint8_t* texel(const Texture& t, int size, float u, float v) {
    const int x = int((u - std::floor(u)) * size) % size, y = int((v - std::floor(v)) * size) % size;
    return &t.rgba[4 * (y * size + x)];
}

// Merges the vertices of an already placed model that fall in the same cube of `cell` centimeters.
inline void simplify(std::vector<Triangle>& tris, float cell) {
    using Cell = std::tuple<int, int, int>;
    auto cellOf = [&](Vec p) { return Cell(std::floor(p.x / cell), std::floor(p.y / cell), std::floor(p.z / cell)); };
    std::map<Cell, std::pair<Vec, int>> sums;
    std::map<std::tuple<Cell, int, int>, std::array<float, 3>> uvs;
    auto uvKey = [&](const Vertex& v) { return std::make_tuple(cellOf(v.p), int(std::floor(v.u * 6)), int(std::floor(v.v * 6))); };
    for (const Triangle& t : tris)
        for (const Vertex& v : t.v) {
            auto& s = sums[cellOf(v.p)];
            s.first = s.first + v.p;
            ++s.second;
            auto& w = uvs[uvKey(v)];
            w[0] += v.u; w[1] += v.v; w[2] += 1;
        }
    std::vector<Triangle> out;
    for (Triangle t : tris) {
        const Cell a = cellOf(t.v[0].p), b = cellOf(t.v[1].p), c = cellOf(t.v[2].p);
        if (a == b || b == c || a == c) continue;
        for (Vertex& v : t.v) {
            const auto& w = uvs[uvKey(v)];
            const auto& s = sums[cellOf(v.p)];
            v.u = w[0] / w[2]; v.v = w[1] / w[2];
            v.p = s.first * (1.f / s.second);
        }
        out.push_back(t);
    }
    tris = out;
}

inline Vec lightAt(Vec p, Vec n) {
    struct Lamp { Vec p; float power, radius; };
    // Lamps of the level LV_Sandbox_MainGame_Light_MainGame, reduced to points.
    static const Lamp lamps[] = {
        {{-131, -305, 351}, 0.8f, 330}, {{133, -305, 351}, 0.8f, 330}, {{-147, -229, 230}, 0.35f, 420},
        {{14, -225, 72}, 0.35f, 330}, {{-5, -323, 60}, 0.35f, 330}, {{0, -80, 260}, 0.55f, 420}};
    float sum = 0.36f;
    for (const Lamp& l : lamps) {
        const Vec d = l.p - p;
        const float r = length(d) / l.radius;
        if (r < 1) sum += l.power * (1 - r * r) * (0.35f + 0.65f * std::max(0.f, dot(n, unit(d))));
    }
    // Pink light panels behind the bottles (the game's bottlelight material).
    static const Vec panels[] = {{-140, -400, 90}, {-140, -400, 200}, {150, -400, 90}, {150, -400, 200},
                                 {0, -425, 70}, {0, -425, 160}, {0, -425, 250}};
    float glow = 0;
    for (const Vec& c : panels) {
        const float r = length(c - p) / 95;
        if (r < 1) glow += 0.55f * (1 - r * r);
    }
    return {std::min(1.f, sum + glow), std::min(1.f, sum + glow * 0.24f), std::min(1.f, sum + glow * 0.64f)};
}

// Battle fog: density halved every 55 cm of height, distance scale 830 cm.
inline float fogAt(Vec p) {
    const float density = std::exp2(-std::max(0.f, p.z) / 54.9f) * length(p - kEye) / 830;
    return 1 - std::exp(-1.2f * density);
}

// The scene written by converter/scene.py, each object in its place.
struct Scene {
    int size = 0; // side of the textures
    std::vector<Texture> textures;
    std::vector<std::vector<Triangle>> parts;
    std::vector<Flame> flames;
};

inline Scene loadScene(const char* path) {
    Scene s;
    FILE* f = std::fopen(path, "rb");
    if (!f) { std::perror(path); std::exit(1); }
    char magic[4];
    uint32_t head[5];
    get(f, magic, 4);
    get(f, head, 5);
    if (std::string(magic, 4) != "BAR2") { std::fprintf(stderr, "scene in another format\n"); std::exit(1); }
    const int size = s.size = head[0];
    s.textures.resize(head[1]);
    for (Texture& t : s.textures) {
        get(f, &t.tint, 1);
        t.rgba.resize(4 * size * size);
        get(f, t.rgba.data(), t.rgba.size());
    }
    std::vector<Mesh> meshes(head[2]);
    for (Mesh& m : meshes) {
        uint32_t n[2];
        get(f, n, 2);
        m.p.resize(n[0]); m.uv.resize(n[0]); m.index.resize(n[1]);
        get(f, m.p.data(), n[0]); get(f, m.uv.data(), n[0]); get(f, m.index.data(), n[1]);
    }
    for (uint32_t i = 0; i < head[3]; ++i) {
        uint32_t in[5];
        float m[12];
        get(f, in, 5);
        get(f, m, 12);
        const Mesh& mesh = meshes.at(in[0]);
        std::vector<Triangle>& part = s.parts.emplace_back();
        for (uint32_t k = in[1]; k + 2 < in[1] + in[2]; k += 3) {
            Triangle t;
            t.texture = in[3];
            t.cutout = in[4] & 1;
            t.panel = in[4] & 2;
            for (int j = 0; j < 3; ++j) {
                const uint32_t v = mesh.index.at(k + j);
                const Vec p = mesh.p.at(v);
                t.v[j].p = {m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3], m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7],
                            m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]};
                t.v[j].u = mesh.uv[v][0];
                t.v[j].v = mesh.uv[v][1];
            }
            part.push_back(t);
        }
    }
    s.flames.resize(head[4]);
    get(f, s.flames.data(), s.flames.size());
    std::fclose(f);
    return s;
}

using NormalKey = std::tuple<int, int, int, uint32_t>;
inline NormalKey normalKey(Vec p, uint32_t t) {
    return {int(std::lround(p.x * 10)), int(std::lround(p.y * 10)), int(std::lround(p.z * 10)), t};
}

// Vertex ready for the console: position, texture (V bottom to top), lit color and fog in alpha.
inline void putTriangle(std::vector<uint8_t>& bytes, const Triangle& t, const Texture& texture, const float (&fog)[3]) {
    const float u0 = std::floor(std::min({t.v[0].u, t.v[1].u, t.v[2].u})), v0 = std::floor(std::min({t.v[0].v, t.v[1].v, t.v[2].v}));
    for (int i = 0; i < 3; ++i) {
        const Vertex& v = t.v[i];
        const float data[5] = {v.p.x, v.p.y, v.p.z, v.u - u0, 1 - (v.v - v0)};
        const Vec tint = texture.tint;
        // Bottles and panels receive no fog, as in the game.
        const uint8_t color[4] = {uint8_t(255 * tint.x * v.light.x), uint8_t(255 * tint.y * v.light.y), uint8_t(255 * tint.z * v.light.z),
                                  uint8_t(t.cutout || t.panel ? 0 : 255 * fog[i])};
        bytes.insert(bytes.end(), (const uint8_t*)data, (const uint8_t*)(data + 5));
        bytes.insert(bytes.end(), color, color + 4);
    }
}
