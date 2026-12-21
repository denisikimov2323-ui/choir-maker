// Кадр управления: что пел ведущий голос в данный момент времени.
#pragma once
#include "Harmony.h"

namespace choir {

struct Frame {
    float midi = 60.0f;   // непрерывная высота
    int note = 60;        // квантованная нота
    bool voiced = false;
    uint32_t noteId = 0;  // меняется на каждой новой ноте
    Chord chord;
};

} // namespace choir
