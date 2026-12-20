#include "PluginEditor.h"

namespace {
using juce::Colour;

// Palette (original): putty hammertone module, graphite side strip, burnt-orange indices
const Colour kPlate      (0xffd3ccbb);
const Colour kPlateEdge  (0xffa79f8c);
const Colour kInk        (0xff26231f);
const Colour kInkDim     (0xff6e675b);
const Colour kAccent     (0xffc65f26);
const Colour kStrip      (0xff2b2c2f);
const Colour kStripEdge  (0xff17181a);
const Colour kCream      (0xffe9e1cf);
const Colour kCreamDim   (0xff9d968a);
const Colour kAmber      (0xffffb54d);

constexpr float kStart = juce::MathConstants<float>::pi * (1.0f + 1.0f / 6.0f);   // 300 degrees of travel
constexpr float kEnd   = juce::MathConstants<float>::pi * (3.0f - 1.0f / 6.0f);
constexpr float kInStart = juce::MathConstants<float>::pi * (1.0f + 1.0f / 12.0f);  // sensitivity switch: 330 degrees
constexpr float kInEnd   = juce::MathConstants<float>::pi * (3.0f - 1.0f / 12.0f);
const char* const kInputHotspot = "@input";   // hotspot id for the combined sensitivity switch

juce::Point<float> polar (juce::Point<float> c, float r, float a) { return { c.x + r * std::sin (a), c.y - r * std::cos (a) }; }

juce::Font font (float size, bool bold = false, float kerning = 0.04f)
{
    juce::Font f (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    f.setExtraKerningFactor (kerning);
    return f;
}

// Layout, logical 420 x 940. Module: x 0..252 (centre 126). Strip: x 252..420 (centre 336).
// knob rectangles include a 6 px margin for the drop shadow (kShadowPad)
constexpr int kShadowPad = 6;
const juce::Rectangle<int> rGain     {  68, 102, 116, 116 };
const juce::Rectangle<int> rHigh     {  88, 314,  76,  76 };
const juce::Rectangle<int> rMidRing  {  74, 450, 104, 104 };
const juce::Rectangle<int> rLowRing  {  74, 612, 104, 104 };
const juce::Rectangle<int> rCut      {  91, 773,  70,  70 };
const juce::Rectangle<int> rFader    { 316, 300,  40, 352 };
const juce::Rectangle<int> rOut      { 302, 694,  68,  68 };
constexpr int kFaderIndent = 22;   // = getSliderThumbRadius

juce::Rectangle<int> innerOf (juce::Rectangle<int> ring) { return ring.withSizeKeepingCentre (60, 60); }
float knobRadius (juce::Rectangle<int> r) { return (float) r.getWidth() * 0.5f - (float) kShadowPad; }

// Brushed-metal cap: radial streaks over a soft gradient
void brushedDisc (juce::Graphics& g, juce::Point<float> c, float r, float alpha)
{
    g.setGradientFill (juce::ColourGradient (Colour (0xffe9e9e6).withMultipliedAlpha (alpha), c.x - r * 0.6f, c.y - r * 0.8f,
                                             Colour (0xff8d9095).withMultipliedAlpha (alpha), c.x + r * 0.7f, c.y + r, true));
    g.fillEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c));
    juce::Random rng (7);
    for (int i = 0; i < 72; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / 72.0f;
        g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha ((0.03f + 0.05f * rng.nextFloat()) * alpha));
        g.drawLine (juce::Line<float> (c, polar (c, r * 0.98f, a)), 1.1f);
    }
    // conic sheen: two bright and two dark sectors
    for (int k = 0; k < 4; ++k)
    {
        juce::Path wedge;
        const float a0 = juce::MathConstants<float>::halfPi * (float) k + 0.5f;
        wedge.addPieSegment (juce::Rectangle<float> (r * 2, r * 2).withCentre (c), a0, a0 + 0.55f, 0.0f);
        g.setColour ((k % 2 ? juce::Colours::black : juce::Colours::white).withAlpha (0.07f * alpha));
        g.fillPath (wedge);
    }
    g.setColour (Colour (0x55000000).withMultipliedAlpha (alpha));
    g.drawEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c), 1.0f);
}

void knurledSkirt (juce::Graphics& g, juce::Point<float> c, float r, int teeth, float alpha)
{
    g.setGradientFill (juce::ColourGradient (Colour (0xff3c3d40).withMultipliedAlpha (alpha), c.x, c.y - r,
                                             Colour (0xff0d0d0e).withMultipliedAlpha (alpha), c.x, c.y + r, false));
    g.fillEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c));
    for (int i = 0; i < teeth; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / (float) teeth;
        const float light = 0.5f + 0.5f * -std::cos (a);   // ridges catch the light from the top
        g.setColour (juce::Colours::white.withAlpha ((0.04f + 0.10f * light) * alpha));
        g.drawLine (juce::Line<float> (polar (c, r - 4.0f, a), polar (c, r - 0.6f, a)), 1.2f);
    }
    g.setColour (Colour (0x30ffffff).withMultipliedAlpha (alpha));
    g.drawEllipse (juce::Rectangle<float> (r * 2 - 1, r * 2 - 1).withCentre (c), 0.8f);
}

void dropShadow (juce::Graphics& g, juce::Point<float> c, float r, float alpha)
{
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.10f * alpha));
        g.fillEllipse (juce::Rectangle<float> (r * 2 + (float) i * 3, r * 2 + (float) i * 3).withCentre (c.translated (0, 2.0f + (float) i)));
    }
}
} // namespace

//==============================================================================
C73LookAndFeel::C73LookAndFeel()
{
    setColour (juce::ComboBox::textColourId, kCream);
    setColour (juce::ComboBox::arrowColourId, kCreamDim);
    setColour (juce::PopupMenu::backgroundColourId, Colour (0xff1e1f21));
    setColour (juce::PopupMenu::textColourId, kCream);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, kAccent.darker (0.2f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::BubbleComponent::backgroundColourId, Colour (0xf01e1f21));
    setColour (juce::BubbleComponent::outlineColourId, kAccent);
    setColour (juce::TooltipWindow::backgroundColourId, Colour (0xf01e1f21));
    setColour (juce::TooltipWindow::textColourId, kCream);
    setColour (juce::TooltipWindow::outlineColourId, Colour (0xff4a4f57));
}

