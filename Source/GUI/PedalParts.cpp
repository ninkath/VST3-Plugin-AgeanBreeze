#include "PedalParts.h"
#include "BinaryData.h"

#include <cmath>

using namespace juce;

namespace
{
    constexpr float pi = MathConstants<float>::pi;
    Point<float> polar (Point<float> c, float a, float r) { return { c.x + r * std::sin (a), c.y - r * std::cos (a) }; }

    /** A slightly wobbly line, like it was drawn with a dip pen. */
    Path inkPath (Rectangle<float> r, float corner, uint32 seed)
    {
        Path p;
        p.addRoundedRectangle (r, corner);
        Path wobbly;
        Random rng ((int64) seed);
        PathFlatteningIterator it (p, {}, 1.5f);
        bool first = true;
        float phase = rng.nextFloat() * 6.0f;
        while (it.next())
        {
            phase += 0.35f;
            const float j = 0.7f * std::sin (phase) + 0.35f * (rng.nextFloat() - 0.5f);
            const Point<float> pt (it.x2 + j, it.y2 + j * 0.6f);
            if (first) { wobbly.startNewSubPath (pt); first = false; }
            else wobbly.lineTo (pt);
        }
        wobbly.closeSubPath();
        return wobbly;
    }
}

//==============================================================================
Font Ink::script (float h)
{
    static auto tf = Typeface::createSystemTypefaceFor (BinaryData::KaushanScriptRegular_ttf, BinaryData::KaushanScriptRegular_ttfSize);
    return Font (FontOptions (tf).withHeight (h));
}

Font Ink::hand (float h)
{
    static auto tf = Typeface::createSystemTypefaceFor (BinaryData::PatrickHandRegular_ttf, BinaryData::PatrickHandRegular_ttfSize);
    return Font (FontOptions (tf).withHeight (h));
}

void Ink::drawInk (Graphics& g, const String& text, Rectangle<float> r, Font f, Justification j, Colour ink, float shadowAlpha)
{
    g.setFont (f);
    const float s = jmax (1.0f, f.getHeight() * 0.04f);
    for (auto off : { Point<float> (s, s * 1.4f), Point<float> (-s * 0.5f, s), Point<float> (s * 1.2f, 0.0f) })
    {
        g.setColour (shadow.withAlpha (shadowAlpha * 0.5f));
        g.drawText (text, r.translated (off.x, off.y), j, false);
    }
    g.setColour (ink);
    g.drawText (text, r, j, false);
}

//==============================================================================
PedalLookAndFeel::PedalLookAndFeel()
{
    setColour (PopupMenu::backgroundColourId, Colour (0xf2fbf4e2));
    setColour (PopupMenu::textColourId, Ink::navy);
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff1fa6a8));
    setColour (PopupMenu::highlightedTextColourId, Ink::white);
    setColour (TooltipWindow::backgroundColourId, Colour (0xf2fbf4e2));
    setColour (TooltipWindow::textColourId, Ink::navy);
    setColour (TooltipWindow::outlineColourId, Ink::navy.withAlpha (0.5f));
}

void PedalLookAndFeel::drawBubble (Graphics& g, BubbleComponent&, const Point<float>&, const Rectangle<float>& body)
{
    g.setColour (Colour (0xf2fbf4e2));
    g.fillRoundedRectangle (body, 6.0f);
    g.setColour (Ink::navy.withAlpha (0.6f));
    g.drawRoundedRectangle (body, 6.0f, 1.2f);
}

void PedalLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
{
    const auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float R = jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float ang = a0 + pos * (a1 - a0);

    // Hand-inked scale dots around the knob
    for (int i = 0; i <= 10; ++i)
    {
        const float a = a0 + (a1 - a0) * (float) i / 10.0f;
        const float r = (i == 0 || i == 10) ? 2.2f : 1.5f;
        g.setColour (Ink::shadow.withAlpha (0.35f));
        g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (polar (c, a, R * 0.93f).translated (0.8f, 1.0f)));
        g.setColour (Ink::white.withAlpha (0.9f));
        g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (polar (c, a, R * 0.93f)));
    }

    const float rk = R * 0.74f;   // skirt radius

    // Drop shadow
    for (int i = 4; i > 0; --i)
    {
        g.setColour (Colours::black.withAlpha (0.07f));
        g.fillEllipse (Rectangle<float> (rk * 2.0f + (float) i * 3.0f, rk * 2.0f + (float) i * 3.0f).withCentre (c.translated (rk * 0.12f, rk * 0.2f)));
    }

    // Fluted ivory skirt (Davies style): scalloped outline, lit from the top left
    {
        Path flutes;
        const int n = 28;
        for (int i = 0; i <= n * 6; ++i)
        {
            const float t = (float) i / (float) (n * 6) * 2.0f * pi;
            const float r = rk * (1.0f - 0.035f * (0.5f + 0.5f * std::cos (t * (float) n)));
            const auto p = polar (c, t + ang, r);
            if (i == 0) flutes.startNewSubPath (p); else flutes.lineTo (p);
        }
        flutes.closeSubPath();
        g.setGradientFill (ColourGradient (Colour (0xfffbf3dc), c.x - rk * 0.6f, c.y - rk * 0.8f, Colour (0xffb9a57e), c.x + rk * 0.7f, c.y + rk * 0.9f, false));
        g.fillPath (flutes);

        // Flute grooves
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) i / (float) n * 2.0f * pi + ang + pi / (float) n;
            const float light = 0.5f + 0.5f * std::cos (t + pi * 0.25f);   // grooves facing the light are softer
            g.setColour (Colour (0xff6e5c3c).withAlpha (0.18f + 0.22f * (1.0f - light)));
            g.drawLine (Line<float> (polar (c, t, rk * 0.66f), polar (c, t, rk * 0.97f)), 1.1f);
        }
        g.setColour (Colour (0xff5e4d31).withAlpha (0.55f));
        g.strokePath (flutes, PathStrokeType (0.9f));
    }

    // Raised cap
    const float rc = rk * 0.64f;
    g.setColour (Colours::black.withAlpha (0.18f));
    g.fillEllipse (Rectangle<float> (rc * 2.0f, rc * 2.0f).withCentre (c.translated (rc * 0.05f, rc * 0.1f)).expanded (1.5f));
    g.setGradientFill (ColourGradient (Colour (0xfffffaea), c.x - rc * 0.5f, c.y - rc * 0.7f, Colour (0xffd8c7a2), c.x + rc * 0.6f, c.y + rc * 0.8f, true));
    g.fillEllipse (Rectangle<float> (rc * 2.0f, rc * 2.0f).withCentre (c));
    g.setColour (Colour (0xff8a7550).withAlpha (0.5f));
    g.drawEllipse (Rectangle<float> (rc * 2.0f, rc * 2.0f).withCentre (c), 0.8f);

    // Pointer line across the cap and down the skirt
    g.setColour (Colour (0xff2a2520));
    g.drawLine (Line<float> (polar (c, ang, rc * 0.15f), polar (c, ang, rk * 0.95f)), jmax (2.0f, rk * 0.07f));
}

//==============================================================================
DaviesKnob::DaviesKnob (AudioProcessorValueTreeState& s, const char* id, String l, int d)
    : label (std::move (l)), dial (d)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (pi * 1.2f, pi * 2.8f, true);
    slider.setMouseDragSensitivity (220);
    slider.setMouseCursor (MouseCursor::PointingHandCursor);
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    if (auto* p = s.getParameter (id))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    addAndMakeVisible (slider);
}

void DaviesKnob::resized()
{
    slider.setBounds (Rectangle<int> (dial, dial).withCentre ({ getWidth() / 2, dial / 2 }));
}

void DaviesKnob::paint (Graphics& g)
{
    const float big = (float) dial > 70.0f ? 1.0f : 0.0f;
    auto r = getLocalBounds().toFloat().withTop ((float) dial - 2.0f);
    Ink::drawInk (g, label, r.removeFromTop (20.0f + 4.0f * big), Ink::hand (19.0f + 5.0f * big), Justification::centred);
    Ink::drawInk (g, valueText, r.removeFromTop (18.0f), Ink::hand (15.0f + 2.0f * big), Justification::centred, Ink::white.withAlpha (0.85f), 0.45f);
}

void DaviesKnob::setValueText (const String& t)
{
    if (t != valueText) { valueText = t; repaint(); }
}

