#include "CustomLookAndFeel.h"

namespace pll {

juce::Font font(float h, bool bold)
{
    return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain));
}

void drawPanel(juce::Graphics& g, juce::Rectangle<float> r, float radius, bool glow)
{
    if (glow)
        for (int i = 4; i > 0; --i)
        {
            g.setColour(col::red.withAlpha(0.06f));
            g.drawRoundedRectangle(r.expanded((float) i), radius + i, 2.5f);
        }
    g.setGradientFill({ glow ? juce::Colour(0xff4a0c11) : col::panelHi, r.getX(), r.getY(),
                        glow ? juce::Colour(0xff17070a) : juce::Colour(0xff101013), r.getX(), r.getBottom(), false });
    g.fillRoundedRectangle(r, radius);
    g.setColour(glow ? col::red : col::line);
    g.drawRoundedRectangle(r.reduced(0.7f), radius, glow ? 1.8f : 1.2f);
}

CustomLookAndFeel::CustomLookAndFeel()
{
    setColour(juce::ComboBox::textColourId, col::text);
    setColour(juce::PopupMenu::backgroundColourId, col::panel);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, col::redDark);
    setColour(juce::ScrollBar::thumbColourId, col::red.withAlpha(0.8f));
    setColour(juce::Slider::textBoxTextColourId, col::text);
    setColour(juce::Slider::trackColourId, col::red);
    setColour(juce::Slider::thumbColourId, col::text);
    setColour(juce::TooltipWindow::backgroundColourId, col::panel);
}

void CustomLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float start, float end, juce::Slider&)
{
    auto r = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(5);
    const float radius = juce::jmin(r.getWidth(), r.getHeight()) / 2, angle = start + pos * (end - start);
    const auto c = r.getCentre();
    juce::Path track, value;
    track.addCentredArc(c.x, c.y, radius, radius, 0, start, end, true);
    value.addCentredArc(c.x, c.y, radius, radius, 0, start, angle, true);
    g.setColour(juce::Colour(0xff3a1014));
    g.strokePath(track, juce::PathStrokeType(6, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(col::red.withAlpha(0.25f)); g.strokePath(value, juce::PathStrokeType(10));
    g.setColour(col::red);                  g.strokePath(value, juce::PathStrokeType(5));
    const float k = radius - 7;
    g.setGradientFill({ juce::Colour(0xff4a4a50), c.x, c.y - k, juce::Colour(0xff09090b), c.x, c.y + k, false });
    g.fillEllipse(c.x - k, c.y - k, 2 * k, 2 * k);
    g.setColour(juce::Colour(0xff1a1a1d));
    g.fillEllipse(c.x - k + 4, c.y - k + 4, 2 * k - 8, 2 * k - 8);
    g.setColour(col::red);
    g.drawLine({ c.getPointOnCircumference(k * 0.3f, angle), c.getPointOnCircumference(k - 3, angle) }, 3.0f);
}

void CustomLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool)
{
    drawPanel(g, b.getLocalBounds().toFloat().reduced(3), 8, b.getToggleState());
    if (over) { g.setColour(juce::Colours::white.withAlpha(0.05f)); g.fillRoundedRectangle(b.getLocalBounds().toFloat().reduced(3), 8); }
}

void CustomLookAndFeel::drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    drawPanel(g, juce::Rectangle<float>(0, 0, (float) w, (float) h).reduced(1), 10, false);
    juce::Path p;
    const float cx = (float) w - 24, cy = (float) h / 2;
    p.startNewSubPath(cx - 7, cy - 4); p.lineTo(cx, cy + 3); p.lineTo(cx + 7, cy - 4);
    g.setColour(box.isEnabled() ? col::text : col::dim);
    g.strokePath(p, juce::PathStrokeType(2.2f));
}

void CustomLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& l)
{
    l.setBounds(10, 1, box.getWidth() - 46, box.getHeight() - 2);
    l.setFont(font(20.0f));
}

IconButton::IconButton(const juce::String& name, Icon i, const juce::String& caption)
    : juce::Button(name), icon(i), label(caption) { setTooltip(name); }