void C73LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                       float startAngle, float endAngle, juce::Slider& s)
{
    const auto style = s.getProperties()["style"].toString();
    const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const auto c = b.getCentre();
    const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - (style == "inner" ? 4.0f : 6.0f);
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float alpha = s.isEnabled() ? 1.0f : 0.55f;

    auto indexLine = [&] (float r0, float r1, float thick, Colour col) {
        g.setColour (col.withMultipliedAlpha (alpha));
        g.drawLine (juce::Line<float> (polar (c, r0, angle), polar (c, r1, angle)), thick);
    };

    if (style == "ring")
    {
        // outer ring of a concentric pair: knurled skirt with a raised pointer tab
        dropShadow (g, c, R, alpha);
        knurledSkirt (g, c, R, 56, alpha);
        g.setColour (Colour (0xff111112).withMultipliedAlpha (alpha));
        g.fillEllipse (juce::Rectangle<float> (R * 1.18f, R * 1.18f).withCentre (c));
        juce::Path tab;
        tab.addRoundedRectangle (-3.5f, -R - 1.0f, 7.0f, 15.0f, 2.5f);
        g.setColour (kAccent.withMultipliedAlpha (alpha));
        g.fillPath (tab, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
        g.setColour (Colour (0x40000000));
        g.strokePath (tab, juce::PathStrokeType (0.8f), juce::AffineTransform::rotation (angle).translated (c.x, c.y));
        return;
    }

    // single knob: knurled skirt, brushed cap, orange index on the skirt, engraved line on the cap
    const bool inner = style == "inner";
    const float capR = inner ? R * 0.80f : R * 0.64f;
    if (! inner) dropShadow (g, c, R, alpha);
    else
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f * alpha));
        g.fillEllipse (juce::Rectangle<float> (R * 2 + 3, R * 2 + 3).withCentre (c.translated (0, 2)));
    }
    knurledSkirt (g, c, R, inner ? 30 : (style == "gain" ? 48 : 36), alpha);
    brushedDisc (g, c, capR, alpha);
    if (! inner) indexLine (capR + 2.0f, R - 1.5f, style == "gain" ? 4.0f : 3.0f, kAccent);
    indexLine (capR * 0.18f, capR * 0.86f, inner ? 2.6f : 2.2f, inner ? kAccent.darker (0.15f) : Colour (0xff2b2b2d));
}

void C73LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                       juce::Slider::SliderStyle, juce::Slider& s)
{
    const float cx = (float) x + (float) w * 0.5f;
    const float alpha = s.isEnabled() ? 1.0f : 0.5f;
    // slot
    const auto slot = juce::Rectangle<float> (cx - 3.0f, (float) y - 6.0f, 6.0f, (float) h + 12.0f);
    g.setColour (Colour (0xff060607));
    g.fillRoundedRectangle (slot, 3.0f);
    g.setColour (Colour (0x22ffffff));
    g.drawRoundedRectangle (slot.expanded (0.5f), 3.0f, 0.8f);
    // cap
    const auto cap = juce::Rectangle<float> (34.0f, 44.0f).withCentre ({ cx, pos });
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (cap.translated (0, 3), 3.0f);
    g.setGradientFill (juce::ColourGradient (Colour (0xff4a4b4f).withMultipliedAlpha (alpha), 0, cap.getY(),
                                             Colour (0xff151517).withMultipliedAlpha (alpha), 0, cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 3.0f);
    for (int i = 0; i < 7; ++i)
    {
        const float yy = cap.getY() + 6.0f + (float) i * 5.4f;
        if (i == 3) continue;
        g.setColour (Colour (0x30ffffff)); g.drawHorizontalLine ((int) yy, cap.getX() + 4, cap.getRight() - 4);
        g.setColour (Colour (0x50000000)); g.drawHorizontalLine ((int) yy + 1, cap.getX() + 4, cap.getRight() - 4);
    }
    g.setColour (kAccent.withMultipliedAlpha (alpha));
    g.fillRect (juce::Rectangle<float> (cap.getWidth() - 6.0f, 2.2f).withCentre (cap.getCentre()));
    g.setColour (Colour (0x30ffffff));
    g.drawRoundedRectangle (cap.reduced (0.5f), 3.0f, 0.8f);
}

void C73LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& btn, const Colour&, bool over, bool down)
{
    // lit square push button: dark bezel, lens that glows amber when engaged
    auto b = btn.getLocalBounds().toFloat().reduced (0.5f);
    const float alpha = btn.isEnabled() ? 1.0f : 0.4f;
    const bool on = btn.getToggleState();
    g.setColour (juce::Colours::black.withAlpha (0.45f * alpha));
    g.fillRoundedRectangle (b.translated (0, 1.5f), 3.0f);
    g.setGradientFill (juce::ColourGradient (Colour (0xff3a3b3e), 0, b.getY(), Colour (0xff141416), 0, b.getBottom(), false));
    g.fillRoundedRectangle (b, 3.0f);
    const auto lens = b.reduced (3.0f).translated (0, down ? 0.8f : 0.0f);
    if (on)
    {
        g.setColour (kAmber.withAlpha (0.25f * alpha));
        g.fillRoundedRectangle (b.expanded (1.5f), 4.0f);
        g.setGradientFill (juce::ColourGradient (Colour (0xffffe0a8).withMultipliedAlpha (alpha), lens.getCentreX(), lens.getCentreY(),
                                                 Colour (0xffe8922f).withMultipliedAlpha (alpha), lens.getX(), lens.getY(), true));
    }
    else
        g.setGradientFill (juce::ColourGradient (Colour (0xff5b554b).withMultipliedAlpha (alpha), 0, lens.getY(),
                                                 Colour (0xff35322d).withMultipliedAlpha (alpha), 0, lens.getBottom(), false));
    g.fillRoundedRectangle (lens, 2.0f);
    g.setColour (Colour (0x28ffffff));
    g.fillRoundedRectangle (lens.withHeight (lens.getHeight() * 0.42f), 2.0f);
    g.setColour ((over ? kAccent.withAlpha (0.8f) : Colour (0xff0a0a0b)).withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (b, 3.0f, 1.0f);
}

void C73LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& btn, bool, bool down)
{
    const bool on = btn.getToggleState();
    g.setFont (font (11.5f, true, 0.08f));
    g.setColour ((on ? Colour (0xff3a2408) : kCream.withAlpha (0.75f)).withMultipliedAlpha (btn.isEnabled() ? 1.0f : 0.45f));
    g.drawText (btn.getButtonText(), btn.getLocalBounds().translated (0, down ? 1 : 0), juce::Justification::centred);
}

void C73LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto b = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (Colour (0xff111213));
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (box.hasKeyboardFocus (false) || box.isMouseOver (true) ? kAccent.withAlpha (0.7f) : Colour (0xff45474b));
    g.drawRoundedRectangle (b, 3.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (kCreamDim);
    g.fillPath (arrow);
}

