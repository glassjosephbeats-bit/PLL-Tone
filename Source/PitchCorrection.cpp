#include "PitchCorrection.h"
#include "FormantProcessor.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace pll {
namespace {

// media móvil centrada, ponderada por máscara
void boxSmooth(std::vector<float>& v, int a, int b, int radius)
{
    if (radius < 1 || b - a < 2) return;
    std::vector<double> sum((size_t) (b - a + 1), 0.0);
    for (int i = a; i < b; ++i) sum[(size_t) (i - a + 1)] = sum[(size_t) (i - a)] + v[(size_t) i];
    for (int i = a; i < b; ++i)
    {
        const int r = std::min({ radius, i - a, b - 1 - i });    // simétrica: no arrastra los bordes
        v[(size_t) i] = (float) ((sum[(size_t) (i - a + r + 1)] - sum[(size_t) (i - a - r)]) / (2 * r + 1));
    }
}

// mapa de tiempo lineal a trozos: salida -> origen
struct TimeMap {
    std::vector<std::pair<double, double>> pts;   // (salida, origen) en muestras
    bool identity = true;
    TimeMap(const std::vector<Note>& notes, double sr, double length)
    {
        pts.push_back({ 0, 0 });
        auto push = [this] (double o, double s)
        {
            o = std::max(o, pts.back().first); s = std::max(s, pts.back().second);
            pts.push_back({ o, s });
        };
        for (auto& n : notes)
        {
            if (std::abs(n.start - n.srcStart) > 1e-6 || std::abs(n.end - n.srcEnd) > 1e-6) identity = false;
            push(std::min(n.start * sr, length), n.srcStart * sr);
            push(std::min(n.end * sr, length), n.srcEnd * sr);
        }
        push(length, length);
    }
    double toSource(double o) const
    {
        auto it = std::lower_bound(pts.begin(), pts.end(), o, [] (auto& p, double v) { return p.first < v; });
        if (it == pts.begin()) return it->second;
        if (it == pts.end()) return pts.back().second;
        auto a = *(it - 1), b = *it;
        return a.second + (b.second - a.second) * (o - a.first) / std::max(1.0, b.first - a.first);
    }
};

// marcas de periodo: cada marca se alinea con la anterior por correlación cruzada
std::vector<int> findMarks(const std::vector<float>& x, const std::vector<PitchFrame>& f, double sr, int a, int b)
{
    const int n = (int) x.size();
    auto period = [&] (int pos)
    {
        int i = std::clamp(pos / kHop, a, b - 1);
        return sr / std::max(40.0f, f[(size_t) i].f0);
    };
    const int lo = a * kHop, hi = std::min(n, b * kHop);
    std::vector<int> marks;
    if (hi <= lo) return marks;
    const int mid = (lo + hi) / 2;
    int seed = mid;
    for (int i = mid; i < std::min(n, mid + (int) period(mid)); ++i)
        if (x[(size_t) i] > x[(size_t) seed]) seed = i;

    auto walk = [&] (int dir)
    {
        int m = seed;
        while (true)
        {
            const int T = (int) std::lround(period(m));
            const int nominal = m + dir * T;
            if (nominal < lo || nominal >= hi) break;
            const int range = std::max(1, T / 8);
            float best = -1.0e30f; int bestPos = nominal;
            for (int d = -range; d <= range; ++d)
            {
                double xy = 0, yy = 1e-9;
                for (int k = -T / 2; k < T / 2; ++k)
                {
                    const int p = m + k, q = nominal + d + k;
                    if (p < 0 || q < 0 || p >= n || q >= n) continue;
                    xy += (double) x[(size_t) p] * x[(size_t) q];
                    yy += (double) x[(size_t) q] * x[(size_t) q];
                }
                const float score = (float) (xy / std::sqrt(yy));
                if (score > best) { best = score; bestPos = nominal + d; }
            }
            if (dir * (bestPos - m) <= 0) break;
            m = bestPos;
            marks.push_back(m);
        }
    };
    walk(-1);
    marks.push_back(seed);
    walk(1);
    std::sort(marks.begin(), marks.end());
    return marks;
}

const Note* noteAtSource(const std::vector<Note>& notes, double t)
{
    for (auto& n : notes) if (t >= n.srcStart && t < n.srcEnd) return &n;
    return nullptr;
}
} // namespace

float PitchCorrection::snapToScale(float midi, int scale)
{
    static const int masks[] = { 0xAB5 /*mayor*/, 0x5AD /*menor*/, 0x9AD /*menor arm.*/,
                                 0x295 /*pent. mayor*/, 0x4A9 /*pent. menor*/ };
    if (scale <= 0 || scale > 60) return std::round(midi);
    const int mask = masks[(scale - 1) / 12], root = (scale - 1) % 12;
    float best = std::round(midi), dist = 100.0f;
    for (int k = (int) midi - 6; k <= (int) midi + 7; ++k)
        if ((mask >> (((k - root) % 12 + 12) % 12)) & 1)
            if (std::abs((float) k - midi) < dist) { dist = std::abs((float) k - midi); best = (float) k; }
    return best;
}

