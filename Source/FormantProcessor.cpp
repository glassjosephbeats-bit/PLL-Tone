#include "FormantProcessor.h"
#include <algorithm>
#include <cmath>

namespace pll {

float FormantProcessor::ratioFor(float semitones) { return std::pow(2.0f, semitones / 12.0f); }

static float hermite(const float* x, int n, double p)
{
    const int i = (int) std::floor(p);
    const float t = (float) (p - i);
    auto at = [x, n] (int k) { return (k >= 0 && k < n) ? x[k] : 0.0f; };
    const float a = at(i - 1), b = at(i), c = at(i + 1), d = at(i + 2);
    return b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
}

void FormantProcessor::addGrain(const float* src, int srcLen, double srcCentre,
                                float* out, float* weight, int outLen, double outCentre,
                                int halfLeft, int halfRight, float ratio)
{
    const int c = (int) std::lround(outCentre);
    for (int k = -halfLeft; k < halfRight; ++k)
    {
        const int o = c + k;
        if (o < 0 || o >= outLen) continue;
        const float half = (float) (k < 0 ? halfLeft : halfRight);
        const float w = 0.5f + 0.5f * std::cos(3.14159265f * (float) k / half);
        const double p = srcCentre + (o - outCentre) * ratio;
        out[o] += w * hermite(src, srcLen, p);
        if (weight != nullptr) weight[o] += w;
    }
}
} // namespace pll
