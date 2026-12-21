// Voice Variation + Humanization + Voice Rendering: один "певец".
#pragma once
#include <vector>
#include "Frame.h"
#include "Profiles.h"
#include "SourceAnalyzer.h"

namespace choir {

// Постоянные черты певца: задаются seed и не меняются.
struct Traits {
    float pan, detune, formant, timing, gainDb, vibRate, vibDepth, vibPhase,
          eq1f, eq1g, eq2f, eq2g, scoop, attack, glide, depth, octave, breath, lag;
};

struct VoiceContext {
    const Params* p;
    const Profile* prof;
    const SourceAnalyzer* src;
    const Frame* frames;
    int numFrames;
    int64_t now;          // абсолютное время начала чанка
    int latency;
    float sr;
    const float* window;  // таблица Ханна
    int windowSize;
};

class Voice {
public:
    static constexpr int kAcc = 1 << 14, kAccMask = kAcc - 1;

    void prepare() { acc.assign(kAcc, 0.0f); }

    void setup(uint32_t seed, int index, bool harmony, float sr) {
        rng.seed(seed * 1009u + (uint32_t)index * 7919u + (harmony ? 500009u : 17u));
        isHarmony = harmony;
        part = index % kNumParts;
        // панорама: равномерно по сцене (золотое сечение), а не случайными кучами
        const float g = std::fmod((index + 0.5f) * 0.6180339887f, 1.0f);
        tr.pan = g * 2.0f - 1.0f;
        tr.detune = rng.bi();
        tr.formant = 0.5f * (rng.bi() + rng.bi());
        tr.timing = rng.uni();
        tr.gainDb = rng.bi();
        tr.vibRate = rng.bi();
        tr.vibDepth = rng.uni();
        tr.vibPhase = rng.uni();
        tr.eq1f = 380.0f * std::pow(3.2f, rng.uni());
        tr.eq1g = rng.bi();
        tr.eq2f = 1900.0f * std::pow(2.3f, rng.uni());
        tr.eq2g = rng.bi();
        tr.scoop = rng.uni();
        tr.attack = rng.uni();
        tr.glide = rng.uni();
        tr.depth = rng.uni();
        tr.octave = std::fmod((index + 0.5f) * 0.7548776662f, 1.0f);  // доли октав профиля
        tr.breath = rng.uni();
        tr.lag = rng.uni();
        eq1.peak(sr, tr.eq1f, 1.4f, tr.eq1g * 5.0f);
        eq2.peak(sr, tr.eq2f, 1.8f, tr.eq2g * 6.0f);
        drPitch.reset(); drForm.reset(); drTime.reset(); drAmp.reset();
        vibPhase = tr.vibPhase;
        reset();
    }

    void reset() {
        std::fill(acc.begin(), acc.end(), 0.0f);
        eq1.reset(); eq2.reset(); air.z = 0; brLp.z = 0;
        nextSynth = -1.0; cursor = 0; gain = 0; env = 0; scoopNow = 0; lastNoteId = 0;
        offset = 0; offsetInit = false; level = 0;
    }

    bool silent() const { return gain < 1.0e-4f; }
    float levelNow() const { return level; }
    float panNow() const { return pan; }
    int partIndex() const { return part; }

