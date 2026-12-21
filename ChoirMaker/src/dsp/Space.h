// Reverb and Room Engine + Delay: ранние отражения, FDN-ревербератор, пинг-понг.
#pragma once
#include <array>
#include <vector>
#include "Common.h"

namespace choir {

struct DelayLine {
    std::vector<float> d; int w = 0, mask = 0;
    void prepare(int maxLen) {
        int n = 1; while (n <= maxLen) n <<= 1;
        d.assign((size_t)n, 0.0f); mask = n - 1; w = 0;
    }
    void clear() { std::fill(d.begin(), d.end(), 0.0f); }
    float read(int delay) const { return d[(size_t)((w - delay) & mask)]; }
    void push(float x) { d[(size_t)w] = x; w = (w + 1) & mask; }
};

class Space {
public:
    void prepare(double sampleRate) {
        sr = (float)sampleRate;
        for (auto& l : early) l.prepare((int)(0.12f * sr));
        for (auto& l : fdn) l.prepare((int)(0.12f * sr));
        for (auto& l : echo) l.prepare((int)(2.1f * sr));
        reset();
    }
    void reset() {
        for (auto& l : early) l.clear();
        for (auto& l : fdn) l.clear();
        for (auto& l : echo) l.clear();
        for (auto& f : damp) f.z = 0;
        room = reverb = delayAmt = 0; delaySamples = 0.375f * sr;
    }

    void process(float* L, float* R, int n, float tRoom, float tReverb, float tDelay, float delaySec) {
        static const float taps[2][6] = { { 7.3f, 11.9f, 17.1f, 23.7f, 31.3f, 41.9f },
                                          { 8.9f, 13.7f, 19.9f, 26.3f, 35.9f, 47.3f } };
        static const float lines[8] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 73.1f };
        room += 0.05f * (tRoom - room);
        reverb += 0.05f * (tReverb - reverb);
        delayAmt += 0.05f * (tDelay - delayAmt);
        const float dampA = OnePole::coef(sr, 7500.0f - 3500.0f * room);
        const float decay = 0.9f + 3.6f * room;        // время затухания, с
        std::array<int, 8> len{};
        std::array<float, 8> fb{};
        for (int k = 0; k < 8; ++k) {
            len[(size_t)k] = (int)(lines[k] * 0.001f * sr);
            fb[(size_t)k] = std::pow(10.0f, -3.0f * lines[k] * 0.001f / decay);
        }
        const float tSamples = clampf(delaySec, 0.05f, 2.0f) * sr;
        for (int i = 0; i < n; ++i) {
            const float in[2] = { L[i], R[i] };
            float er[2];
            for (int ch = 0; ch < 2; ++ch) {
                early[ch].push(in[ch]);
                float s = 0, g = 0.5f;
                for (int k = 0; k < 6; ++k) {
                    s += early[ch].read(1 + (int)(taps[ch][k] * (0.5f + 1.5f * room) * 0.001f * sr)) * ((k & 1) ? -g : g);
                    g *= 0.82f;
                }
                er[ch] = s;
            }
            // FDN 8x8 с матрицей Адамара
            std::array<float, 8> v{};
            for (int k = 0; k < 8; ++k) v[(size_t)k] = fdn[k].read(len[(size_t)k]);
            const float wetL = v[0] - v[2] + v[4] - v[6], wetR = v[1] - v[3] + v[5] - v[7];
            for (int h = 1; h < 8; h <<= 1)
                for (int a = 0; a < 8; a += h << 1)
                    for (int b = a; b < a + h; ++b) {
                        const float x = v[(size_t)b], y = v[(size_t)(b + h)];
                        v[(size_t)b] = x + y; v[(size_t)(b + h)] = x - y;
                    }
            for (int k = 0; k < 8; ++k)
                fdn[k].push(damp[k].lp(v[(size_t)k] * 0.35355339f, dampA) * fb[(size_t)k]
                            + (in[k & 1] + er[k & 1] * 0.5f) * 0.25f);

            delaySamples += 0.0005f * (tSamples - delaySamples);
            const float dl = echo[0].read((int)delaySamples), dr = echo[1].read((int)delaySamples);
            echo[0].push((in[0] + in[1]) * 0.5f + dr * 0.38f);
            echo[1].push(dl * 0.9f);

            L[i] = in[0] + er[0] * room * 0.55f + wetL * reverb * 0.9f + dl * delayAmt * 0.6f;
            R[i] = in[1] + er[1] * room * 0.55f + wetR * reverb * 0.9f + dr * delayAmt * 0.6f;
        }
    }

private:
    float sr = 48000, room = 0, reverb = 0, delayAmt = 0, delaySamples = 18000;
    DelayLine early[2], fdn[8], echo[2];
    OnePole damp[8];
};

} // namespace choir
