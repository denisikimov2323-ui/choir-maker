// Автотесты DSP-ядра (без JUCE). Запуск: choir_tests [папка_для_демо_wav]
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <string>
#include <vector>
#include "../src/dsp/ChoirEngine.h"
#include "synth.h"

using namespace choir;

static std::atomic<bool> gWatch{false};
static std::atomic<int> gAllocs{0};
void* operator new(std::size_t n) {
    if (gWatch) ++gAllocs;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

static int failures = 0;
static void check(bool ok, const char* name, double value = 0) {
    std::printf("[%s] %s (%.4f)\n", ok ? " OK " : "FAIL", name, value);
    if (!ok) ++failures;
}

static const float SR = 48000.0f;
struct Stereo { std::vector<float> l, r; };

static Stereo run(const std::vector<float>& in, Params p, int block = 256,
                  void (*change)(ChoirEngine&, Params&, size_t) = nullptr) {
    auto e = std::make_unique<ChoirEngine>();
    e->setParams(p);
    e->prepare(SR, block);
    Stereo o{ std::vector<float>(in.size()), std::vector<float>(in.size()) };
    for (size_t i = 0; i < in.size(); i += (size_t)block) {
        const int n = (int)std::min((size_t)block, in.size() - i);
        if (change) change(*e, p, i);
        e->setParams(p);
        const float* src[1] = { in.data() + i };
        gWatch = true;
        e->process(src, 1, src[0], src[0], o.l.data() + i, o.r.data() + i, n);
        gWatch = false;
    }
    return o;
}

// доля энергии на частоте hz (алгоритм Гёрцеля)
static double goertzel(const std::vector<float>& x, size_t from, size_t len, double hz) {
    const double c = 2 * std::cos(2 * 3.14159265358979 * hz / SR);
    double a = 0, b = 0;
    for (size_t i = 0; i < len; ++i) {
        const double w = 0.5 - 0.5 * std::cos(2 * 3.14159265358979 * i / len);
        const double s = x[from + i] * w + c * a - b;
        b = a; a = s;
    }
    return std::sqrt(std::max(0.0, a * a + b * b - c * a * b)) / len;
}
// сила ноты: первые три гармоники, с допуском на детюн
static double noteStrength(const std::vector<float>& x, int midi) {
    const double f = 440.0 * std::pow(2.0, (midi - 69) / 12.0);
    double best = 0;
    for (double c = -30; c <= 30; c += 5) {
        double s = 0;
        for (int h = 1; h <= 3; ++h) s += goertzel(x, (size_t)(SR * 1.0), (size_t)SR, f * h * std::pow(2.0, c / 1200));
        best = std::max(best, s);
    }
    return best;
}
static double rms(const std::vector<float>& x) {
    double e = 0;
    for (float v : x) e += (double)v * v;
    return std::sqrt(e / std::max<size_t>(1, x.size()));
}
static double maxStep(const std::vector<float>& x, size_t from, size_t to) {
    double m = 0;
    for (size_t i = from + 1; i < to; ++i) m = std::max(m, (double)std::fabs(x[i] - x[i - 1]));
    return m;
}

static void writeWav(const std::string& path, const Stereo& s) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    const uint32_t data = (uint32_t)s.l.size() * 4;
    std::fwrite("RIFF", 1, 4, f); u32(36 + data); std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16(2); u32(48000); u32(48000 * 4); u16(4); u16(16);
    std::fwrite("data", 1, 4, f); u32(data);
    for (size_t i = 0; i < s.l.size(); ++i) {
        u16((uint16_t)(int16_t)(clampf(s.l[i], -1, 1) * 32767));
        u16((uint16_t)(int16_t)(clampf(s.r[i], -1, 1) * 32767));
    }
    std::fclose(f);
}

