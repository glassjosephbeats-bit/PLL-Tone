#include "AudioFileManager.h"

namespace pll {

juce::String AudioFileManager::load(const juce::File& file, std::vector<std::vector<float>>& ch, double& sr)
{
    juce::AudioFormatManager formats;
    formats.registerFormat(new juce::WavAudioFormat(), true);
    formats.registerFormat(new juce::AiffAudioFormat(), false);
    std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(file));
    if (r == nullptr) return "No se pudo abrir el archivo (solo WAV o AIFF).";
    if (r->numChannels > 2) return "Solo se admiten archivos mono o estereo.";
    if (r->lengthInSamples < 2048) return "El archivo es demasiado corto.";
    if ((double) r->lengthInSamples / r->sampleRate > maxSeconds) return "El archivo supera los 10 minutos.";

    const int n = (int) r->lengthInSamples;
    juce::AudioBuffer<float> b((int) r->numChannels, n);
    if (! r->read(&b, 0, n, 0, true, true)) return "Error de lectura.";
    ch.clear();
    for (int c = 0; c < b.getNumChannels(); ++c)
        ch.emplace_back(b.getReadPointer(c), b.getReadPointer(c) + n);
    sr = r->sampleRate;
    return {};
}

// sinc con ventana (32 cruces por cero), con filtrado anti-alias al reducir
std::vector<float> AudioFileManager::resample(const std::vector<float>& x, double from, double to)
{
    if (std::abs(from - to) < 0.5 || x.empty()) return x;
    const double ratio = from / to, cutoff = std::min(1.0, to / from) * 0.97;
    const int half = (int) std::ceil(16.0 / cutoff);
    constexpr int res = 512;
    std::vector<float> table((size_t) half * res + 2, 0.0f);
    for (int i = 0; i <= half * res; ++i)
    {
        const double t = (double) i / res, a = juce::MathConstants<double>::pi * t * cutoff;
        const double w = 0.42 + 0.5 * std::cos(juce::MathConstants<double>::pi * t / half)
                       + 0.08 * std::cos(2 * juce::MathConstants<double>::pi * t / half);
        table[(size_t) i] = (float) (cutoff * (i == 0 ? 1.0 : std::sin(a) / a) * w);
    }
    const int n = (int) x.size(), outLen = (int) std::llround(n / ratio);
    std::vector<float> y((size_t) outLen);
    for (int i = 0; i < outLen; ++i)
    {
        const double p = i * ratio;
        const int c = (int) p;
        float sum = 0;
        for (int k = std::max(0, c - half + 1); k <= std::min(n - 1, c + half); ++k)
        {
            const double t = std::abs(p - k) * res;
            const int ti = (int) t;
            if (ti >= half * res) continue;
            sum += x[(size_t) k] * (table[(size_t) ti] + (float) (t - ti) * (table[(size_t) ti + 1] - table[(size_t) ti]));
        }
        y[(size_t) i] = sum;
    }
    return y;
}

juce::String AudioFileManager::exportWav(const juce::File& file, const std::vector<std::vector<float>>& ch,
                                         double sourceRate, double targetRate, int bits)
{
    if (ch.empty()) return "No hay audio que exportar.";
    if (targetRate <= 0) targetRate = sourceRate;
    std::vector<std::vector<float>> out;
    float peak = 0;
    for (auto& c : ch)
    {
        out.push_back(resample(c, sourceRate, targetRate));
        for (float v : out.back()) peak = std::max(peak, std::abs(v));
    }
    const float gain = (bits < 32 && peak > 0.999f) ? 0.999f / peak : 1.0f;   // evita recorte en enteros

    juce::AudioBuffer<float> b((int) out.size(), (int) out[0].size());
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        b.copyFrom(c, 0, out[(size_t) c].data(), b.getNumSamples());
        b.applyGain(c, 0, b.getNumSamples(), gain);
    }
    juce::TemporaryFile temp(file);
    {
        auto stream = temp.getFile().createOutputStream();
        if (stream == nullptr) return "No se puede escribir en esa ubicacion.";
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(stream.get(), targetRate,
            (unsigned int) b.getNumChannels(), bits, {}, 0));
        if (w == nullptr) return "Formato de exportacion no admitido.";
        stream.release();
        if (! w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples())) return "Error al escribir.";
    }
    if (! temp.overwriteTargetFileWithTemporary()) return "No se pudo reemplazar el archivo.";
    return {};
}
} // namespace pll
