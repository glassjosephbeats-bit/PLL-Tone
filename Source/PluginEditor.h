#pragma once
#include "NoteEditor.h"

/** Todo el diseño usa las coordenadas de la imagen de referencia (1672 x 883) y se escala. */
class MainPanel : public juce::Component, private juce::ChangeListener, private juce::Timer
{
public:
    explicit MainPanel(PLLToneAudioProcessor&);
    ~MainPanel() override;
    void paint(juce::Graphics&) override;
    bool keyPressed(const juce::KeyPress& k) override { return editor.keyPressed(k); }
    static constexpr int W = 1672, H = 883;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override;
    void refresh();
    void openFile();
    void exportFile();
    void showSettings();
    void showHelp();
    void setTab(int);
    void setTool(int);

    PLLToneAudioProcessor& proc;
    pll::NoteEditor editor;
    juce::Image logo;

    pll::IconButton tabs[4], tools[5];
    pll::IconButton gear, help, undoB, redoB, openB, playB, stopB, loopB, saveB, monitorB;
    juce::TextButton modes[3], autoB;
    juce::ComboBox behaviour, snap, scale, view;
    juce::Slider knobs[6], extra, extra2;
    juce::Label extraLabel, extra2Label, status;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach[6], extraAttach, extra2Attach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> scaleAttach;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> meters { 1484, 646, 80, 156 };
    float inLevel = 0, outLevel = 0;
    juce::String lastParams;
};

class PLLToneAudioProcessorEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget
{
public:
    explicit PLLToneAudioProcessorEditor(PLLToneAudioProcessor&);
    ~PLLToneAudioProcessorEditor() override;
    void resized() override;
    void paint(juce::Graphics& g) override { g.fillAll(pll::col::bg); }
    bool isInterestedInFileDrag(const juce::StringArray& f) override;
    void filesDropped(const juce::StringArray& f, int, int) override;

private:
    PLLToneAudioProcessor& proc;
    pll::CustomLookAndFeel look;
    std::unique_ptr<MainPanel> panel;
    juce::TooltipWindow tips { this, 700 };
};
