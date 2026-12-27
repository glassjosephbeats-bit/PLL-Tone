#include "AudioEngine.h"

namespace pll {

void AudioEngine::prepare(double sr)
{
    rate = sr; gain = 0;
    pos = position.load() * sr;
}

void AudioEngine::publish(Buffer next)
{
    Buffer old;                       // se destruye fuera del candado y fuera del hilo de audio
    {
        const juce::SpinLock::ScopedLockType l(lock);
        old = std::move(previous);
        previous = std::move(current);
        current = std::move(next);
        ++version;
    }
}

static void meter(const juce::AudioBuffer<float>& b, std::atomic<float>& peak, std::atomic<bool>& clip)
{
    const float m = b.getMagnitude(0, b.getNumSamples());
    if (m > peak.load()) peak = m;
    if (m >= 1.0f) clip = true;
}

void AudioEngine::process(juce::AudioBuffer<float>& io, bool hostPlaying, double hostSeconds)
{
    meter(io, inPeak, inClip);
    const juce::SpinLock::ScopedTryLockType l(lock);
    if (! l.isLocked()) { if (! monitor) io.clear(); meter(io, outPeak, outClip); return; }
    if (current == nullptr) { meter(io, outPeak, outClip); return; }     // sin archivo: paso directo

    const double seekTo = seekRequest.exchange(-1.0);
    if (seekTo >= 0) { pos = seekTo * rate; gain = 0; }

    const bool synced = followHost && hostPlaying;
    if (synced && std::abs(hostSeconds * rate - pos) > 64) { pos = hostSeconds * rate; gain = 0; }
    const bool run = synced || playing;
    const float target = run ? 1.0f : 0.0f;
    const float step = (float) (1.0 / (0.005 * rate));

    const int n = io.getNumSamples(), len = current->getNumSamples();
    const bool swapped = version != seenVersion && previous != nullptr;
    seenVersion = version;
    const double a = loopStart * rate;
    const double b = loopEnd > loopStart ? juce::jmin((double) len, loopEnd * rate) : (double) len;

    for (int i = 0; i < n; ++i)
    {
        gain = target > gain ? juce::jmin(target, gain + step) : juce::jmax(target, gain - step);
        const int p = (int) pos;
        const float blend = swapped ? (float) (i + 1) / (float) n : 1.0f;   // sin clics al cambiar de render
        for (int c = 0; c < io.getNumChannels(); ++c)
        {
            float v = 0;
            if (gain > 0 && p >= 0 && p < len)
            {
                v = current->getSample(juce::jmin(c, current->getNumChannels() - 1), p);
                if (blend < 1.0f && p < previous->getNumSamples())
                    v = v * blend + previous->getSample(juce::jmin(c, previous->getNumChannels() - 1), p) * (1 - blend);
            }
            io.setSample(c, i, v * gain + (monitor ? io.getSample(c, i) : 0.0f));
        }
        if (run || gain > 0) pos += 1.0;
        if (! synced && playing)
        {
            if (loop && pos >= b) pos = a;
            else if (pos >= len) { playing = false; pos = len; }
        }
    }
    position = pos / rate;
    meter(io, outPeak, outClip);
}
} // namespace pll
