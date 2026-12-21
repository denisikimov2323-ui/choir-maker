// Все управляющие параметры движка. Плагин заполняет структуру перед каждым блоком.
#pragma once
#include <cstdint>
#include "Common.h"

namespace choir {

enum class Mode { Unison, Harmony, Mix };
enum class HarmonyControl { Auto, Midi, Manual };
enum class HarmonyStyle { Chorale, Thirds, Fifths, Octaves, Sevenths };

struct PartParams {
    float levelDb = 0.0f;
    float pan = 0.0f;        // -1..1
    int interval = 0;        // MANUAL: полутоны
    int octave = 0;          // MANUAL: октавы
    bool enabled = true;
};

struct Params {
    Mode mode = Mode::Unison;
    HarmonyControl control = HarmonyControl::Auto;
    HarmonyStyle style = HarmonyStyle::Chorale;
    int profile = 9;               // индекс в Profiles.h
    int voices = 100;              // общий предел
    int unisonVoices = 16;
    int harmonyVoices = 16;
    int key = 0;                   // 0 = C
    int scale = 0;                 // 0 мажор, 1 минор
    float detune = 14.0f;          // центы
    float formant = 0.0f;          // полутоны
    float humanize = 0.5f, timing = 0.4f, character = 0.5f;
    float width = 1.0f, spread = 0.8f, depth = 0.4f;
    float room = 0.3f, reverb = 0.2f, delay = 0.0f;
    float dry = 0.0f, wet = 1.0f;  // линейные уровни
    float outputDb = 0.0f;
    float glideMs = 45.0f;
    float delayTimeSec = 0.375f;
    uint32_t seed = 1;
    PartParams parts[kNumParts] = { {0, 0.35f, 7, 0, true}, {0, -0.35f, 4, 0, true},
                                    {0, 0.6f, -5, 0, true}, {0, -0.15f, 0, -1, true} };
};

} // namespace choir