//==============================================================================
MiniToggle::MiniToggle (RangedAudioParameter& p, String l, String r, String c)
    : left (std::move (l)), right (std::move (r)), caption (std::move (c)),
      attachment (p, [this] (float v) { isRight = v > 0.5f; repaint(); })
{
    attachment.sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void MiniToggle::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const Point<float> c { b.getCentreX(), 17.0f };

    // Option labels either side
    const float labelSize = (left.length() <= 1 && right.length() <= 1) ? 22.0f : 16.0f;
    Ink::drawInk (g, left,  Rectangle<float> (0.0f, 6.0f, c.x - 15.0f, 22.0f), Ink::hand (labelSize), Justification::centredRight,
                  isRight ? Ink::white.withAlpha (0.55f) : Ink::white);
    Ink::drawInk (g, right, Rectangle<float> (c.x + 15.0f, 6.0f, b.getWidth() - c.x - 15.0f, 22.0f), Ink::hand (labelSize), Justification::centredLeft,
                  isRight ? Ink::white : Ink::white.withAlpha (0.55f));

    // Hex nut and bushing
    {
        Path hex;
        for (int i = 0; i < 6; ++i)
        {
            const auto p = polar (c, pi / 6.0f + (float) i * pi / 3.0f, 9.0f);
            if (i == 0) hex.startNewSubPath (p); else hex.lineTo (p);
        }
        hex.closeSubPath();
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillPath (hex, AffineTransform::translation (1.0f, 2.0f));
        g.setGradientFill (ColourGradient (Colour (0xfff4f6f8), c.x - 6.0f, c.y - 8.0f, Colour (0xff6b7078), c.x + 6.0f, c.y + 8.0f, false));
        g.fillPath (hex);
        g.setColour (Colour (0xff3d4148));
        g.strokePath (hex, PathStrokeType (0.7f));
        g.setColour (Colour (0xff1d2024));
        g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre (c));
    }

    // Bat lever leaning toward the chosen side
    {
        const float dir = isRight ? 1.0f : -1.0f;
        const Point<float> tip { c.x + dir * 11.0f, c.y - 9.0f };
        Path lever;
        lever.startNewSubPath (c.x - 2.2f, c.y);
        lever.lineTo (tip.x - 3.0f, tip.y);
        lever.lineTo (tip.x + 3.0f, tip.y);
        lever.lineTo (c.x + 2.2f, c.y);
        lever.closeSubPath();
        g.setColour (Colours::black.withAlpha (0.3f));
        g.fillPath (lever, AffineTransform::translation (1.5f, 2.0f));
        g.setGradientFill (ColourGradient (Colour (0xffffffff), tip.x - 2.0f, tip.y, Colour (0xff7d838c), c.x + 2.0f, c.y, false));
        g.fillPath (lever);
        g.setGradientFill (ColourGradient (Colour (0xffffffff), tip.x - 2.0f, tip.y - 2.0f, Colour (0xff8a9099), tip.x + 3.0f, tip.y + 3.0f, true));
        g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre (tip));
        g.setColour (Colour (0xff4a4f57));
        g.drawEllipse (Rectangle<float> (7.0f, 7.0f).withCentre (tip), 0.6f);
    }

    Ink::drawInk (g, caption, Rectangle<float> (0.0f, 30.0f, b.getWidth(), 20.0f), Ink::hand (16.0f), Justification::centred);
}

void MiniToggle::mouseDown (const MouseEvent&)
{
    attachment.setValueAsCompleteGesture (isRight ? 0.0f : 1.0f);
}

//==============================================================================
Footswitch::Footswitch (RangedAudioParameter& p)
    : attachment (p, [this] (float v) { on = v > 0.5f; repaint(); })
{
    attachment.sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void Footswitch::mouseDown (const MouseEvent&)
{
    pressed = true;
    attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f);
    repaint();
}

void Footswitch::mouseUp (const MouseEvent&)
{
    pressed = false;
    repaint();
}

