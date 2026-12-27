#include "NoteEditor.h"

namespace pll {

NoteEditor::NoteEditor(PLLToneAudioProcessor& p) : proc(p)
{
    for (auto* b : { &hbar, &vbar }) { addAndMakeVisible(b); b->addListener(this); b->setAutoHide(false); }
    setWantsKeyboardFocus(true);
}

void NoteEditor::resized()
{
    vbar.setBounds(getWidth() - 10, rulerH, 8, getHeight() - rulerH - 10);
    hbar.setBounds(pianoW, getHeight() - 9, getWidth() - pianoW - 12, 8);
    updateScrollbars();
}

void NoteEditor::updateScrollbars()
{
    const double dur = data != nullptr ? data->duration() + 1.0 : 8.0, visible = (getWidth() - pianoW) / pxPerSec;
    hbar.setRangeLimits(0, juce::jmax(dur, viewStart + visible), juce::dontSendNotification);
    hbar.setCurrentRange(viewStart, visible, juce::dontSendNotification);
    vbar.setRangeLimits(0, 96, juce::dontSendNotification);          // MIDI 24..120, de arriba abajo
    vbar.setCurrentRange(120 - topMidi, (getHeight() - rulerH) / pxPerSemi, juce::dontSendNotification);
}

void NoteEditor::scrollBarMoved(juce::ScrollBar* b, double v)
{
    if (b == &hbar) viewStart = v; else topMidi = (float) (120 - v);
    repaint();
}

void NoteEditor::refresh()
{
    data = proc.getAnalysis();
    edit = proc.getEdit();
    recompute();
    if (data.get() != seen)          // archivo nuevo: encuadrar
    {
        seen = data.get();
        viewStart = 0;
        if (data != nullptr)
        {
            pxPerSec = (getWidth() - pianoW) / juce::jlimit(2.0, 8 * 60.0 / bpm(), data->duration());
            std::vector<float> c; for (auto& n : edit.notes) c.push_back(n.center);
            if (! c.empty())
            {
                std::sort(c.begin(), c.end());
                topMidi = juce::jlimit(48.0f, 120.0f, c[c.size() / 2] + (getHeight() - rulerH) / pxPerSemi * 0.5f);
            }
        }
    }
    updateScrollbars();
    repaint();
}

void NoteEditor::recompute()
{
    shift.clear(); meanShift.assign(edit.notes.size(), 0.0f);
    if (data == nullptr) return;
    shift = PitchCorrection::shiftCurve(data->frames, edit.notes, edit.drawn,
                                        ParameterManager::read(proc.apvts), data->sampleRate);
    for (size_t k = 0; k < edit.notes.size(); ++k)
    {
        const double secs = kHop / data->sampleRate;
        float sum = 0; int count = 0;
        for (int i = (int) (edit.notes[k].srcStart / secs); i < (int) (edit.notes[k].srcEnd / secs) && i < (int) shift.size(); ++i)
            if (data->frames[(size_t) i].f0 > 0) { sum += shift[(size_t) i]; ++count; }
        meanShift[k] = count > 0 ? sum / (float) count : 0.0f;
    }
}

float NoteEditor::shownPitch(const Note& n, size_t i) const { return n.center + (i < meanShift.size() ? meanShift[i] : 0.0f); }

double NoteEditor::bpm() const { return proc.manualBpm > 0 ? proc.manualBpm : juce::jlimit(30.0, 300.0, proc.hostBpm.load()); }

double NoteEditor::snapTime(double t) const
{
    if (! snapGrid) return t;
    const double step = 15.0 / bpm();          // semicorchea
    return std::round(t / step) * step;
}

int NoteEditor::noteAt(juce::Point<float> p) const
{
    for (size_t i = 0; i < edit.notes.size(); ++i)
    {
        auto& n = edit.notes[i];
        const float y = midiToY(shownPitch(n, i));
        if (p.x >= timeToX(n.start) && p.x < timeToX(n.end) && std::abs(p.y - y) < juce::jmax(10.0f, pxPerSemi))
            return (int) i;
    }
    return -1;
}

void NoteEditor::commit(bool undoable, const EditState* before)
{
    proc.setEdit(edit, undoable, before);
    recompute(); repaint();
}

//==============================================================================
void NoteEditor::paint(juce::Graphics& g)
{
    const float W = (float) getWidth(), H = (float) getHeight();
    g.fillAll(juce::Colour(0xff121215));
    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(pianoW, rulerH, (int) W - pianoW, (int) H - rulerH);
        const auto scale = ParameterManager::read(proc.apvts).scale;
        for (int m = (int) yToMidi(H) - 1; m <= (int) topMidi + 1; ++m)
        {
            const bool dark = juce::MidiMessage::isMidiNoteBlack(m);
            const bool out = scale > 0 && (int) PitchCorrection::snapToScale((float) m, scale) != m;
            g.setColour(juce::Colour(out ? 0xff0e0e10 : dark ? 0xff17171a : 0xff202024));
            g.fillRect((float) pianoW, midiToY(m + 0.5f), W, pxPerSemi);
            g.setColour(juce::Colour(0x18ffffff));
            g.fillRect((float) pianoW, midiToY(m - 0.5f), W, 1.0f);
        }
    }

