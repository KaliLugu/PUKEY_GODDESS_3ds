#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

// assets/manifest.txt: the list of files in a pack, to detect one that is incomplete,
// damaged or too old.
//   pukey-3ds-assets 2
//   <crc32 hex> <size> <path>

constexpr int kManifestVersion = 2;
constexpr const char* kManifestMagic = "pukey-3ds-assets";
constexpr uint32_t kMaxAssetSize = 16 * 1024 * 1024;

struct ManifestEntry {
    uint32_t crc = 0;
    uint32_t size = 0;
};
using Manifest = std::map<std::string, ManifestEntry>;

enum class ManifestResult { Ok, Invalid, WrongVersion };

ManifestResult parseManifest(const std::string& text, Manifest& out);
uint32_t crc32(const void* data, size_t size);