int main(int argc, char** argv) {
    const auto held = synth::sing({ { 64, 4.0f, 0 } }, SR, 76, 0.05f);   // E4

    Params base;
    base.reverb = 0; base.room = 0; base.profile = 9;

    {   // 1, 4: унисон — различимые слои, а не копии с задержкой
        Params p = base; p.unisonVoices = 8; p.width = 1.0f; p.spread = 1.0f;
        const Stereo o = run(held, p);
        double lr = 0, ll = 0, rr = 0;
        for (size_t i = 24000; i < o.l.size() - 4800; ++i) { lr += (double)o.l[i] * o.r[i]; ll += (double)o.l[i] * o.l[i]; rr += (double)o.r[i] * o.r[i]; }
        const double corr = lr / std::sqrt(ll * rr + 1e-12);
        check(rms(o.l) > 0.02, "unison: есть сигнал", rms(o.l));
        check(corr < 0.85, "unison: каналы декоррелированы", corr);
        Params q = p; q.seed = 2;
        const Stereo o2 = run(held, q);
        double d = 0;
        for (size_t i = 0; i < o.l.size(); ++i) d += std::fabs(o.l[i] - o2.l[i]);
        check(d / o.l.size() > 0.005, "unison: другой seed даёт другой состав", d / o.l.size());
    }
    {   // 2: гармония — правильные ноты (MANUAL и AUTO)
        Params p = base; p.mode = Mode::Harmony; p.control = HarmonyControl::Manual; p.harmonyVoices = 4;
        p.profile = 2; p.detune = 3; p.character = 0.1f;
        for (int i = 0; i < 4; ++i) { p.parts[i] = PartParams{}; p.parts[i].interval = 7; }
        const Stereo o = run(held, p);
        const double fifth = noteStrength(o.l, 71), wrong = noteStrength(o.l, 70);
        check(fifth > wrong * 3, "harmony manual: квинта B4 на месте", fifth / (wrong + 1e-12));
        p.control = HarmonyControl::Auto; p.style = HarmonyStyle::Thirds;
        for (int i = 0; i < 4; ++i) p.parts[i].enabled = i == 0;
        const Stereo t = run(held, p);
        const double g = noteStrength(t.l, 67), gs = noteStrength(t.l, 68);
        check(g > gs * 3, "harmony auto: терция от E в до мажоре = G", g / (gs + 1e-12));
        HarmonyEngine h; Params c; bool allOk = true;
        for (int scale = 0; scale < 2; ++scale)
            for (int note = 55; note < 80; ++note) {
                c.scale = scale;
                if (!HarmonyEngine::inScale(note, 0, scale)) continue;
                const Chord ch = h.make(note, c);
                for (int i = 0; i < 4; ++i) {
                    const int n = ch.note[(size_t)i];
                    const bool leading = scale == 1 && n % 12 == 11;     // вводный тон в V
                    allOk = allOk && (leading || HarmonyEngine::inScale(n, 0, scale)) && n >= 36 && n <= 84;
                }
            }
        check(allOk, "harmony chorale: все ноты в ладу и в диапазонах");
        Params m = base; m.control = HarmonyControl::Midi; h.reset(); h.noteOn(72); h.noteOn(48); h.noteOn(64);
        const Chord mc = h.make(60, m);
        check(mc.note[0] == 72 && mc.note[1] == 64 && mc.note[3] == 48, "harmony midi: ноты распределены по партиям");
    }
    {   // 3: MIX
        Params p = base; p.mode = Mode::Mix; p.control = HarmonyControl::Manual; p.unisonVoices = 8; p.harmonyVoices = 8;
        for (int i = 0; i < 4; ++i) p.parts[i].interval = 7, p.parts[i].octave = 0;
        const Stereo o = run(held, p);
        check(noteStrength(o.l, 64) > noteStrength(o.l, 63) * 3 && noteStrength(o.l, 71) > noteStrength(o.l, 70) * 3,
              "mix: унисон и гармония звучат вместе");
    }
    {   // MIDI и дополнительные дубли - через весь движок
        Params p = base; p.mode = Mode::Harmony; p.control = HarmonyControl::Midi; p.harmonyVoices = 8;
        p.profile = 2; p.detune = 3; p.character = 0.1f;
        auto midi = [](ChoirEngine& e, Params&, size_t pos) { if (pos == 0) e.noteOn(69); };
        const Stereo o = run(held, p, 256, midi);
        check(noteStrength(o.l, 69) > noteStrength(o.l, 68) * 3, "harmony midi: движок поёт ноту с клавиатуры (A4)");

        const auto take = synth::sing({ { 64, 4.0f, 2 } }, SR, 76, 0.25f);
        Params u = base; u.unisonVoices = 8;
        auto e = std::make_unique<ChoirEngine>();
        e->setParams(u); e->prepare(SR, 256);
        Stereo two{ std::vector<float>(held.size()), std::vector<float>(held.size()) };
        for (size_t i = 0; i + 256 <= held.size(); i += 256) {
            const float* src[2] = { held.data() + i, take.data() + i };
            e->process(src, 2, src[0], src[0], two.l.data() + i, two.r.data() + i, 256);
        }
        const Stereo one = run(held, u);
        double d = 0;
        for (size_t i = 0; i < one.l.size(); ++i) d += std::fabs(one.l[i] - two.l[i]);
        check(d / one.l.size() > 0.01 && rms(two.l) > 0.02, "дубли: второй вход участвует в хоре", d / one.l.size());
    }
    {   // 5: переключение режимов без щелчков
        Params p = base; p.mode = Mode::Unison;
        auto sw = [](ChoirEngine&, Params& pp, size_t pos) {
            pp.mode = (Mode)((pos / 24000) % 3);
            pp.profile = (int)((pos / 36000) % 10);
        };
        const Stereo ref = run(held, p), o = run(held, p, 256, sw);
        const double a = maxStep(ref.l, 20000, ref.l.size() - 5000), b = maxStep(o.l, 20000, o.l.size() - 5000);
        check(b < a * 2.5 + 0.03, "переключение режимов и профилей без щелчков", b / (a + 1e-9));
    }
    {   // воспроизводимость, устойчивость, клиппинг
        Params p = base; p.mode = Mode::Mix; p.unisonVoices = 50; p.harmonyVoices = 50;
        const auto song = synth::sing({ { 60, 1, 0 }, { 64, 1, 1 }, { 0, 0.5f, 0 }, { 67, 1, 2 }, { 72, 1, 3 } }, SR);
        const Stereo a = run(song, p), b = run(song, p);
        check(a.l == b.l && a.r == b.r, "один seed = идентичный результат");
        Params hot = p; hot.outputDb = 18; hot.dry = 1; hot.delay = 1; hot.reverb = 1; hot.room = 1;
        const Stereo h = run(song, hot);
        float peak = 0; bool finite = true;
        for (float v : h.l) { peak = std::max(peak, std::fabs(v)); finite = finite && std::isfinite(v); }
        check(finite && peak <= 0.981f, "нет NaN и клиппинга при +18 дБ", peak);
        for (int block : { 1, 17, 4096 }) {
            const Stereo s = run(song, p, block);
            bool ok = rms(s.l) > 0.01;
            for (float v : s.l) ok = ok && std::isfinite(v);
            check(ok, "произвольный размер блока", block);
        }
        const std::vector<float> silence(48000, 0.0f);
        check(rms(run(silence, p).l) < 1e-6, "тишина на входе = тишина на выходе");
        check(gAllocs == 0, "нет выделения памяти в process()", gAllocs.load());

        const auto t0 = std::chrono::steady_clock::now();
        run(held, p);
        const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const double load = sec / (held.size() / SR);
        check(load < 0.8, "100 голосов быстрее реального времени (доля одного ядра)", load);
    }

    if (argc > 1) {
        const std::string dir = argv[1];
        const std::vector<synth::Note> tune = { { 64, 1, 0 }, { 64, 1, 0 }, { 65, 1, 1 }, { 67, 1, 1 }, { 67, 1, 2 },
            { 65, 1, 2 }, { 64, 1, 1 }, { 62, 1, 1 }, { 60, 1, 0 }, { 60, 1, 0 }, { 62, 1, 1 }, { 64, 1, 1 },
            { 64, 1.5f, 2 }, { 62, 0.5f, 3 }, { 62, 2, 3 }, { 0, 1, 0 } };
        auto song = synth::sing(tune, SR, 92);
        song.resize(song.size() + 96000, 0.0f);
        Stereo dry{ song, song };
        writeWav(dir + "/1_solo.wav", dry);
        Params p; p.profile = 9; p.unisonVoices = 24; p.reverb = 0.22f; p.room = 0.4f;
        writeWav(dir + "/2_unison.wav", run(song, p));
        p.mode = Mode::Harmony; p.profile = 2; p.harmonyVoices = 24; p.reverb = 0.3f;
        writeWav(dir + "/3_harmony.wav", run(song, p));
        p.mode = Mode::Mix; p.profile = 8; p.unisonVoices = 50; p.harmonyVoices = 50;
        p.reverb = 0.38f; p.room = 0.65f; p.width = 1.35f;
        writeWav(dir + "/4_epic_100.wav", run(song, p));
    }
    std::printf("\n%s: %d ошибок\n", failures ? "ПРОВАЛ" : "УСПЕХ", failures);
    return failures ? 1 : 0;
}