    const double beat = 60.0 / bpm();
    const int every = juce::jmax(1, (int) std::ceil(60.0 / (beat * pxPerSec)));
    g.setFont(font(19));
    for (int b = juce::jmax(0, (int) (viewStart / beat)); timeToX(b * beat) < W; ++b)
    {
        const float x = timeToX(b * beat);
        if (x < pianoW) continue;
        g.setColour(juce::Colour(b % 4 == 0 ? 0x80ffffff : 0x50ffffff));
        g.fillRect(x, 0.0f, 1.3f, H);
        g.setColour(juce::Colour(0x18ffffff));
        for (int s = 1; s < 4 && pxPerSec * beat > 60; ++s) g.fillRect(timeToX((b + s * 0.25) * beat), (float) rulerH, 1.0f, H);
        g.setColour(col::dim);
        if (b % every == 0)
            g.drawText(juce::String(b / 4 + 1) + "." + juce::String(b % 4 + 1), (int) x + 7, 2, 60, rulerH - 4, juce::Justification::left);
    }

    if (data == nullptr)
    {
        g.setColour(col::dim); g.setFont(font(26));
        g.drawText(juce::String::fromUTF8("Arrastra aquí una voz en WAV o AIFF, o pulsa Abrir"),
                   getLocalBounds().withTrimmedLeft(pianoW), juce::Justification::centred);
    }
    else
    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(pianoW, rulerH, (int) W - pianoW, (int) H - rulerH);
        const double secs = kHop / data->sampleRate;
        juce::Point<float> prevEnd; double prevT = -10;
        for (size_t k = 0; k < edit.notes.size(); ++k)
        {
            auto& n = edit.notes[k];
            if (onlySelected && ! n.selected) continue;
            const float x1 = timeToX(n.start), x2 = timeToX(n.end);
            if (x2 < pianoW || x1 > W) { prevT = -10; continue; }
            const float cy = midiToY(shownPitch(n, k));
            const int a = juce::jlimit(0, (int) data->frames.size(), (int) (n.srcStart / secs));
            const int b = juce::jlimit(a, (int) data->frames.size(), (int) (n.srcEnd / secs));
            auto frameX = [&] (int i) { return x1 + (x2 - x1) * (float) ((i * secs - n.srcStart) / juce::jmax(secs, n.srcEnd - n.srcStart)); };

            if (b - a > 1)       // forma de onda de la voz original
            {
                juce::Path wave;
                const float amp = pxPerSemi * 5.0f;
                wave.startNewSubPath(x1, cy);
                for (int i = a; i < b; ++i) wave.lineTo(frameX(i), cy - data->peaks[(size_t) i] * amp);
                for (int i = b - 1; i >= a; --i) wave.lineTo(frameX(i), cy + data->peaks[(size_t) i] * amp);
                wave.closeSubPath();
                g.setColour(juce::Colours::white.withAlpha(0.13f));
                g.fillPath(wave);
            }

            const juce::Rectangle<float> r(x1, cy - pxPerSemi, x2 - x1, pxPerSemi * 2.0f);
            const auto base = n.bypass ? juce::Colour(0xff77777d) : col::red;
            for (int i = 4; i > 0; --i) { g.setColour(base.withAlpha(0.07f)); g.fillRoundedRectangle(r.expanded((float) i), 5.0f + i); }
            g.setColour(base.withAlpha(0.92f)); g.fillRoundedRectangle(r, 4);
            if (n.selected) { g.setColour(juce::Colours::white); g.drawRoundedRectangle(r.expanded(2), 5, 2); }

            juce::Path contour, original;
            juce::Point<float> first, last; bool started = false;
            for (int i = a; i < b; ++i)
            {
                const float f0 = data->frames[(size_t) i].f0;
                if (f0 <= 0) continue;
                const float x = frameX(i), m = hzToMidi(f0);
                const float y = midiToY(m + (i < (int) shift.size() ? shift[(size_t) i] : 0.0f));
                if (! started) { contour.startNewSubPath(x, y); original.startNewSubPath(x, midiToY(m)); first = { x, y }; started = true; }
                else           { contour.lineTo(x, y);          original.lineTo(x, midiToY(m)); }
                last = { x, y };
            }
            if (showOriginal) { g.setColour(col::dim.withAlpha(0.55f)); g.strokePath(original, juce::PathStrokeType(1.0f)); }
            g.setColour(juce::Colours::white); g.strokePath(contour, juce::PathStrokeType(2.0f));
            if (started)
            {
                if (n.start - prevT < 0.08) { g.setColour(col::red); g.drawLine({ prevEnd, first }, 2.0f); }
                g.setColour(juce::Colours::white);
                for (auto p : { first, last }) g.fillEllipse(p.x - 4, p.y - 4, 8, 8);
                prevEnd = last; prevT = n.end;
            }
            if (tab == formantTab && std::abs(n.formant) > 0.01f)
                g.drawText(juce::String(n.formant, 1) + " st", r.translated(0, -22).toNearestInt(), juce::Justification::centred);
        }
        if (dragMode == 4) { g.setColour(col::red.withAlpha(0.15f)); g.fillRect(band); g.setColour(col::red); g.drawRect(band); }
    }

    // teclado
    g.setColour(juce::Colour(0xffd6d6da)); g.fillRect(0, rulerH, pianoW, (int) H - rulerH);
    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(0, rulerH, pianoW, (int) H - rulerH);
        for (int m = (int) yToMidi(H) - 1; m <= (int) topMidi + 1; ++m)
        {
            const int pc = ((m % 12) + 12) % 12;
            if (juce::MidiMessage::isMidiNoteBlack(m))
            {
                g.setColour(juce::Colour(0xff0e0e10));
                g.fillRoundedRectangle(0, midiToY(m + 0.5f), pianoW * 0.53f, pxPerSemi, 2);
            }
            else if (pc == 0 || pc == 5) { g.setColour(juce::Colour(0xff77777d)); g.fillRect(0.0f, midiToY(m - 0.5f), (float) pianoW, 1.0f); }
            if (pc == 0)
            {
                g.setColour(juce::Colour(0xff151518)); g.setFont(font(20, true));
                g.drawText("C" + juce::String(m / 12 - 1), 0, (int) midiToY((float) m) - 11, pianoW - 10, 22, juce::Justification::right);
            }
        }
    }

    const float px = timeToX(proc.engine.position.load());
    if (px >= pianoW && px <= W)
    {
        juce::Path head; head.addTriangle(px - 11, 0, px + 11, 0, px, 18);
        g.setColour(col::red); g.fillPath(head); g.fillRect(px - 1, 0.0f, 2.0f, H);
    }
}

