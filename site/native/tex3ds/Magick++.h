// Replaces ImageMagick: the bare minimum for the tex3ds files reused here.
// Magick++ 6 interface: its "alpha" is an inverted opacity (0 = opaque).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#define MagickLibVersion 0x600
#define QuantumRange (static_cast<Magick::Quantum>(65535))

namespace Magick {
typedef uint16_t Quantum;
enum FilterTypes { UndefinedFilter, BoxFilter };
enum CompositeOperator { OverCompositeOp };

struct Geometry {
    size_t w, h, x, y;
    Geometry(size_t w, size_t h, size_t x = 0, size_t y = 0) : w(w), h(h), x(x), y(y) {}
};

class Color {
    Quantum r = 0, g = 0, b = 0, o = 0;
public:
    Color() = default;
    Color(Quantum r, Quantum g, Quantum b, Quantum o = 0) : r(r), g(g), b(b), o(o) {}
    Quantum redQuantum() const { return r; }
    Quantum greenQuantum() const { return g; }
    Quantum blueQuantum() const { return b; }
    Quantum alphaQuantum() const { return o; }
    void redQuantum(Quantum v) { r = v; }
    void greenQuantum(Quantum v) { g = v; }
    void blueQuantum(Quantum v) { b = v; }
    void alphaQuantum(Quantum v) { o = v; }
};
typedef Color PixelPacket;

class Image {
    size_t w = 0, h = 0;
    std::vector<Color> px;
    std::string name;
    std::map<std::string, std::string> attributes;
    friend class Pixels;
public:
    Image() = default;
    Image(const std::string& path); // t3x.cpp
    Image(const Geometry& g, const Color& c) : w(g.w), h(g.h), px(g.w * g.h, c) {}
    size_t columns() const { return w; }
    size_t rows() const { return h; }
    std::string fileName() const { return name; }
    void fileName(const std::string& n) { name = n; }
    std::string attribute(const std::string& k) const { return attributes.at(k); }
    void attribute(const std::string& k, const std::string& v) { attributes[k] = v; }
    void page(const Geometry&) {}
    void trim() { throw std::runtime_error("trim : non repris"); }

    // Always on a transparent background here: "over" amounts to a copy.
    void composite(const Image& s, const Geometry& at, CompositeOperator) {
        for (size_t y = 0; y < s.h && y + at.y < h; ++y)
            for (size_t x = 0; x < s.w && x + at.x < w; ++x) {
                const Color& c = s.px[y * s.w + x];
                px[(y + at.y) * w + x + at.x] = c.alphaQuantum() == QuantumRange ? Color(0, 0, 0, QuantumRange) : c;
            }
    }
    void rotate(double angle) { // a quarter turn counterclockwise
        if (angle != -90) throw std::runtime_error("rotation : non reprise");
        std::vector<Color> out(px.size());
        for (size_t y = 0; y < h; ++y)
            for (size_t x = 0; x < w; ++x) out[(w - 1 - x) * h + y] = px[y * w + x];
        px.swap(out);
        std::swap(w, h);
    }
    // "Box" filter, for sizes divided by a power of 2: average weighted by opacity.
    Image shrunk(size_t factor) const {
        Image out(Geometry(w / factor, h / factor), Color());
        for (size_t y = 0; y < out.h; ++y)
            for (size_t x = 0; x < out.w; ++x) {
                double r = 0, g = 0, b = 0, a = 0;
                for (size_t j = 0; j < factor; ++j)
                    for (size_t i = 0; i < factor; ++i) {
                        const Color& c = px[(y * factor + j) * w + x * factor + i];
                        const double k = QuantumRange - c.alphaQuantum();
                        r += k * c.redQuantum(); g += k * c.greenQuantum(); b += k * c.blueQuantum(); a += k;
                    }
                const double k = a > 0 ? 1 / a : 0;
                auto q = [](double v) { return static_cast<Quantum>(v + 0.5); };
                out.px[y * out.w + x] = Color(q(r * k), q(g * k), q(b * k), q(QuantumRange - a / (factor * factor)));
            }
        return out;
    }
};

class Pixels { // a contiguous copy of the requested area, written back to the image by sync()
    Image& img;
    std::vector<Color> zone;
    size_t x = 0, y = 0, w = 0, h = 0;
    template <typename F> void rows(F f) {
        for (size_t j = 0; j < h; ++j) f(img.px.begin() + (y + j) * img.w + x, zone.begin() + j * w);
    }
public:
    Pixels(Image& img) : img(img) {}
    PixelPacket* get(size_t x_, size_t y_, size_t w_, size_t h_) {
        x = x_, y = y_, w = w_, h = h_;
        zone.resize(w * h);
        rows([this](auto image, auto copy) { std::copy(image, image + w, copy); });
        return zone.data();
    }
    void sync() {
        rows([this](auto image, auto copy) { std::copy(copy, copy + w, image); });
    }
};
}
