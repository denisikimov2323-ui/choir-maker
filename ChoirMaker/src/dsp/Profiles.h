// Профили звучания: каждый меняет реальные параметры DSP.
#pragma once

namespace choir {

struct Profile {
    const char* name;
    float formant;        // сдвиг формант, полутоны
    float formantSpread;  // разброс формант между певцами, полутоны
    float octDown;        // доля унисонных голосов на октаву ниже
    float octUp;          // доля на октаву выше
    float vibrato;        // множитель глубины вибрато
    float vibratoRate;    // Гц
    float detune;         // множитель детюна
    float highpass;       // Гц
    float lowpass;        // Гц
    float presenceDb;     // полка присутствия около 3 кГц
    float bodyDb;         // "тело" около 220 Гц
    float breath;         // уровень придыхания
    float attackMs;       // средняя атака
    float reverbAdd;
};

constexpr int kNumProfiles = 10;

inline const Profile& profileAt(int i) {
    static const Profile table[kNumProfiles] = {
        //  name          form  fSpr  down   up    vib  rate  det   hp     lp    pres  body  breath att  rev
        { "Male Choir",   -2.6f, 1.1f, 0.45f, 0.00f, 0.8f, 5.0f, 1.0f,  60, 12000, -1.0f,  2.5f, 0.02f, 30, 0.00f },
        { "Female Choir",  2.0f, 1.0f, 0.00f, 0.10f, 1.0f, 5.6f, 1.0f, 140, 17000,  1.5f, -1.5f, 0.03f, 30, 0.00f },
        { "Mixed Choir",   0.0f, 2.2f, 0.25f, 0.15f, 0.9f, 5.3f, 1.0f,  75, 16000,  0.0f,  0.5f, 0.02f, 30, 0.00f },
        { "Low Choir",    -3.2f, 1.0f, 0.70f, 0.00f, 0.7f, 4.7f, 0.9f,  40,  8500, -3.0f,  4.0f, 0.02f, 45, 0.02f },
        { "High Choir",    2.4f, 1.0f, 0.00f, 0.45f, 1.0f, 5.8f, 1.0f, 200, 18000,  2.5f, -3.0f, 0.03f, 25, 0.02f },
        { "Childlike",     4.5f, 0.8f, 0.00f, 0.15f, 0.35f,5.5f, 0.8f, 220, 14000,  2.0f, -4.0f, 0.04f, 20, 0.00f },
        { "Dark Choir",   -2.0f, 1.4f, 0.40f, 0.00f, 0.8f, 4.6f, 1.3f,  45,  5200, -5.0f,  3.0f, 0.01f, 80, 0.10f },
        { "Angelic",       2.8f, 1.2f, 0.00f, 0.35f, 0.9f, 5.2f, 0.9f, 230, 19000,  3.5f, -4.0f, 0.09f, 140,0.22f },
        { "Epic Choir",   -0.8f, 2.4f, 0.30f, 0.20f, 1.1f, 5.4f, 1.4f,  50, 17000,  2.0f,  3.0f, 0.03f, 40, 0.14f },
        { "Human Choir",   0.0f, 1.8f, 0.08f, 0.04f, 1.0f, 5.3f, 1.1f,  70, 16500,  0.0f,  0.0f, 0.05f, 45, 0.00f },
    };
    return table[(i < 0 || i >= kNumProfiles) ? kNumProfiles - 1 : i];
}

} // namespace choir
