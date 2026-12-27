#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "AudioFileManager.h"

using namespace pll;

PLLToneAudioProcessor::PLLToneAudioProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread("PLL-Tone worker"),
      apvts(*this, nullptr, "PLLTONE", ParameterManager::createLayout())
{
    for (auto& id : ParameterManager::ids()) apvts.addParameterListener(id, this);
    startThread();
}

PLLToneAudioProcessor::~PLLToneAudioProcessor()
{
    for (auto& id : ParameterManager::ids()) apvts.removeParameterListener(id, this);
    stopThread(20000);
}

void PLLToneAudioProcessor::prepareToPlay(double sr, int)
{
    if (std::abs(hostRate.exchange(sr) - sr) > 0.5) dirty = true;
    engine.prepare(sr);
}

bool PLLToneAudioProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
        && l.getMainInputChannelSet() == out;
}

void PLLToneAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    bool playing = false; double seconds = 0;
    if (auto* head = getPlayHead())
        if (auto p = head->getPosition())
        {
            playing = p->getIsPlaying();
            if (auto t = p->getTimeInSeconds()) seconds = *t;
            if (auto b = p->getBpm()) hostBpm = *b;
        }
    engine.process(buffer, playing, seconds);
}

juce::AudioProcessorEditor* PLLToneAudioProcessor::createEditor() { return new PLLToneAudioProcessorEditor(*this); }

void PLLToneAudioProcessor::loadFile(const juce::File& f)
{
    { const juce::ScopedLock l(docLock); pendingLoad = f; restored.reset(); }
    engine.stop();
    notify();
}

void PLLToneAudioProcessor::exportFile(const juce::File& f)
{
    { const juce::ScopedLock l(docLock); pendingExport = f; }
    notify();
}

std::shared_ptr<const Analysis> PLLToneAudioProcessor::getAnalysis() const { const juce::ScopedLock l(docLock); return analysis; }
EditState PLLToneAudioProcessor::getEdit() const { const juce::ScopedLock l(docLock); return edit; }
juce::String PLLToneAudioProcessor::getStatus() const { const juce::ScopedLock l(docLock); return status; }
void PLLToneAudioProcessor::setStatus(const juce::String& s) { { const juce::ScopedLock l(docLock); status = s; } sendChangeMessage(); }

void PLLToneAudioProcessor::setEdit(EditState next, bool undoable, const EditState* before)
{
    {
        const juce::ScopedLock l(docLock);
        if (undoable)
        {
            undoStack.push_back(before != nullptr ? *before : edit);
            if (undoStack.size() > 100) undoStack.erase(undoStack.begin());
            redoStack.clear();
        }
        edit = std::move(next);
    }
    dirty = true;
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    sendChangeMessage();
}

void PLLToneAudioProcessor::undo()
{
    {
        const juce::ScopedLock l(docLock);
        if (undoStack.empty()) return;
        redoStack.push_back(edit); edit = undoStack.back(); undoStack.pop_back();
    }
    dirty = true; sendChangeMessage();
}

void PLLToneAudioProcessor::redo()
{
    {
        const juce::ScopedLock l(docLock);
        if (redoStack.empty()) return;
        undoStack.push_back(edit); edit = redoStack.back(); redoStack.pop_back();
    }
    dirty = true; sendChangeMessage();
}

void PLLToneAudioProcessor::run()
{
    while (! threadShouldExit())
    {
        juce::File load, save;
        {
            const juce::ScopedLock l(docLock);
            std::swap(load, pendingLoad);
            std::swap(save, pendingExport);
        }

        if (load != juce::File())
        {
            busy = true;
            setStatus("Analizando " + load.getFileName() + "...");
            auto a = std::make_shared<Analysis>();
            const auto error = AudioFileManager::load(load, a->channels, a->sampleRate);
            if (error.isEmpty())
            {
                std::vector<Note> notes;
                AudioAnalysis::analyse(*a, notes);
                {
                    const juce::ScopedLock l(docLock);
                    analysis = a; sourceFile = load;
                    if (restored != nullptr) edit = *restored;
                    else edit = { notes, std::vector<float>(a->frames.size(), 0.0f) };
                    edit.drawn.resize(a->frames.size(), 0.0f);
                    restored.reset(); undoStack.clear(); redoStack.clear();
                }
                dirty = true;
                setStatus(load.getFileName() + "  |  " + juce::String((int) getEdit().notes.size()) + " notas");
            }
            else setStatus(error);
            busy = false;
        }

        if (dirty.exchange(false) || save != juce::File())
        {
            auto a = getAnalysis();
            if (a != nullptr)
            {
                busy = true;
                const auto e = getEdit();
                const auto y = PitchCorrection::render(a->channels, a->frames, e.notes, e.drawn,
                                                       ParameterManager::read(apvts), a->sampleRate);
                const double sr = hostRate;
                std::shared_ptr<juce::AudioBuffer<float>> b;
                for (size_t c = 0; c < y.size(); ++c)
                {
                    const auto r = AudioFileManager::resample(y[c], a->sampleRate, sr);
                    if (b == nullptr) b = std::make_shared<juce::AudioBuffer<float>>((int) y.size(), (int) r.size());
                    b->copyFrom((int) c, 0, r.data(), (int) r.size());
                }
                engine.publish(b);
                busy = false;
                if (save != juce::File())
                {
                    const auto error = AudioFileManager::exportWav(save, y, a->sampleRate, exportRate, exportBits);
                    setStatus(error.isEmpty() ? "Exportado: " + save.getFileName() : error);
                }
                else sendChangeMessage();
            }
        }
        wait(40);
    }
}

void PLLToneAudioProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto xml = apvts.copyState().createXml();
    const juce::ScopedLock l(docLock);
    auto* doc = xml->createNewChildElement("DOC");
    const auto file = pendingLoad != juce::File() ? pendingLoad : sourceFile;
    doc->setAttribute("file", file.getFullPathName());
    doc->setAttribute("bpm", manualBpm);
    doc->setAttribute("bits", exportBits);
    doc->setAttribute("rate", exportRate);
    doc->setAttribute("width", editorWidth);
    doc->setAttribute("follow", engine.followHost.load());
    doc->setAttribute("loop", engine.loop.load());

    const EditState& e = restored != nullptr ? *restored : edit;
    for (auto& n : e.notes)
    {
        auto* x = doc->createNewChildElement("N");
        x->setAttribute("ss", n.srcStart); x->setAttribute("se", n.srcEnd);
        x->setAttribute("s", n.start);     x->setAttribute("e", n.end);
        x->setAttribute("c", n.center);    x->setAttribute("o", n.offset);
        x->setAttribute("v", n.vibrato);   x->setAttribute("f", n.formant);
        x->setAttribute("t", n.transitionMs); x->setAttribute("b", n.bypass);
    }
    juce::MemoryBlock drawn(e.drawn.data(), e.drawn.size() * sizeof(float));
    doc->setAttribute("drawn", drawn.toBase64Encoding());
    copyXmlToBinary(*xml, dest);
}

void PLLToneAudioProcessor::setStateInformation(const void* data, int size)
{
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || ! xml->hasTagName(apvts.state.getType())) return;
    std::unique_ptr<juce::XmlElement> doc;
    if (auto* d = xml->getChildByName("DOC")) { doc = std::make_unique<juce::XmlElement>(*d); xml->removeChildElement(d, true); }
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
    dirty = true;
    if (doc == nullptr) return;

    manualBpm = doc->getDoubleAttribute("bpm");
    exportBits = doc->getIntAttribute("bits", 24);
    exportRate = doc->getDoubleAttribute("rate");
    editorWidth = doc->getIntAttribute("width", 1254);
    engine.followHost = doc->getBoolAttribute("follow");
    engine.loop = doc->getBoolAttribute("loop");

    const juce::String path = doc->getStringAttribute("file");
    if (path.isEmpty()) return;
    const juce::File file(path);
    if (! file.existsAsFile()) { setStatus("Falta el archivo: " + path); return; }

    auto e = std::make_unique<EditState>();
    for (auto* x : doc->getChildWithTagNameIterator("N"))
    {
        Note n;
        n.srcStart = x->getDoubleAttribute("ss"); n.srcEnd = x->getDoubleAttribute("se");
        n.start = x->getDoubleAttribute("s");     n.end = x->getDoubleAttribute("e");
        n.center = (float) x->getDoubleAttribute("c"); n.offset = (float) x->getDoubleAttribute("o");
        n.vibrato = (float) x->getDoubleAttribute("v", 1); n.formant = (float) x->getDoubleAttribute("f");
        n.transitionMs = (float) x->getDoubleAttribute("t", -1); n.bypass = x->getBoolAttribute("b");
        e->notes.push_back(n);
    }
    juce::MemoryBlock drawn;
    if (drawn.fromBase64Encoding(doc->getStringAttribute("drawn")))
    {
        auto* p = static_cast<const float*>(drawn.getData());
        e->drawn.assign(p, p + drawn.getSize() / sizeof(float));
    }
    { const juce::ScopedLock l(docLock); pendingLoad = file; restored = std::move(e); }
    notify();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PLLToneAudioProcessor(); }
