#pragma once
#include "PitchDetector.h"
#include <cmath>
#include <vector>

namespace pll {

inline float hzToMidi(float hz) { return 69.0f + 12.0f * std::log2(hz / 440.0f); }
inline float midiToHz(float m)  { return 440.0f * std::pow(2.0f, (m - 69.0f) / 12.0f); }

/** Nota editable. Los tiempos van en segundos; src = audio original, start/end = salida. */
struct Note {
    double srcStart = 0, srcEnd = 0, start = 0, end = 0;
    float center = 60;        // afinación media detectada (MIDI)
    float offset = 0;         // edición manual (semitonos)
    float vibrato = 1;        // 1 = vibrato original
    float formant = 0;        // semitonos
    float transitionMs = -1;  // -1 = valor global
    bool  bypass = false;     // goma: deja la nota sin tocar
    bool  selected = false;
};

struct NoteDetection {
    static std::vector<Note> detect(const std::vector<PitchFrame>& frames, double sampleRate);
    static float medianMidi(const std::vector<PitchFrame>& frames, int a, int b);
};

} // namespace pll
