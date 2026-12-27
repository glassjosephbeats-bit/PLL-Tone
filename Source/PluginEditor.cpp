#include "PluginEditor.h"
#include "BinaryData.h"

using namespace pll;
using I = IconButton;

static const char* knobIds[] = { "correction", "drift", "formant", "transition", "speed", "strength" };
static const int knobX[] = { 115, 309, 491, 668, 1232, 1378 };
static juce::String es(const char* s) { return juce::String::fromUTF8(s); }

MainPanel::MainPanel(PLLToneAudioProcessor& p)
    : proc(p), editor(p),
      tabs { { "Melody", I::melody, "Melody" }, { "Pitch", I::pitch, "Pitch" }, { "Formant", I::formant, "Formant" }, { "Auto", I::automatic, "Auto" } },
      tools { { "Seleccionar", I::arrow }, { "Dibujar afinacion", I::pencil }, { "Borrar (dejar original)", I::eraser }, { "Separar nota", I::split }, { "Transicion (arrastrar arriba/abajo)", I::curve } },
      gear("Ajustes", I::gear), help("Ayuda", I::help), undoB("Deshacer", I::undo), redoB("Rehacer", I::redo),
      openB("Abrir WAV/AIFF", I::open), playB("Reproducir / pausa", I::play), stopB("Stop", I::stop),
      loopB("Loop (seleccion o todo)", I::loop), saveB("Exportar WAV", I::save), monitorB("Monitorizar la entrada", I::speaker)
{
    logo = juce::ImageCache::getFromMemory(BinaryData::logo_png, BinaryData::logo_pngSize);
    auto add = [this] (juce::Component& c, int x, int y, int w, int h) { addAndMakeVisible(c); c.setBounds(x, y - 58, w, h); };
    add(editor, 18, 252, 1634, 426);

    const int tx[] = { 477, 675, 845, 1049 }, tw[] = { 194, 166, 200, 163 };
    for (int i = 0; i < 4; ++i) { add(tabs[i], tx[i], 87, tw[i], 68); tabs[i].onClick = [this, i] { setTab(i); }; }
    const int ox[] = { 33, 115, 197, 279, 362 };
    for (int i = 0; i < 5; ++i) { add(tools[i], ox[i], 177, 70, 60); tools[i].onClick = [this, i] { setTool(i); }; }

    add(behaviour, 1294, 91, 204, 54);
    behaviour.addItemList(ParameterManager::behaviours(), 1);
    behaviour.onChange = [this] { ParameterManager::applyPreset(proc.apvts, behaviour.getSelectedItemIndex()); };
    add(gear, 1516, 87, 60, 62);   gear.onClick = [this] { showSettings(); };
    add(help, 1588, 87, 60, 62);   help.onClick = [this] { showHelp(); };

    IconButton* transport[] = { &openB, &playB, &stopB, &loopB, &saveB };
    for (int i = 0; i < 5; ++i) add(*transport[i], 444 + i * 46, 180, 46, 54);
    add(undoB, 686, 180, 60, 54); add(redoB, 744, 180, 60, 54);
    openB.onClick = [this] { openFile(); };
    saveB.onClick = [this] { exportFile(); };
    playB.onClick = [this] { if (proc.engine.playing) proc.engine.pause(); else proc.engine.play(); };
    stopB.onClick = [this] { proc.engine.stop(); editor.repaint(); };
    loopB.onClick = [this]
    {
        proc.engine.loop = ! proc.engine.loop.load();
        double a = 1e9, b = 0;
        for (auto& n : proc.getEdit().notes) if (n.selected) { a = juce::jmin(a, n.start); b = juce::jmax(b, n.end); }
        proc.engine.loopStart = b > a ? a : 0.0; proc.engine.loopEnd = b > a ? b : 0.0;
    };
    undoB.onClick = [this] { proc.undo(); };
    redoB.onClick = [this] { proc.redo(); };

    add(snap, 1022, 181, 133, 52); snap.addItem("Grid", 1); snap.addItem("Off", 2); snap.setSelectedId(1, juce::dontSendNotification);
    snap.onChange = [this] { editor.snapGrid = snap.getSelectedId() == 1; };

    add(scale, 1255, 181, 167, 52);
    const auto names = ParameterManager::scaleNames();
    scale.getRootMenu()->addItem(1, names[0]);
    const char* types[] = { "Major", "Minor", "Harmonic Minor", "Major Pent.", "Minor Pent." };
    for (int t = 0; t < 5; ++t)
    {
        juce::PopupMenu sub;
        for (int r = 0; r < 12; ++r) sub.addItem(2 + t * 12 + r, names[1 + t * 12 + r]);
        scale.getRootMenu()->addSubMenu(types[t], sub);
    }
    scaleAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, "scale", scale);

    add(view, 1520, 181, 113, 52);
    view.addItemList({ "All", "Selected", "Zoom sel.", "Original" }, 1);
    view.setSelectedId(1, juce::dontSendNotification);
    view.onChange = [this]
    {
        const int id = view.getSelectedId();
        if (id == 1) { editor.onlySelected = false; editor.zoomToSelection(true); }
        if (id == 2) editor.onlySelected = true;
        if (id == 3) editor.zoomToSelection(false);
        if (id == 4) editor.showOriginal = ! editor.showOriginal;
        editor.repaint();
    };

    for (int i = 0; i < 6; ++i)
    {
        auto& k = knobs[i];
        k.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        k.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 100, 30);
        k.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        add(k, knobX[i] - 50, 745, 100, 118);
        attach[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, knobIds[i], k);
        k.textFromValueFunction = [i] (double v) { return i == 3 ? juce::String(v, 0) + " ms" : juce::String(v, i == 2 ? 1 : 0) + " %"; };
        k.updateText();
    }

    const char* m[] = { "Monophonic", "Polyphonic", "Hybrid" };
    const int mx[] = { 779, 894, 1008 }, mw[] = { 115, 114, 115 };
    for (int i = 0; i < 3; ++i)
    {
        modes[i].setButtonText(m[i]); add(modes[i], mx[i], 759, mw[i], 57);
        modes[i].onClick = [this, i] { ParameterManager::set(proc.apvts, "mode", (float) i); };
    }
    modes[1].setEnabled(false);   // no implementado: no se simula
    modes[1].setTooltip(es("Edición polifónica: todavía no está implementada"));
    modes[2].setTooltip(es("Corrige solo los tramos con afinación clara; deja intactos soplos y voz rota"));

    add(extraLabel, 560, 624, 130, 34); add(extra, 690, 624, 400, 34);
    add(extra2Label, 1110, 624, 120, 34); add(extra2, 1230, 624, 400, 34);
    for (auto* l : { &extraLabel, &extra2Label }) l->setColour(juce::Label::backgroundColourId, col::panel.withAlpha(0.92f));
    extra2.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 26); add(autoB, 1380, 618, 250, 46);
    extra.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 26);
    autoB.setButtonText("Corregir todo"); autoB.onClick = [this] { editor.autoCorrectAll(); };
    add(monitorB, 1600, 767, 40, 40);
    monitorB.onClick = [this] { proc.engine.monitor = ! proc.engine.monitor.load(); };
    add(status, 30, 898, 420, 30); status.setFont(font(17)); status.setColour(juce::Label::textColourId, col::dim);

    proc.addChangeListener(this);
    setTool(0); setTab(0);
    refresh();
    startTimerHz(30);
}