void C73LookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 0, box.getWidth() - 24, box.getHeight());
    label.setFont (getComboBoxFont (box));
}

juce::Font C73LookAndFeel::getComboBoxFont (juce::ComboBox&) { return font (11.0f, false, 0.0f); }
juce::Font C73LookAndFeel::getPopupMenuFont() { return font (13.5f, false, 0.0f); }

//==============================================================================
ToggleSwitch::ToggleSwitch (const juce::String& t, const juce::String& off, const juce::String& on)
    : juce::Button (t), title (t), offText (off), onText (on)
{
    setClickingTogglesState (true);
}

void ToggleSwitch::paintButton (juce::Graphics& g, bool over, bool)
{
    const float alpha = isEnabled() ? 1.0f : 0.4f;
    const bool on = getToggleState();
    const auto b = getLocalBounds().toFloat();
    g.setFont (font (10.0f, true, 0.1f));
    g.setColour (kCream.withMultipliedAlpha (alpha));
    g.drawText (title, b.withHeight (14.0f), juce::Justification::centred);

    const juce::Point<float> c (b.getCentreX(), 34.0f);
    // side legends
    g.setFont (font (10.0f, true, 0.04f));
    g.setColour ((on ? kCreamDim : kCream).withMultipliedAlpha (alpha));
    g.drawText (offText, juce::Rectangle<float> (b.getX(), c.y - 7, c.x - 22.0f - b.getX(), 14), juce::Justification::centredRight);
    g.setColour ((on ? kCream : kCreamDim).withMultipliedAlpha (alpha));
    g.drawText (onText, juce::Rectangle<float> (c.x + 22.0f, c.y - 7, b.getRight() - c.x - 22.0f, 14), juce::Justification::centredLeft);

    // hex-nut bushing
    juce::Path nut;
    nut.addPolygon (c, 6, 9.5f, 0.0f);
    g.setGradientFill (juce::ColourGradient (Colour (0xffd8d9db).withMultipliedAlpha (alpha), c.x - 6, c.y - 8,
                                             Colour (0xff6b6e73).withMultipliedAlpha (alpha), c.x + 6, c.y + 8, false));
    g.fillPath (nut);
    g.setColour (Colour (0x80000000));
    g.strokePath (nut, juce::PathStrokeType (0.8f));
    g.setColour (Colour (0xff2a2b2e));
    g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (c));

    // bat lever, thrown left (off) or right (on)
    const float dir = on ? 1.0f : -1.0f;
    const juce::Point<float> tip (c.x + dir * 15.0f, c.y - 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawLine (juce::Line<float> (c.translated (0, 3), tip.translated (0, 4)), 5.0f);
    juce::Path lever;
    lever.startNewSubPath (c.translated (0, -2.2f));
    lever.lineTo (tip.translated (0, -3.0f));
    lever.lineTo (tip.translated (0, 3.0f));
    lever.lineTo (c.translated (0, 2.2f));
    lever.closeSubPath();
    g.setGradientFill (juce::ColourGradient (Colour (0xfff2f2f2).withMultipliedAlpha (alpha), c.x, c.y - 4,
                                             Colour (0xff7a7d82).withMultipliedAlpha (alpha), c.x, c.y + 4, false));
    g.fillPath (lever);
    g.fillEllipse (juce::Rectangle<float> (8.5f, 8.5f).withCentre (tip));
    g.setColour (Colour (0x70000000));
    g.drawEllipse (juce::Rectangle<float> (8.5f, 8.5f).withCentre (tip), 0.7f);
    if (over && isEnabled())
    {
        g.setColour (kAccent.withAlpha (0.5f));
        g.drawRoundedRectangle (juce::Rectangle<float> (b.getWidth() - 4, 26).withCentre (c), 4.0f, 1.0f);
    }
}

//==============================================================================
VuMeter::VuMeter (Channel73Processor& p) : proc (p)
{
    setTooltip ("Output level. 0 VU = a sine peaking at -18 dBFS (0 dBu in Channel73's calibration).");
    startTimerHz (60);
}

void VuMeter::timerCallback()
{
    // 0 VU: sine of amplitude -18 dBFS -> RMS 0.0890. Scale position is linear in voltage,
    // full scale (+3 VU) = 1.4125 x the 0 VU voltage, as on a moving-coil VU.
    const double rms = std::sqrt (std::max (0.0f, proc.getOutputMeanSquare()));
    const double target = juce::jlimit (0.0, 1.08, (rms / 0.08902) / 1.4125);
    // second-order needle: ~300 ms to reach reading with a slight overshoot
    const double dt = 1.0 / 60.0, w = 2.0 * juce::MathConstants<double>::pi * 1.9, zeta = 0.78;
    for (int i = 0; i < 4; ++i)
    {
        const double h = dt / 4.0;
        velocity += h * (w * w * (target - needle) - 2.0 * zeta * w * velocity);
        needle += h * velocity;
    }
    needle = juce::jlimit (-0.03, 1.1, needle);
    if (std::abs (needle - drawn) > 0.0012) { drawn = needle; repaint(); }
}