    // target: желаемая громкость (0 = голос выключен). Результат прибавляется к L/R.
    void render(const VoiceContext& c, float target, float* L, float* R, int n) {
        if (target <= 0.0f && silent()) {
            if (nextSynth >= 0) reset();
            return;
        }
        const Params& p = *c.p;
        const Profile& pr = *c.prof;
        const float sr = c.sr, dt = n / sr;
        const float human = p.humanize;

        const float dPitch = drPitch.tick(rng, dt * (0.7f + human));
        const float dForm = drForm.tick(rng, dt * 0.6f);
        const float dTime = drTime.tick(rng, dt * 0.5f);
        const float dAmp = drAmp.tick(rng, dt);
        vibPhase += dt * (pr.vibratoRate + tr.vibRate * 0.7f);
        vibPhase -= std::floor(vibPhase);

        // задержка исполнения этого певца относительно ведущего
        const float depthPos = tr.depth * p.depth;
        const float lagMs = p.timing * (tr.timing * 38.0f + dTime * 6.0f + 6.0f) + depthPos * 9.0f;
        const double delay = c.latency + std::max(0.0f, lagMs) * 0.001 * sr;

        const Frame& f = frameAt(c, (double)c.now - delay);
        if (f.noteId != lastNoteId) {          // новая нота: "подъезд" снизу
            lastNoteId = f.noteId;
            scoopNow = -p.character * (0.2f + tr.scoop) * (0.3f + 0.7f * rng.uni()) * 0.9f;
        }
        scoopNow *= std::exp(-dt / (0.05f + 0.09f * tr.glide));

        // музыкальный интервал этой партии с плавным переходом между нотами
        float want = 0.0f;
        bool sounding = true;
        if (isHarmony) {
            sounding = f.chord.on[(size_t)part];
            if (sounding) {
                want = (float)(f.chord.note[(size_t)part] - f.note);
                if (f.voiced) want -= 0.35f * (f.midi - (float)f.note);
            }
        } else {
            if (tr.octave < pr.octDown) want = -12.0f;
            else if (tr.octave > 1.0f - pr.octUp) want = 12.0f;
        }
        if (!offsetInit) { offset = want; offsetInit = true; }
        else if (sounding) {
            const float tau = 0.001f * (p.glideMs * (0.6f + 0.8f * tr.glide)) + 1.0e-4f;
            offset += (want - offset) * (1.0f - std::exp(-dt / tau));
        }

        const float cents = p.detune * pr.detune * (tr.detune * 0.85f + 0.4f * human * dPitch);
        const float vibCents = pr.vibrato * p.character * (6.0f + 26.0f * tr.vibDepth)
                             * std::sin(2 * kPi * vibPhase);
        const float ratio = semiToRatio(offset + scoopNow + (cents + vibCents) * 0.01f);
        const float formant = clampf(semiToRatio(p.formant + pr.formant + tr.formant * pr.formantSpread
                                                 + dForm * 0.35f * human), 0.6f, 1.7f);

        synthesize(c, delay, ratio, formant, n);

        // артикуляция: у каждого своя атака
        const float attackS = 0.001f * pr.attackMs * (0.4f + 1.4f * tr.attack * (0.3f + p.character));
        const float kA = 1.0f - std::exp(-1.0f / (attackS * sr));
        const float kR = 1.0f - std::exp(-1.0f / (0.06f * sr));
        const float want01 = (sounding && target > 0) ? 1.0f : 0.0f;

        const float amp = dbToGain(tr.gainDb * 3.0f * (0.3f + human) + dAmp * 2.0f * human)
                        * (1.0f - 0.45f * depthPos) * (target > 0 ? target : lastTarget);
        if (target > 0) lastTarget = target;
        pan = clampf(tr.pan * p.spread + (isHarmony ? p.parts[part].pan : 0.0f), -1.0f, 1.0f);
        const float angle = (pan + 1.0f) * 0.25f * kPi;
        const float gl = std::cos(angle), gr = std::sin(angle);
        const float airA = OnePole::coef(sr, 18000.0f - 12000.0f * depthPos);
        const float breath = pr.breath * (0.4f + 1.2f * tr.breath);
        const float brA = OnePole::coef(sr, 2500.0f);

        const int64_t start = c.now;
        float peak = 0;
        for (int i = 0; i < n; ++i) {
            const size_t idx = (size_t)((start + i) & kAccMask);
            float x = acc[idx];
            acc[idx] = 0.0f;
            env += 0.004f * (std::fabs(x) - env);
            if (breath > 0) { const float w = rng.bi(); x += (w - brLp.lp(w, brA)) * env * breath * 2.0f; }
            x = air.lp(eq2.process(eq1.process(x)), airA);
            gain += (want01 > gain ? kA : kR) * (want01 - gain);
            const float y = x * gain * amp;
            peak = std::max(peak, std::fabs(y));
            L[i] += y * gl;
            R[i] += y * gr;
        }
        level = std::max(peak, level * 0.9f);
    }

private:
    const Frame& frameAt(const VoiceContext& c, double t) const {
        const int64_t slot = std::max<int64_t>(0, (int64_t)t / kChunk);
        return c.frames[slot % c.numFrames];
    }

