#include "ChoirEngine.h"

namespace choir {

void ChoirEngine::prepare(double sampleRate, int) {
    sr = (float)sampleRate;
    latency = (int)(0.058 * sampleRate);
    analyzers.reset(new SourceAnalyzer[kMaxSources]);
    for (int i = 0; i < kMaxSources; ++i) analyzers[i].prepare(sampleRate);
    unison.reset(new Voice[kMaxVoices]);
    harm.reset(new Voice[kMaxVoices]);
    for (int i = 0; i < kMaxVoices; ++i) { unison[i].prepare(); harm[i].prepare(); }
    space.prepare(sampleRate);
    for (auto& d : dryLine) d.prepare(latency + 8);
    for (int i = 0; i < kWindow; ++i) window[(size_t)i] = 0.5f - 0.5f * std::cos(2 * kPi * i / (kWindow - 1));
    reset();
}

void ChoirEngine::reset() {
    if (!analyzers) return;
    for (int i = 0; i < kMaxSources; ++i) analyzers[i].reset();
    seedInUse = p.seed;
    for (int i = 0; i < kMaxVoices; ++i) {
        unison[i].setup(p.seed, i, false, sr);
        harm[i].setup(p.seed, i, true, sr);
        singers[(size_t)i].on = false;
    }
    harmony.reset();
    space.reset();
    for (auto& d : dryLine) d.clear();
    for (int c = 0; c < 2; ++c) { hp[c].reset(); lp[c].reset(); pres[c].reset(); body[c].reset(); }
    profileInUse = -1;
    now = 0; frameSlot = 0; unvoicedFor = 1 << 20; noteCandidateCount = 0;
    current = Frame{};
    frames.fill(Frame{});
    wetGain = p.wet; dryGain = p.dry; outGain = dbToGain(p.outputDb); width = p.width;
    norm = 0; limiter = 1;
}

void ChoirEngine::setParams(const Params& np) {
    p = np;
    if (p.seed != seedInUse && analyzers) {      // новый seed: новый состав хора
        seedInUse = p.seed;
        for (int i = 0; i < kMaxVoices; ++i) {
            unison[i].setup(p.seed, i, false, sr);
            harm[i].setup(p.seed, i, true, sr);
        }
    }
}

void ChoirEngine::process(const float* const* sources, int numSources,
                          const float* dryL, const float* dryR, float* outL, float* outR, int numSamples) {
    numSources = std::max(1, std::min(numSources, kMaxSources));
    for (int off = 0; off < numSamples; off += kChunk) {
        const int n = std::min(kChunk, numSamples - off);
        const float* src[kMaxSources];
        for (int s = 0; s < numSources; ++s) src[s] = sources[s] ? sources[s] + off : zeros;
        processChunk(src, numSources, dryL + off, dryR + off, outL + off, outR + off, n);
    }
}

void ChoirEngine::updateFrame(int) {
    const SourceAnalyzer& lead = analyzers[0];
    const float hz = lead.frequency();
    current.voiced = hz > 0;
    if (current.voiced) {
        current.midi = hzToMidi(hz);
        const int rounded = (int)std::lround(current.midi);
        const bool fresh = unvoicedFor > (int64_t)(0.06f * sr);
        // гистерезис: не дёргаем ноту на вибрато и переходах
        if (std::fabs(current.midi - (float)current.note) > 0.65f) noteCandidateCount += 1.0f;
        else noteCandidateCount = 0;
        if (fresh || noteCandidateCount > 0.022f * sr / kChunk) {
            current.note = rounded;
            ++current.noteId;
            noteCandidateCount = 0;
        }
        unvoicedFor = 0;
        detectedMidi = current.midi;
    } else {
        unvoicedFor += kChunk;
        detectedMidi = -1.0f;
    }
    current.chord = harmony.make(current.note, p);

    const int64_t slot = std::max<int64_t>(0, now - lead.lag()) / kChunk;
    while (frameSlot <= slot) frames[(size_t)(frameSlot++ % kFrames)] = current;
}

void ChoirEngine::processChunk(const float* const* src, int numSources, const float* dl, const float* dr,
                               float* outL, float* outR, int n) {
    float inL[kChunk], inR[kChunk];
    for (int i = 0; i < n; ++i) { inL[i] = dl[i]; inR[i] = dr[i]; }

    int live[kMaxSources] = { 0 };
    int numLive = 1;
    for (int s = 0; s < kMaxSources; ++s) {
        analyzers[s].push(s < numSources ? src[s] : zeros, n);
        if (s > 0 && s < numSources && analyzers[s].active()) live[numLive++] = s;
    }
    updateFrame(n);

    const Profile& prof = profileAt(p.profile);
    if (p.profile != profileInUse) {
        profileInUse = p.profile;
        for (int c = 0; c < 2; ++c) {
            hp[c].highpass(sr, prof.highpass);
            lp[c].lowpass(sr, prof.lowpass);
            pres[c].peak(sr, 3100.0f, 0.8f, prof.presenceDb);
            body[c].peak(sr, 230.0f, 0.8f, prof.bodyDb);
        }
    }

    // сколько голосов в каждом движке
    const int cap = std::max(1, std::min(p.voices, kMaxVoices));
    int nU = p.mode == Mode::Harmony ? 0 : std::max(0, std::min(p.unisonVoices, kMaxVoices));
    int nH = p.mode == Mode::Unison ? 0 : std::max(0, std::min(p.harmonyVoices, kMaxVoices));
    if (nU + nH > cap) {
        const int total = nU + nH;
        nU = (int)std::lround((double)cap * nU / total);
        nH = cap - nU;
    }

    float L[kChunk] = {}, R[kChunk] = {};
    VoiceContext c{ &p, &prof, nullptr, frames.data(), kFrames, now, latency, sr, window.data(), kWindow };
    for (int i = 0; i < kMaxVoices; ++i) {
        c.src = &analyzers[live[i % numLive]];
        unison[i].render(c, i < nU ? 1.0f : 0.0f, L, R, n);
        const PartParams& part = p.parts[i % kNumParts];
        const float hg = (i < nH && part.enabled) ? dbToGain(part.levelDb) : 0.0f;
        harm[i].render(c, hg, L, R, n);
    }

    // нормировка громкости по числу некоррелированных голосов
    const float targetNorm = 1.5f / std::sqrt((float)std::max(2, nU + nH));
    norm = norm <= 0 ? targetNorm : norm + 0.03f * (targetNorm - norm);
    for (int i = 0; i < n; ++i) {
        L[i] = body[0].process(pres[0].process(lp[0].process(hp[0].process(L[i] * norm))));
        R[i] = body[1].process(pres[1].process(lp[1].process(hp[1].process(R[i] * norm))));
    }

    space.process(L, R, n, p.room, clampf(p.reverb + prof.reverbAdd, 0.0f, 1.0f), p.delay, p.delayTimeSec);

    float peak = 0;
    const float tOut = dbToGain(p.outputDb);
    for (int i = 0; i < n; ++i) {
        wetGain += 0.002f * (p.wet - wetGain);
        dryGain += 0.002f * (p.dry - dryGain);
        outGain += 0.002f * (tOut - outGain);
        width += 0.002f * (p.width - width);
        const float mid = 0.5f * (L[i] + R[i]), side = 0.5f * (L[i] - R[i]) * width;
        dryLine[0].push(inL[i]);
        dryLine[1].push(inR[i]);
        float l = ((mid + side) * wetGain + dryLine[0].read(latency + 1) * dryGain) * outGain;
        float r = ((mid - side) * wetGain + dryLine[1].read(latency + 1) * dryGain) * outGain;
        // защита от клиппинга: быстрый лимитер + мягкое колено
        const float m = std::max(std::fabs(l), std::fabs(r));
        const float need = m > 0.95f ? 0.95f / m : 1.0f;
        limiter = need < limiter ? need : limiter + 0.0002f * (need - limiter);
        l = clampf(l * limiter, -0.98f, 0.98f);
        r = clampf(r * limiter, -0.98f, 0.98f);
        peak = std::max(peak, std::max(std::fabs(l), std::fabs(r)));
        outL[i] = l;
        outR[i] = r;
    }
    outputPeak = std::max(peak, outputPeak.load() * 0.95f);

    for (int i = 0; i < kMaxVoices; ++i) {       // для "сцены" в интерфейсе
        SingerView& v = singers[(size_t)i];
        const bool isU = i < nU, isH = !isU && i < nU + nH;
        const Voice* voice = isU ? &unison[i] : isH ? &harm[i - nU] : nullptr;
        v.on = voice != nullptr;
        if (voice) {
            v.level = voice->levelNow();
            v.pan = voice->panNow();
            v.part = isH ? voice->partIndex() : -1;
        }
    }
    now += n;
}

} // namespace choir