void VuMeter::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    // bezel
    g.setColour (Colour (0xff09090a));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (Colour (0x30ffffff));
    g.drawRoundedRectangle (b.reduced (0.5f), 5.0f, 1.0f);
    const auto face = b.reduced (5.0f);
    // backlit face
    g.setGradientFill (juce::ColourGradient (Colour (0xfff6ecd0), face.getCentreX(), face.getBottom() - 6,
                                             Colour (0xffcbb98d), face.getX(), face.getY(), true));
    g.fillRoundedRectangle (face, 3.0f);

    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (face.toNearestInt());
    const juce::Point<float> pivot (face.getCentreX(), face.getBottom() + 28.0f);
    const float rScale = face.getHeight() + 6.0f;
    constexpr float sweep = 0.55f;   // radians each side of centre
    auto angleFor = [&] (double posn) { return (float) (-sweep + 2.0 * sweep * posn); };
    auto posFor = [] (double db) { return std::pow (10.0, db / 20.0) / 1.4125; };

    // red zone 0..+3
    {
        juce::Path arc;
        arc.addCentredArc (pivot.x, pivot.y, rScale, rScale, 0.0f, angleFor (posFor (0.0)), angleFor (1.0), true);
        g.setColour (Colour (0xffb8362a));
        g.strokePath (arc, juce::PathStrokeType (4.0f));
        juce::Path arc2;
        arc2.addCentredArc (pivot.x, pivot.y, rScale, rScale, 0.0f, angleFor (posFor (-20.0)), angleFor (posFor (0.0)), true);
        g.setColour (Colour (0xff2a2622));
        g.strokePath (arc2, juce::PathStrokeType (1.2f));
    }
    struct Mark { double db; const char* text; };
    const Mark marks[] = { { -20, "20" }, { -10, "10" }, { -7, "7" }, { -5, "5" }, { -3, "3" }, { -2, "" }, { -1, "" },
                           { 0, "0" }, { 1, "" }, { 2, "" }, { 3, "+3" } };
    for (const auto& m : marks)
    {
        const float a = angleFor (posFor (m.db));
        const bool red = m.db >= 0.0;
        g.setColour (red ? Colour (0xffb8362a) : Colour (0xff2a2622));
        g.drawLine (juce::Line<float> (polar (pivot, rScale - 1.0f, a), polar (pivot, rScale + (m.text[0] ? 7.0f : 5.0f), a)), 1.3f);
        if (m.text[0])
        {
            g.setFont (font (9.0f, true, 0.0f));
            g.drawText (m.text, juce::Rectangle<float> (22, 11).withCentre (polar (pivot, rScale + 14.0f, a)), juce::Justification::centred);
        }
    }
    g.setFont (font (8.0f, true, 0.0f));
    g.setColour (Colour (0xff2a2622));
    g.drawText ("-", juce::Rectangle<float> (10, 10).withCentre (polar (pivot, rScale + 14.0f, angleFor (posFor (-20)) - 0.12f)), juce::Justification::centred);
    g.setFont (font (15.0f, true, 0.05f));
    g.drawText ("VU", juce::Rectangle<float> (40, 16).withCentre ({ face.getCentreX(), face.getBottom() - 22.0f }), juce::Justification::centred);

    // needle
    const float na = angleFor (drawn < 0 ? needle : drawn);
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.drawLine (juce::Line<float> (pivot.translated (2.5f, 1.5f), polar (pivot, rScale + 12.0f, na).translated (2.5f, 1.5f)), 1.4f);
    g.setColour (Colour (0xff121212));
    g.drawLine (juce::Line<float> (pivot, polar (pivot, rScale + 12.0f, na)), 1.3f);
    // pivot housing and glass
    g.setColour (Colour (0xff1b1b1c));
    g.fillEllipse (juce::Rectangle<float> (62, 62).withCentre (pivot));
    g.setGradientFill (juce::ColourGradient (Colour (0x3effffff), face.getX(), face.getY(), Colour (0x00ffffff), face.getCentreX(), face.getCentreY() + 10, false));
    g.fillRect (face);
}

//==============================================================================
C73Panel::C73Panel (Channel73Processor& p) : proc (p), vu (p)
{
    setLookAndFeel (&lnf);
    auto& st = proc.apvts;

    // hammertone texture tile
    hammertone = juce::Image (juce::Image::ARGB, 128, 128, true);
    {
        juce::Graphics tg (hammertone);
        juce::Random rng (1073 + 1);
        for (int i = 0; i < 2600; ++i)
        {
            const float x = rng.nextFloat() * 128.0f, y = rng.nextFloat() * 128.0f, r = 0.5f + rng.nextFloat() * 1.6f;
            const bool light = rng.nextBool();
            tg.setColour ((light ? juce::Colours::white : juce::Colours::black).withAlpha (0.018f + 0.03f * rng.nextFloat()));
            for (float dx : { -128.0f, 0.0f, 128.0f })
                for (float dy : { -128.0f, 0.0f, 128.0f })
                    tg.fillEllipse (x + dx - r, y + dy - r, r * 2, r * 2);
        }
    }

    setupKnob (inputKnob, "gain", "Sensitivity switch for both inputs, labelled in sensitivity (dB). "
                                  "Left: MIC -20 to -80 (20 to 80 dB of gain, clockwise = more). "
                                  "Right: LINE -20 to +10 (+20 to -10 dB, counter-clockwise = more). OFF at both ends mutes.");
    inputKnob.setRange (0.0, (double) (kInputPositions - 1), 1.0);
    inputKnob.setRotaryParameters (kInStart, kInEnd, true);
    inputKnob.setMouseDragSensitivity (200);
    inputKnob.textFromValueFunction = [] (double v) { return inputPosText (juce::roundToInt (v)); };
    inputKnob.onDragStart = [this] {
        inputDragging = true;
        for (const char* id : { ParamIDs::inputMic, ParamIDs::micGain, ParamIDs::lineGain })
            if (auto* prm = proc.apvts.getParameter (id)) prm->beginChangeGesture();
    };
    inputKnob.onDragEnd = [this] {
        inputDragging = false;
        for (const char* id : { ParamIDs::inputMic, ParamIDs::micGain, ParamIDs::lineGain })
            if (auto* prm = proc.apvts.getParameter (id)) prm->endChangeGesture();
    };
    inputKnob.onValueChange = [this] {
        if (! inputSyncing) applyInputPos (juce::roundToInt (inputKnob.getValue()), ! inputDragging);
    };
    setupKnob (highGain, "knob",  "High shelf, +/-16 dB at 12 kHz. Double-click for 0.");
    setupKnob (midFreq,  "ring",  "Mid frequency (outer ring): OFF, 360, 700, 1.6k, 3.2k, 4.8k, 7.2k");
    setupKnob (midGain,  "inner", "Mid gain (centre knob), +/-18 dB. Double-click for 0.");
    setupKnob (lowFreq,  "ring",  "Low shelf frequency (outer ring): OFF, 35, 60, 110, 220 Hz");
    setupKnob (lowGain,  "inner", "Low shelf gain (centre knob), +/-16 dB. Double-click for 0.");
    setupKnob (lowCut,   "knob",  "Low cut, 18 dB/octave: OFF, 50, 80, 160, 300 Hz");
    setupKnob (output,   "knob",  "Output: clean trim after the model, +/-24 dB. Double-click for 0.");

    level.setSliderStyle (juce::Slider::LinearVertical);
    level.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    level.setPopupDisplayEnabled (true, true, this, 1200);
    level.setTooltip ("Level: the output-stage fader, -inf to +10 dB. Above 0 dB it drives the output amplifier. Double-click for 0.");
    addAndMakeVisible (level);

    aHigh  = std::make_unique<SA> (st, ParamIDs::highGain, highGain);
    aCut   = std::make_unique<SA> (st, ParamIDs::lowCut, lowCut);
    aMidF  = std::make_unique<SA> (st, ParamIDs::midFreq, midFreq);
    aMidG  = std::make_unique<SA> (st, ParamIDs::midGain, midGain);
    aLowF  = std::make_unique<SA> (st, ParamIDs::lowFreq, lowFreq);
    aLowG  = std::make_unique<SA> (st, ParamIDs::lowGain, lowGain);
    aLevel = std::make_unique<SA> (st, ParamIDs::level, level);
    aOut   = std::make_unique<SA> (st, ParamIDs::output, output);
    for (auto* s : std::initializer_list<juce::Slider*> { &highGain, &midGain, &lowGain, &level, &output })
        s->setDoubleClickReturnValue (true, 0.0);

    // rings first, so the centre knobs sit on top and get clicks in the middle
    inputKnob.setBounds (rGain);
    highGain.setBounds (rHigh); lowCut.setBounds (rCut);
    midFreq.setBounds (rMidRing); midGain.setBounds (innerOf (rMidRing));
    lowFreq.setBounds (rLowRing); lowGain.setBounds (innerOf (rLowRing));
    level.setBounds (rFader);   output.setBounds (rOut);
    midGain.toFront (false); lowGain.toFront (false);

    setupLit (eqlBtn,   "EQL",   "EQ in/out. Out, the EQ circuit still colours and loads the preamp, as on the hardware.", true);
    setupLit (phaseBtn, "PHASE", "Polarity invert", true);
    aEql   = std::make_unique<BA> (st, ParamIDs::eql, eqlBtn);
    aPhase = std::make_unique<BA> (st, ParamIDs::phase, phaseBtn);

    zSwitch.setTooltip ("Mic input impedance. HI: 1.2k (-20..-50) / 600 ohm (-55..-80). LO: 300 ohm with 6 dB more transformer step-up (louder, more loading; e.g. ribbon mics). Mic only.");
    padSwitch.setTooltip ("-20 dB pad ahead of the mic transformer. Mic only.");
    powerSwitch.setTooltip ("Power off = bypass (dry signal, latency-aligned)");
    for (auto* t : { &zSwitch, &padSwitch, &powerSwitch }) addAndMakeVisible (*t);
    aZ     = std::make_unique<BA> (st, ParamIDs::micZHi, zSwitch);
    aPad   = std::make_unique<BA> (st, ParamIDs::pad, padSwitch);
    aPower = std::make_unique<BA> (st, ParamIDs::power, powerSwitch);

    quality.addItemList (Labels::quality, 1);
    quality.setTooltip ("Oversampling. Latency is reported to the host. 1x = zero latency; 2x/4x reduce aliasing when driven hard.");
    addAndMakeVisible (quality);
    aQuality = std::make_unique<CA> (st, ParamIDs::quality, quality);

    for (int i = 0; i < proc.getNumPrograms(); ++i) presets.addItem (proc.getProgramName (i), i + 1);
    presets.setTextWhenNothingSelected ("Presets");
    presets.setTooltip ("Starting points");
    presets.onChange = [this] {
        const int id = presets.getSelectedId();
        if (id > 0) { proc.setCurrentProgram (id - 1); lastProgram = id - 1; }
    };
    addAndMakeVisible (presets);
    addAndMakeVisible (vu);

    timerCallback();
    startTimerHz (20);
}

