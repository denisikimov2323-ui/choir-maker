// Общие примитивы DSP. Без JUCE и без выделения памяти.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace choir {

constexpr float kPi = 3.14159265358979f;
constexpr int kChunk = 64;          // внутренний шаг управления, сэмплы
constexpr int kMaxVoices = 100;
constexpr int kMaxSources = 4;      // основной вход + 3 дополнительных дубля
constexpr int kNumParts = 4;        // S, A, T, B

inline float clampf(float x, float lo, float hi) { return std::min(hi, std::max(lo, x)); }
inline float dbToGain(float db) { return std::pow(10.0f, db * 0.05f); }
inline float semiToRatio(float s) { return std::pow(2.0f, s / 12.0f); }
inline float hzToMidi(float hz) { return 69.0f + 12.0f * std::log2(hz / 440.0f); }

// Детерминированный генератор (xorshift32): один и тот же seed = тот же хор.
struct Rng {
    uint32_t s = 1;
    void seed(uint32_t v) { s = v * 2654435761u ^ 0x9E3779B9u; if (s == 0) s = 1; next(); next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float)(next() >> 8) * (1.0f / 16777216.0f); }   // [0, 1)
    float bi() { return uni() * 2.0f - 1.0f; }                             // [-1, 1)
};

// Плавный случайный дрейф в диапазоне [-1, 1] (без скачков значения и наклона).
struct Drift {
    float from = 0, to = 0, phase = 1, inc = 0;
    void reset() { from = to = 0; phase = 1; inc = 0; }
    float tick(Rng& r, float dt) {
        phase += inc * dt;
        if (phase >= 1.0f) { from = to; to = r.bi(); inc = 1.0f / (0.25f + 0.9f * r.uni()); phase = 0.0f; }
        const float t = phase * phase * (3.0f - 2.0f * phase);
        return from + (to - from) * t;
    }
};

struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    float process(float x) {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void set(float nb0, float nb1, float nb2, float a0, float na1, float na2) {
        b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0;
    }
    void peak(float sr, float f, float q, float db) {
        const float A = std::pow(10.0f, db / 40.0f), w = 2 * kPi * std::min(f, sr * 0.45f) / sr;
        const float al = std::sin(w) / (2 * q), c = std::cos(w);
        set(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void highpass(float sr, float f) {
        const float w = 2 * kPi * std::min(f, sr * 0.45f) / sr, al = std::sin(w) / 1.414f, c = std::cos(w);
        set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void lowpass(float sr, float f) {
        const float w = 2 * kPi * std::min(f, sr * 0.45f) / sr, al = std::sin(w) / 1.414f, c = std::cos(w);
        set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
};

struct OnePole {
    float z = 0;
    float lp(float x, float a) { z += a * (x - z); return z; }
    static float coef(float sr, float hz) { return 1.0f - std::exp(-2 * kPi * std::min(hz, sr * 0.45f) / sr); }
};

} // namespace choir
