#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <vector>

namespace pll {

struct AudioFileManager {
    static constexpr double maxSeconds = 600.0;
    /** WAV o AIFF, mono o estéreo. Devuelve un texto de error, vacío si todo fue bien. */
    static juce::String load(const juce::File&, std::vector<std::vector<float>>& channels, double& sampleRate);
    static std::vector<float> resample(const std::vector<float>&, double from, double to);
    static juce::String exportWav(const juce::File&, const std::vector<std::vector<float>>&,
                                  double sourceRate, double targetRate, int bits);
};

} // namespace pll
