// Prepares the room to walk in: finds the free floor, keeps the triangles visible from
// that floor and sorts them into blocks, so the console only draws what is in front of it.
//   room <scene.bin> <room.m3d> [preview.ppm]
#include "scene.hpp"

#include <queue>
#include <thread>

const float kEyeHeight = 155;
const int kCell = 10;               // side of a map cell, in centimeters
const int kX0 = -440, kY0 = -440;   // corner of the map
const int kNX = 86, kNY = 56;       // up to (420, 120): the room, without the restroom or the street
const float kBody = 24;             // the player keeps this distance from the furniture
const Vec kFam{0, -244, 0};         // Fam waits behind the counter (level LV_Sandbox_SearchMode_Fam)
const float kChunk = 160;           // side of a block
enum : uint8_t { Nothing, Free, Furniture };

struct Map {
    std::vector<uint8_t> cells = std::vector<uint8_t>(kNX * kNY, Nothing);
    static bool inside(int x, int y) { return x >= 0 && y >= 0 && x < kNX && y < kNY; }
    uint8_t& at(int x, int y) { return cells[y * kNX + x]; }
    static Vec center(int x, int y) { return {kX0 + (x + 0.5f) * kCell, kY0 + (y + 0.5f) * kCell, 0}; }
};

// A cell is free if there is floor, nothing between knees and head, and it can be reached from the start.
Map buildMap(const Scene& s) {
    std::vector<uint8_t> floor(kNX * kNY), solid(kNX * kNY);
    for (const auto& part : s.parts)
        for (const Triangle& t : part) {
            const Vec a = t.v[0].p, ab = t.v[1].p - a, ac = t.v[2].p - a;
            const int n = std::min(400, 1 + int(std::max({length(ab), length(ac), length(ab - ac)}) / (kCell / 2)));
            for (int i = 0; i <= n; ++i)
                for (int j = 0; i + j <= n; ++j) {
                    const Vec p = a + ab * (float(i) / n) + ac * (float(j) / n);
                    const int x = int(std::floor((p.x - kX0) / kCell)), y = int(std::floor((p.y - kY0) / kCell));
                    if (!Map::inside(x, y)) continue;
                    if (p.z > 25 && p.z < 165) solid[y * kNX + x] = 1;
                    else if (p.z > -12 && p.z <= 12) floor[y * kNX + x] = 1;
                }
        }
    Map m;
    const int reach = int(std::ceil(kBody / kCell));
    auto free = [&](int x, int y) {
        if (!floor[y * kNX + x] || length(Map::center(x, y) - kFam) < 60) return false;
        for (int dy = -reach; dy <= reach; ++dy)
            for (int dx = -reach; dx <= reach; ++dx)
                if (Map::inside(x + dx, y + dy) && std::hypot(dx, dy) * kCell <= kBody && solid[(y + dy) * kNX + x + dx]) return false;
        return true;
    };
    for (size_t i = 0; i < m.cells.size(); ++i) if (solid[i]) m.cells[i] = Furniture;
    std::queue<std::pair<int, int>> open;
    open.push({(0 - kX0) / kCell, (0 - kY0) / kCell});
    while (!open.empty()) {
        const auto [x, y] = open.front();
        open.pop();
        if (!Map::inside(x, y) || m.at(x, y) == Free || !free(x, y)) continue;
        m.at(x, y) = Free;
        for (auto [dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) open.push({x + dx, y + dy});
    }
    return m;
}

// Rotates a triangle around the eye so that the camera looks towards -Y, as raster() expects.
Triangle turned(Triangle t, Vec eye, float yaw) {
    const float c = std::cos(yaw), s = std::sin(yaw);
    for (Vertex& v : t.v) {
        const Vec d = v.p - eye;
        v.p = eye + Vec{c * d.x + s * d.y, c * d.y - s * d.x, d.z};
    }
    return t;
}

Vec roomLight(Vec p, Vec n) {
    struct Lamp { Vec p; float power, radius; };
    // Lamps added by exploration mode (LV_Sandbox_MainGame_Light_Search_Backup).
    static const Lamp lamps[] = {{{-435, -211, 205}, 0.6f, 420}, {{-197, 53, 200}, 0.4f, 380}, {{-57, 103, 200}, 0.35f, 380},
                                 {{464, -119, 364}, 0.7f, 480}, {{169, -307, 364}, 0.6f, 420}, {{-87, -307, 364}, 0.6f, 420},
                                 {{-4, -439, 233}, 0.4f, 350}, {{260, 20, 260}, 0.4f, 420}};
    Vec light = lightAt(p, n);
    float more = 0;
    for (const Lamp& l : lamps) {
        const Vec d = l.p - p;
        const float r = length(d) / l.radius;
        if (r < 1) more += 0.7f * l.power * (1 - r * r) * (0.35f + 0.65f * std::max(0.f, dot(n, unit(d))));
    }
    return {std::min(1.f, light.x + more), std::min(1.f, light.y + more * 0.86f), std::min(1.f, light.z + more * 0.8f)};
}

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: room <scene.bin> <room.m3d> [preview.ppm]\n"); return 1; }
    Scene s = loadScene(argv[1]);
    Map map = buildMap(s);
    std::vector<Vec> floor, eyes;
    for (int y = 0; y < kNY; ++y)
        for (int x = 0; x < kNX; ++x) {
            if (map.at(x, y) != Free) continue;
            floor.push_back(Map::center(x, y));
            // A viewpoint every 60 cm, and on the edges of the free area, from where one can see behind the furniture.
            if ((x % 6 == 0 && y % 6 == 0) || (x % 4 == 0 && y % 4 == 0 && (!Map::inside(x, y - 3) || map.at(x, y - 3) != Free)))
                eyes.push_back(Map::center(x, y) + Vec{0, 0, kEyeHeight});
        }
    if (floor.size() < 50) { std::fprintf(stderr, "room: not enough free floor\n"); return 1; }

    std::vector<Triangle> scene;
    for (std::vector<Triangle>& part : s.parts) {
        part.erase(std::remove_if(part.begin(), part.end(), [](const Triangle& t) {
            int out = 63;
            for (const Vertex& v : t.v)
                out &= (v.p.x < kX0 - 500) | (v.p.x > 1000) << 1 | (v.p.y < -800) << 2 | (v.p.y > 400) << 3 | (v.p.z < -60) << 4 | (v.p.z > 450) << 5;
            return out != 0;
        }), part.end());
        if (part.size() > 60) { // cubes a few pixels wide, seen from the nearest free floor
            float nearest = 1e9f;
            for (size_t i = 0; i < part.size(); i += 1 + part.size() / 200)
                for (const Vec& f : floor) nearest = std::min(nearest, length(part[i].v[0].p - (f + Vec{0, 0, kEyeHeight})));
            simplify(part, std::max(60.f, nearest) / (kFocal * 400 / W) * (part.size() > 5000 ? 12.f : 5.f));
        }
        scene.insert(scene.end(), part.begin(), part.end());
    }

    // Visibility: 6 directions per viewpoint, tall image to cover looking up and down.
    const int w = 600, h = 760, turns = 6;
    std::vector<int> seen(scene.size(), -1); // viewpoint that saw it
    std::vector<std::thread> pool;
#ifdef __EMSCRIPTEN__
    const size_t workers = 1; // the conversion site has no threads
#else
    const size_t workers = std::clamp(std::thread::hardware_concurrency() / 2, 1u, 12u);
#endif
    std::vector<std::vector<int>> found(workers, std::vector<int>(scene.size(), -1));
    for (size_t id = 0; id < workers; ++id) {
        auto look = [&, id] {
            std::vector<float> depth(w * h);
            std::vector<int> owner(w * h);
            for (size_t job = id; job < eyes.size() * turns; job += workers) {
                const Vec eye = eyes[job / turns];
                const float yaw = 2 * float(M_PI) * (job % turns) / turns;
                std::fill(depth.begin(), depth.end(), 0);
                std::fill(owner.begin(), owner.end(), -1);
                for (size_t i = 0; i < scene.size(); ++i) {
                    const Triangle t = turned(scene[i], eye, yaw);
                    if (t.v[0].p.y > eye.y && t.v[1].p.y > eye.y && t.v[2].p.y > eye.y) continue;
                    raster(t, eye, [&](int x, int y, float z, float a, float b, float c) {
                        if (z <= depth[y * w + x]) return;
                        if (t.cutout && texel(s.textures[t.texture], s.size, t.v[0].u * a + t.v[1].u * b + t.v[2].u * c,
                                              t.v[0].v * a + t.v[1].v * b + t.v[2].v * c)[3] < 128) return;
                        depth[y * w + x] = z;
                        owner[y * w + x] = int(i);
                    }, w, h);
                }
                for (int o : owner) if (o >= 0) found[id][o] = int(job / turns);
            }
        };
        if (workers == 1) look();
        else pool.emplace_back(look);
    }
    for (std::thread& t : pool) t.join();
    for (const auto& f : found) for (size_t i = 0; i < f.size(); ++i) seen[i] = std::max(seen[i], f[i]);

    struct Kept { Triangle t; Vec eye; int cx, cy; };
    std::vector<Kept> kept;
    for (size_t i = 0; i < scene.size(); ++i) {
        if (seen[i] < 0) continue;
        const Vec c = (scene[i].v[0].p + scene[i].v[1].p + scene[i].v[2].p) * (1 / 3.f);
        kept.push_back({scene[i], eyes[seen[i]], int(std::floor(c.x / kChunk)), int(std::floor(c.y / kChunk))});
    }
    std::map<NormalKey, Vec> normals;
    auto facing = [](const Kept& k) { // towards the one that saw it
        const Vec n = cross(k.t.v[1].p - k.t.v[0].p, k.t.v[2].p - k.t.v[0].p);
        return dot(n, k.eye - k.t.v[0].p) < 0 ? n * -1 : n;
    };
    for (const Kept& k : kept) for (const Vertex& v : k.t.v) { Vec& n = normals[normalKey(v.p, k.t.texture)]; n = n + facing(k); }
    for (Kept& k : kept)
        for (Vertex& v : k.t.v) {
            const Vec face = unit(facing(k)), smooth = unit(normals[normalKey(v.p, k.t.texture)]);
            v.light = k.t.cutout || k.t.panel ? Vec{1, 1, 1} : roomLight(v.p, dot(face, smooth) > 0.6f ? smooth : face);
        }

    auto order = [](const Kept& k) { return std::make_tuple(k.t.panel, k.t.cutout, k.t.texture, k.cx, k.cy); };
    std::stable_sort(kept.begin(), kept.end(), [&](const Kept& a, const Kept& b) { return order(a) < order(b); });
    struct Batch { uint32_t texture, flags, first, count; float x, y, z, radius; };
    std::vector<Batch> batches;
    std::vector<uint8_t> bytes;
    for (size_t i = 0; i < kept.size();) {
        size_t end = i;
        Vec low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
        for (; end < kept.size() && order(kept[end]) == order(kept[i]); ++end)
            for (const Vertex& v : kept[end].t.v) {
                low = {std::min(low.x, v.p.x), std::min(low.y, v.p.y), std::min(low.z, v.p.z)};
                high = {std::max(high.x, v.p.x), std::max(high.y, v.p.y), std::max(high.z, v.p.z)};
            }
        const Triangle& t = kept[i].t;
        const Vec c = (low + high) * 0.5f;
        batches.push_back({t.texture, uint32_t(t.cutout ? 1 : 0) | (t.panel ? 8 : 0), uint32_t(3 * i), uint32_t(3 * (end - i)), c.x, c.y, c.z, length(high - c)});
        for (; i < end; ++i) {
            float fog[3]; // the player moves: mist near the floor, without the distance
            for (int k = 0; k < 3; ++k) fog[k] = 1 - std::exp(-0.32f * std::exp2(-std::max(0.f, kept[i].t.v[k].p.z) / 54.9f));
            putTriangle(bytes, kept[i].t, s.textures[kept[i].t.texture], fog);
        }
    }

    FILE* o = std::fopen(argv[2], "wb");
    if (!o) { std::perror(argv[2]); return 1; }
    const uint32_t head[5] = {0x314C4153u, uint32_t(batches.size()), uint32_t(3 * kept.size()), uint32_t(s.flames.size()), kCell};
    const int32_t grid[4] = {kX0, kY0, kNX, kNY};
    const float fam[4] = {kFam.x, kFam.y, kEyeHeight, kFov};
    std::fwrite(head, 4, 5, o);
    std::fwrite(grid, 4, 4, o);
    std::fwrite(fam, 4, 4, o);
    std::fwrite(batches.data(), sizeof(Batch), batches.size(), o);
    std::fwrite(bytes.data(), 1, bytes.size(), o);
    std::fwrite(s.flames.data(), sizeof(Flame), s.flames.size(), o);
    std::fwrite(map.cells.data(), 1, map.cells.size(), o);
    std::fclose(o);
    std::printf("Room: %zu free cells, %zu viewpoints, %zu simplified triangles, %zu visible, %zu batches, %zu KB\n", floor.size(),
                eyes.size(), scene.size(), kept.size(), batches.size(), bytes.size() / 1024);

    if (argc > 3) { // four views side by side, then the map in the terminal
        const int vw = 480, vh = 288;
        std::vector<uint8_t> image(3 * vw * 2 * vh * 2);
        const struct { Vec eye; float yaw; } views[] = {{{0, 40, kEyeHeight}, 0}, {{-200, 0, kEyeHeight}, 1.57f}, {{200, 0, kEyeHeight}, -1.57f}, {{330, -150, kEyeHeight}, -0.9f}};
        for (int n = 0; n < 4; ++n) {
            std::vector<float> depth(vw * vh);
            for (const Kept& k : kept) {
                const Triangle t = turned(k.t, views[n].eye, views[n].yaw);
                raster(t, views[n].eye, [&](int x, int y, float z, float a, float b, float c) {
                    if (z <= depth[y * vw + x]) return;
                    const uint8_t* q = texel(s.textures[t.texture], s.size, t.v[0].u * a + t.v[1].u * b + t.v[2].u * c, t.v[0].v * a + t.v[1].v * b + t.v[2].v * c);
                    if (t.cutout && q[3] < 128) return;
                    depth[y * vw + x] = z;
                    const Vec l = t.v[0].light * a + t.v[1].light * b + t.v[2].light * c, k2 = s.textures[t.texture].tint;
                    uint8_t* p = &image[3 * ((y + n / 2 * vh) * vw * 2 + x + n % 2 * vw)];
                    p[0] = q[0] * l.x * k2.x; p[1] = q[1] * l.y * k2.y; p[2] = q[2] * l.z * k2.z;
                }, vw, vh);
            }
        }
        FILE* q = std::fopen(argv[3], "wb");
        std::fprintf(q, "P6 %d %d 255\n", vw * 2, vh * 2);
        std::fwrite(image.data(), 1, image.size(), q);
        std::fclose(q);
        for (int y = 0; y < kNY; ++y) {
            for (int x = 0; x < kNX; ++x) std::putchar(" .#"[map.at(x, y)]);
            std::putchar('\n');
        }
    }
    return 0;
}
