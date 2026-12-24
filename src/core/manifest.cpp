#include "manifest.hpp"

#include <array>
#include <sstream>

ManifestResult parseManifest(const std::string& text, Manifest& out) {
    std::istringstream in(text);
    std::string magic;
    int version = 0;
    if (!(in >> magic >> version) || magic != kManifestMagic) return ManifestResult::Invalid;
    if (version != kManifestVersion) return ManifestResult::WrongVersion;

    Manifest files;
    ManifestEntry e;
    std::string path;
    while (in >> std::hex >> e.crc) {
        if (!(in >> std::dec >> e.size >> path) || e.size > kMaxAssetSize) return ManifestResult::Invalid;
        if (!files.emplace(path, e).second) return ManifestResult::Invalid;
    }
    if (!in.eof() || files.empty()) return ManifestResult::Invalid;
    out = std::move(files);
    return ManifestResult::Ok;
}

uint32_t crc32(const void* data, size_t size) {
    static const std::array<uint32_t, 256> table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (c & 1 ? 0xEDB88320u : 0);
            t[i] = c;
        }
        return t;
    }();
    uint32_t c = 0xFFFFFFFFu;
    const auto* p = static_cast<const uint8_t*>(data);
    while (size--) c = table[(c ^ *p++) & 0xFF] ^ (c >> 8);
    return ~c;
}
