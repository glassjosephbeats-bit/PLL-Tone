#pragma once
#include "PluginProcessor.h"
#include "CustomLookAndFeel.h"

namespace pll {

class NoteEditor : public juce::Component, private juce::ScrollBar::Listener {
public:
    enum Tool { select, draw, erase, split, curve };
    enum Tab { melodyTab, pitchTab, formantTab, autoTab };

    explicit NoteEditor(PLLToneAudioProcessor&);
    void refresh();                   // releer documento y parámetros
    void updatePlayhead();
    void zoomToSelection(bool all);
    void mergeSelected();
    void resetSelected();
    void setSelectedVibrato(float);
    void autoCorrectAll();

    Tool tool = select;
    Tab tab = melodyTab;
    bool snapGrid = true, showOriginal = true, onlySelected = false;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    static constexpr int pianoW = 120, rulerH = 32;
    void scrollBarMoved(juce::ScrollBar*, double) override;
    void updateScrollbars();
    void recompute();
    void commit(bool undoable, const EditState* before = nullptr);
    float timeToX(double t) const { return (float) (pianoW + (t - viewStart) * pxPerSec); }
    double xToTime(float x) const { return viewStart + (x - pianoW) / pxPerSec; }
    float midiToY(float m) const { return (float) (rulerH + (topMidi - m) * pxPerSemi); }
    float yToMidi(float y) const { return topMidi - (y - rulerH) / pxPerSemi; }
    float shownPitch(const Note&, size_t index) const;
    int noteAt(juce::Point<float>) const;
    double snapTime(double t) const;
    double bpm() const;
    void splitNote(int index, double t);
    void drawStroke(juce::Point<float> from, juce::Point<float> to);

    PLLToneAudioProcessor& proc;
    std::shared_ptr<const Analysis> data;
    const Analysis* seen = nullptr;
    EditState edit, dragStart;
    std::vector<float> shift, meanShift;
    juce::ScrollBar hbar { false }, vbar { true };
    double viewStart = 0, pxPerSec = 370;
    float topMidi = 89.5f, pxPerSemi = 9.0f;
    int dragNote = -1, dragMode = 0;       // 1 mover, 2 borde izq, 3 borde der, 4 goma elástica, 5 dibujar, 6 curva, 7 cursor
    bool changed = false;
    juce::Point<float> downAt, lastAt;
    juce::Rectangle<float> band;
    float lastPlayX = -1;
};

} // namespace pll
