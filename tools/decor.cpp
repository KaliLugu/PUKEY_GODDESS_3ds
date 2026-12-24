// Prepares the 3D bar for the console: simplifies the models, keeps the triangles visible
// from the player's seat and precomputes the lighting.
//   decor <scene.bin> <bar.m3d> [preview.ppm]
#include "scene.hpp"

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: decor <scene.bin> <bar.m3d> [preview.ppm]\n"); return 1; }
    Scene loaded = loadScene(argv[1]);
    const int size = loaded.size;
    std::vector<Texture>& textures = loaded.textures;
    std::vector<Flame>& flames = loaded.flames;
    std::vector<Triangle> scene;
    size_t before = 0;
    for (std::vector<Triangle>& part : loaded.parts) {
        part.erase(std::remove_if(part.begin(), part.end(), [](const Triangle& t) {
            int outside = 31; // edges of the view that all three corners are beyond
            for (const Vertex& v : t.v) {
                const Vec d = v.p - kEye;
                const float side = -d.y * 0.8f + 60, height = -d.y * 0.5f + 60;
                outside &= (d.y > -5) | (d.x > side) << 1 | (d.x < -side) << 2 | (d.z > height) << 3 | (d.z < -height) << 4;
            }
            return outside != 0;
        }), part.end());
        before += part.size();
        if (part.size() > 400) { // about one pixel at most, at the distance of the nearest point
            float nearest = 1e9f;
            for (const Triangle& t : part)
                for (const Vertex& v : t.v) nearest = std::min(nearest, std::max(30.f, kEye.y - v.p.y));
            simplify(part, nearest / (kFocal * 400 / W) * (part.size() > 5000 ? 1.3f : 0.8f));
        }
        scene.insert(scene.end(), part.begin(), part.end());
    }
    flames.erase(std::remove_if(flames.begin(), flames.end(), [](const Flame& l) {
        const float d = kEye.y - l.y;
        return d < 20 || std::fabs(l.x - kEye.x) > d * 0.75f;
    }), flames.end());

    // Visibility, with a margin for stereo and small camera movements.
    std::vector<uint8_t> visible(scene.size());
    const Vec moves[] = {{0, 0, 0}, {8, 0, 0}, {-8, 0, 0}, {0, 0, 6}, {0, 0, -6}};
    std::vector<float> depth(W * H);
    std::vector<int> owner(W * H);
    for (int layer = 0; layer < 2; ++layer) // behind Fam, then in front
        for (const Vec& move : moves) {
            std::fill(depth.begin(), depth.end(), 0);
            std::fill(owner.begin(), owner.end(), -1);
            for (size_t i = 0; i < scene.size(); ++i) {
                const Triangle& t = scene[i];
                const bool ahead = (t.v[0].p.y + t.v[1].p.y + t.v[2].p.y) / 3 > kFamY;
                if (layer == 1 && !ahead) continue;
                raster(t, kEye + move, [&](int x, int y, float z, float a, float b, float c) {
                    if (z <= depth[y * W + x]) return;
                    if (t.cutout && texel(textures[t.texture], size, t.v[0].u * a + t.v[1].u * b + t.v[2].u * c,
                                          t.v[0].v * a + t.v[1].v * b + t.v[2].v * c)[3] < 128) return;
                    depth[y * W + x] = z;
                    owner[y * W + x] = i;
                });
            }
            for (int o : owner) if (o >= 0) visible[o] = 1;
        }

    std::vector<Triangle> kept;
    for (size_t i = 0; i < scene.size(); ++i) if (visible[i]) kept.push_back(scene[i]);
    std::map<NormalKey, Vec> normals; // normals smoothed by position and material
    auto facing = [](const Triangle& t) {
        const Vec n = cross(t.v[1].p - t.v[0].p, t.v[2].p - t.v[0].p);
        return dot(n, kEye - t.v[0].p) < 0 ? n * -1 : n; // always towards the player
    };
    for (const Triangle& t : kept) for (const Vertex& v : t.v) { Vec& n = normals[normalKey(v.p, t.texture)]; n = n + facing(t); }
    for (Triangle& t : kept)
        for (Vertex& v : t.v) {
            const Vec face = unit(facing(t)), smooth = unit(normals[normalKey(v.p, t.texture)]);
            v.light = t.cutout || t.panel ? Vec{1, 1, 1} : lightAt(v.p, dot(face, smooth) > 0.6f ? smooth : face);
        }

    // Batches by layer and texture. Vertex: position and texture as floats, RGBA color.
    std::stable_sort(kept.begin(), kept.end(), [](const Triangle& a, const Triangle& b) {
        auto k = [](const Triangle& t) { return std::make_tuple((t.v[0].p.y + t.v[1].p.y + t.v[2].p.y) / 3 > kFamY, t.panel, t.cutout, t.texture); };
        return k(a) < k(b);
    });
    struct Batch { uint32_t texture, flags, first, count; };
    std::vector<Batch> batches;
    std::vector<uint8_t> bytes;
    for (size_t i = 0; i < kept.size(); ++i) {
        const Triangle& t = kept[i];
        const uint32_t flags = (t.cutout ? 1 : 0) | (t.panel ? 8 : 0) | ((t.v[0].p.y + t.v[1].p.y + t.v[2].p.y) / 3 > kFamY ? 2 : 0);
        if (batches.empty() || batches.back().texture != t.texture || batches.back().flags != flags)
            batches.push_back({t.texture, flags, uint32_t(3 * i), 0});
        batches.back().count += 3;
        putTriangle(bytes, t, textures[t.texture], {fogAt(t.v[0].p), fogAt(t.v[1].p), fogAt(t.v[2].p)});
    }
    // Glows: fans added to the image, bright in the center and black at the edge.
    size_t vertices = 3 * kept.size();
    auto halo = [&](Vec center, float rx, float rz, Vec color, uint32_t flags) {
        const int sides = 24;
        batches.push_back({0, flags | 4, uint32_t(vertices), 3 * sides});
        auto put = [&](Vec p, Vec c) {
            const float data[5] = {p.x, p.y, p.z, 0, 0};
            const uint8_t rgba[4] = {uint8_t(255 * c.x), uint8_t(255 * c.y), uint8_t(255 * c.z), 0};
            bytes.insert(bytes.end(), (const uint8_t*)data, (const uint8_t*)(data + 5));
            bytes.insert(bytes.end(), rgba, rgba + 4);
            ++vertices;
        };
        for (int i = 0; i < sides; ++i) {
            const float a = 2 * float(M_PI) * i / sides, b = 2 * float(M_PI) * (i + 1) / sides;
            put(center, color);
            put(center + Vec{rx * std::cos(a), 0, rz * std::sin(a)}, {});
            put(center + Vec{rx * std::cos(b), 0, rz * std::sin(b)}, {});
        }
    };
    const Vec pink{0.24f, 0.07f, 0.16f};
    halo({-130, -355, 150}, 75, 150, pink, 0);
    halo({140, -355, 150}, 75, 150, pink, 0);
    halo({0, -355, 165}, 110, 140, pink, 0);
    for (const Flame& l : flames) halo({l.x, l.y, l.z - 190 * l.sz}, 26, 26, {0.42f, 0.12f, 0.26f}, 2);

    FILE* o = std::fopen(argv[2], "wb");
    if (!o) { std::perror(argv[2]); return 1; }
    const uint32_t out[5] = {0x3252414Du, uint32_t(textures.size()), uint32_t(batches.size()), uint32_t(vertices), uint32_t(flames.size())};
    const float camera[5] = {kEye.x, kEye.y, kEye.z, kFov, kFamY};
    std::fwrite(out, 4, 5, o);
    std::fwrite(camera, 4, 5, o);
    std::fwrite(batches.data(), sizeof(Batch), batches.size(), o);
    std::fwrite(bytes.data(), 1, bytes.size(), o);
    std::fwrite(flames.data(), sizeof(Flame), flames.size(), o);
    std::fclose(o);
    std::printf("Bar: %zu triangles in the scene, %zu simplified, %zu visible, %zu batches, %zu KB, %zu flames\n", before,
                scene.size(), kept.size(), batches.size(), bytes.size() / 1024, flames.size());

    if (argc > 3) {
        std::vector<uint8_t> image(3 * W * H);
        std::fill(depth.begin(), depth.end(), 0);
        for (const Triangle& t : kept)
            raster(t, kEye, [&](int x, int y, float z, float a, float b, float c) {
                if (z <= depth[y * W + x]) return;
                const uint8_t* s = texel(textures[t.texture], size, t.v[0].u * a + t.v[1].u * b + t.v[2].u * c, t.v[0].v * a + t.v[1].v * b + t.v[2].v * c);
                if (t.cutout && s[3] < 128) return;
                depth[y * W + x] = z;
                const Vec l = t.v[0].light * a + t.v[1].light * b + t.v[2].light * c;
                const Vec k = textures[t.texture].tint, tint{k.x * l.x, k.y * l.y, k.z * l.z};
                uint8_t* p = &image[3 * (y * W + x)];
                p[0] = s[0] * tint.x; p[1] = s[1] * tint.y; p[2] = s[2] * tint.z;
            });
        FILE* q = std::fopen(argv[3], "wb");
        std::fprintf(q, "P6 %d %d 255\n", W, H);
        std::fwrite(image.data(), 1, image.size(), q);
        std::fclose(q);
    }
}
