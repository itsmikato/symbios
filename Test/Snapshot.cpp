// Renders the real plugin window into a PNG, without a host.   Usage: SymbiosSnapshot out.png [splash] [three]
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::puts ("usage: SymbiosSnapshot out.png"); return 1; }

    SimpleSynthProcessor proc;
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto* se = dynamic_cast<SimpleSynthEditor*> (ed.get());
    const juce::StringArray flags (argv + 2, argc - 2);
    if (! flags.contains ("splash")) se->skipSplash();          // "splash": with the opening mark still up
    if (flags.contains ("three"))                               // "three": the third oscillator turned up
        if (auto* p = proc.apvts.getParameter ("osc3Level")) p->setValueNotifyingHost (0.5f);
    se->freezeScope (0.9);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    const juce::File out { juce::String (argv[1]) };
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("snapshot written: %s\n", out.getFullPathName().toRawUTF8());
    return 0;
}
