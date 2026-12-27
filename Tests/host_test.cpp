// Prueba de integración: carga, reproducción, edición, exportación, estado y captura del editor.
#include "PluginEditor.h"
#include "AudioFileManager.h"
#include <cstdio>

static int failures = 0;
static void check(bool ok, const char* what) { std::printf("%s  %s\n", ok ? "OK   " : "FALLO", what); if (! ok) ++failures; }
static void pump(int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); }

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const double sr = 44100, pi = juce::MathConstants<double>::pi;
    std::vector<std::vector<float>> v(1, std::vector<float>((size_t) (4.3 * sr), 0.0f));
    const float midi[] = { 63.3f, 67.4f, 66.6f, 69.3f, 72.3f, 70.7f, 68.2f, 71.6f, 64.4f, 66.8f };
    double phase = 0;
    for (size_t i = 0; i < v[0].size(); ++i)
    {
        const double t = i / sr - 0.05; const int k = (int) (t / 0.41);
        if (t < 0 || k >= 10 || t - k * 0.41 > 0.39) continue;
        const double u = t - k * 0.41, env = std::min({ 1.0, u / 0.03, (0.39 - u) / 0.04 });
        phase += 2 * pi * 440 * std::pow(2.0, (midi[k] - 69 + 0.25 * std::sin(2 * pi * 5.5 * u)) / 12) / sr;
        double s = 0; for (int h = 1; h <= 12; ++h) s += std::sin(h * phase) / h;
        v[0][i] = (float) (0.3 * env * s * (0.8 + 0.2 * std::sin(17 * t)));
    }
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory);
    auto in = dir.getChildFile("plltone_in.wav"), outFile = dir.getChildFile("plltone_out.wav");
    check(pll::AudioFileManager::exportWav(in, v, sr, 0, 24).isEmpty(), "crear WAV de entrada");

    PLLToneAudioProcessor p;
    p.setPlayConfigDetails(2, 2, 48000, 512); p.prepareToPlay(48000, 512);
    p.loadFile(in);
    for (int i = 0; i < 200 && p.getAnalysis() == nullptr; ++i) pump(50);
    check(p.getAnalysis() != nullptr && p.getEdit().notes.size() >= 9, "cargar y analizar");
    pump(500);

    juce::AudioBuffer<float> b(2, 512); juce::MidiBuffer midiBuf; float peak = 0;
    p.engine.play();
    for (int i = 0; i < 100; ++i) { b.clear(); p.processBlock(b, midiBuf); peak = std::max(peak, b.getMagnitude(0, 512)); }
    check(peak > 0.05f && peak < 1.0f, "reproduccion a 48 kHz");
    check(std::abs(p.engine.position.load() - 100 * 512 / 48000.0) < 0.01, "posicion de reproduccion");
    p.engine.pause();

    auto e = p.getEdit(); e.notes[2].offset = 1; p.setEdit(e, true);
    p.undo(); check(p.getEdit().notes[2].offset == 0, "deshacer");
    p.redo(); check(p.getEdit().notes[2].offset == 1, "rehacer");
    p.exportRate = 44100; p.exportFile(outFile);
    for (int i = 0; i < 200 && ! outFile.existsAsFile(); ++i) pump(50);
    pump(200);
    std::vector<std::vector<float>> got; double gotSr = 0;
    check(pll::AudioFileManager::load(outFile, got, gotSr).isEmpty() && gotSr == 44100 && got[0].size() == v[0].size(), "exportar y releer");

    juce::MemoryBlock state; p.getStateInformation(state);
    PLLToneAudioProcessor q; q.setStateInformation(state.getData(), (int) state.getSize());
    for (int i = 0; i < 200 && q.getAnalysis() == nullptr; ++i) pump(50);
    check(q.getAnalysis() != nullptr && q.getEdit().notes.size() == e.notes.size() && q.getEdit().notes[2].offset == 1, "guardar y recuperar estado");

    e.notes[2].offset = 0; p.setEdit(e, false); p.engine.seek(0);
    for (int i = 0; i < 3; ++i)
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        ed->setSize(1672, 883); pump(400);
        if (i == 2 && argc > 1)
        {
            juce::File png(argv[1]); png.deleteFile();
            juce::FileOutputStream s(png);
            juce::PNGImageFormat().writeImageToStream(ed->createComponentSnapshot(ed->getLocalBounds()), s);
        }
    }
    check(true, "abrir y cerrar el editor 3 veces");
    in.deleteFile(); outFile.deleteFile();
    std::printf("%d fallos\n", failures);
    return failures;
}
