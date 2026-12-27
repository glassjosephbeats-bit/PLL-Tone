#include "NoteDetection.h"
#include <algorithm>

namespace pll {

float NoteDetection::medianMidi(const std::vector<PitchFrame>& f, int a, int b)
{
    std::vector<float> v;
    for (int i = std::max(0, a); i < std::min((int) f.size(), b); ++i)
        if (f[(size_t) i].f0 > 0) v.push_back(hzToMidi(f[(size_t) i].f0));
    if (v.empty()) return 60.0f;
    std::nth_element(v.begin(), v.begin() + (long) v.size() / 2, v.end());
    return v[v.size() / 2];
}

std::vector<Note> NoteDetection::detect(const std::vector<PitchFrame>& f, double sr)
{
    std::vector<Note> notes;
    const double secs = kHop / sr;
    const int n = (int) f.size();
    const int minFrames = std::max(3, (int) (0.07 / secs));
    const int smooth = std::max(1, (int) (0.09 / secs));   // ~ medio ciclo de vibrato

    auto add = [&] (int a, int b)
    {
        Note note;
        note.srcStart = note.start = a * secs;
        note.srcEnd = note.end = b * secs;
        note.center = medianMidi(f, a, b);
        notes.push_back(note);
    };

    int i = 0;
    while (i < n)
    {
        if (f[(size_t) i].f0 <= 0) { ++i; continue; }
        int j = i;
        while (j < n && f[(size_t) j].f0 > 0) ++j;          // tramo sonoro [i, j)

        // contorno suavizado para que el vibrato no parta las notas
        std::vector<float> s((size_t) (j - i));
        for (int k = i; k < j; ++k)
        {
            float sum = 0; int c = 0;
            for (int m = std::max(i, k - smooth); m <= std::min(j - 1, k + smooth); ++m, ++c)
                sum += hzToMidi(f[(size_t) m].f0);
            s[(size_t) (k - i)] = sum / (float) c;
        }

        int noteStart = i; double mean = s[0]; int count = 1, away = 0;
        for (int k = i + 1; k < j; ++k)
        {
            const float v = s[(size_t) (k - i)];
            away = std::abs(v - (float) mean) > 0.8f ? away + 1 : 0;
            if (away >= minFrames / 2 && k - away + 1 - noteStart >= minFrames && j - (k - away + 1) >= minFrames)
            {
                const int cut = k - away + 1;
                add(noteStart, cut);
                noteStart = cut; mean = v; count = 1; away = 0;
            }
            else if (away == 0) { mean += (v - mean) / ++count; }
        }
        if (j - noteStart >= minFrames) add(noteStart, j);
        i = j;
    }
    return notes;
}
} // namespace pll