void NoteEditor::updatePlayhead()
{
    const float x = timeToX(proc.engine.position.load());
    if (std::abs(x - lastPlayX) < 0.5f) return;
    if (proc.engine.playing && x > getWidth() - 20) { viewStart = proc.engine.position.load(); updateScrollbars(); repaint(); }
    else { repaint((int) lastPlayX - 14, 0, 28, getHeight()); repaint((int) x - 14, 0, 28, getHeight()); }
    lastPlayX = x;
}

//==============================================================================
void NoteEditor::splitNote(int i, double t)
{
    auto n = edit.notes[(size_t) i];
    if (t - n.start < 0.04 || n.end - t < 0.04) return;
    const double srcT = n.srcStart + (n.srcEnd - n.srcStart) * (t - n.start) / (n.end - n.start);
    auto right = n;
    right.start = t; right.srcStart = srcT;
    edit.notes[(size_t) i].end = t; edit.notes[(size_t) i].srcEnd = srcT;
    const double secs = kHop / data->sampleRate;
    edit.notes[(size_t) i].center = NoteDetection::medianMidi(data->frames, (int) (n.srcStart / secs), (int) (srcT / secs));
    right.center = NoteDetection::medianMidi(data->frames, (int) (srcT / secs), (int) (n.srcEnd / secs));
    edit.notes.insert(edit.notes.begin() + i + 1, right);
}

