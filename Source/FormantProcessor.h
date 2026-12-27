#pragma once
#include <vector>

namespace pll {

/** Formantes en TD-PSOLA: cada grano conserva la envolvente espectral original.
    Para desplazarla sin cambiar el tono se remuestrea el contenido del grano. */
struct FormantProcessor {
    static float ratioFor(float semitones);
    /** Suma en out (centrado en outCentre) un grano Hann de semilongitud `half`
        leído de src alrededor de srcCentre, con lectura escalada por `ratio`. */
    static void addGrain(const float* src, int srcLen, double srcCentre,
                         float* out, float* weight, int outLen, double outCentre,
                         int halfLeft, int halfRight, float ratio);
};

} // namespace pll