std::vector<float> PitchCorrection::shiftCurve(const std::vector<PitchFrame>& f, const std::vector<Note>& notes,
                                               const std::vector<float>& drawn, const CorrectionSettings& s,
                                               double sr)
{
    const int n = (int) f.size();
    const double secs = kHop / sr;
    std::vector<float> shift((size_t) n, 0.0f);

    for (auto& note : notes)
    {
        if (note.bypass) continue;
        const int a = std::clamp((int) std::lround(note.srcStart / secs), 0, n);
        const int b = std::clamp((int) std::lround(note.srcEnd / secs), a, n);
        if (b <= a) continue;

        // descomposición: centro + deriva lenta + vibrato/microvariación
        std::vector<float> dev((size_t) (b - a), 0.0f);
        float last = 0.0f;
        for (int i = a; i < b; ++i)
        {
            if (f[(size_t) i].f0 > 0) last = hzToMidi(f[(size_t) i].f0) - note.center;
            dev[(size_t) (i - a)] = std::clamp(last, -3.0f, 3.0f);
        }
        auto slow = dev;
        boxSmooth(slow, 0, b - a, (int) (0.12 / secs));
        boxSmooth(slow, 0, b - a, (int) (0.12 / secs));

        const float amount = s.correction * s.strength;
        const float target = note.center + (snapToScale(note.center, s.scale) - note.center) * amount;
        const float base = target - note.center + note.offset + s.transpose;
        const float tau = 0.002f + 0.25f * (1.0f - s.speed) * (1.0f - s.speed);

        for (int i = a; i < b; ++i)
        {
            const float d = dev[(size_t) (i - a)], sl = slow[(size_t) (i - a)];
            const float ramp = 1.0f - std::exp(-(float) ((i - a + 1) * secs) / tau);
            float v = note.offset + s.transpose
                    + (base - note.offset - s.transpose) * ramp
                    - sl * s.drift * s.strength * ramp
                    + (d - sl) * (s.vibrato * note.vibrato - 1.0f);
            if (i < (int) drawn.size() && drawn[(size_t) i] > 0 && f[(size_t) i].f0 > 0)
                v = drawn[(size_t) i] - hzToMidi(f[(size_t) i].f0);
            if (s.hybrid && f[(size_t) i].confidence < 0.85f) v = note.offset + s.transpose;
            shift[(size_t) i] = v;
        }
    }

    // transiciones: se suaviza el DESPLAZAMIENTO (no el tono), así sobreviven los glissandos
    int i = 0;
    while (i < n)
    {
        if (f[(size_t) i].f0 <= 0) { ++i; continue; }
        int j = i; while (j < n && f[(size_t) j].f0 > 0) ++j;
        auto original = shift;
        boxSmooth(shift, i, j, (int) (s.transitionMs * 0.0005 / secs));
        for (auto& note : notes)        // transición propia de una nota
        {
            if (note.transitionMs < 0) continue;
            const int c = (int) std::lround(note.srcStart / secs);
            if (c <= i || c >= j) continue;
            const int half = (int) (std::max(note.transitionMs, s.transitionMs) * 0.0005 / secs) + 1;
            auto local = original;
            boxSmooth(local, i, j, (int) (note.transitionMs * 0.0005 / secs));
            for (int k = std::max(i, c - half); k < std::min(j, c + half); ++k) shift[(size_t) k] = local[(size_t) k];
        }
        i = j;
    }
    return shift;
}

