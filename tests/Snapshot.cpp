// Renders the Agean Breeze editor to a PNG. usage: Agean_Snapshot out.png [preset 0..7]
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outFile (argc > 1 ? argv[1] : "agean.png");

    AgeanBreezeProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    proc.setCurrentProgram (argc > 2 ? juce::String (argv[2]).getIntValue() : 0);

    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    for (int b = 0; b < 30; ++b) { buf.clear(); proc.processBlock (buf, midi); }

    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorAndMakeActive());
    ed->setSize (BreezePanel::designWidth, BreezePanel::designHeight);
    if (auto* e = dynamic_cast<AgeanBreezeEditor*> (ed.get())) e->tickForTest();
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    const auto t1 = juce::Time::getMillisecondCounterHiRes();

    outFile.deleteFile();
    juce::FileOutputStream os (outFile);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("wrote %s, preset %s, first paint %.0f ms\n", outFile.getFullPathName().toRawUTF8(),
                 proc.getProgramName (proc.getCurrentProgram()).toRawUTF8(), t1 - t0);
    return 0;
}
