// Harmony Generation Engine: AUTO / MIDI / MANUAL.
#pragma once
#include <array>
#include "Params.h"

namespace choir {

// Диапазоны партий (MIDI-ноты): сопрано, альт, тенор, бас.
constexpr int kRangeLo[kNumParts] = { 60, 53, 48, 40 };
constexpr int kRangeHi[kNumParts] = { 81, 74, 69, 62 };

struct Chord { std::array<int, kNumParts> note{}; std::array<bool, kNumParts> on{}; };

class HarmonyEngine {
public:
    void reset() { lastRoot = 0; numHeld = 0; }
    void noteOn(int n) {
        noteOff(n);
        if (numHeld < (int)held.size()) held[(size_t)numHeld++] = n;
    }
    void noteOff(int n) {
        for (int i = 0; i < numHeld; ++i)
            if (held[(size_t)i] == n) { held[(size_t)i] = held[(size_t)--numHeld]; return; }
    }
    void allNotesOff() { numHeld = 0; }

    static bool inScale(int midi, int key, int scale) {
        const int pc = ((midi - key) % 12 + 12) % 12;
        for (int i = 0; i < 7; ++i) if (step(scale, i) == pc) return true;
        return false;
    }

    Chord make(int lead, const Params& p) {
        Chord c;
        if (p.control == HarmonyControl::Midi) return fromMidi();
        for (int i = 0; i < kNumParts; ++i) c.on[(size_t)i] = true;
        if (p.control == HarmonyControl::Manual) {
            for (int i = 0; i < kNumParts; ++i)
                c.note[(size_t)i] = lead + p.parts[i].interval + 12 * p.parts[i].octave;
            return c;
        }
        // ближайшая ступень лада под нотой мелодии
        int base = lead;
        if (!inScale(base, p.key, p.scale)) base -= 1;
        if (!inScale(base, p.key, p.scale)) base += 2;
        const int off = lead - base;

        switch (p.style) {
            case HarmonyStyle::Thirds:  set(c, p, base, 2, -2, -5, -7); break;
            case HarmonyStyle::Fifths:  set(c, p, base, 4, -3, -7, -10); break;
            case HarmonyStyle::Octaves:
                c.note = { lead + 12, lead, lead - 12, lead - 24 }; break;
            case HarmonyStyle::Chorale: chordal(c, p, base, false); break;
            case HarmonyStyle::Sevenths: chordal(c, p, base, true); break;
        }
        for (int i = 0; i < kNumParts; ++i) {
            int& n = c.note[(size_t)i];
            if (p.style != HarmonyStyle::Octaves && p.style != HarmonyStyle::Chorale
                && p.style != HarmonyStyle::Sevenths) n += off;
            while (n < kRangeLo[i]) n += 12;
            while (n > kRangeHi[i]) n -= 12;
        }
        return c;
    }

private:
    static int step(int scale, int i) {
        static const int major[7] = { 0, 2, 4, 5, 7, 9, 11 }, minor[7] = { 0, 2, 3, 5, 7, 8, 10 };
        return scale == 0 ? major[i] : minor[i];
    }
    // нота на steps ступеней от ноты base (base должна лежать в ладу)
    static int move(int base, int steps, const Params& p) {
        int n = base;
        const int dir = steps > 0 ? 1 : -1;
        for (int k = 0; k < std::abs(steps); ++k) {
            do n += dir; while (!inScale(n, p.key, p.scale));
        }
        return n;
    }
    static void set(Chord& c, const Params& p, int base, int s, int a, int t, int b) {
        c.note = { move(base, s, p), move(base, a, p), move(base, t, p), move(base, b, p) };
    }
    static int degreeOf(int midi, const Params& p) {
        const int pc = ((midi - p.key) % 12 + 12) % 12;
        for (int i = 0; i < 7; ++i) if (step(p.scale, i) == pc) return i;
        return 0;
    }
    // Хорал: выбираем диатонический аккорд, содержащий ноту мелодии.
    void chordal(Chord& c, const Params& p, int lead, bool sevenths) {
        const int deg = degreeOf(lead, p);
        const int size = sevenths ? 4 : 3;
        auto contains = [&](int root) {
            for (int k = 0; k < size; ++k) if ((root + 2 * k) % 7 == deg) return true;
            return false;
        };
        static const int prefer[6] = { 0, 4, 3, 5, 1, 2 };     // I V IV vi ii iii
        int root = lastRoot;
        const bool keep = contains(lastRoot) && (deg == lastRoot || deg == (lastRoot + 4) % 7);
        if (!keep)
            for (int r : prefer) if (contains(r)) { root = r; break; }
        lastRoot = root;

        int pcs[4];
        for (int k = 0; k < size; ++k) {
            const int d = (root + 2 * k) % 7;
            pcs[k] = (p.key + step(p.scale, d)) % 12;
            if (p.scale == 1 && root == 4 && d == 6) pcs[k] = (pcs[k] + 1) % 12;  // гармонический минор в V
        }
        auto isTone = [&](int n) {
            for (int k = 0; k < size; ++k) if (((n % 12) + 12) % 12 == pcs[k]) return true;
            return false;
        };
        auto above = [&](int n) { do ++n; while (!isTone(n)); return n; };
        auto below = [&](int n) { do --n; while (!isTone(n)); return n; };
        const int s = above(lead), a = below(lead), t = below(a);
        int b = t - 1;
        while (((b % 12) + 12) % 12 != pcs[0]) --b;            // бас поёт основной тон
        c.note = { s, a, t, b };
    }
    Chord fromMidi() const {
        Chord c;
        if (numHeld == 0) return c;
        std::array<int, 16> sorted = held;
        std::sort(sorted.begin(), sorted.begin() + numHeld, [](int a, int b) { return a > b; });
        for (int i = 0; i < kNumParts; ++i) {
            c.note[(size_t)i] = sorted[(size_t)(i % numHeld)];
            c.on[(size_t)i] = true;
        }
        if (numHeld > 1 && numHeld < kNumParts) c.note[3] = sorted[(size_t)(numHeld - 1)];
        return c;
    }

    std::array<int, 16> held{};
    int numHeld = 0, lastRoot = 0;
};

} // namespace choir
