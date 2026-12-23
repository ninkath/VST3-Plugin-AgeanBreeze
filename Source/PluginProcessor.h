#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/Engine.h"
#include "Presets.h"

namespace IDs
{
    inline constexpr const char* phaserOn    = "phaserOn";
    inline constexpr const char* phaserSpeed = "phaserSpeed";
    inline constexpr const char* phaserSync  = "phaserSync";
    inline constexpr const char* cvOn        = "cvOn";
    inline constexpr const char* cvSpeed     = "cvSpeed";
    inline constexpr const char* cvDepth     = "cvDepth";
    inline constexpr const char* cvMode      = "cvMode";        // 0 = C (chorus), 1 = V (vibrato)
    inline constexpr const char* cvIntensity = "cvIntensity";   // 0 = -, 1 = +
    inline constexpr const char* cvSync      = "cvSync";
    inline constexpr const char* multiplier  = "multiplier";
    inline constexpr const char* order       = "order";         // 0 = Ripple first, 1 = WaterFall first
    inline constexpr const char* input       = "input";
    inline constexpr const char* mix         = "mix";
    inline constexpr const char* spread      = "spread";
}

/** Musical note lengths for tempo sync, slowest first. The speed knob picks one when SYNC is on. */
namespace SyncDivisions
{
    inline constexpr int count = 12;
    inline const char* names[count] = { "4/1", "2/1", "1/1", "1/2", "1/2T", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
    inline constexpr double beats[count] = { 16.0, 8.0, 4.0, 2.0, 4.0 / 3.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    inline int indexFor (float normalised) { return juce::jlimit (0, count - 1, juce::roundToInt (normalised * (float) (count - 1))); }
}

class AgeanBreezeProcessor final : public juce::AudioProcessor
{
public:
    AgeanBreezeProcessor();
    ~AgeanBreezeProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Agean Breeze"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }

    int getNumPrograms() override { return (int) getFactoryPresets().size(); }
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override { loadPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}
    void loadPreset (int index);

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** Text for a speed knob: Hz, or the note length when that LFO is synced. */
    juce::String speedText (bool phaser) const;

    const BreezeEngine& getEngine() const noexcept { return engine; }

    juce::AudioProcessorValueTreeState apvts;

private:
    juce::AudioProcessorEditor* createEditor() override;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    BreezeEngine engine;
    std::atomic<int> currentPreset { 0 };
    double lastBpm = 120.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AgeanBreezeProcessor)
};