C73Panel::~C73Panel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void C73Panel::setupKnob (juce::Slider& s, const char* style, const char* tip)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (kStart, kEnd, true);
    s.setPopupDisplayEnabled (true, true, this, 1200);
    s.getProperties().set ("style", style);
    s.setTooltip (tip);
    s.setMouseDragSensitivity (180);
    addAndMakeVisible (s);
}

void C73Panel::setupLit (juce::TextButton& b, const juce::String& text, const char* tip, bool toggles)
{
    b.setButtonText (text);
    b.setClickingTogglesState (toggles);
    b.setTooltip (tip);
    addAndMakeVisible (b);
}

void C73Panel::setParam (const char* id, float value)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

float C73Panel::getParam (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }

void C73Panel::resized()
{
    eqlBtn.setBounds   (46, 882, 78, 28);
    phaseBtn.setBounds (128, 882, 78, 28);

    presets.setBounds (262, 70, 148, 22);
    vu.setBounds (264, 102, 144, 96);
    zSwitch.setBounds (258, 214, 76, 52);
    padSwitch.setBounds (338, 214, 76, 52);
    powerSwitch.setBounds (284, 806, 100, 52);
    quality.setBounds (262, 884, 148, 22);
}

void C73Panel::timerCallback()
{
    // only repaint the legends when something they show has changed
    uint64_t h = 1469598103934665603ull;
    for (const char* id : { ParamIDs::inputMic, ParamIDs::micGain, ParamIDs::lineGain, ParamIDs::micZHi, ParamIDs::pad,
                            ParamIDs::highGain, ParamIDs::midFreq, ParamIDs::midGain, ParamIDs::lowFreq, ParamIDs::lowGain,
                            ParamIDs::lowCut, ParamIDs::eql, ParamIDs::level, ParamIDs::output, ParamIDs::power })
    {
        const float v = getParam (id);
        uint32_t bits; std::memcpy (&bits, &v, 4);
        h = (h ^ bits) * 1099511628211ull;
    }

    const bool mic = getParam (ParamIDs::inputMic) > 0.5f;
    if (! inputDragging)
    {
        const juce::ScopedValueSetter<bool> svs (inputSyncing, true);
        inputKnob.setValue ((double) inputPosFromParams(), juce::dontSendNotification);
    }
    zSwitch.setEnabled (mic);     // Mic Z and Pad cannot be switched on the line input
    padSwitch.setEnabled (mic);

    if (proc.getCurrentProgram() != lastProgram)
    {
        lastProgram = proc.getCurrentProgram();
        presets.setSelectedId (lastProgram + 1, juce::dontSendNotification);
    }
    if (h != lastStateHash) { lastStateHash = h; repaint(); }
}

//==============================================================================
int C73Panel::inputPosFromParams() const
{
    if (getParam (ParamIDs::inputMic) > 0.5f)
        return juce::jlimit (0, 13, juce::roundToInt (getParam (ParamIDs::micGain)));       // 0 = OFF, 1..13 = -20..-80
    const int li = juce::jlimit (0, 7, juce::roundToInt (getParam (ParamIDs::lineGain)));    // 0..6 = -20..+10, 7 = OFF
    return 14 + li;
}

