#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <memory>

namespace pll {

/** Reproduce el render ya calculado. process() no reserva ni libera memoria. */
class AudioEngine {
public:
    using Buffer = std::shared_ptr<const juce::AudioBuffer<float>>;

    void prepare(double sampleRate);
    void publish(Buffer next);      // hilo de trabajo
    void process(juce::AudioBuffer<float>&, bool hostPlaying, double hostSeconds);

    void play()  { playing = true; }
    void pause() { playing = false; }
    void stop()  { playing = false; seek(loop ? loopStart.load() : 0.0); }
    void seek(double seconds) { seekRequest = seconds; position = seconds; }

    std::atomic<bool> playing { false }, loop { false }, followHost { false }, monitor { false };
    std::atomic<double> position { 0.0 }, loopStart { 0.0 }, loopEnd { 0.0 };   // segundos
    std::atomic<float> inPeak { 0 }, outPeak { 0 };
    std::atomic<bool> inClip { false }, outClip { false };

private:
    double rate = 44100, pos = 0;
    float gain = 0;
    std::atomic<double> seekRequest { -1.0 };
    juce::SpinLock lock;
    Buffer current, previous;
    int version = 0, seenVersion = 0;
};

} // namespace pll
