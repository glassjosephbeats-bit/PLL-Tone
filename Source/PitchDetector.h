#pragma once
#include <vector>

namespace pll {

constexpr int kHop = 256;          // muestras entre tramas de análisis (a la frecuencia del archivo)

struct PitchFrame { float f0 = 0.0f; float confidence = 0.0f; float rms = 0.0f; };

/** F0 monofónica: candidatos YIN + seguimiento Viterbi (evita saltos de octava). */
class PitchDetector {
public:
    struct Settings { float minHz = 60.0f, maxHz = 1100.0f, maxAperiodicity = 0.35f; };
    static std::vector<PitchFrame> analyse(const float* mono, int numSamples, double sampleRate,
                                           const Settings& settings);
    static std::vector<PitchFrame> analyse(const float* mono, int n, double sr) { return analyse(mono, n, sr, Settings()); }
};

} // namespace pll
