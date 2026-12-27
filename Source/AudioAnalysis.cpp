#include "AudioAnalysis.h"
#include <algorithm>
#include <cmath>

namespace pll {
void AudioAnalysis::analyse(Analysis& a, std::vector<Note>& notes)
{
    const size_t len = a.channels.empty() ? 0 : a.channels[0].size();
    std::vector<float> mono(len, 0.0f);
    for (auto& c : a.channels) for (size_t i = 0; i < len; ++i) mono[i] += c[i] / (float) a.channels.size();
    a.frames = PitchDetector::analyse(mono.data(), (int) len, a.sampleRate);
    a.peaks.assign(a.frames.size(), 0.0f);
    for (size_t i = 0; i < len; ++i)
    {
        auto& p = a.peaks[std::min(i / kHop, a.peaks.size() - 1)];
        p = std::max(p, std::abs(mono[i]));
    }
    notes = NoteDetection::detect(a.frames, a.sampleRate);
}
} // namespace pll
