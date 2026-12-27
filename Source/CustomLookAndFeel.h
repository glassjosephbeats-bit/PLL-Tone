#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace pll {

namespace col {
    const juce::Colour bg { 0xff0b0b0d }, panel { 0xff151518 }, panelHi { 0xff222226 }, line { 0xff34343a },
                       red { 0xffff2a2f }, redDark { 0xff5a0b10 }, text { 0xffeeeef0 }, dim { 0xffa6a6ad };
}

juce::Font font(float height, bool bold = false);
void drawPanel(juce::Graphics&, juce::Rectangle<float>, float radius, bool glow);

class CustomLookAndFeel : public juce::LookAndFeel_V4 {
public:
    CustomLookAndFeel();
    juce::Label* createSliderTextBox(juce::Slider& s) override
    { auto* l = juce::LookAndFeel_V4::createSliderTextBox(s); l->setFont(font(21.0f)); return l; }
    juce::Font getLabelFont(juce::Label& l) override { return l.getFont(); }
    void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return font(20.0f); }
    juce::Font getTextButtonFont(juce::TextButton&, int h) override { return font(juce::jmin(20.0f, h * 0.55f)); }
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
};

/** Botón con icono vectorial (y texto opcional). */
class IconButton : public juce::Button {
public:
    enum Icon { none, melody, pitch, formant, automatic, gear, help, arrow, pencil, eraser, split, curve,
                undo, redo, open, play, stop, loop, save, speaker };
    IconButton(const juce::String& name, Icon i, const juce::String& caption = {});
    void paintButton(juce::Graphics&, bool, bool) override;
    Icon icon;
private:
    juce::String label;
};

} // namespace pll