void NoteEditor::drawStroke(juce::Point<float> from, juce::Point<float> to)
{
    const double secs = kHop / data->sampleRate;
    if (from.x > to.x) std::swap(from, to);
    for (auto& n : edit.notes)
    {
        if (n.bypass) continue;
        const int a = (int) (n.srcStart / secs), b = juce::jmin((int) (n.srcEnd / secs), (int) edit.drawn.size());
        for (int i = a; i < b; ++i)
        {
            const float x = timeToX(n.start + (n.end - n.start) * (i * secs - n.srcStart) / (n.srcEnd - n.srcStart));
            if (x < from.x - 1 || x > to.x + 1) continue;
            const float u = to.x > from.x ? juce::jlimit(0.0f, 1.0f, (x - from.x) / (to.x - from.x)) : 1.0f;
            edit.drawn[(size_t) i] = yToMidi(from.y + u * (to.y - from.y));
            changed = true;
        }
    }
}

void NoteEditor::mouseDown(const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    downAt = lastAt = e.position; dragMode = 0; changed = false;
    if (data == nullptr) return;
    if (e.position.y < rulerH || e.position.x < pianoW) { dragMode = 7; proc.engine.seek(juce::jlimit(0.0, data->duration(), xToTime(e.position.x))); repaint(); return; }

    dragStart = edit;
    dragNote = noteAt(e.position);

    if (e.mods.isPopupMenu())
    {
        if (dragNote >= 0 && ! edit.notes[(size_t) dragNote].selected)
        { for (auto& n : edit.notes) n.selected = false; edit.notes[(size_t) dragNote].selected = true; }
        const double t = xToTime(e.position.x);
        juce::PopupMenu m;
        m.addItem("Unir seleccionadas (M)", [this] { mergeSelected(); });
        m.addItem("Separar aqui", dragNote >= 0, false, [this, t, i = dragNote]
        { if (i < (int) edit.notes.size()) { auto before = edit; splitNote(i, t); commit(true, &before); } });
        for (int v : { 0, 50, 100, 150 })
            m.addItem("Vibrato " + juce::String(v) + " %", [this, v] { setSelectedVibrato(v / 100.0f); });
        m.addItem("Restaurar", [this] { resetSelected(); });
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition());
        repaint(); return;
    }

    if (tool == draw) { dragMode = 5; drawStroke(e.position, e.position); recompute(); repaint(); return; }

    if (dragNote < 0)
    {
        if (! e.mods.isShiftDown()) for (auto& n : edit.notes) n.selected = false;
        dragMode = 4; band = {};
        proc.setEdit(edit, false); repaint(); return;
    }

    auto& note = edit.notes[(size_t) dragNote];
    if (tool == erase)
    {
        note.bypass = ! note.bypass; note.offset = 0; note.formant = 0; note.vibrato = 1; note.transitionMs = -1;
        const double secs = kHop / data->sampleRate;
        for (int i = (int) (note.srcStart / secs); i < (int) (note.srcEnd / secs) && i < (int) edit.drawn.size(); ++i) edit.drawn[(size_t) i] = 0;
        commit(true, &dragStart); return;
    }
    if (tool == split) { splitNote(dragNote, xToTime(e.position.x)); commit(true, &dragStart); return; }

    if (e.mods.isShiftDown()) note.selected = ! note.selected;
    else if (! note.selected) { for (auto& n : edit.notes) n.selected = false; note.selected = true; }
    dragStart = edit;
    if (tool == curve) dragMode = 6;
    else if (tab == melodyTab && e.position.x - timeToX(note.start) < 7) dragMode = 2;
    else if (tab == melodyTab && timeToX(note.end) - e.position.x < 7) dragMode = 3;
    else dragMode = 1;
    proc.setEdit(edit, false); repaint();
}

