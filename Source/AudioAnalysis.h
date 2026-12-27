#pragma once
#include "NoteDetection.h"
#include <vector>

namespace pll {

/** Resultado inmutable del análisis; el audio original nunca se modifica. */
struct Analysis {
    std::vector<std::vector<float>> channels;
    double sampleRate = 44100;
    std::vector<PitchFrame> frames;
    std::vector<float> peaks;      // pico absoluto por trama (forma de onda)
    double duration() const { return channels.empty() ? 0.0 : (double) channels[0].size() / sampleRate; }
};

struct AudioAnalysis {
    static void analyse(Analysis& a, std::vector<Note>& notes);
};

} // namespace pll
