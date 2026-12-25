#include "wav.hpp"

#include <algorithm>
#include <cstring>
#include <vector>

namespace {

constexpr int kPcm = 1, kImaAdpcm = 0x11, kExtensible = 0xFFFE;
constexpr uint32_t kPcmBlockFrames = 1024;

const int16_t kSteps[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
    107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871,
    5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623,
    27086, 29794, 32767};
const int8_t kIndexShift[16] = {-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};

uint32_t u16(const uint8_t* p) { return p[0] | p[1] << 8; }
uint32_t u32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }
int16_t s16(const uint8_t* p) { return static_cast<int16_t>(u16(p)); }

// One channel of IMA ADPCM: each 4-bit code moves the sample by a step that adapts to the signal.
struct Ima {
    int sample = 0, index = 0;

    int16_t next(int code) {
        const int step = kSteps[index];
        int diff = step >> 3;
        if (code & 4) diff += step;
        if (code & 2) diff += step >> 1;
        if (code & 1) diff += step >> 2;
        sample = std::clamp(code & 8 ? sample - diff : sample + diff, -32768, 32767);
        index = std::clamp(index + kIndexShift[code], 0, 88);
        return static_cast<int16_t>(sample);
    }
};

} // namespace

bool parseWav(const uint8_t* data, size_t available, size_t fileSize, Wav& out) {
    if (available < 12 || std::memcmp(data, "RIFF", 4) != 0 || std::memcmp(data + 8, "WAVE", 4) != 0) return false;
    Wav w;
    uint32_t format = 0, bits = 0, factFrames = 0;
    bool fact = false;
    for (size_t p = 12; p + 8 <= available;) {
        const uint8_t* chunk = data + p;
        const uint32_t size = u32(chunk + 4);
        if (std::memcmp(chunk, "data", 4) == 0) {
            w.dataOffset = static_cast<uint32_t>(p + 8);
            w.dataSize = static_cast<uint32_t>(std::min<size_t>(size, fileSize > p + 8 ? fileSize - (p + 8) : 0));
            break;
        }
        if (p + 8 + size > available) return false;
        if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16) {
            format = u16(chunk + 8);
            w.channels = u16(chunk + 10);
            w.rate = u32(chunk + 12);
            w.blockBytes = u16(chunk + 20);
            bits = u16(chunk + 22);
            if (format == kExtensible && size >= 40) format = u16(chunk + 32); // first bytes of the sub-format
            if (format == kImaAdpcm && size >= 20 && u16(chunk + 24) >= 2) w.blockFrames = u16(chunk + 26);
        } else if (std::memcmp(chunk, "fact", 4) == 0 && size >= 4) {
            factFrames = u32(chunk + 8);
            fact = true;
        }
        p += 8 + size + (size & 1);
    }
    if (!w.dataOffset || w.channels < 1 || w.channels > 2 || w.rate < 4000 || w.rate > 96000) return false;
    if (format == kPcm && bits == 16) {
        w.blockFrames = kPcmBlockFrames;
        w.blockBytes = kPcmBlockFrames * w.channels * 2;
        w.frames = w.dataSize / (w.channels * 2);
    } else if (format == kImaAdpcm && bits == 4) {
        // A block: for each channel, its first sample and its step, then 4 bytes (8 samples) per channel in turn.
        const uint32_t header = 4 * w.channels;
        if (w.blockBytes <= header || (w.blockBytes - header) % header != 0) return false;
        const uint32_t frames = (w.blockBytes - header) * 2 / w.channels + 1;
        if (w.blockFrames && w.blockFrames != frames) return false;
        w.blockFrames = frames;
        w.adpcm = true;
        const uint32_t whole = w.dataSize / w.blockBytes * frames; // the last block is complete, padded by ffmpeg
        w.frames = fact ? std::min(factFrames, whole) : whole;
    } else {
        return false;
    }
    out = w;
    return true;
}

void decodeBlock(const Wav& w, const uint8_t* in, int16_t* out) {
    const int channels = w.channels;
    if (!w.adpcm) {
        for (uint32_t i = 0; i < w.blockFrames * channels; ++i, in += 2) out[i] = s16(in);
        return;
    }
    Ima state[2];
    for (int c = 0; c < channels; ++c, in += 4) {
        state[c].sample = s16(in);
        state[c].index = std::min<int>(in[2], 88);
        out[c] = s16(in);
    }
    for (uint32_t group = 0; group < (w.blockFrames - 1) / 8; ++group)
        for (int c = 0; c < channels; ++c)
            for (int k = 0; k < 4; ++k, ++in) { // low half of the byte first
                int16_t* o = out + (1 + group * 8 + k * 2) * channels + c;
                o[0] = state[c].next(*in & 15);
                o[channels] = state[c].next(*in >> 4);
            }
}

void decodeWav(const Wav& w, const uint8_t* file, int16_t* out) {
    const uint8_t* in = file + w.dataOffset;
    if (!w.adpcm) { // the last block may stop short: read sample by sample
        for (size_t i = 0; i < static_cast<size_t>(w.frames) * w.channels; ++i, in += 2) out[i] = s16(in);
        return;
    }
    std::vector<int16_t> block(w.blockFrames * w.channels);
    for (uint32_t done = 0; done < w.frames; done += w.blockFrames, in += w.blockBytes) {
        const uint32_t n = std::min(w.blockFrames, w.frames - done);
        decodeBlock(w, in, block.data());
        std::copy(block.begin(), block.begin() + n * w.channels, out + static_cast<size_t>(done) * w.channels);
    }
}
