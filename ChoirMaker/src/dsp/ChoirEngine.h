// Главный движок: связывает модули и смешивает выход (Output Mixing Engine).
#pragma once
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include "Space.h"
#include "Voice.h"

namespace choir {

struct SingerView { std::atomic<float> level{0}, pan{0}; std::atomic<int> part{-1}; std::atomic<bool> on{false}; };

class ChoirEngine {
public:
    void prepare(double sampleRate, int maxBlock);
    void reset();
    // Задержка плагина в сэмплах (DAW компенсирует её автоматически).
    int latencySamples() const { return latency; }

    void setParams(const Params& np);
    void noteOn(int n) { harmony.noteOn(n); }
    void noteOff(int n) { harmony.noteOff(n); }
    void allNotesOff() { harmony.allNotesOff(); }

    // sources[0] - основной моно-вход; sources[1..3] - дополнительные дубли или nullptr.
    // outL/outR могут совпадать с входными буферами хоста: входы копируются раньше записи.
    void process(const float* const* sources, int numSources,
                 const float* dryL, const float* dryR, float* outL, float* outR, int numSamples);

    std::array<SingerView, kMaxVoices> singers;
    std::atomic<float> detectedMidi{-1.0f}, outputPeak{0.0f};

private:
    void processChunk(const float* const* src, int numSources, const float* dl, const float* dr,
                      float* outL, float* outR, int n);
    void updateFrame(int n);

    static constexpr int kFrames = 4096, kWindow = 2048;
    float sr = 48000;
    int latency = 2640;
    Params p;
    uint32_t seedInUse = 0;
    int64_t now = 0, frameSlot = 0;

    std::unique_ptr<SourceAnalyzer[]> analyzers;
    std::unique_ptr<Voice[]> unison, harm;
    HarmonyEngine harmony;
    Frame current;
    std::array<Frame, kFrames> frames{};
    float noteCandidateCount = 0;
    int64_t unvoicedFor = 0;

    Space space;
    Biquad hp[2], lp[2], pres[2], body[2];
    int profileInUse = -1;
    DelayLine dryLine[2];
    std::array<float, kWindow> window{};
    float wetGain = 0, dryGain = 0, outGain = 1, width = 1, norm = 1, limiter = 1;
    float zeros[kChunk] = {};
};

} // namespace choir