void C73Panel::applyInputPos (int pos, bool asGesture)
{
    pos = juce::jlimit (0, kInputPositions - 1, pos);
    auto set = [&] (const char* id, float value) {
        if (auto* prm = proc.apvts.getParameter (id))
        {
            const float norm = prm->convertTo0to1 (value);
            if (std::abs (prm->getValue() - norm) < 1e-6f) return;
            if (asGesture) prm->beginChangeGesture();
            prm->setValueNotifyingHost (norm);
            if (asGesture) prm->endChangeGesture();
        }
    };
    if (pos <= 13) { set (ParamIDs::micGain, (float) pos);        set (ParamIDs::inputMic, 1.0f); }
    else           { set (ParamIDs::lineGain, (float) (pos - 14)); set (ParamIDs::inputMic, 0.0f); }
}

juce::String C73Panel::inputPosText (int pos)
{
    if (pos <= 0 || pos >= kInputPositions - 1) return "OFF";
    if (pos <= 13) { const int sens = -20 - 5 * (pos - 1); return "MIC " + juce::String (sens) + "  (+" + juce::String (-sens) + " dB)"; }
    const int sens = -20 + 5 * (pos - 14);
    const int gain = -sens;
    return "LINE " + juce::String (sens > 0 ? "+" : "") + juce::String (sens) + "  (" + (gain > 0 ? "+" : "") + juce::String (gain) + " dB)";
}

void C73Panel::drawInputScale (juce::Graphics& g)
{
    const auto c = rGain.toFloat().getCentre();
    const float R = (float) rGain.getWidth() * 0.5f - 6.0f;
    const int cur = inputPosFromParams();
    auto angleOf = [] (int pos) { return kInStart + (kInEnd - kInStart) * (float) pos / (float) (kInputPositions - 1); };

    drawDots (g, rGain, R + 8.0f, kInputPositions, kInk, kInStart, kInEnd);

    struct L { int pos; const char* text; };
    const L labels[] = { { 0, "OFF" }, { 1, "-20" }, { 3, "30" }, { 5, "40" }, { 7, "50" }, { 9, "60" }, { 11, "70" }, { 13, "-80" },
                         { 14, "-20" }, { 16, "10" }, { 18, "0" }, { 20, "+10" }, { 21, "OFF" } };
    g.setFont (font (10.5f, true, 0.02f));
    for (const auto& l : labels)
    {
        const float a = angleOf (l.pos);
        const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), l.text) + 4.0f;
        const float r = R + 21.0f + 0.22f * tw * std::abs (std::sin (a));
        const auto area = juce::Rectangle<float> (tw, 14.5f).withCentre (polar (c, r, a));
        g.setColour (l.pos == cur ? kAccent : kInk);
        g.drawText (l.text, area, juce::Justification::centred);
        hotspots.push_back ({ area.expanded (2), kInputHotspot, (float) l.pos });
    }
    // range legends, highlighted for the input in use
    const bool mic = cur >= 1 && cur <= 13, line = cur >= 14 && cur <= 20;
    g.setFont (font (11.0f, true, 0.14f));
    g.setColour (mic ? kAccent : kInk);
    g.drawText ("MIC", juce::Rectangle<float> (16, 246, 60, 14), juce::Justification::centred);
    g.setColour (line ? kAccent : kInk);
    g.drawText ("LINE", juce::Rectangle<float> ((float) kModuleW - 76.0f, 246, 60, 14), juce::Justification::centred);
}

void C73Panel::drawDots (juce::Graphics& g, juce::Rectangle<int> knob, float radius, int count, Colour col)
{
    drawDots (g, knob, radius, count, col, kStart, kEnd);
}

void C73Panel::drawScrew (juce::Graphics& g, juce::Point<float> pt, float angle)
{
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre (pt.translated (0, 1)));
    g.setGradientFill (juce::ColourGradient (Colour (0xffc9cbce), pt.x - 4, pt.y - 4, Colour (0xff55585d), pt.x + 4, pt.y + 5, false));
    g.fillEllipse (juce::Rectangle<float> (11, 11).withCentre (pt));
    g.setColour (Colour (0xff1d1e20));
    g.drawLine (juce::Line<float> (polar (pt, 4.0f, angle), polar (pt, 4.0f, angle + juce::MathConstants<float>::pi)), 1.5f);
}

void C73Panel::drawDots (juce::Graphics& g, juce::Rectangle<int> knob, float radius, int count, Colour col,
                         float startAngle, float endAngle)
{
    const auto c = knob.toFloat().getCentre();
    g.setColour (col);
    for (int i = 0; i < count; ++i)
    {
        const float a = startAngle + (endAngle - startAngle) * (float) i / (float) (count - 1);
        g.fillEllipse (juce::Rectangle<float> (3.4f, 3.4f).withCentre (polar (c, radius, a)));
    }
}

void C73Panel::drawScale (juce::Graphics& g, juce::Rectangle<int> knob, float labelRadius, const juce::StringArray& labels,
                          const char* paramId, bool dark, float fontSize, bool clickable)
{
    auto* prm = proc.apvts.getParameter (paramId);
    const auto c = knob.toFloat().getCentre();
    const float current = getParam (paramId);
    g.setFont (font (fontSize, true, 0.02f));
    for (int i = 0; i < labels.size(); ++i)
    {
        // "value|text" places a caption at a real parameter value; plain text is a choice index
        auto text = labels[i];
        float value = (float) i;
        if (text.containsChar ('|'))
        {
            value = text.upToFirstOccurrenceOf ("|", false, false).getFloatValue();
            text = text.fromFirstOccurrenceOf ("|", false, false);
        }
        const float a = kStart + prm->convertTo0to1 (value) * (kEnd - kStart);
        const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text) + 4.0f;
        // push wide labels a little further out at the sides so they clear the dots
        const float r = labelRadius + 0.22f * tw * std::abs (std::sin (a));
        const auto area = juce::Rectangle<float> (tw, fontSize + 4).withCentre (polar (c, r, a));
        const bool active = std::abs (current - value) < 0.05f;
        g.setColour (active ? kAccent : (dark ? kInk : kCream));
        g.drawText (text, area, juce::Justification::centred);
        if (clickable) hotspots.push_back ({ area.expanded (2), paramId, value });
    }
}