std::vector<std::vector<float>> PitchCorrection::render(const std::vector<std::vector<float>>& ch,
        const std::vector<PitchFrame>& f, const std::vector<Note>& notes,
        const std::vector<float>& drawn, const CorrectionSettings& s, double sr)
{
    if (ch.empty() || ch[0].empty() || f.empty()) return ch;
    const int len = (int) ch[0].size(), nf = (int) f.size();
    const auto shift = shiftCurve(f, notes, drawn, s, sr);
    const TimeMap map(notes, sr, len);

    std::vector<float> mono((size_t) len, 0.0f);
    for (auto& c : ch) for (int i = 0; i < len; ++i) mono[(size_t) i] += c[(size_t) i] / (float) ch.size();

    std::vector<int> marks;
    std::vector<int> voicedId((size_t) nf, -1);
    for (int i = 0, id = 0; i < nf; )
    {
        if (f[(size_t) i].f0 <= 0) { ++i; continue; }
        int j = i; while (j < nf && f[(size_t) j].f0 > 0) voicedId[(size_t) j++] = id;
        auto m = findMarks(mono, f, sr, i, j);
        marks.insert(marks.end(), m.begin(), m.end());
        i = j; ++id;
    }

    auto frameOf = [nf] (double p) { return std::clamp((int) std::lround(p / kHop), 0, nf - 1); };
    auto formantAt = [&] (double srcPos)
    {
        auto* n = noteAtSource(notes, srcPos / sr);
        if (n != nullptr && n->bypass) return 0.0f;
        return s.formant + (n != nullptr ? n->formant : 0.0f);
    };

    // 1) qué muestras de salida necesitan resíntesis (el resto se copia bit a bit)
    std::vector<uint8_t> need((size_t) len, 0);
    for (int o = 0; o < len; o += 64)
    {
        const double src = map.toSource(o);
        const int fr = frameOf(src);
        const bool pitched = f[(size_t) fr].f0 > 0 && std::abs(shift[(size_t) fr]) > 0.005f;
        const bool formant = f[(size_t) fr].f0 > 0 && std::abs(formantAt(src)) > 0.01f;
        const bool moved = ! map.identity && std::abs(src - o) > 1.0;
        if (pitched || formant || moved)
            std::fill(need.begin() + o, need.begin() + std::min(len, o + 64), (uint8_t) 1);
    }
    if (std::none_of(need.begin(), need.end(), [] (uint8_t v) { return v != 0; })) return ch;

    std::vector<float> mix((size_t) len);
    {
        std::vector<float> m((size_t) len);
        for (int i = 0; i < len; ++i) m[(size_t) i] = need[(size_t) i];
        const int fade = (int) (0.005 * sr);
        double acc = 0;
        for (int i = -fade; i < len; ++i)
        {
            if (i + fade < len) acc += m[(size_t) (i + fade)];
            if (i - fade - 1 >= 0) acc -= m[(size_t) (i - fade - 1)];
            if (i >= 0) mix[(size_t) i] = (float) std::clamp(acc / (2 * fade + 1), 0.0, 1.0);
        }
    }

    // 2) plan de granos (común a todos los canales: conserva la imagen estéreo)
    struct Grain { double src, out; int left, right; float formant; };
    std::vector<Grain> grains;
    const int unvoicedHop = (int) (0.006 * sr);
    double o = 0;
    uint32_t rnd = 0x2545F491u;
    while (o < len)
    {
        const double src = map.toSource(o);
        const int fr = frameOf(src);
        if (f[(size_t) fr].f0 > 0 && marks.size() > 2)
        {
            auto it = std::lower_bound(marks.begin(), marks.end(), (int) src);
            if (it == marks.end()) --it;
            if (it != marks.begin() && src - *(it - 1) < *it - src) --it;
            const size_t k = (size_t) (it - marks.begin());
            const int maxT = (int) (sr / 50.0);
            const int nominal = (int) (sr / f[(size_t) fr].f0);
            int L = k > 0 ? marks[k] - marks[k - 1] : nominal;
            int R = k + 1 < marks.size() ? marks[k + 1] - marks[k] : nominal;
            if (L > maxT) L = nominal;
            if (R > maxT) R = nominal;
            const double ratio = std::pow(2.0, shift[(size_t) fr] / 12.0f);
            const double outPeriod = std::max(16.0, (L + R) * 0.5 / ratio);
            grains.push_back({ (double) marks[k], o, L, R, formantAt(src) });
            o += outPeriod;
        }
        else
        {
            // sin voz: granos fijos; con estirado, variación aleatoria para no crear periodicidad falsa
            double jitter = 0;
            if (! map.identity) { rnd = rnd * 1664525u + 1013904223u; jitter = ((rnd >> 16) / 65535.0 - 0.5) * unvoicedHop * 0.5; }
            grains.push_back({ src + jitter, o, unvoicedHop, unvoicedHop, 0.0f });
            o += unvoicedHop;
        }
    }

    // 3) solapamiento y suma normalizada
    std::vector<std::vector<float>> out;
    std::vector<float> wet((size_t) len), weight((size_t) len);
    for (auto& c : ch)
    {
        std::fill(wet.begin(), wet.end(), 0.0f);
        std::fill(weight.begin(), weight.end(), 0.0f);
        for (auto& g : grains)
        {
            // el grano cubre un periodo de origen a cada lado del centro
            FormantProcessor::addGrain(c.data(), len, g.src, wet.data(), weight.data(), len, g.out,
                                       g.left, g.right, FormantProcessor::ratioFor(g.formant));
        }
        std::vector<float> y(c);
        for (int i = 0; i < len; ++i)
        {
            const float m = mix[(size_t) i];
            if (m > 0)
                y[(size_t) i] = c[(size_t) i] * (1 - m) + (wet[(size_t) i] / std::max(0.35f, weight[(size_t) i])) * m;
        }
        out.push_back(std::move(y));
    }
    return out;
}
} // namespace pll