void NoteEditor::mouseDrag(const juce::MouseEvent& e)
{
    if (data == nullptr) return;
    const auto p = e.position;
    if (dragMode == 7) { proc.engine.seek(juce::jlimit(0.0, data->duration(), xToTime(p.x))); repaint(); return; }
    if (dragMode == 5) { drawStroke(lastAt, p); lastAt = p; recompute(); repaint(); return; }
    if (dragMode == 4)
    {
        band = juce::Rectangle<float>(downAt, p);
        for (size_t i = 0; i < edit.notes.size(); ++i)
        {
            auto& n = edit.notes[i];
            const float y = midiToY(shownPitch(n, i));
            n.selected = band.intersects(juce::Rectangle<float>(timeToX(n.start), y - 6, timeToX(n.end) - timeToX(n.start), 12));
        }
        repaint(); return;
    }
    if (dragMode == 0 || dragNote < 0 || e.getDistanceFromDragStart() < 3) return;

    edit = dragStart; changed = true;
    const double dt = (p.x - downAt.x) / pxPerSec;
    float dm = (downAt.y - p.y) / pxPerSemi;
    auto& notes = edit.notes;
    const double minLen = 0.05, dur = data->duration();

    if (dragMode == 6) notes[(size_t) dragNote].transitionMs = juce::jlimit(0.0f, 400.0f, 80.0f + (downAt.y - p.y) * 2.0f);
    else if (dragMode == 2 || dragMode == 3)
    {
        // el borde compartido arrastra también a la nota vecina
        auto& n = notes[(size_t) dragNote];
        const bool left = dragMode == 2;
        const int other = dragNote + (left ? -1 : 1);
        const bool has = other >= 0 && other < (int) notes.size();
        const double edge = left ? n.start : n.end;
        const bool touching = has && std::abs((left ? notes[(size_t) other].end : notes[(size_t) other].start) - edge) < 0.005;
        double lo = left ? (has ? (touching ? notes[(size_t) other].start + minLen : notes[(size_t) other].end) : 0.0) : n.start + minLen;
        double hi = left ? n.end - minLen : (has ? (touching ? notes[(size_t) other].end - minLen : notes[(size_t) other].start) : dur);
        const double t = juce::jlimit(lo, juce::jmax(lo, hi), snapTime(edge + dt));
        (left ? n.start : n.end) = t;
        if (touching) (left ? notes[(size_t) other].end : notes[(size_t) other].start) = t;
    }
    else
    {
        const bool horizontal = tab == melodyTab && std::abs(p.x - downAt.x) > std::abs(p.y - downAt.y);
        if (horizontal)
        {
            auto& n = notes[(size_t) dragNote];
            const double length = n.end - n.start;
            const double lo = dragNote > 0 ? notes[(size_t) dragNote - 1].end : 0.0;
            const double hi = (dragNote + 1 < (int) notes.size() ? notes[(size_t) dragNote + 1].start : dur) - length;
            if (hi > lo) { n.start = juce::jlimit(lo, hi, snapTime(n.start + dt)); n.end = n.start + length; }
        }
        else if (tab == formantTab)
        {
            for (auto& n : notes) if (n.selected) n.formant = juce::jlimit(-6.0f, 6.0f, n.formant + dm * 0.25f);
        }
        else
        {
            const auto scale = ParameterManager::read(proc.apvts).scale;
            if (tab == melodyTab && ! e.mods.isAltDown() && dragNote < (int) meanShift.size())
            {
                const float now = shownPitch(dragStart.notes[(size_t) dragNote], (size_t) dragNote);
                dm = PitchCorrection::snapToScale(now + dm, scale) - now;
            }
            for (auto& n : notes) if (n.selected) n.offset = juce::jlimit(-24.0f, 24.0f, n.offset + dm);
        }
    }
    recompute(); repaint();
}

void NoteEditor::mouseUp(const juce::MouseEvent&)
{
    const int mode = dragMode; dragMode = 0;
    if (mode == 4) { proc.setEdit(edit, false); }
    else if (changed && mode != 7) commit(true, &dragStart);
    changed = false; repaint();
}

void NoteEditor::mouseDoubleClick(const juce::MouseEvent& e)
{
    const int i = noteAt(e.position);
    if (i < 0 || tool != select) return;
    auto before = edit;
    auto& n = edit.notes[(size_t) i];
    const auto scale = ParameterManager::read(proc.apvts).scale;
    n.offset += PitchCorrection::snapToScale(shownPitch(n, (size_t) i), scale) - shownPitch(n, (size_t) i);
    commit(true, &before);
}

void NoteEditor::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float d = std::abs(w.deltaX) > std::abs(w.deltaY) ? w.deltaX : w.deltaY;
    if (e.mods.isCtrlDown() || e.mods.isCommandDown())
    {
        const double t = xToTime(e.position.x);
        pxPerSec = juce::jlimit(20.0, 3000.0, pxPerSec * std::pow(2.0, (double) d));
        viewStart = juce::jmax(0.0, t - (e.position.x - pianoW) / pxPerSec);
    }
    else if (e.mods.isAltDown())
    {
        const float m = yToMidi(e.position.y);
        pxPerSemi = juce::jlimit(5.0f, 50.0f, pxPerSemi * std::pow(2.0f, d));
        topMidi = m + (e.position.y - rulerH) / pxPerSemi;
    }
    else if (e.mods.isShiftDown() || std::abs(w.deltaX) > std::abs(w.deltaY))
        viewStart = juce::jmax(0.0, viewStart - d * 400 / pxPerSec);
    else topMidi = juce::jlimit(48.0f, 120.0f, topMidi + d * 12);
    updateScrollbars(); repaint();
}

