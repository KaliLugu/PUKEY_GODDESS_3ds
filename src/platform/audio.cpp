#include "audio.hpp"
#include "../core/wav.hpp"

#include <3ds.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

constexpr int kMusicChannel = 0;
constexpr int kFirstEffect = 1, kEffects = 8; // up to 8 effects at once
constexpr int kBuffers = 3;                   // music: queued one after the other, refilled as they finish
constexpr uint32_t kBufferFrames = 4096;      // 0.13 s at 32 kHz
constexpr float kMusicVolume = 0.7f, kEffectVolume = 1.0f;

// The music being streamed. Only touched with lock_ held: by the main thread to change it, by the thread to refill it.
struct Music {
    std::string path;
    FILE* file = nullptr;
    Wav wav;
    uint32_t frame = 0;           // frames read since the start of the file
    std::vector<uint8_t> block;   // one block, as stored in the file
    std::vector<int16_t> decoded; // the same block, decoded
    uint32_t decodedFrames = 0, used = 0;
    int16_t* pcm = nullptr;       // the kBuffers buffers, in linear memory, room for stereo
    ndspWaveBuf waves[kBuffers] = {};
    int next = 0;                 // the next buffer to fill
    bool broken = false;          // unreadable: stays silent
};

bool ready_ = false;
Thread thread_;
LightEvent wake_;
LightLock lock_;
volatile bool quit_ = false;
Music music_;
ndspWaveBuf effects_[kEffects] = {};
u64 busyUntil_[kEffects] = {};

void setup(int channel, int channels, int rate, float volume) {
    ndspChnSetInterp(channel, NDSP_INTERP_POLYPHASE);
    ndspChnSetRate(channel, rate);
    ndspChnSetFormat(channel, channels == 2 ? NDSP_FORMAT_STEREO_PCM16 : NDSP_FORMAT_MONO_PCM16);
    float mix[12] = {};
    mix[0] = mix[1] = volume; // front left and right
    ndspChnSetMix(channel, mix);
}

// The next block of the music, from the start again after the last one.
bool readBlock() {
    Music& m = music_;
    if (m.frame >= m.wav.frames) {
        if (m.wav.frames == 0 || std::fseek(m.file, m.wav.dataOffset, SEEK_SET) != 0) return false;
        m.frame = 0;
    }
    const uint32_t frames = std::min(m.wav.blockFrames, m.wav.frames - m.frame);
    const size_t bytes = m.wav.adpcm ? m.wav.blockBytes : frames * m.wav.channels * 2;
    if (std::fread(m.block.data(), 1, bytes, m.file) != bytes) return false;
    decodeBlock(m.wav, m.block.data(), m.decoded.data());
    m.decodedFrames = frames;
    m.used = 0;
    m.frame += frames;
    return true;
}

uint32_t fill(int16_t* out, uint32_t frames) {
    Music& m = music_;
    const int channels = m.wav.channels;
    uint32_t done = 0;
    while (done < frames) {
        if (m.used == m.decodedFrames && !readBlock()) break;
        const uint32_t n = std::min(frames - done, m.decodedFrames - m.used);
        std::memcpy(out + done * channels, m.decoded.data() + m.used * channels, n * channels * sizeof(int16_t));
        m.used += n;
        done += n;
    }
    return done;
}

// Queues every finished buffer again, in order, with what follows in the file.
void refill() {
    Music& m = music_;
    while (m.file && !m.broken) {
        ndspWaveBuf& wave = m.waves[m.next];
        if (wave.status != NDSP_WBUF_FREE && wave.status != NDSP_WBUF_DONE) return;
        int16_t* out = m.pcm + m.next * kBufferFrames * 2;
        const uint32_t n = fill(out, kBufferFrames);
        if (n == 0) {
            m.broken = true;
            return;
        }
        wave.data_vaddr = out;
        wave.nsamples = n;
        DSP_FlushDataCache(out, n * m.wav.channels * sizeof(int16_t));
        ndspChnWaveBufAdd(kMusicChannel, &wave);
        m.next = (m.next + 1) % kBuffers;
    }
}

void stopMusic() {
    Music& m = music_;
    ndspChnWaveBufClear(kMusicChannel);
    if (m.file) std::fclose(m.file);
    m.file = nullptr;
    m.path.clear();
    m.frame = m.decodedFrames = m.used = 0;
    m.next = 0;
    m.broken = false;
    for (ndspWaveBuf& w : m.waves) w = {};
}