MainPanel::~MainPanel() { proc.removeChangeListener(this); }

void MainPanel::setTab(int t)
{
    editor.tab = (NoteEditor::Tab) t;
    for (int i = 0; i < 4; ++i) tabs[i].setToggleState(i == t, juce::dontSendNotification);
    extraAttach.reset(); extra2Attach.reset();
    for (juce::Component* c : { (juce::Component*) &extra, (juce::Component*) &extra2, (juce::Component*) &extra2Label }) c->setVisible(t == 1);
    extraLabel.setVisible(t == 1 || t == 2); autoB.setVisible(t == 3);
    extraLabel.setBounds(t == 2 ? juce::Rectangle<int>(1020, 566, 610, 34) : juce::Rectangle<int>(560, 566, 130, 34));
    if (t == 1)
    {
        extraLabel.setText("Transpose (st)", juce::dontSendNotification);
        extra2Label.setText("Vibrato (%)", juce::dontSendNotification);
        extraAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, "transpose", extra);
        extra2Attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, "vibrato", extra2);
    }
    if (t == 2) extraLabel.setText("Arrastra notas arriba o abajo para cambiar sus formantes", juce::dontSendNotification);
    editor.repaint();
}

void MainPanel::setTool(int t)
{
    editor.tool = (NoteEditor::Tool) t;
    for (int i = 0; i < 5; ++i) tools[i].setToggleState(i == t, juce::dontSendNotification);
}

void MainPanel::refresh()
{
    behaviour.setSelectedItemIndex((int) proc.apvts.getRawParameterValue("behaviour")->load(), juce::dontSendNotification);
    const int mode = (int) proc.apvts.getRawParameterValue("mode")->load();
    for (int i = 0; i < 3; ++i) modes[i].setToggleState(i == mode, juce::dontSendNotification);
    undoB.setEnabled(proc.canUndo()); redoB.setEnabled(proc.canRedo());
    status.setText(proc.getStatus(), juce::dontSendNotification);
    editor.refresh();
}