    // TD-PSOLA: шаг гранул задаёт высоту, скорость чтения гранулы задаёт форманты.
    void synthesize(const VoiceContext& c, double delay, float ratio, float formant, int n) {
        const SourceAnalyzer& s = *c.src;
        const double end = (double)(c.now + n);
        if (nextSynth < 0) {
            nextSynth = (double)c.now + rng.uni() * 0.005 * c.sr;
            cursor = std::max<int64_t>(0, s.markCount() - 1);
        }
        if (cursor < s.markCount() - SourceAnalyzer::kMarks + 16) cursor = s.markCount() - SourceAnalyzer::kMarks + 16;
        const float maxHalf = 0.022f * c.sr;
        int guard = 0;
        while (nextSynth - maxHalf < end && ++guard < 256) {
            const double a = nextSynth - delay;
            while (cursor > 0 && (double)s.mark(cursor).pos > a
                   && cursor > s.markCount() - SourceAnalyzer::kMarks + 16) --cursor;
            while (cursor + 1 < s.markCount() && (double)s.mark(cursor + 1).pos <= a) ++cursor;
            int64_t use = cursor;
            if (use + 1 < s.markCount() && (double)s.mark(use + 1).pos - a < a - (double)s.mark(use).pos) ++use;
            const Mark m = s.mark(use);

            const float T = clampf(m.period, 16.0f, c.sr / 65.0f);
            const float r = m.voiced ? ratio : 1.0f;
            const float step = clampf(T / r, 16.0f, 0.03f * c.sr);
            float half = T / formant;
            half = clampf(std::max(half, step * 0.6f), 8.0f, maxHalf);
            const float g = std::min(1.3f, step / half);
            // глухие звуки: каждый певец берёт чуть другой участок, чтобы не было фланжера
            const double jitter = m.voiced ? 0.0 : (rng.uni() - 0.5) * 0.006 * c.sr;
            const double centre = (double)m.pos + jitter;

            const int64_t first = std::max<int64_t>(c.now, (int64_t)std::ceil(nextSynth - half));
            const int64_t last = (int64_t)std::floor(nextSynth + half);
            const float wScale = (c.windowSize - 1) / (2.0f * half);
            for (int64_t t = first; t <= last; ++t) {
                const float rel = (float)((double)t - nextSynth);
                int w = (int)((rel + half) * wScale);
                w = std::max(0, std::min(c.windowSize - 1, w));
                const double read = centre + rel * formant;
                if (read < 0) continue;
                acc[(size_t)(t & kAccMask)] += g * c.window[w] * s.sampleAt(read);
            }
            const float jit = m.voiced ? 1.0f + rng.bi() * 0.006f * c.p->humanize
                                       : 1.0f + rng.bi() * 0.3f;
            nextSynth += step * jit;
        }
    }

    std::vector<float> acc;
    Traits tr{};
    Rng rng;
    Drift drPitch, drForm, drTime, drAmp;
    Biquad eq1, eq2;
    OnePole air, brLp;
    bool isHarmony = false, offsetInit = false;
    int part = 0;
    uint32_t lastNoteId = 0;
    double nextSynth = -1.0;
    int64_t cursor = 0;
    float vibPhase = 0, scoopNow = 0, offset = 0, gain = 0, env = 0, level = 0, pan = 0, lastTarget = 0;
};

} // namespace choir
