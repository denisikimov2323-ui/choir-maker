// Pitch Detection Engine: YIN на прореженном сигнале.
#pragma once
#include <vector>
#include "Common.h"

namespace choir {

class PitchDetector {
public:
    void prepare(double sampleRate) {
        sr = (float)sampleRate;
        decim = std::max(1, (int)std::lround(sr / 12000.0f));
        dsr = sr / decim;
        tauMin = std::max(2, (int)(dsr / 1000.0f));
        tauMax = (int)(dsr / 65.0f) + 1;
        window = tauMax * 2;
        ring.assign(2048, 0.0f);
        lin.assign((size_t)(window + tauMax + 2), 0.0f);
        diff.assign((size_t)(tauMax + 2), 0.0f);
        reset();
    }
    void reset() {
        std::fill(ring.begin(), ring.end(), 0.0f);
        write = 0; acc = 0; count = 0; lpA.z = lpB.z = 0;
        aa = OnePole::coef(sr, dsr * 0.35f);
    }
    void push(float x) {
        x = lpB.lp(lpA.lp(x, aa), aa);
        acc += x;
        if (++count == decim) {
            ring[(size_t)write] = acc / decim;
            write = (write + 1) & 2047;
            count = 0; acc = 0;
        }
    }
    // Задержка оценки относительно входа, в сэмплах.
    int lagSamples() const { return (window + tauMax) / 2 * decim; }

    // Возвращает частоту в Гц или 0 для глухих/тихих участков.
    float detect() {
        const int n = window + tauMax;
        float energy = 0;
        for (int i = 0; i < n; ++i) {
            lin[(size_t)i] = ring[(size_t)((write - n + i + 4096) & 2047)];
            energy += lin[(size_t)i] * lin[(size_t)i];
        }
        if (energy / n < 1.0e-6f) return 0.0f;
        float running = 0;
        diff[0] = 1.0f;
        for (int tau = 1; tau <= tauMax; ++tau) {
            float d = 0;
            for (int i = 0; i < window; ++i) {
                const float e = lin[(size_t)i] - lin[(size_t)(i + tau)];
                d += e * e;
            }
            running += d;
            diff[(size_t)tau] = running > 0 ? d * tau / running : 1.0f;
        }
        int best = -1;
        for (int tau = tauMin; tau < tauMax; ++tau) {
            if (diff[(size_t)tau] < 0.18f) {
                while (tau + 1 < tauMax && diff[(size_t)(tau + 1)] < diff[(size_t)tau]) ++tau;
                best = tau;
                break;
            }
        }
        if (best < 0) return 0.0f;
        const float a = diff[(size_t)(best - 1)], b = diff[(size_t)best], c = diff[(size_t)(best + 1)];
        const float den = a - 2 * b + c;
        const float shift = std::fabs(den) > 1.0e-9f ? clampf(0.5f * (a - c) / den, -1.0f, 1.0f) : 0.0f;
        return dsr / (best + shift);
    }

private:
    float sr = 48000, dsr = 12000, aa = 0.5f, acc = 0;
    int decim = 4, tauMin = 12, tauMax = 185, window = 370, write = 0, count = 0;
    OnePole lpA, lpB;
    std::vector<float> ring, lin, diff;
};

} // namespace choir
