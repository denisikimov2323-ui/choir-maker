// Синтетический "певец" для тестов и демо: глоттальный импульс + три форманты.
#pragma once
#include <vector>
#include "../src/dsp/Common.h"

namespace synth {
using namespace choir;

struct Note { int midi; float beats; int vowel; };

inline std::vector<float> sing(const std::vector<Note>& notes, float sr, float bpm = 76.0f, float vib = 0.18f) {
    // форманты гласных А, О, Э, У
    static const float F[4][3] = { { 800, 1150, 2900 }, { 450, 800, 2830 }, { 500, 1750, 2500 }, { 325, 700, 2530 } };
    std::vector<float> out;
    Rng rng; rng.seed(77);
    float phase = 0, t = 0, f[3] = { 800, 1150, 2900 }, midi = notes.empty() ? 60.0f : (float)notes[0].midi;
    float y1[3] = {}, y2[3] = {}, prevG = 0;
    for (const auto& nt : notes) {
        const int len = (int)(nt.beats * 60.0f / bpm * sr);
        for (int i = 0; i < len; ++i, t += 1.0f / sr) {
            const bool rest = nt.midi <= 0;
            const float pos = (float)i / sr, left = (float)(len - i) / sr;
            const float env = rest ? 0.0f : std::min({ 1.0f, pos / 0.05f, left / 0.07f });
            if (!rest) midi += (nt.midi - midi) * (1.0f - std::exp(-1.0f / (0.03f * sr)));
            const float m = midi + vib * std::min(1.0f, pos / 0.4f) * std::sin(2 * kPi * 5.4f * t);
            phase += 440.0f * semiToRatio(m - 69.0f) / sr;
            phase -= std::floor(phase);
            float g = phase < 0.4f ? 0.5f * (1 - std::cos(kPi * phase / 0.4f))
                    : phase < 0.56f ? std::cos(kPi * 0.5f * (phase - 0.4f) / 0.16f) : 0.0f;
            const float src = (g - prevG) * 12.0f + rng.bi() * 0.006f;
            prevG = g;
            float s = 0;
            for (int k = 0; k < 3; ++k) {
                if (!rest) f[k] += (F[nt.vowel][k] - f[k]) * 0.0006f;
                const float bw = 80.0f + 40.0f * k;
                const float r = std::exp(-kPi * bw / sr), c = 2 * r * std::cos(2 * kPi * f[k] / sr);
                const float y = src * (1 - r) + c * y1[k] - r * r * y2[k];
                y2[k] = y1[k]; y1[k] = y;
                s += y * (k == 0 ? 1.0f : k == 1 ? 0.6f : 0.35f);
            }
            out.push_back(s * env * 0.9f);
        }
    }
    float peak = 1e-6f;
    for (float v : out) peak = std::max(peak, std::fabs(v));
    for (float& v : out) v *= 0.6f / peak;
    return out;
}
} // namespace synth
