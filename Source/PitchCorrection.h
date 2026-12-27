#pragma once
#include "NoteDetection.h"
#include <vector>

namespace pll {

struct CorrectionSettings {
    float correction = 0.7f;     // 0..1  cuánto se acerca el centro de la nota a la escala
    float strength = 1.0f;       // 0..1  multiplica la corrección
    float speed = 1.0f;          // 0..1  rapidez con que entra la corrección
    float drift = 0.3f;          // 0..1  cuánta deriva lenta se elimina
    float vibrato = 1.0f;        // escala global de vibrato
    float transitionMs = 80;
    float formant = 0;           // semitonos
    float transpose = 0;         // semitonos
    int   scale = 0;             // 0 = cromática; después 12 tónicas por escala
    bool  hybrid = false;        // solo corrige tramas de alta confianza
};

struct PitchCorrection {
    static float snapToScale(float midi, int scale);
    /** Desplazamiento en semitonos por trama (en tiempo de ORIGEN).
        drawn: afinación dibujada (MIDI) por trama, <= 0 si no hay. */
    static std::vector<float> shiftCurve(const std::vector<PitchFrame>&, const std::vector<Note>&,
                                         const std::vector<float>& drawn, const CorrectionSettings&,
                                         double sampleRate);
    /** Resintetiza. channels y out: [canal][muestra]. */
    static std::vector<std::vector<float>> render(const std::vector<std::vector<float>>& channels,
                                                  const std::vector<PitchFrame>&, const std::vector<Note>&,
                                                  const std::vector<float>& drawn,
                                                  const CorrectionSettings&, double sampleRate);
};

} // namespace pll
