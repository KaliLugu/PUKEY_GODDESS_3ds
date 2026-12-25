#pragma once
#include "../core/content.hpp"
#include "../core/manifest.hpp"
#include "../core/progress.hpp"
#include "../core/rng.hpp"
#include "audio.hpp"
#include "bar.hpp"
#include "room.hpp"

#include <citro2d.h>
#include <map>
#include <string>
#include <vector>

constexpr const char* kAssetDir = "sdmc:/3ds/pukey-3ds/assets/";

// Sequence of frames. Without an animation in the pack, the still image of the same name is used.
struct Animation {
    float fps = 1;
    std::vector<C2D_Image> frames;
    float length() const { return frames.size() / fps; }
};

// Assets read from the SD card. Nothing is embedded in the executable.
class Assets {
public:
    Assets() = default;
    Assets(const Assets&) = delete;
    Assets& operator=(const Assets&) = delete;
    ~Assets();

    // On failure, error tells the player what is wrong.
    bool load(std::string& error);

    const Content& content() const { return content_; }
    const Campaign& campaign() const { return campaign_; }
    const Texts& texts() const { return texts_; } // empty if the pack has none
    const Room* room() const { return room_.ready() ? &room_ : nullptr; } // nullptr if missing from the pack
    bool hasImage(const std::string& name) const { return images_.count(name) > 0; }
    C2D_Image image(const std::string& name) const { return images_.at(name); }
    const Animation* animation(const std::string& name) const; // nullptr if missing
    std::string variant(const std::string& name) const;        // name, name_2, name_3... at random, among those in the pack
    const Bar* bar() const { return bar_.ready() ? &bar_ : nullptr; } // nullptr if missing from the pack
    C2D_Image drink(int index) const { return drinks_[index]; }
    C2D_Image card(int index) const { return cards_[index]; }
    // Sounds, optional: nothing happens when the pack or the console does not have them.
    void play(const std::string& effect) const; // one of its variants, at random
    void music(const std::string& name) const;  // loops it; "" stops; keeps the current music if missing
    bool silent() const { return silent_; }      // the pack has sounds, but the console cannot play them

private:
    bool readFile(const std::string& path, std::string& out, std::string& error) const;
    bool loadSheet(const std::string& path, C2D_SpriteSheet& sheet, std::string& error);
    bool loadAnimations(std::string& error);
    bool loadBar(std::string& error);
    bool loadImage(const std::string& name, C2D_Image& out, std::string& error);
    bool loadSounds(std::string& error);

    Manifest manifest_;
    Content content_;
    Campaign campaign_;
    Texts texts_;
    std::vector<C2D_SpriteSheet> sheets_;
    std::map<std::string, C2D_Image> images_;
    std::map<std::string, Animation> animations_;
    Bar bar_;
    Room room_;
    std::vector<C2D_Image> drinks_, cards_;
    std::map<std::string, std::vector<Sound>> sounds_; // effect -> its variants
    std::map<std::string, std::string> musics_;        // music -> its file
    mutable Rng rng_{1};
    bool silent_ = false;
};
