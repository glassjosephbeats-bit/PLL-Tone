#include "PitchDetector.h"
#include <algorithm>
#include <cmath>

namespace pll {
namespace {
struct Candidate { float f0; float cost; };   // f0 == 0 -> sin voz
}

std::vector<PitchFrame> PitchDetector::analyse(const float* x, int n, double sr, const Settings& s)
{
    const int tauMin = std::max(2, (int) (sr / s.maxHz));
    const int tauMax = (int) (sr / s.minHz) + 1;
    const int window = tauMax;                       // ventana de integración
    const int numFrames = n / kHop + 1;

    std::vector<PitchFrame> out((size_t) numFrames);
    std::vector<std::vector<Candidate>> cands((size_t) numFrames);
    std::vector<float> buf((size_t) (window + tauMax + 1)), d((size_t) tauMax + 1);

    for (int f = 0; f < numFrames; ++f)
    {
        const int start = f * kHop - (window + tauMax) / 2;   // trama centrada en f*kHop
        double energy = 0.0;
        for (int i = 0; i < (int) buf.size(); ++i)
        {
            const int k = start + i;
            buf[(size_t) i] = (k >= 0 && k < n) ? x[k] : 0.0f;
            energy += (double) buf[(size_t) i] * buf[(size_t) i];
        }
        out[(size_t) f].rms = (float) std::sqrt(energy / (double) buf.size());

        auto& c = cands[(size_t) f];
        float bestAperiodicity = 1.0f;

        if (out[(size_t) f].rms > 0.002f)            // puerta de silencio (~ -54 dBFS)
        {
            double running = 0.0;
            d[0] = 1.0f;
            for (int tau = 1; tau <= tauMax; ++tau)
            {
                float sum = 0.0f;
                const float* a = buf.data();
                const float* b = a + tau;
                for (int i = 0; i < window; ++i) { const float e = a[i] - b[i]; sum += e * e; }
                running += sum;
                d[(size_t) tau] = running > 0.0 ? (float) (sum * tau / running) : 1.0f;
            }
            for (int tau = tauMin; tau < tauMax; ++tau)
            {
                const float y0 = d[(size_t) tau - 1], y1 = d[(size_t) tau], y2 = d[(size_t) tau + 1];
                if (y1 < s.maxAperiodicity && y1 <= y0 && y1 < y2)
                {
                    const float den = y0 - 2.0f * y1 + y2;
                    const float shift = std::abs(den) > 1.0e-9f ? 0.5f * (y0 - y2) / den : 0.0f;
                    const float freq = (float) (sr / (tau + shift));
                    // ligero sesgo hacia periodos cortos: evita elegir la suboctava
                    c.push_back({ freq, y1 + 0.02f * (float) tau / (float) tauMax });
                    bestAperiodicity = std::min(bestAperiodicity, y1);
                }
            }
            std::sort(c.begin(), c.end(), [] (auto& a, auto& b) { return a.cost < b.cost; });
            if (c.size() > 6) c.resize(6);
        }
        c.push_back({ 0.0f, c.empty() ? 0.0f : std::max(0.08f, 0.5f - bestAperiodicity) });
    }

    // Viterbi
    std::vector<std::vector<int>> back((size_t) numFrames);
    std::vector<float> prev, cur;
    for (int f = 0; f < numFrames; ++f)
    {
        const auto& c = cands[(size_t) f];
        cur.assign(c.size(), 0.0f);
        back[(size_t) f].assign(c.size(), 0);
        for (size_t j = 0; j < c.size(); ++j)
        {
            float best = f == 0 ? 0.0f : 1.0e30f;
            for (size_t i = 0; f > 0 && i < cands[(size_t) f - 1].size(); ++i)
            {
                const float a = cands[(size_t) f - 1][i].f0, b = c[j].f0;
                float trans = 0.0f;
                if (a > 0 && b > 0)      trans = 0.35f * std::abs(std::log2(b / a));
                else if (a > 0 || b > 0) trans = 0.12f;
                if (prev[i] + trans < best) { best = prev[i] + trans; back[(size_t) f][j] = (int) i; }
            }
            cur[j] = best + c[j].cost;
        }
        prev = cur;
    }

    int state = (int) (std::min_element(prev.begin(), prev.end()) - prev.begin());
    for (int f = numFrames - 1; f >= 0; --f)
    {
        const auto& c = cands[(size_t) f][(size_t) state];
        out[(size_t) f].f0 = c.f0;
        out[(size_t) f].confidence = c.f0 > 0 ? std::clamp(1.0f - c.cost, 0.0f, 1.0f) : 0.0f;
        state = back[(size_t) f][(size_t) state];
    }
    return out;
}
} // namespace pll