void C73Panel::drawCaption (juce::Graphics& g, juce::Rectangle<int> knob, int dy, const juce::String& text, int icon, Colour col)
{
    g.setFont (font (10.5f, true, 0.08f));
    const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text);
    const float iconW = icon ? 18.0f : 0.0f;
    const float x0 = (float) knob.getCentreX() - 0.5f * (tw + iconW);
    const float y = (float) (knob.getBottom() - kShadowPad + dy);
    g.setColour (col);
    g.drawText (text, juce::Rectangle<float> (x0 + iconW, y, tw + 2, 14), juce::Justification::centredLeft);
    if (! icon) return;
    // small response symbol: 1 high shelf, 2 bell, 3 low shelf, 4 high-pass
    juce::Path p;
    const float ix = x0, iy = y + 7.0f;
    switch (icon)
    {
        case 1: p.startNewSubPath (ix, iy + 2); p.lineTo (ix + 5, iy + 2); p.cubicTo (ix + 8, iy + 2, ix + 8, iy - 3, ix + 11, iy - 3); p.lineTo (ix + 14, iy - 3); break;
        case 2: p.startNewSubPath (ix, iy + 3); p.cubicTo (ix + 5, iy + 3, ix + 5, iy - 4, ix + 7, iy - 4); p.cubicTo (ix + 9, iy - 4, ix + 9, iy + 3, ix + 14, iy + 3); break;
        case 3: p.startNewSubPath (ix, iy - 3); p.lineTo (ix + 3, iy - 3); p.cubicTo (ix + 6, iy - 3, ix + 6, iy + 2, ix + 9, iy + 2); p.lineTo (ix + 14, iy + 2); break;
        default: p.startNewSubPath (ix, iy + 4); p.cubicTo (ix + 3, iy + 4, ix + 4, iy - 3, ix + 8, iy - 3); p.lineTo (ix + 14, iy - 3); break;
    }
    g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void C73Panel::drawFaderScale (juce::Graphics& g)
{
    auto* prm = proc.apvts.getParameter (ParamIDs::level);
    const float top = (float) (rFader.getY() + kFaderIndent), bottom = (float) (rFader.getBottom() - kFaderIndent);
    const float cx = (float) rFader.getCentreX();
    struct M { float v; const char* t; };
    const M marks[] = { { 10, "+10" }, { 5, "+5" }, { 0, "0" }, { -5, "5" }, { -10, "10" }, { -20, "20" }, { -30, "30" }, { -60, "-" } };
    const float current = getParam (ParamIDs::level);
    for (const auto& m : marks)
    {
        const float y = bottom - prm->convertTo0to1 (m.v) * (bottom - top);
        g.setColour (kCreamDim);
        g.drawLine (cx - 24.0f, y, cx - 14.0f, y, 1.0f);
        g.drawLine (cx + 14.0f, y, cx + 24.0f, y, 1.0f);
        const bool active = std::abs (current - m.v) < 0.05f;
        g.setColour (active ? kAccent : kCream);
        g.setFont (font (10.0f, true, 0.0f));
        const auto area = juce::Rectangle<float> (cx - 58.0f, y - 7.0f, 30.0f, 14.0f);
        if (m.v <= -59.0f)
        {
            // infinity mark
            juce::Path inf;
            const float ix = area.getRight() - 6.0f, iy = y;
            inf.addEllipse (ix - 8.0f, iy - 2.5f, 5.0f, 5.0f);
            inf.addEllipse (ix - 3.0f, iy - 2.5f, 5.0f, 5.0f);
            g.strokePath (inf, juce::PathStrokeType (1.2f));
        }
        else
            g.drawText (m.t, area, juce::Justification::centredRight);
        hotspots.push_back ({ area.expanded (2), ParamIDs::level, m.v });
    }
    // minor ticks
    g.setColour (kCreamDim.withAlpha (0.6f));
    for (float v : { 7.5f, 2.5f, -2.5f, -7.5f, -15.0f, -25.0f, -40.0f })
    {
        const float y = bottom - prm->convertTo0to1 (v) * (bottom - top);
        g.drawLine (cx - 20.0f, y, cx - 14.0f, y, 0.8f);
        g.drawLine (cx + 14.0f, y, cx + 20.0f, y, 0.8f);
    }
}

