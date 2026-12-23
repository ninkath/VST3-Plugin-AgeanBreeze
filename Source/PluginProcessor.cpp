#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace
{
    NormalisableRange<float> logRange (float lo, float hi)
    {
        return { lo, hi,
                 [] (float a, float b, float x) { return a * std::pow (b / a, x); },
                 [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
                 [] (float, float, float v) { return v; } };
    }

    String hzText (float hz, int) { return String (hz, hz < 1.0f ? 2 : 1) + " Hz"; }
    String pctText (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; }
}

AudioProcessorValueTreeState::ParameterLayout AgeanBreezeProcessor::createLayout()
{
    const auto& d = getFactoryPresets()[0].s;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto flt = [] (const char* id, const String& name, NormalisableRange<float> r, float def, std::function<String (float, int)> txt)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (std::move (txt)));
    };
    auto boolean = [] (const char* id, const String& name, bool def)
    {
        return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def);
    };

    l.add (boolean (IDs::phaserOn, "Ripple On", d.phaserOn));
    l.add (flt (IDs::phaserSpeed, "Ripple Speed", logRange (0.1f, 8.0f), d.phaserHz, hzText));
    l.add (boolean (IDs::phaserSync, "Ripple Sync", false));

    l.add (boolean (IDs::cvOn, "WaterFall On", d.cvOn));
    l.add (flt (IDs::cvSpeed, "WaterFall Speed", logRange (0.1f, 10.0f), d.cvHz, hzText));
    l.add (flt (IDs::cvDepth, "WaterFall Depth", { 0.0f, 1.0f }, d.cvDepth, pctText));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { IDs::cvMode, 1 }, "WaterFall Mode", StringArray { "Chorus", "Vibrato" }, d.vibrato ? 1 : 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { IDs::cvIntensity, 1 }, "WaterFall Intensity", StringArray { "-", "+" }, d.deep ? 1 : 0));
    l.add (boolean (IDs::cvSync, "WaterFall Sync", false));

    l.add (boolean (IDs::multiplier, "3x Speed", d.multiplier));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { IDs::order, 1 }, "Order",
                                                   StringArray { "Ripple > WaterFall", "WaterFall > Ripple" }, 0));
    l.add (flt (IDs::input, "Input Gain", { -12.0f, 12.0f, 0.1f }, d.inputDb,
                [] (float db, int) { return (db > 0.05f ? "+" : "") + String (db, 1) + " dB"; }));
    l.add (flt (IDs::mix, "Mix", { 0.0f, 1.0f }, d.mix, pctText));
    l.add (flt (IDs::spread, "Stereo Spread", { 0.0f, 1.0f }, d.spread, pctText));
    return l;
}

AgeanBreezeProcessor::AgeanBreezeProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AgeanBreeze", createLayout())
{
}

bool AgeanBreezeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    if (in != AudioChannelSet::mono() && in != AudioChannelSet::stereo()) return false;
    return in.size() <= out.size();   // mono -> mono, mono -> stereo, stereo -> stereo
}

const String AgeanBreezeProcessor::getProgramName (int index)
{
    const auto& p = getFactoryPresets();
    if (! isPositiveAndBelow (index, (int) p.size())) return {};
    return String (index + 1).paddedLeft ('0', 2) + "  " + p[(size_t) index].name;
}

void AgeanBreezeProcessor::loadPreset (int index)
{
    const auto& presets = getFactoryPresets();
    index = jlimit (0, (int) presets.size() - 1, index);
    currentPreset.store (index);
    const auto& s = presets[(size_t) index].s;

    auto set = [this] (const char* id, float v)
    {
        if (auto* p = apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
    };
    set (IDs::phaserOn, s.phaserOn ? 1.0f : 0.0f);
    set (IDs::phaserSpeed, s.phaserHz);
    set (IDs::cvOn, s.cvOn ? 1.0f : 0.0f);
    set (IDs::cvSpeed, s.cvHz);
    set (IDs::cvDepth, s.cvDepth);
    set (IDs::cvMode, s.vibrato ? 1.0f : 0.0f);
    set (IDs::cvIntensity, s.deep ? 1.0f : 0.0f);
    set (IDs::multiplier, s.multiplier ? 1.0f : 0.0f);
    set (IDs::input, s.inputDb);
    set (IDs::mix, s.mix);
    set (IDs::spread, s.spread);
    set (IDs::order, s.chorusFirst ? 1.0f : 0.0f);
    set (IDs::phaserSync, 0.0f);
    set (IDs::cvSync, 0.0f);
}

String AgeanBreezeProcessor::speedText (bool phaser) const
{
    auto* p = apvts.getParameter (phaser ? IDs::phaserSpeed : IDs::cvSpeed);
    const bool sync = apvts.getRawParameterValue (phaser ? IDs::phaserSync : IDs::cvSync)->load() > 0.5f;
    if (sync) return SyncDivisions::names[SyncDivisions::indexFor (p->getValue())];
    return p->getCurrentValueAsText();
}

void AgeanBreezeProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
}

void AgeanBreezeProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    // Mono in, stereo out: feed the mono signal to both sides
    if (getTotalNumInputChannels() == 1 && buffer.getNumChannels() > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());

    BreezeEngine::Transport tp;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) lastBpm = *bpm;
            tp.playing = pos->getIsPlaying();
            if (auto ppq = pos->getPpqPosition()) tp.ppq = *ppq; else tp.playing = false;
        }
    tp.bpm = lastBpm;

    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    BreezeEngine::Settings s;
    s.phaserOn   = v (IDs::phaserOn) > 0.5f;
    s.phaserHz   = v (IDs::phaserSpeed);
    s.cvOn       = v (IDs::cvOn) > 0.5f;
    s.cvHz       = v (IDs::cvSpeed);
    s.cvDepth    = v (IDs::cvDepth);
    s.vibrato    = v (IDs::cvMode) > 0.5f;
    s.deep       = v (IDs::cvIntensity) > 0.5f;
    s.multiplier = v (IDs::multiplier) > 0.5f;
    s.chorusFirst = v (IDs::order) > 0.5f;
    s.inputDb    = v (IDs::input);
    s.mix        = v (IDs::mix);
    s.spread     = v (IDs::spread);

    // Tempo sync: the speed knob picks a note length; the LFO locks to the song position
    if (v (IDs::phaserSync) > 0.5f)
    {
        s.phaserBeats = SyncDivisions::beats[SyncDivisions::indexFor (apvts.getParameter (IDs::phaserSpeed)->getValue())];
        s.phaserHz = (float) (tp.bpm / 60.0 / s.phaserBeats);
    }
    if (v (IDs::cvSync) > 0.5f)
    {
        s.cvBeats = SyncDivisions::beats[SyncDivisions::indexFor (apvts.getParameter (IDs::cvSpeed)->getValue())];
        s.cvHz = (float) (tp.bpm / 60.0 / s.cvBeats);
    }

    engine.setSettings (s);
    engine.process (buffer, tp);
}

void AgeanBreezeProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void AgeanBreezeProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = ValueTree::fromXml (*xml);
            currentPreset.store (jlimit (0, getNumPrograms() - 1, (int) state.getProperty ("preset", 0)));
            apvts.replaceState (state);
        }
}

AudioProcessorEditor* AgeanBreezeProcessor::createEditor() { return new AgeanBreezeEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AgeanBreezeProcessor(); }
