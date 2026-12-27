// Pruebas del motor con voz sintética (pulsos glotales + resonadores de formantes).
#include "AudioAnalysis.h"
#include "PitchCorrection.h"
#include <array>
#include <chrono>
#include <cstdio>

using namespace pll;
static int failures = 0;
static void check(bool ok, const char* what, double value)
{
    std::printf("%s  %-52s %.3f\n", ok ? "OK   " : "FALLO", what, value);
    if (! ok) ++failures;
}

static const double sr = 44100.0, pi = 3.14159265358979;

// vocal con F0 variable: f0At(t) en Hz (0 = silencio)
template <class F> std::vector<float> voice(double seconds, F f0At)
{
    std::vector<float> x((size_t) (seconds * sr), 0.0f);
    double phase = 0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double f = f0At(i / sr);
        if (f <= 0) continue;
        phase += f / sr;
        if (phase >= 1) { phase -= 1; x[i] = 1.0f; }
    }
    std::vector<float> y(x.size(), 0.0f);
    for (auto [freq, bw, g] : { std::array<double, 3>{ 700, 90, 1.0 }, { 1220, 110, 0.6 }, { 2600, 170, 0.3 } })
    {
        const double r = std::exp(-pi * bw / sr), a1 = 2 * r * std::cos(2 * pi * freq / sr), a2 = -r * r;
        double z1 = 0, z2 = 0;
        for (size_t i = 0; i < x.size(); ++i) { const double v = x[i] + a1 * z1 + a2 * z2; z2 = z1; z1 = v; y[i] += (float) (g * v * (1 - r)); }
    }
    float peak = 1e-9f; for (float v : y) peak = std::max(peak, std::abs(v));
    for (float& v : y) v *= 0.6f / peak;
    return y;
}

static float medianHz(const std::vector<float>& y, double from, double to)
{
    auto f = PitchDetector::analyse(y.data(), (int) y.size(), sr);
    return midiToHz(NoteDetection::medianMidi(f, (int) (from * sr / kHop), (int) (to * sr / kHop)));
}

// magnitud de la DFT en una frecuencia
static double mag(const std::vector<float>& y, double hz, size_t a, size_t n)
{
    double re = 0, im = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(2 * pi * i / n);
        re += w * y[a + i] * std::cos(2 * pi * hz * i / sr);
        im += w * y[a + i] * std::sin(2 * pi * hz * i / sr);
    }
    return std::hypot(re, im);
}
// centro de la envolvente en la zona del primer formante, medido sobre los armónicos
static double firstFormant(const std::vector<float>& y, double f0)
{
    double num = 0, den = 0;
    for (double h = f0; h < 1000; h += f0)
    {
        if (h < 450) continue;
        const double m = std::pow(mag(y, h, 13230, 16384), 2);
        num += h * m; den += m;
    }
    return num / den;
}

