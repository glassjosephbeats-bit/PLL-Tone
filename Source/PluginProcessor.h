#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "AudioAnalysis.h"
#include "AudioEngine.h"
#include "ParameterManager.h"

struct EditState { std::vector<pll::Note> notes; std::vector<float> drawn; };

class PLLToneAudioProcessor : public juce::AudioProcessor,
                              public juce::ChangeBroadcaster,
                              private juce::Thread,
                              private juce::AudioProcessorValueTreeState::Listener
{
public:
    PLLToneAudioProcessor();
    ~PLLToneAudioProcessor() override;

    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "PLL-Tone"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // documento (hilo de mensajes)
    void loadFile(const juce::File&);
    void exportFile(const juce::File&);
    std::shared_ptr<const pll::Analysis> getAnalysis() const;
    EditState getEdit() const;
    void setEdit(EditState, bool undoable, const EditState* before = nullptr);
    void undo();
    void redo();
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    juce::String getStatus() const;
    bool isBusy() const { return busy; }

    juce::AudioProcessorValueTreeState apvts;
    pll::AudioEngine engine;
    std::atomic<double> hostBpm { 120.0 };
    double manualBpm = 0;            // 0 = usar el del host
    int exportBits = 24;
    double exportRate = 0;           // 0 = la del archivo
    int editorWidth = 1254;

private:
    void run() override;
    void parameterChanged(const juce::String&, float) override { dirty = true; }
    void setStatus(const juce::String&);

    mutable juce::CriticalSection docLock;
    std::shared_ptr<const pll::Analysis> analysis;
    EditState edit;
    std::vector<EditState> undoStack, redoStack;
    juce::File sourceFile, pendingLoad, pendingExport;
    std::unique_ptr<EditState> restored;
    juce::String status;
    std::atomic<bool> dirty { false }, busy { false };
    std::atomic<double> hostRate { 44100.0 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PLLToneAudioProcessor)
};