void MainPanel::timerCallback()
{
    juce::String params;
    for (auto& id : ParameterManager::ids()) params << proc.apvts.getRawParameterValue(id)->load() << ",";
    params << proc.hostBpm.load();
    if (params != lastParams) { lastParams = params; refresh(); }

    inLevel = juce::jmax(proc.engine.inPeak.exchange(0), inLevel * 0.85f);
    outLevel = juce::jmax(proc.engine.outPeak.exchange(0), outLevel * 0.85f);
    repaint(meters);
    playB.setToggleState(proc.engine.playing, juce::dontSendNotification);
    loopB.setToggleState(proc.engine.loop, juce::dontSendNotification);
    monitorB.setToggleState(proc.engine.monitor, juce::dontSendNotification);
    editor.updatePlayhead();
}

void MainPanel::paint(juce::Graphics& g)
{
    g.fillAll(col::bg);
    g.addTransform(juce::AffineTransform::translation(0, -58));     // coordenadas de la imagen

    g.setGradientFill({ juce::Colour(0xff3a080c), 0, 60, col::bg, 620, 170, false });
    g.fillRect(4, 62, 1664, 106);
    g.drawImage(logo, juce::Rectangle<float>(58, 72, 90, 86), juce::RectanglePlacement::centred);
    auto title = juce::Font(juce::FontOptions(52.0f, juce::Font::bold | juce::Font::italic));
    juce::GlyphArrangement a;
    a.addLineOfText(title, "PLL", 182, 135);
    const float end = a.getBoundingBox(0, -1, true).getRight();
    g.setFont(title);
    g.setColour(col::text); g.drawSingleLineText("PLL", 182, 135);
    g.setColour(col::red);  g.drawSingleLineText("-Tone", (int) end + 2, 135);

    drawPanel(g, { 18, 170, 1634, 75 }, 16, false);
    drawPanel(g, { 682, 181, 124, 52 }, 10, false);
    g.setColour(col::text); g.setFont(font(21));
    g.drawText("Snap:", 930, 181, 80, 52, juce::Justification::right);
    g.drawText("Scale:", 1160, 181, 84, 52, juce::Justification::right);
    g.drawText("View:", 1430, 181, 80, 52, juce::Justification::right);

    drawPanel(g, { 18, 696, 193, 178 }, 16, true);
    drawPanel(g, { 221, 696, 1237, 178 }, 16, false);
    drawPanel(g, { 764, 712, 374, 146 }, 12, false);
    drawPanel(g, { 1470, 696, 182, 178 }, 16, false);
    g.setColour(col::line);
    for (int x : { 400, 582, 750, 1152 }) g.fillRect(x, 712, 1, 146);

    g.setColour(col::text); g.setFont(font(21));
    const char* names[] = { "Correction", "Pitch Drift", "Formant Shift", "Transition", "Speed", "Strength" };
    for (int i = 0; i < 6; ++i) g.drawText(names[i], knobX[i] - 85, 712, 170, 28, juce::Justification::centred);
    g.drawText("Mode", 764, 714, 374, 28, juce::Justification::centred);

    const float levels[] = { inLevel, outLevel };
    const bool clips[] = { proc.engine.inClip, proc.engine.outClip };
    for (int i = 0; i < 2; ++i)
    {
        const float x = 1504.0f + i * 55;
        g.setColour(col::text); g.setFont(font(19));
        g.drawText(i == 0 ? "In" : "Out", (int) x - 14, 710, 52, 24, juce::Justification::centred);
        juce::Rectangle<float> r(x, 742, 23, 113);
        g.setColour(clips[i] ? col::red : juce::Colour(0xff25251c)); g.fillRoundedRectangle(r, 8);
        const float db = juce::Decibels::gainToDecibels(levels[i], -60.0f);
        const float h = r.getHeight() * juce::jlimit(0.0f, 1.0f, (db + 60) / 60);
        g.setGradientFill({ juce::Colour(0xfff0d000), x, 742, juce::Colour(0xff10c818), x, 830, false });
        g.fillRoundedRectangle(r.withTop(r.getBottom() - h), 8);
    }

    g.setColour(col::red.withAlpha(0.6f));
    juce::Path foot; foot.startNewSubPath(10, 886); foot.lineTo(420, 886); foot.lineTo(450, 894);
    foot.lineTo(1225, 894); foot.lineTo(1255, 886); foot.lineTo(1662, 886);
    g.strokePath(foot, juce::PathStrokeType(2));
    g.setColour(col::dim); g.setFont(font(20).withExtraKerningFactor(0.14f));
    g.drawText(es("PLL-Tone  •  Natural Pitch Correction"), 500, 900, 672, 32, juce::Justification::centred);
}