void Footswitch::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float R = jmin (b.getWidth(), b.getHeight()) * 0.5f - 4.0f;

    // Shadow on the enclosure
    for (int i = 4; i > 0; --i)
    {
        g.setColour (Colours::black.withAlpha (0.08f));
        g.fillEllipse (Rectangle<float> (R * 2.0f + (float) i * 3.0f, R * 2.0f + (float) i * 3.0f).withCentre (c.translated (R * 0.1f, R * 0.18f)));
    }

    // Big hex nut
    Path hex;
    for (int i = 0; i < 6; ++i)
    {
        const auto p = polar (c, (float) i * pi / 3.0f, R);
        if (i == 0) hex.startNewSubPath (p); else hex.lineTo (p);
    }
    hex.closeSubPath();
    g.setGradientFill (ColourGradient (Colour (0xfff7f8fa), c.x - R * 0.7f, c.y - R * 0.8f, Colour (0xff5d626a), c.x + R * 0.7f, c.y + R * 0.9f, false));
    g.fillPath (hex);
    // facet shading
    for (int i = 0; i < 6; ++i)
    {
        Path facet;
        facet.startNewSubPath (c);
        facet.lineTo (polar (c, (float) i * pi / 3.0f, R));
        facet.lineTo (polar (c, (float) (i + 1) * pi / 3.0f, R));
        facet.closeSubPath();
        const float light = 0.5f + 0.5f * std::cos ((float) i * pi / 3.0f + pi / 6.0f + pi * 1.75f);
        g.setColour ((light > 0.5f ? Colours::white : Colours::black).withAlpha (0.12f * std::abs (light - 0.5f) * 2.0f));
        g.fillPath (facet);
    }
    g.setColour (Colour (0xff383c43));
    g.strokePath (hex, PathStrokeType (1.0f));

    // Threaded bushing ring
    const float rb = R * 0.72f;
    g.setGradientFill (ColourGradient (Colour (0xff6c7178), c.x, c.y - rb, Colour (0xffe8eaee), c.x, c.y + rb, false));
    g.fillEllipse (Rectangle<float> (rb * 2.0f, rb * 2.0f).withCentre (c));
    for (int i = 0; i < 3; ++i)
    {
        g.setColour (Colours::black.withAlpha (0.25f));
        g.drawEllipse (Rectangle<float> (rb * 2.0f - (float) i * 3.0f, rb * 2.0f - (float) i * 3.0f).withCentre (c), 0.7f);
    }

    // Stomp button: domed chrome, sinks a little while pressed
    const float rs = R * 0.55f;
    const auto sc = pressed ? c.translated (0.0f, 1.5f) : c;
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (Rectangle<float> (rs * 2.0f, rs * 2.0f).withCentre (sc.translated (0.0f, 2.5f)));
    ColourGradient dome (Colour (0xffffffff), sc.x - rs * 0.35f, sc.y - rs * 0.45f, Colour (0xff70767e), sc.x + rs, sc.y + rs, true);
    dome.addColour (0.35, Colour (0xffd9dde2));
    dome.addColour (0.75, Colour (0xff9aa0a8));
    g.setGradientFill (dome);
    g.fillEllipse (Rectangle<float> (rs * 2.0f, rs * 2.0f).withCentre (sc));
    g.setColour (Colours::white.withAlpha (pressed ? 0.25f : 0.55f));
    g.fillEllipse (Rectangle<float> (rs * 0.7f, rs * 0.38f).withCentre (sc.translated (-rs * 0.28f, -rs * 0.42f)));
    g.setColour (Colour (0xff42464d));
    g.drawEllipse (Rectangle<float> (rs * 2.0f, rs * 2.0f).withCentre (sc), 1.0f);
}

