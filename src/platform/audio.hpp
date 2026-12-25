#pragma once
#include <cstdint>
#include <string>

// A sound effect, decoded into memory that the DSP can read.
struct Sound {
    int16_t* samples = nullptr; // interleaved in stereo
    uint32_t frames = 0;
    int channels = 1;
    int rate = 0;
};

// Sound output: effects played from memory, music streamed from the SD card by a thread of its own.
// The console needs its DSP firmware (sdmc:/3ds/dspfirm.cdc): without it, everything stays silent.
namespace audio {

bool init();
void exit();
bool ready(); // false: nothing can be played
bool load(const std::string& file, Sound& out); // file: a whole .wav file (src/core/wav.hpp)
void release(Sound& sound);
void play(const Sound& sound);
void stopEffects(); // before releasing sounds that may be playing
void music(const std::string& path); // loops this .wav file; "" stops; the current file keeps playing

} // namespace audio
