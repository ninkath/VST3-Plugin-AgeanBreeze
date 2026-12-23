#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "GUI/PedalParts.h"

class BreezePanel final : public juce::Component
{
public:
    static constexpr int designWidth  = 980;
    static constexpr int designHeight = 700;

    explicit BreezePanel (AgeanBreezeProcessor&);
    ~BreezePanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void tick();

private:
    void renderBackground();
    void showPresetList();

    AgeanBreezeProcessor& processor;
    PedalLookAndFeel lnf;

    DaviesKnob input, mix, spread, phaserSpeed, cvSpeed, cvDepth;
    MiniToggle phaserSync, cvSync, order, mode, intensity;
    Footswitch phaserSwitch, multSwitch, cvSwitch;
    Nameplate nameplate;
    juce::TooltipWindow tooltips { this, 800 };

    juce::Image background;
    float ledPhaser = 0.0f, ledCv = 0.0f, ledMult = 0.0f;
};

class AgeanBreezeEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AgeanBreezeEditor (AgeanBreezeProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tickForTest() { panel.tick(); }

private:
    void timerCallback() override { panel.tick(); }
    BreezePanel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AgeanBreezeEditor)
};