void startMusic(const std::string& path) {
    Music& m = music_;
    m.path = path; // kept even if the file is unreadable: not tried again on every frame
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return;
    std::setvbuf(f, nullptr, _IOFBF, 16 * 1024);
    uint8_t head[4096];
    const size_t n = std::fread(head, 1, sizeof head, f);
    long size = 0;
    if (std::fseek(f, 0, SEEK_END) == 0) size = std::ftell(f);
    if (size <= 0 || !parseWav(head, n, size, m.wav) || std::fseek(f, m.wav.dataOffset, SEEK_SET) != 0) {
        std::fclose(f);
        return;
    }
    m.file = f;
    m.block.resize(m.wav.blockBytes);
    m.decoded.resize(m.wav.blockFrames * m.wav.channels);
    setup(kMusicChannel, m.wav.channels, m.wav.rate, kMusicVolume);
    refill();
}

// The DSP has finished a frame (every 5 ms): the thread checks the music's buffers.
void wake(void*) { LightEvent_Signal(&wake_); }

void run(void*) {
    while (!quit_) {
        LightEvent_Wait(&wake_);
        LightLock_Lock(&lock_);
        refill();
        LightLock_Unlock(&lock_);
    }
}

} // namespace

namespace audio {

bool init() {
    if (ready_) return true;
    if (R_FAILED(ndspInit())) return false;
    music_.pcm = static_cast<int16_t*>(linearAlloc(kBuffers * kBufferFrames * 2 * sizeof(int16_t)));
    LightEvent_Init(&wake_, RESET_ONESHOT);
    LightLock_Init(&lock_);
    // Above the main thread, on the same core: refilling the music goes before drawing or loading.
    s32 priority = 0x30;
    svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
    quit_ = false;
    thread_ = music_.pcm ? threadCreate(run, nullptr, 32 * 1024, std::clamp<s32>(priority - 1, 0x18, 0x3F), -2, false) : nullptr;
    if (!thread_) {
        if (music_.pcm) linearFree(music_.pcm);
        music_.pcm = nullptr;
        ndspExit();
        return false;
    }
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    for (int channel = 0; channel < kFirstEffect + kEffects; ++channel) ndspChnReset(channel);
    ndspSetCallback(wake, nullptr);
    ready_ = true;
    return true;
}

void exit() {
    if (!ready_) return;
    ndspSetCallback(nullptr, nullptr);
    quit_ = true;
    LightEvent_Signal(&wake_);
    threadJoin(thread_, U64_MAX);
    threadFree(thread_);
    stopMusic();
    stopEffects();
    ndspExit();
    linearFree(music_.pcm);
    music_.pcm = nullptr;
    ready_ = false;
}

bool ready() { return ready_; }

bool load(const std::string& file, Sound& out) {
    const auto* data = reinterpret_cast<const uint8_t*>(file.data());
    Wav wav;
    if (!parseWav(data, file.size(), file.size(), wav) || wav.frames == 0) return false;
    const size_t bytes = static_cast<size_t>(wav.frames) * wav.channels * sizeof(int16_t);
    auto* samples = static_cast<int16_t*>(linearAlloc(bytes));
    if (!samples) return false;
    decodeWav(wav, data, samples);
    DSP_FlushDataCache(samples, bytes);
    out = {samples, wav.frames, wav.channels, wav.rate};
    return true;
}

void release(Sound& sound) {
    if (sound.samples) linearFree(sound.samples);
    sound = {};
}

// On a free channel, or on the one that will be free the soonest.
void play(const Sound& sound) {
    if (!ready_ || !sound.samples) return;
    const int slot = static_cast<int>(std::min_element(busyUntil_, busyUntil_ + kEffects) - busyUntil_);
    const int channel = kFirstEffect + slot;
    ndspChnWaveBufClear(channel);
    setup(channel, sound.channels, sound.rate, kEffectVolume);
    ndspWaveBuf& wave = effects_[slot];
    wave = {};
    wave.data_vaddr = sound.samples;
    wave.nsamples = sound.frames;
    ndspChnWaveBufAdd(channel, &wave);
    busyUntil_[slot] = osGetTime() + static_cast<u64>(sound.frames) * 1000 / sound.rate + 1;
}

void stopEffects() {
    if (!ready_) return;
    for (int slot = 0; slot < kEffects; ++slot) {
        ndspChnWaveBufClear(kFirstEffect + slot);
        busyUntil_[slot] = 0;
    }
    svcSleepThread(20 * 1000 * 1000); // the DSP lets go of the samples at its next frames
}

void music(const std::string& path) {
    if (!ready_ || path == music_.path) return;
    LightLock_Lock(&lock_);
    stopMusic();
    if (!path.empty()) startMusic(path);
    LightLock_Unlock(&lock_);
}

} // namespace audio
