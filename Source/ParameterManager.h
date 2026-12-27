#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PitchCorrection.h"

namespace pll {

struct ParameterManager {
    static juce::StringArray behaviours() { return { "Natural", "Smooth", "Modern", "Hard" }; }
    static juce::StringArray scaleNames();
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static CorrectionSettings read(const juce::AudioProcessorValueTreeState&);
    static void set(juce::AudioProcessorValueTreeState&, const juce::String& id, float value);
    static void applyPreset(juce::AudioProcessorValueTreeState&, int behaviour);
    static const juce::StringArray& ids();
};

} // namespace pll
