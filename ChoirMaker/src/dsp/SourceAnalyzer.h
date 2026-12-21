// Анализ одного вокального источника: буфер, высота тона, питч-метки для PSOLA.
#pragma once
#include <vector>
#include "PitchDetector.h"

namespace choir {

struct Mark { int64_t pos; float period; bool voiced; };

class SourceAnalyzer {
public:
    static constexpr int kBufBits = 18, kBuf = 1 << kBufBits, kMask = kBuf - 1;
    static constexpr int kMarks = 4096, kMarkMask = kMarks - 1;

    void prepare(double sampleRate) {
        sr = (float)sampleRate;
        buf.assign(kBuf, 0.0f);
        periods.assign(kBuf / kChunk, 0.0f);
        marks.assign(kMarks, Mark{0, 1.0f, false});
        det.prepare(sampleRate);
        reset();
    }
    void reset() {
        std::fill(buf.begin(), buf.end(), 0.0f);
        std::fill(periods.begin(), periods.end(), 0.0f);
        det.reset();
        written = 0; numMarks = 1; marks[0] = { 0, sr * 0.005f, false };
        sinceDetect = 0; f0 = 0; h1 = h2 = 0; rms = 0; holdSamples = 0; periodSlot = 0;
    }

    void push(const float* x, int n) {
        float e = 0;
        for (int i = 0; i < n; ++i) {
            buf[(size_t)((written + i) & kMask)] = x[i];
            det.push(x[i]);
            e += x[i] * x[i];
        }
        rms = std::sqrt(e / std::max(1, n));
        holdSamples = rms > 0.0005f ? (int64_t)(sr * 1.5f) : std::max<int64_t>(0, holdSamples - n);
        written += n;
        sinceDetect += n;
        if (sinceDetect >= 256) {
            sinceDetect = 0;
            const float h = det.detect();
            // медиана трёх оценок подавляет одиночные октавные ошибки
            const float med = std::max(std::min(h1, h2), std::min(std::max(h1, h2), h));
            h2 = h1; h1 = h;
            f0 = med;
        }
        const int64_t at = std::max<int64_t>(0, written - det.lagSamples());
        const int64_t slot = at / kChunk;
        while (periodSlot <= slot) periods[(size_t)(periodSlot++ % (int64_t)periods.size())] = f0 > 0 ? sr / f0 : 0.0f;
        makeMarks(at);
    }

    float sampleAt(double p) const {
        const int64_t i = (int64_t)p;
        const float fr = (float)(p - (double)i);
        const float a = buf[(size_t)(i & kMask)], b = buf[(size_t)((i + 1) & kMask)];
        return a + (b - a) * fr;
    }
    const Mark& mark(int64_t i) const { return marks[(size_t)(i & kMarkMask)]; }
    int64_t markCount() const { return numMarks; }
    float frequency() const { return f0; }
    bool active() const { return holdSamples > 0; }
    int lag() const { return det.lagSamples(); }

private:
    float at(int64_t i) const { return buf[(size_t)(i & kMask)]; }

    void makeMarks(int64_t limit) {
        for (;;) {
            const Mark last = marks[(size_t)((numMarks - 1) & kMarkMask)];
            const float T = periods[(size_t)((last.pos / kChunk) % (int64_t)periods.size())];
            const bool voiced = T > 0;
            const float p = voiced ? T : sr * 0.005f;
            if (last.pos + (int64_t)(p * 1.7f) + 2 >= limit) return;
            int64_t next = last.pos + (int64_t)p;
            if (voiced) {
                const int half = (int)(p * 0.5f);
                if (!last.voiced) {                      // начало ноты: привязка к пику
                    float peak = -1.0e9f;
                    for (int k = half; k < half + (int)p; ++k)
                        if (at(last.pos + k) > peak) { peak = at(last.pos + k); next = last.pos + k; }
                } else {                                 // выравнивание по корреляции
                    const int lo = (int)(p * 0.86f), hi = (int)(p * 1.16f);
                    float best = -1.0e9f; int bestK = (int)p;
                    for (int k = lo; k <= hi; k += 2) {
                        const float c = correlate(last.pos, last.pos + k, half, 2);
                        if (c > best) { best = c; bestK = k; }
                    }
                    const int coarse = bestK;
                    for (int k = coarse - 1; k <= coarse + 1; k += 2) {
                        const float c = correlate(last.pos, last.pos + k, half, 2);
                        if (c > best) { best = c; bestK = k; }
                    }
                    next = last.pos + bestK;
                }
            }
            next = std::max(next, last.pos + 16);
            marks[(size_t)(numMarks & kMarkMask)] = { next, voiced ? (float)(next - last.pos) : p, voiced };
            if (voiced && !last.voiced) marks[(size_t)(numMarks & kMarkMask)].period = p;
            ++numMarks;
        }
    }
    float correlate(int64_t a, int64_t b, int half, int step) const {
        float ab = 0, aa = 1.0e-9f, bb = 1.0e-9f;
        for (int i = -half; i < half; i += step) {
            const float x = at(a + i), y = at(b + i);
            ab += x * y; aa += x * x; bb += y * y;
        }
        return ab / std::sqrt(aa * bb);
    }

    float sr = 48000, f0 = 0, h1 = 0, h2 = 0, rms = 0;
    int sinceDetect = 0;
    int64_t written = 0, numMarks = 1, holdSamples = 0, periodSlot = 0;
    std::vector<float> buf, periods;
    std::vector<Mark> marks;
    PitchDetector det;
};

} // namespace choir