void C73Panel::paint (juce::Graphics& g)
{
    hotspots.clear();

    // ---------------- module faceplate ----------------
    const auto mod = juce::Rectangle<float> (2.0f, 2.0f, (float) kModuleW - 4.0f, (float) kH - 4.0f);
    g.setColour (Colour (0xff121213));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (kPlate.brighter (0.06f), 0, 0, kPlate.darker (0.10f), 0, (float) kH, false));
    g.fillRoundedRectangle (mod, 3.0f);
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (mod.toNearestInt());
        g.setTiledImageFill (hammertone, 0, 0, 1.0f);
        g.fillRect (mod);
    }
    g.setColour (Colour (0x55ffffff));
    g.drawLine (mod.getX() + 3, mod.getY() + 0.5f, mod.getRight() - 3, mod.getY() + 0.5f, 1.0f);
    g.setColour (kPlateEdge);
    g.drawRoundedRectangle (mod, 3.0f, 1.0f);

    // ---------------- side strip ----------------
    const auto strip = juce::Rectangle<float> ((float) kModuleW + 2.0f, 2.0f, (float) (kW - kModuleW) - 4.0f, (float) kH - 4.0f);
    g.setGradientFill (juce::ColourGradient (kStrip.brighter (0.08f), 0, 0, kStrip.darker (0.2f), 0, (float) kH, false));
    g.fillRoundedRectangle (strip, 3.0f);
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (strip.toNearestInt());
        g.setTiledImageFill (hammertone, 0, 0, 0.45f);
        g.fillRect (strip);
    }
    g.setColour (kStripEdge);
    g.drawRoundedRectangle (strip, 3.0f, 1.0f);

    // ---------------- module legends ----------------
    g.setColour (kInk);
    g.setFont (font (10.5f, true, 0.12f));
    g.drawText ("SENSITIVITY  dB", juce::Rectangle<int> (0, 26, kModuleW, 14), juce::Justification::centred);

    drawInputScale (g);

    // high shelf
    const float hR = knobRadius (rHigh);
    drawDots (g, rHigh, hR + 7.0f, 17, kInk);
    drawScale (g, rHigh, hR + 20.0f, { "-16|-16", "-8|-8", "0|0", "8|+8", "16|+16" }, ParamIDs::highGain, true, 10.0f, true);
    drawCaption (g, rHigh, 26, "HIGH  12 kHz", 1, kInk);

    // mid and low concentric pairs
    const float ringR = knobRadius (rMidRing);
    // dot ring = the centre (gain) knob's scale, 17 steps with 0 dB at the top;
    // the frequency legends around it belong to the outer ring
    for (auto ring : { rMidRing, rLowRing })
    {
        drawDots (g, ring, ringR + 7.0f, 17, kInk);
        const auto c = ring.toFloat().getCentre();
        g.setColour (kInk);
        g.setFont (font (13.0f, true, 0.0f));
        g.drawText ("-", juce::Rectangle<float> (12, 12).withCentre (polar (c, ringR + 7.0f, kStart - 0.17f)), juce::Justification::centred);
        g.drawText ("+", juce::Rectangle<float> (12, 12).withCentre (polar (c, ringR + 7.0f, kEnd + 0.17f)), juce::Justification::centred);
    }
    drawScale (g, rMidRing, ringR + 20.0f, Labels::midFreq, ParamIDs::midFreq, true, 10.0f, true);
    drawScale (g, rLowRing, ringR + 20.0f, Labels::lowFreq, ParamIDs::lowFreq, true, 10.0f, true);
    auto gainCaption = [&] (juce::Rectangle<int> ring, const char* title, const char* unit, const char* gainId, int icon) {
        const float v = getParam (gainId);
        const juce::String t = juce::String (title) + "  " + unit + "   " + (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
        drawCaption (g, ring, 24, t, icon, kInk);
        hotspots.push_back ({ juce::Rectangle<float> ((float) ring.getX() - 30.0f, (float) (ring.getBottom() - kShadowPad) + 22.0f, (float) ring.getWidth() + 60.0f, 16.0f), gainId, 0.0f });
    };
    gainCaption (rMidRing, "MID", "kHz", ParamIDs::midGain, 2);
    gainCaption (rLowRing, "LOW", "Hz", ParamIDs::lowGain, 3);

    // low cut
    const float cR = knobRadius (rCut);
    drawDots (g, rCut, cR + 7.0f, Labels::lowCut.size(), kInk);
    drawScale (g, rCut, cR + 19.0f, Labels::lowCut, ParamIDs::lowCut, true, 10.0f, true);
    drawCaption (g, rCut, 27, "LOW CUT  Hz", 4, kInk);

    // engraved separators between sections
    g.setColour (kInkDim.withAlpha (0.35f));
    for (int y : { 286, 436 })
        g.drawLine (26.0f, (float) y, (float) kModuleW - 26.0f, (float) y, 0.8f);

    drawScrew (g, { 16.0f, 16.0f }, 0.6f);
    drawScrew (g, { (float) kModuleW - 16.0f, 16.0f }, 2.1f);
    drawScrew (g, { 16.0f, (float) kH - 16.0f }, 1.2f);
    drawScrew (g, { (float) kModuleW - 16.0f, (float) kH - 16.0f }, 0.2f);

    // ---------------- strip legends ----------------
    const float sx = (float) kModuleW, sw = (float) (kW - kModuleW);
    g.setColour (kCream);
    g.setFont (font (17.0f, true, 0.14f));
    g.drawText ("CHANNEL 73", juce::Rectangle<float> (sx, 26, sw, 20), juce::Justification::centred);
    g.setColour (kAccent);
    g.fillRect (juce::Rectangle<float> (sx + 30.0f, 49.0f, sw - 60.0f, 1.6f));
    g.setColour (kCreamDim);
    g.setFont (font (8.5f, true, 0.14f));
    g.drawText ("CLASS-A  MIC / LINE  AMPLIFIER", juce::Rectangle<float> (sx, 53, sw, 12), juce::Justification::centred);

    g.setColour (kCream);
    g.setFont (font (10.0f, true, 0.12f));
    g.drawText ("LEVEL", juce::Rectangle<float> (sx, 280, sw, 14), juce::Justification::centred);
    drawFaderScale (g);

    const float oR = knobRadius (rOut);
    drawDots (g, rOut, oR + 7.0f, 9, kCreamDim);
    drawScale (g, rOut, oR + 18.0f, { "-24|-24", "-12|-12", "0|0", "12|+12", "24|+24" }, ParamIDs::output, false, 9.5f, true);
    g.setColour (kCream);
    g.setFont (font (10.0f, true, 0.12f));
    g.drawText ("OUTPUT  dB", juce::Rectangle<float> (sx, (float) (rOut.getBottom() - kShadowPad) + 22.0f, sw, 14), juce::Justification::centred);

    // power pilot lamp
    {
        const bool on = getParam (ParamIDs::power) > 0.5f;
        const juce::Point<float> lamp (sx + sw - 24.0f, 840.0f);
        g.setColour (Colour (0xff0b0b0c));
        g.fillEllipse (juce::Rectangle<float> (14, 14).withCentre (lamp));
        if (on)
        {
            g.setColour (kAmber.withAlpha (0.25f));
            g.fillEllipse (juce::Rectangle<float> (20, 20).withCentre (lamp));
        }
        g.setGradientFill (juce::ColourGradient (on ? Colour (0xffffe2a6) : Colour (0xff5a4a32), lamp.x - 2, lamp.y - 2,
                                                 on ? Colour (0xffe07f22) : Colour (0xff2a2218), lamp.x + 4, lamp.y + 4, true));
        g.fillEllipse (juce::Rectangle<float> (9, 9).withCentre (lamp));
    }

    g.setColour (kCreamDim);
    g.setFont (font (9.0f, true, 0.12f));
    g.drawText ("OVERSAMPLING", juce::Rectangle<float> (sx, 868, sw, 12), juce::Justification::centred);

    drawScrew (g, { sx + 14.0f, 16.0f }, 1.7f);
    drawScrew (g, { (float) kW - 14.0f, 16.0f }, 0.9f);
    drawScrew (g, { sx + 14.0f, (float) kH - 16.0f }, 2.4f);
    drawScrew (g, { (float) kW - 14.0f, (float) kH - 16.0f }, 0.4f);
}

void C73Panel::mouseDown (const juce::MouseEvent& e)
{
    // click a printed value to jump there; click a MID/LOW gain readout to reset it
    for (const auto& h : hotspots)
        if (h.area.contains (e.position))
        {
            if (h.paramId == kInputHotspot) applyInputPos ((int) h.value, true);
            else setParam (h.paramId, h.value);
            return;
        }
}

//==============================================================================
Channel73Editor::Channel73Editor (Channel73Processor& p) : AudioProcessorEditor (p), panel (p)
{
    addAndMakeVisible (panel);
    setResizable (true, true);
    setResizeLimits (252, 564, 756, 1692);
    getConstrainer()->setFixedAspectRatio ((double) C73Panel::kW / (double) C73Panel::kH);
    setSize (378, 846);
}

void Channel73Editor::resized()
{
    const float s = (float) getWidth() / (float) C73Panel::kW;
    panel.setBounds (0, 0, C73Panel::kW, C73Panel::kH);
    panel.setTransform (juce::AffineTransform::scale (s));
}