int main()
{
    for (double hz : { 82.4, 146.8, 220.0, 440.0, 880.0 })
    {
        auto y = voice(1.0, [=] (double) { return hz; });
        const float got = medianHz(y, 0.2, 0.8);
        check(std::abs(1200 * std::log2(got / hz)) < 5, "F0: error en cents", 1200 * std::log2(got / hz));
    }

    // dos notas desafinadas con vibrato
    Analysis a; a.sampleRate = sr;
    a.channels.push_back(voice(2.0, [] (double t)
    {
        if (t < 0.1 || t > 1.9) return 0.0;
        const double base = t < 1.0 ? midiToHz(57.35f) : midiToHz(60.6f);
        return base * std::pow(2.0, 0.3 * std::sin(2 * pi * 5.5 * t) / 12.0);
    }));
    std::vector<Note> notes;
    AudioAnalysis::analyse(a, notes);
    check(notes.size() == 2, "Notas detectadas (esperadas 2)", (double) notes.size());

    CorrectionSettings off; off.correction = 0; off.drift = 0; off.transitionMs = 0;
    auto same = PitchCorrection::render(a.channels, a.frames, notes, {}, off, sr);
    check(same[0] == a.channels[0], "Sin cambios: salida identica bit a bit", same[0] == a.channels[0]);

    CorrectionSettings full; full.correction = 1; full.drift = 0;
    auto fixed = PitchCorrection::render(a.channels, a.frames, notes, {}, full, sr);
    for (auto [from, to, target] : { std::array<double, 3>{ 0.3, 0.8, 57 }, { 1.2, 1.7, 61 } })
    {
        const double cents = 1200 * std::log2(medianHz(fixed[0], from, to) / midiToHz((float) target));
        check(std::abs(cents) < 10, "Correccion 100%: error en cents", cents);
    }

    Analysis b; b.sampleRate = sr;
    b.channels.push_back(voice(1.0, [] (double) { return 140.0; }));
    std::vector<Note> one; AudioAnalysis::analyse(b, one);
    one[0].offset = 4;
    auto up = PitchCorrection::render(b.channels, b.frames, one, {}, off, sr);
    const double hz = medianHz(up[0], 0.2, 0.8), expected = 140.0 * std::pow(2.0, 4.0 / 12);
    check(std::abs(1200 * std::log2(hz / expected)) < 10, "+4 semitonos: error en cents", 1200 * std::log2(hz / expected));
    const double f1a = firstFormant(b.channels[0], 140.0), f1b = firstFormant(up[0], expected);
    check(std::abs(f1b / f1a - 1) < 0.1, "Formante conservado (razon; sin preservar ~1.26)", f1b / f1a);

    one[0].offset = 0; CorrectionSettings fs = off; fs.formant = 3;
    auto formant = PitchCorrection::render(b.channels, b.frames, one, {}, fs, sr);
    check(std::abs(1200 * std::log2(medianHz(formant[0], 0.2, 0.8) / 140.0)) < 10, "Formant shift no cambia la afinacion", medianHz(formant[0], 0.2, 0.8));
    check(firstFormant(formant[0], 140.0) / f1a > 1.05, "Formant shift sube el formante (razon)", firstFormant(formant[0], 140.0) / f1a);

    // mover y estirar la segunda nota
    auto moved = notes; moved[1].start += 0.03; moved[1].end += 0.09;
    auto st = PitchCorrection::render(a.channels, a.frames, moved, {}, off, sr);
    bool finite = true; float peak = 0, step = 0, stepIn = 0; double at = 0;
    for (size_t i = 1; i < st[0].size(); ++i)
    {
        finite = finite && std::isfinite(st[0][i]);
        peak = std::max(peak, std::abs(st[0][i]));
        if (std::abs(st[0][i] - st[0][i - 1]) > step) { step = std::abs(st[0][i] - st[0][i - 1]); at = i / sr; }
        stepIn = std::max(stepIn, std::abs(a.channels[0][i] - a.channels[0][i - 1]));
    }
    std::printf("mayor salto en %.4f s (%.3f vs %.3f)\n", at, step, stepIn);
    check(finite && peak < 1.0f, "Estirado: sin NaN ni recorte (pico)", peak);
    check(step < stepIn * 1.6f, "Estirado: sin saltos (razon de pendiente maxima)", step / stepIn);

    std::vector<float> longVoice = voice(30.0, [] (double) { return 180.0; });
    Analysis c; c.sampleRate = sr; c.channels.push_back(longVoice); std::vector<Note> cn;
    auto t0 = std::chrono::steady_clock::now();
    AudioAnalysis::analyse(c, cn);
    auto t1 = std::chrono::steady_clock::now();
    PitchCorrection::render(c.channels, c.frames, cn, {}, full, sr);
    auto t2 = std::chrono::steady_clock::now();
    std::printf("30 s de audio: analisis %.2f s, render %.2f s\n",
                std::chrono::duration<double>(t1 - t0).count(), std::chrono::duration<double>(t2 - t1).count());
    std::printf("%d fallos\n", failures);
    return failures;
}
