#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace Ink
{
    const juce::Colour white   { 0xfffdf8ec };
    const juce::Colour shadow  { 0xff06323b };
    const juce::Colour navy    { 0xff0b3440 };
    const juce::Colour amber   { 0xffffa726 };
    const juce::Colour aqua    { 0xff1ec8ff };
    const juce::Colour magenta { 0xffff2d8a };

    juce::Font script (float height);     // hand-lettered brush script (Kaushan Script, OFL)
    juce::Font hand (float height);       // handwritten ink labels (Patrick Hand, OFL)

    /** White ink text with a soft dark shadow so it reads over light and dark paint. */
    void drawInk (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Font, juce::Justification,
                  juce::Colour ink = white, float shadowAlpha = 0.55f);
}

/** Cream/ivory fluted Davies-style pointer knob, labels in white ink. */
class PedalLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    PedalLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    juce::Font getPopupMenuFont() override { return Ink::hand (19.0f); }
    void drawBubble (juce::Graphics&, juce::BubbleComponent&, const juce::Point<float>&, const juce::Rectangle<float>&) override;
    juce::Font getSliderPopupFont (juce::Slider&) override { return Ink::hand (17.0f); }
};

class DaviesKnob final : public juce::Component, public juce::SettableTooltipClient
{
public:
    DaviesKnob (juce::AudioProcessorValueTreeState&, const char* paramID, juce::String label, int dialSize);
    void resized() override;
    void paint (juce::Graphics&) override;
    void setValueText (const juce::String&);

    juce::Slider slider;

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String label, valueText;
    int dial;
};

/** Chrome bat-handle mini toggle, lever leaning to the left or right option. Bound to a 2-state parameter. */
class MiniToggle final : public juce::Component, public juce::SettableTooltipClient
{
public:
    MiniToggle (juce::RangedAudioParameter&, juce::String leftText, juce::String rightText, juce::String caption);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::String left, right, caption;
    bool isRight = false;
    juce::ParameterAttachment attachment;
};

/** Metal 3PDT footswitch. Click to stomp; toggles a bool parameter. */
class Footswitch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Footswitch (juce::RangedAudioParameter&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool isOn() const noexcept { return on; }

private:
    bool on = false, pressed = false;
    juce::ParameterAttachment attachment;
};

/** Jewel LED in a chrome bezel; brightness 0..1. */
void drawJewelLed (juce::Graphics&, juce::Point<float> centre, float radius, juce::Colour, float brightness);

/** Hand-inked semi-transparent preset nameplate with previous/next arrows and a drop-down list. */
class Nameplate final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void (int delta)> onStep;
    std::function<void()> onOpenList;
    void setText (const juce::String& t) { if (t != text) { text = t; repaint(); } }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    juce::Rectangle<float> leftArrow() const  { return getLocalBounds().toFloat().removeFromLeft (44.0f); }
    juce::Rectangle<float> rightArrow() const { return getLocalBounds().toFloat().removeFromRight (44.0f); }
    juce::String text;
};
