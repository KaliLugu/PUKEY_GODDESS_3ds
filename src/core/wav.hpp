#pragma once
#include <cstddef>
#include <cstdint>

// The pack's sounds: .wav files in 16-bit PCM or in 4-bit IMA ADPCM, as ffmpeg writes them.
// They are read in blocks: blockBytes bytes of the file give blockFrames frames (one sample per channel).
struct Wav {
    int channels = 0;
    int rate = 0;
    bool adpcm = false;
    uint32_t blockBytes = 0, blockFrames = 0;
    uint32_t dataOffset = 0, dataSize = 0; // the samples, in the file
    uint32_t frames = 0;                   // in the whole file
};

// data: the first `available` bytes of a file of fileSize bytes, at least up to the start of the samples.
bool parseWav(const uint8_t* data, size_t available, size_t fileSize, Wav& out);
// One block of the file into wav.blockFrames interleaved frames. The last block may hold fewer valid frames.
void decodeBlock(const Wav& wav, const uint8_t* block, int16_t* out);
// The whole file is in memory: wav.frames interleaved frames.
void decodeWav(const Wav& wav, const uint8_t* file, int16_t* out);
