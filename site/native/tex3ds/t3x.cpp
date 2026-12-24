// Reduced version of tex3ds (GPLv3, Michael Theall) for the browser: without ImageMagick or threads.
//   tex3ds [--atlas] -f auto-etc1|etc1|etc1a4|rgba4 [-m box] -z auto -o output.t3x image.png...
// Only the options used by converter/convert.py exist. The sequence of operations follows tex3ds.cpp.
#include "atlas.h"
#include "compress.h"
#include "encode.h"
#include "quantum.h"
#include "swizzle.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"

#include <cstring>

Magick::Image::Image(const std::string& path) : name(path) {
    int width, height, channels;
    uint8_t* data = stbi_load(path.c_str(), &width, &height, &channels, 4);
    if (!data) throw std::runtime_error("unreadable image: " + path);
    w = width;
    h = height;
    px.resize(w * h);
    for (size_t i = 0; i < px.size(); ++i) {
        const uint8_t* p = data + 4 * i;
        // Like the original: a fully transparent pixel is black.
        px[i] = p[3] ? Color(p[0] * 257, p[1] * 257, p[2] * 257, (255 - p[3]) * 257) : Color(0, 0, 0, QuantumRange);
    }
    stbi_image_free(data);
}

static size_t potCeil(size_t x) {
    size_t p = 8;
    while (p < x) p *= 2;
    return p;
}

static int log2of(size_t x) {
    int n = 0;
    while (x >>= 1) ++n;
    return n;
}

static std::vector<uint8_t> compressNone(const void* src, size_t len) {
    const uint8_t* p = static_cast<const uint8_t*>(src);
    std::vector<uint8_t> out;
    compressionHeader(out, 0, len);
    out.insert(out.end(), p, p + len);
    out.resize((out.size() + 3) & ~size_t(3));
    return out;
}

static int run(int argc, char** argv) {
    std::string format, output;
    std::vector<std::string> inputs;
    bool atlas = false, mipmaps = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--atlas") atlas = true;
        else if (a.size() == 2 && a[0] == '-' && i + 1 < argc) {
            const std::string v = argv[++i];
            if (a == "-f") format = v;
            else if (a == "-o") output = v;
            else if (a == "-m" && v == "box") mipmaps = true;
            else if (!(a == "-z" && v == "auto")) throw std::runtime_error("option non reprise : " + a + " " + v);
        } else inputs.push_back(a);
    }
    if (output.empty() || inputs.empty() || (inputs.size() > 1 && !atlas)) throw std::runtime_error("arguments incorrects");

    std::vector<SubImage> subs;
    Magick::Image img;
    if (atlas) {
        Atlas built = Atlas::build(inputs, false, 0, 0);
        subs.swap(built.subs);
        img = built.img;
    } else img = Magick::Image(inputs[0]);

    const size_t width = potCeil(img.columns()), height = potCeil(img.rows());
    if (img.columns() > 1024 || img.rows() > 1024) throw std::runtime_error("image trop grande");
    if (!atlas)
        subs.emplace_back(0, "", 0.f, 1.f, float(img.columns()) / width, 1.f - float(img.rows()) / height, false);
    if (width != img.columns() || height != img.rows()) {
        Magick::Image canvas(Magick::Geometry(width, height), transparent());
        canvas.composite(img, Magick::Geometry(0, 0, 0, 0), Magick::OverCompositeOp);
        img = canvas;
    }

    // The console's format numbers. auto-etc1 picks etc1a4 as soon as one pixel is not fully transparent,
    // like the original.
    uint8_t code;
    void (*process)(encode::WorkUnit&);
    if (format == "auto-etc1") {
        Magick::Pixels cache(img);
        const PixelPacket p = cache.get(0, 0, width, height);
        const bool alpha = std::any_of(p, p + width * height, [](const Magick::Color& c) { return quantum_to_bits<4>(quantumAlpha(c)); });
        format = alpha ? "etc1a4" : "etc1";
    }
    if (format == "etc1") code = 0x0C, process = encode::etc1;
    else if (format == "etc1a4") code = 0x0D, process = encode::etc1a4;
    else if (format == "rgba4") code = 0x04, process = encode::rgba4444;
    else throw std::runtime_error("format non repris : " + format);
    if (code != 0x04) rg_etc1::pack_etc1_block_init();

    encode::Buffer data;
    int levels = 0;
    for (size_t factor = 1;; factor *= 2, ++levels) {
        Magick::Image level = factor == 1 ? img : img.shrunk(factor);
        const size_t w = level.columns(), h = level.rows();
        if (code == 0x04) swizzle(level, false);
        Magick::Pixels cache(level);
        const PixelPacket p = cache.get(0, 0, w, h);
        for (size_t y = 0; y < h; y += 8)
            for (size_t x = 0; x < w; x += 8) {
                encode::WorkUnit work(0, p + y * w + x, w, rg_etc1::cMediumQuality, true, false, process);
                process(work);
                data.insert(data.end(), work.result.begin(), work.result.end());
            }
        if (!mipmaps || w <= 8 || h <= 8) break;
    }

    encode::Buffer file;
    encode::encode<uint16_t>(subs.size(), file);
    encode::encode<uint8_t>((log2of(width) - 3) | (log2of(height) - 3) << 3, file);
    encode::encode<uint8_t>(code, file);
    encode::encode<uint8_t>(levels, file);
    for (const SubImage& s : subs) {
        const uint16_t w = s.rotated ? (s.right - s.left) * height : (s.right - s.left) * width;
        const uint16_t h = s.rotated ? (s.bottom - s.top) * width : (s.top - s.bottom) * height;
        encode::encode(s, w, h, file);
    }
    std::vector<uint8_t> best = compressNone(data.data(), data.size());
    for (auto compress : {lzssEncode, lz11Encode, huffEncode, rleEncode}) {
        std::vector<uint8_t> out = compress(data.data(), data.size());
        if (!out.empty() && out.size() < best.size()) best.swap(out);
    }
    file.insert(file.end(), best.begin(), best.end());

    FILE* f = std::fopen(output.c_str(), "wb");
    if (!f) throw std::runtime_error("cannot write: " + output);
    const bool ok = std::fwrite(file.data(), 1, file.size(), f) == file.size();
    if (std::fclose(f) || !ok) throw std::runtime_error("cannot write: " + output);
    return 0;
}

int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "tex3ds : %s\n", e.what());
        return 1;
    }
}