void NoteEditor::mergeSelected()
{
    if (data == nullptr) return;
    auto before = edit;
    const double secs = kHop / data->sampleRate;
    for (size_t i = 0; i + 1 < edit.notes.size(); )
    {
        auto& a = edit.notes[i]; auto& b = edit.notes[i + 1];
        if (a.selected && b.selected && b.srcStart - a.srcEnd < 0.1)
        {
            a.end = b.end; a.srcEnd = b.srcEnd;
            a.center = NoteDetection::medianMidi(data->frames, (int) (a.srcStart / secs), (int) (a.srcEnd / secs));
            edit.notes.erase(edit.notes.begin() + (long) i + 1);
        }
        else ++i;
    }
    if (edit.notes.size() != before.notes.size()) commit(true, &before);
}

void NoteEditor::resetSelected()
{
    if (data == nullptr) return;
    auto before = edit;
    const double secs = kHop / data->sampleRate;
    for (auto& n : edit.notes) if (n.selected)
    {
        n.offset = n.formant = 0; n.vibrato = 1; n.transitionMs = -1; n.bypass = false;
        for (int i = (int) (n.srcStart / secs); i < (int) (n.srcEnd / secs) && i < (int) edit.drawn.size(); ++i) edit.drawn[(size_t) i] = 0;
    }
    commit(true, &before);
}

void NoteEditor::setSelectedVibrato(float v)
{
    auto before = edit;
    for (auto& n : edit.notes) if (n.selected) n.vibrato = v;
    commit(true, &before);
}

void NoteEditor::autoCorrectAll()
{
    if (data == nullptr) return;
    auto before = edit;
    for (auto& n : edit.notes) { n.offset = 0; n.bypass = false; }
    std::fill(edit.drawn.begin(), edit.drawn.end(), 0.0f);
    ParameterManager::applyPreset(proc.apvts, (int) proc.apvts.getRawParameterValue("behaviour")->load());
    commit(true, &before);
}

void NoteEditor::zoomToSelection(bool all)
{
    if (data == nullptr) return;
    double a = 1e9, b = 0; float lo = 200, hi = 0;
    for (auto& n : edit.notes) if (all || n.selected)
    { a = juce::jmin(a, n.start); b = juce::jmax(b, n.end); lo = juce::jmin(lo, n.center); hi = juce::jmax(hi, n.center); }
    if (b <= a) return;
    viewStart = juce::jmax(0.0, a - 0.1);
    pxPerSec = juce::jlimit(20.0, 3000.0, (getWidth() - pianoW) / (b - a + 0.2));
    pxPerSemi = juce::jlimit(5.0f, 50.0f, (getHeight() - rulerH) / (hi - lo + 8));
    topMidi = hi + 4;
    updateScrollbars(); repaint();
}

bool NoteEditor::keyPressed(const juce::KeyPress& k)
{
    const bool cmd = k.getModifiers().isCommandDown();
    if (k == juce::KeyPress::spaceKey) { if (proc.engine.playing) proc.engine.pause(); else proc.engine.play(); return true; }
    if (cmd && k.getKeyCode() == 'Z') { if (k.getModifiers().isShiftDown()) proc.redo(); else proc.undo(); return true; }
    if (cmd && k.getKeyCode() == 'Y') { proc.redo(); return true; }
    if (cmd && k.getKeyCode() == 'A') { for (auto& n : edit.notes) n.selected = true; proc.setEdit(edit, false); return true; }
    if (k.getKeyCode() == 'M') { mergeSelected(); return true; }
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { resetSelected(); return true; }
    const int dir = k.getKeyCode() == juce::KeyPress::upKey ? 1 : k.getKeyCode() == juce::KeyPress::downKey ? -1 : 0;
    if (dir != 0)
    {
        auto before = edit;
        for (auto& n : edit.notes) if (n.selected) n.offset += dir * (k.getModifiers().isShiftDown() ? 0.1f : 1.0f);
        commit(true, &before); return true;
    }
    return false;
}
} // namespace pll
