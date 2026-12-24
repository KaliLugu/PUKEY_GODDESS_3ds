// Writes manifest.txt for an assets folder: manifest <folder>
#include "../src/core/manifest.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>

namespace fs = std::filesystem;

int main(int argc, char** argv) {
    if (argc != 2 || !fs::is_directory(argv[1])) return std::cerr << "usage: manifest <folder>\n", 2;
    const fs::path root = argv[1];
    std::map<std::string, fs::path> files;
    for (const auto& f : fs::recursive_directory_iterator(root))
        if (f.is_regular_file() && f.path() != root / "manifest.txt")
            files[f.path().lexically_relative(root).generic_string()] = f.path();

    std::ofstream out(root / "manifest.txt");
    out << kManifestMagic << " " << kManifestVersion << "\n";
    for (const auto& [name, path] : files) {
        std::ifstream in(path, std::ios::binary);
        const std::string data((std::istreambuf_iterator<char>(in)), {});
        if (!in || data.size() > kMaxAssetSize || name.find(' ') != std::string::npos)
            return std::cerr << "file refused: " << name << "\n", 1;
        out << std::hex << crc32(data.data(), data.size()) << std::dec << " " << data.size() << " "
            << name << "\n";
    }
    out.close();
    if (!out) return std::cerr << "cannot write the manifest\n", 1;
}