void MainPanel::openFile()
{
    chooser = std::make_unique<juce::FileChooser>("Abrir voz", juce::File(), "*.wav;*.aif;*.aiff");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this] (const juce::FileChooser& c) { if (c.getResult().existsAsFile()) proc.loadFile(c.getResult()); });
}

void MainPanel::exportFile()
{
    chooser = std::make_unique<juce::FileChooser>("Exportar WAV", juce::File(), "*.wav");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                         [this] (const juce::FileChooser& c)
                         { if (c.getResult() != juce::File()) proc.exportFile(c.getResult().withFileExtension("wav")); });
}

void MainPanel::showSettings()
{
    juce::PopupMenu m, bpm, bits, rate;
    for (int v : { 0, 70, 80, 90, 100, 110, 120, 128, 140, 160 })
        bpm.addItem(v == 0 ? "Seguir al host" : juce::String(v), true, (int) proc.manualBpm == v, [this, v] { proc.manualBpm = v; editor.repaint(); });
    for (int v : { 16, 24, 32 })
        bits.addItem(juce::String(v) + (v == 32 ? " bit float" : " bit"), true, proc.exportBits == v, [this, v] { proc.exportBits = v; });
    for (int v : { 0, 44100, 48000, 88200, 96000 })
        rate.addItem(v == 0 ? "La del archivo" : juce::String(v) + " Hz", true, (int) proc.exportRate == v, [this, v] { proc.exportRate = v; });
    m.addItem("Sincronizar con el transporte del host", true, proc.engine.followHost,
              [this] { proc.engine.followHost = ! proc.engine.followHost.load(); });
    m.addSubMenu("Tempo de la rejilla", bpm);
    m.addSubMenu(es("Exportar: profundidad"), bits);
    m.addSubMenu("Exportar: frecuencia de muestreo", rate);
    m.addItem("Borrar indicadores de clipping", [this] { proc.engine.inClip = false; proc.engine.outClip = false; });
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&gear));
}

void MainPanel::showHelp()
{
    juce::AlertWindow::showAsync(juce::MessageBoxOptions()
        .withTitle("PLL-Tone").withButton("OK").withAssociatedComponent(this)
        .withMessage(es("Arrastrar nota: afinar (Alt = libre) o mover. Bordes: duración.\n"
                        "Doble clic: llevar a la escala. Clic derecho: unir, separar, vibrato.\n"
                        "Flechas: semitono (Mayús = 10 cents). Supr: restaurar. M: unir.\n"
                        "Ctrl+rueda: zoom horizontal. Alt+rueda: zoom vertical. Mayús+rueda: desplazar.\n"
                        "Espacio: reproducir/pausa. Ctrl+Z / Ctrl+Y: deshacer / rehacer.")), nullptr);
}

PLLToneAudioProcessorEditor::PLLToneAudioProcessorEditor(PLLToneAudioProcessor& p) : AudioProcessorEditor(p), proc(p)
{
    setLookAndFeel(&look);
    panel = std::make_unique<MainPanel>(p);
    addAndMakeVisible(*panel);
    panel->sendLookAndFeelChange();
    const int w = proc.editorWidth;
    setResizable(true, true);
    setResizeLimits(836, 442, 2508, 1325);
    getConstrainer()->setFixedAspectRatio((double) MainPanel::W / MainPanel::H);
    setSize(w, juce::roundToInt(w * (double) MainPanel::H / MainPanel::W));
}

PLLToneAudioProcessorEditor::~PLLToneAudioProcessorEditor() { panel.reset(); setLookAndFeel(nullptr); }

void PLLToneAudioProcessorEditor::resized()
{
    if (panel == nullptr) return;
    panel->setBounds(0, 0, MainPanel::W, MainPanel::H);
    panel->setTransform(juce::AffineTransform::scale((float) getWidth() / MainPanel::W));
    proc.editorWidth = getWidth();
}

bool PLLToneAudioProcessorEditor::isInterestedInFileDrag(const juce::StringArray& f)
{
    return f.size() == 1 && juce::File(f[0]).hasFileExtension("wav;aif;aiff");
}
void PLLToneAudioProcessorEditor::filesDropped(const juce::StringArray& f, int, int) { proc.loadFile(juce::File(f[0])); }