static juce::Path iconPath(IconButton::Icon i)      // en una caja de 24 x 24
{
    juce::Path p;
    auto line = [&p] (float x1, float y1, float x2, float y2) { p.startNewSubPath(x1, y1); p.lineTo(x2, y2); };
    switch (i)
    {
        case IconButton::melody: { const float v[] = { 12,12,8,16,3,21,9,15,12,12 };
            p.startNewSubPath(0, v[0]); for (int k = 1; k < 10; ++k) p.lineTo(k * 2.4f, v[k]); p.lineTo(24, 12); break; }
        case IconButton::pitch:   p.addEllipse(4, 4, 16, 16); p.addEllipse(10, 10, 4, 4); line(12,0,12,6); line(12,18,12,24); line(0,12,6,12); line(18,12,24,12); break;
        case IconButton::formant: for (float y : { 6.0f, 12.0f, 18.0f }) { p.startNewSubPath(1, y); p.cubicTo(8, y - 7, 15, y + 7, 23, y); } break;
        case IconButton::automatic: p.addStar({ 10, 14 }, 4, 2.5f, 10); p.addStar({ 19, 5 }, 4, 1.5f, 5); break;
        case IconButton::gear:    p.addStar({ 12, 12 }, 8, 8.5f, 11.5f); p.addEllipse(8, 8, 8, 8); break;
        case IconButton::arrow:   p.startNewSubPath(6,2); p.lineTo(19,14); p.lineTo(13,15); p.lineTo(16,22); p.lineTo(12,23); p.lineTo(10,16); p.lineTo(6,20); p.closeSubPath(); break;
        case IconButton::pencil:  p.startNewSubPath(3,21); p.lineTo(5,15); p.lineTo(17,3); p.lineTo(21,7); p.lineTo(9,19); p.closeSubPath(); line(14,6,18,10); break;
        case IconButton::eraser:  p.startNewSubPath(3,16); p.lineTo(14,4); p.lineTo(22,11); p.lineTo(13,21); p.lineTo(7,21); p.closeSubPath(); line(8,11,17,18); break;
        case IconButton::split:   line(12,1,12,23); line(1,12,8,12); line(16,12,23,12); line(15,8,20,4); break;
        case IconButton::curve:   p.startNewSubPath(2,18); p.cubicTo(8,0,16,24,22,6); break;
        case IconButton::undo:    p.startNewSubPath(4,10); p.cubicTo(14,2,24,10,18,20); line(4,10,11,10); line(4,10,6,3); break;
        case IconButton::redo:    p.startNewSubPath(20,10); p.cubicTo(10,2,0,10,6,20); line(20,10,13,10); line(20,10,18,3); break;
        case IconButton::open:    p.startNewSubPath(2,6); p.lineTo(9,6); p.lineTo(11,9); p.lineTo(22,9); p.lineTo(20,20); p.lineTo(2,20); p.closeSubPath(); break;
        case IconButton::play:    p.addTriangle(6,3, 21,12, 6,21); break;
        case IconButton::stop:    p.addRectangle(5,5,14,14); break;
        case IconButton::loop:    p.addCentredArc(12,12,9,7,0,0.6f,5.6f,true); line(17,2,18,8); line(18,8,12,8); break;
        case IconButton::save:    line(12,3,12,15); line(7,10,12,15); line(17,10,12,15); line(3,21,21,21); break;
        case IconButton::speaker: p.startNewSubPath(2,9); p.lineTo(7,9); p.lineTo(13,3); p.lineTo(13,21); p.lineTo(7,15); p.lineTo(2,15); p.closeSubPath();
                                  p.addCentredArc(13,12,6,6,0,0.7f,2.4f,true); break;
        default: break;
    }
    return p;
}

void IconButton::paintButton(juce::Graphics& g, bool over, bool down)
{
    if (icon != speaker) getLookAndFeel().drawButtonBackground(g, *this, {}, over, down);
    auto r = getLocalBounds().toFloat();
    const float size = juce::jmin(26.0f, r.getHeight() - 14);
    auto area = label.isEmpty() ? r.withSizeKeepingCentre(size, size)
                                : r.removeFromLeft(r.getWidth() * 0.36f).withSizeKeepingCentre(size, size).translated(6, 0);
    g.setColour(! isEnabled() ? col::dim.withAlpha(0.4f) : (icon == speaker && getToggleState()) ? col::red : col::text);
    if (icon == help) { g.setFont(font(30, true)); g.drawText("?", getLocalBounds(), juce::Justification::centred); }
    else
    {
        auto p = iconPath(icon);
        p.applyTransform(juce::AffineTransform::scale(size / 24.0f).translated(area.getX(), area.getY()));
        if (icon == play || icon == stop) g.fillPath(p); else g.strokePath(p, juce::PathStrokeType(2.1f));
    }
    if (label.isNotEmpty()) { g.setFont(font(20, true)); g.drawText(label, r.toNearestInt(), juce::Justification::centred); }
}
} // namespace pll