//==============================================================================
void drawJewelLed (Graphics& g, Point<float> c, float r, Colour col, float b)
{
    b = jlimit (0.0f, 1.0f, b);

    // Glow on the paint
    if (b > 0.01f)
    {
        g.setGradientFill (ColourGradient (col.withAlpha (0.5f * b), c.x, c.y, col.withAlpha (0.0f), c.x + r * 5.5f, c.y, true));
        g.fillEllipse (Rectangle<float> (r * 11.0f, r * 11.0f).withCentre (c));
        g.setGradientFill (ColourGradient (col.brighter (0.3f).withAlpha (0.75f * b), c.x, c.y, col.withAlpha (0.0f), c.x + r * 2.6f, c.y, true));
        g.fillEllipse (Rectangle<float> (r * 5.2f, r * 5.2f).withCentre (c));
    }

    // Knurled chrome bezel
    const float rb = r * 1.45f;
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (Rectangle<float> (rb * 2.0f, rb * 2.0f).withCentre (c.translated (1.0f, 2.0f)));
    g.setGradientFill (ColourGradient (Colour (0xfff2f4f6), c.x - rb, c.y - rb, Colour (0xff595e66), c.x + rb, c.y + rb, false));
    g.fillEllipse (Rectangle<float> (rb * 2.0f, rb * 2.0f).withCentre (c));
    for (int i = 0; i < 24; ++i)
    {
        const float a = (float) i / 24.0f * 2.0f * pi;
        g.setColour (Colours::black.withAlpha (0.25f));
        g.drawLine (Line<float> (polar (c, a, rb * 0.82f), polar (c, a, rb)), 0.7f);
    }

    // Faceted lens
    const auto lens = b > 0.01f ? col.interpolatedWith (Colours::white, 0.15f * b) : col.withMultipliedBrightness (0.35f).withMultipliedSaturation (0.8f);
    const auto lensOff = col.withMultipliedBrightness (0.3f);
    const auto body = lensOff.interpolatedWith (lens, b);
    g.setGradientFill (ColourGradient (body.brighter (0.5f), c.x - r * 0.4f, c.y - r * 0.5f, body.darker (0.6f), c.x + r, c.y + r, true));
    g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
    for (int i = 0; i < 8; ++i)
    {
        const float a = (float) i / 8.0f * 2.0f * pi + 0.2f;
        g.setColour ((i % 2 ? Colours::white : Colours::black).withAlpha (0.12f));
        Path facet;
        facet.startNewSubPath (c);
        facet.lineTo (polar (c, a, r));
        facet.lineTo (polar (c, a + pi / 4.0f, r));
        facet.closeSubPath();
        g.fillPath (facet);
    }
    g.setColour (Colours::white.withAlpha (0.5f + 0.4f * b));
    g.fillEllipse (Rectangle<float> (r * 0.55f, r * 0.4f).withCentre (c.translated (-r * 0.32f, -r * 0.38f)));
    if (b > 0.01f)
    {
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.9f * b), c.x, c.y, col.brighter (0.4f).withAlpha (0.0f), c.x + r * 0.8f, c.y, true));
        g.fillEllipse (Rectangle<float> (r * 1.6f, r * 1.6f).withCentre (c));
    }
}

//==============================================================================
void Nameplate::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (3.0f);

    // Semi-transparent plate with a hand-inked double border
    g.setColour (Colour (0xfffdf6e4).withAlpha (0.26f));
    g.fillRoundedRectangle (b, 12.0f);
    g.setColour (Colours::white.withAlpha (0.06f));
    g.fillRoundedRectangle (b.withHeight (b.getHeight() * 0.45f).reduced (3.0f, 2.0f), 10.0f);
    g.setColour (Ink::shadow.withAlpha (0.35f));
    g.strokePath (inkPath (b.translated (1.0f, 1.5f), 12.0f, 5), PathStrokeType (1.6f));
    g.setColour (Ink::white.withAlpha (0.95f));
    g.strokePath (inkPath (b, 12.0f, 5), PathStrokeType (1.6f));
    g.setColour (Ink::white.withAlpha (0.45f));
    g.strokePath (inkPath (b.reduced (4.0f), 9.0f, 9), PathStrokeType (0.9f));

    // Arrows
    const auto mouse = getMouseXYRelative().toFloat();
    for (int side = 0; side < 2; ++side)
    {
        const auto a = side == 0 ? leftArrow() : rightArrow();
        const auto ac = a.getCentre();
        const float s = side == 0 ? -1.0f : 1.0f;
        Path p;
        p.startNewSubPath (ac.x - 4.0f * s, ac.y - 8.0f);
        p.quadraticTo (ac.x + 1.0f * s, ac.y - 3.0f, ac.x + 5.0f * s, ac.y + 0.5f);
        p.quadraticTo (ac.x + 1.0f * s, ac.y + 4.0f, ac.x - 4.0f * s, ac.y + 8.5f);
        const bool over = isMouseOver() && a.contains (mouse);
        g.setColour (Ink::shadow.withAlpha (0.4f));
        g.strokePath (p, PathStrokeType (2.6f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (1.0f, 1.5f));
        g.setColour (over ? Colour (0xffffd77a) : Ink::white);
        g.strokePath (p, PathStrokeType (2.6f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    Ink::drawInk (g, text, b.reduced (46.0f, 0.0f), Ink::hand (25.0f), Justification::centred);
}

void Nameplate::mouseDown (const MouseEvent& e)
{
    const auto p = e.position;
    if (leftArrow().contains (p))       { if (onStep) onStep (-1); }
    else if (rightArrow().contains (p)) { if (onStep) onStep (1); }
    else if (onOpenList)                onOpenList();
}
