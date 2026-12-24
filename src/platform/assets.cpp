#include "assets.hpp"
#include "../core/strings.hpp"

#include <cstdio>
#include <sstream>

namespace {

bool slurp(const std::string& path, size_t maxSize, std::string& out) {
    FILE* f = std::fopen((kAssetDir + path).c_str(), "rb");
    if (!f) return false;
    out.clear();
    static char chunk[16 * 1024];
    size_t n;
    while (out.size() <= maxSize && (n = std::fread(chunk, 1, sizeof chunk, f)) > 0) out.append(chunk, n);
    const bool ok = !std::ferror(f) && out.size() <= maxSize;
    std::fclose(f);
    return ok;
}

std::string numbered(const char* prefix, int id) {
    char name[32];
    std::snprintf(name, sizeof name, "%s_%03d", prefix, id);
    return name;
}

} // namespace

Assets::~Assets() {
    for (C2D_SpriteSheet s : sheets_) C2D_SpriteSheetFree(s);
}

bool Assets::readFile(const std::string& path, std::string& out, std::string& error) const {
    const auto entry = manifest_.find(path);
    if (entry == manifest_.end()) {
        error = tr(Str::NotInPack, {path});
        return false;
    }
    if (!slurp(path, entry->second.size, out)) {
        error = tr(Str::MissingFile, {path});
        return false;
    }
    if (out.size() != entry->second.size || crc32(out.data(), out.size()) != entry->second.crc) {
        error = tr(Str::DamagedFile, {path});
        return false;
    }
    return true;
}

const Animation* Assets::animation(const std::string& name) const {
    const auto it = animations_.find(name);
    return it == animations_.end() ? nullptr : &it->second;
}

bool Assets::loadSheet(const std::string& path, C2D_SpriteSheet& sheet, std::string& error) {
    std::string data;
    if (!readFile(path, data, error)) return false;
    sheet = C2D_SpriteSheetLoadFromMem(data.data(), data.size());
    if (!sheet || C2D_SpriteSheetCount(sheet) == 0) {
        if (sheet) C2D_SpriteSheetFree(sheet);
        error = tr(Str::BadImage, {path});
        return false;
    }
    sheets_.push_back(sheet);
    return true;
}

bool Assets::loadImage(const std::string& name, C2D_Image& out, std::string& error) {
    C2D_SpriteSheet sheet;
    if (!loadSheet("gfx/" + name + ".t3x", sheet, error)) return false;
    out = C2D_SpriteSheetGetImage(sheet, 0);
    return true;
}

// data/anim.txt is optional: one "name frames/s sheets" per line.
bool Assets::loadAnimations(std::string& error) {
    if (!manifest_.count("data/anim.txt")) return true;
    std::string text, line;
    if (!readFile("data/anim.txt", text, error)) return false;
    std::istringstream lines(text);
    while (std::getline(lines, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream in(line);
        std::string name;
        int fps = 0, sheets = 0;
        if (!(in >> name >> fps >> sheets) || fps < 1 || fps > 60 || sheets < 1 || sheets > 16) {
            error = "data/anim.txt:\n" + line;
            return false;
        }
        Animation& anim = animations_[name];
        anim.fps = fps;
        for (int i = 0; i < sheets; ++i) {
            C2D_SpriteSheet sheet;
            if (!loadSheet("anim/" + name + "_" + std::to_string(i) + ".t3x", sheet, error)) return false;
            for (size_t k = 0; k < C2D_SpriteSheetCount(sheet); ++k)
                anim.frames.push_back(C2D_SpriteSheetGetImage(sheet, k));
        }
    }
    return true;
}

// The 3D bar and room are optional: without them, the background and table images are the scenery.
bool Assets::loadBar(std::string& error) {
    if (!manifest_.count("gfx/bar.m3d")) return true;
    std::string data;
    if (!readFile("gfx/bar.m3d", data, error) || !bar_.open(data, error)) return false;
    if (manifest_.count("gfx/room.m3d") && (!readFile("gfx/room.m3d", data, error) || !room_.open(data, bar_.textureCount(), error)))
        return false;
    for (size_t i = 0; i < bar_.textureCount(); ++i) {
        if (!bar_.uses(i) && !room_.uses(i)) continue;
        char path[32];
        std::snprintf(path, sizeof path, "gfx/bar_%02u.t3x", static_cast<unsigned>(i));
        if (!readFile(path, data, error) || !bar_.setTexture(i, data, error)) return false;
    }
    return true;
}

bool Assets::load(std::string& error) {
    std::string text;
    if (!slurp("manifest.txt", 1024 * 1024, text)) {
        error = tr(Str::NoAssets);
        return false;
    }
    switch (parseManifest(text, manifest_)) {
    case ManifestResult::Ok: break;
    case ManifestResult::Invalid:
        error = tr(Str::DamagedFile, {"manifest.txt"});
        return false;
    case ManifestResult::WrongVersion:
        error = tr(Str::WrongAssets);
        return false;
    }

    if (!readFile("data/battle.txt", text, error)) return false;
    std::string detail;
    if (!parseContent(text, content_, detail)) {
        error = "data/battle.txt:\n" + detail;
        return false;
    }

    if (!readFile("data/progress.txt", text, error)) return false;
    if (!parseCampaign(text, campaign_, detail)) {
        error = "data/progress.txt:\n" + detail;
        return false;
    }
    // Game texts, optional: English first, so that it fills any gap in the console's language.
    for (Language l : {Language::English, language()}) {
        const std::string path = std::string("data/text_") + languageCode(l) + ".txt";
        if (!manifest_.count(path)) continue;
        if (!readFile(path, text, error)) return false;
        texts_.parse(text);
    }
    for (Drink& d : content_.drinks) d.name = texts_.get(numbered("DRINK", d.id), d.name);
    for (Card& c : content_.cards) c.name = texts_.get(numbered("CARD", c.id), c.name);

    for (const char* name : {"background", "table", "fam_idle", "fam_drink", "fam_win", "fam_lose", "glass_hidden"})
        if (!loadImage(name, images_[name], error)) return false;
    for (const char* name : {"logo", "fam_standing"})
        if (manifest_.count(std::string("gfx/") + name + ".t3x") && !loadImage(name, images_[name], error)) return false;
    if (!loadAnimations(error) || !loadBar(error)) return false;
    for (const Drink& d : content_.drinks)
        if (!loadImage(numbered("drink", d.id), drinks_.emplace_back(), error)) return false;
    for (const Card& c : content_.cards)
        if (!loadImage(numbered("card", c.id), cards_.emplace_back(), error)) return false;
    return true;
}
