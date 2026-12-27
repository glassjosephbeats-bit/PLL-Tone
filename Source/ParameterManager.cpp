#include "ParameterManager.h"

namespace pll {

juce::StringArray ParameterManager::scaleNames()
{
    juce::StringArray s { "Chromatic" };
    for (auto* type : { "Major", "Minor", "Harmonic Minor", "Major Pent.", "Minor Pent." })
        for (auto* root : { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" })
            s.add(juce::String(root) + " " + type);
    return s;
}

const juce::StringArray& ParameterManager::ids()
{
    static const juce::StringArray a { "correction", "drift", "formant", "transition", "speed", "strength",
                                       "vibrato", "transpose", "mode", "behaviour", "scale" };
    return a;
}

juce::AudioProcessorValueTreeState::ParameterLayout ParameterManager::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto f = [&l] (const char* id, const char* name, float lo, float hi, float step, float def)
    {
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { id, 1 }, name,
                                                          juce::NormalisableRange<float>(lo, hi, step), def));
    };
    f("correction", "Correction", 0, 100, 1, 70);
    f("drift", "Pitch Drift", 0, 100, 1, 15);
    f("formant", "Formant Shift", -100, 100, 0.5f, 0);
    f("transition", "Transition", 0, 400, 1, 80);
    f("speed", "Speed", 0, 100, 1, 100);
    f("strength", "Strength", 0, 100, 1, 100);
    f("vibrato", "Vibrato", 0, 200, 1, 100);
    f("transpose", "Transpose", -12, 12, 0.01f, 0);
    auto c = [&l] (const char* id, const char* name, juce::StringArray items)
    { l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { id, 1 }, name, items, 0)); };
    c("mode", "Mode", { "Monophonic", "Polyphonic", "Hybrid" });
    c("behaviour", "Behaviour", behaviours());
    c("scale", "Scale", scaleNames());
    return l;
}

CorrectionSettings ParameterManager::read(const juce::AudioProcessorValueTreeState& s)
{
    auto v = [&s] (const char* id) { return s.getRawParameterValue(id)->load(); };
    CorrectionSettings c;
    c.correction = v("correction") / 100.0f;
    c.drift = v("drift") / 100.0f;
    c.formant = v("formant") / 100.0f * 6.0f;     // +-100 % = +-6 semitonos
    c.transitionMs = v("transition");
    c.speed = v("speed") / 100.0f;
    c.strength = v("strength") / 100.0f;
    c.vibrato = v("vibrato") / 100.0f;
    c.transpose = v("transpose");
    c.scale = (int) v("scale");
    c.hybrid = (int) v("mode") == 2;
    return c;
}

void ParameterManager::set(juce::AudioProcessorValueTreeState& s, const juce::String& id, float value)
{
    if (auto* p = s.getParameter(id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(value));
        p->endChangeGesture();
    }
}

void ParameterManager::applyPreset(juce::AudioProcessorValueTreeState& s, int i)
{
    //                         corr drift trans speed strength vibrato
    static const float t[4][6] = { { 70,  15,  80, 100, 100, 100 },
                                   { 55,  20, 160,  50,  90, 100 },
                                   { 90,  50,  50,  90, 100,  80 },
                                   { 100, 100,  0, 100, 100,   0 } };
    static const char* names[] = { "correction", "drift", "transition", "speed", "strength", "vibrato" };
    i = juce::jlimit(0, 3, i);
    set(s, "behaviour", (float) i);
    for (int k = 0; k < 6; ++k) set(s, names[k], t[i][k]);
}
} // namespace pll
