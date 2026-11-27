#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "MikatoLook.h"
#include "OscScope.h"

class SimpleSynthEditor : public juce::AudioProcessorEditor
{
public:
    explicit SimpleSynthEditor (SimpleSynthProcessor&);
    ~SimpleSynthEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void skipSplash() { splash.finish(); }   // for offline snapshots
    void freezeScope (double seconds) { scope.freezeAt (seconds); }

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    // One knob or dropdown bound to a parameter.
    struct Control
    {
        juce::Label label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<SliderAttachment> sliderAttachment;
        std::unique_ptr<ComboAttachment> comboAttachment;
    };

    struct Section
    {
        juce::String title;
        juce::Colour colour;
        std::vector<Control*> controls;
        juce::Rectangle<int> bounds;
    };

    void addSection (int row, const juce::String& title, juce::Colour colour,
                     std::initializer_list<std::pair<const char*, const char*>> params);

    SimpleSynthProcessor& synthProcessor;
    mikato::Look look;                  // the look shared with Pitch Coach
    mikato::Splash splash { "Symbios", mikato::drawSymbiosMark };   // the name and the mark, while it opens
    juce::OwnedArray<Control> controls;
    std::vector<Section> sections;
    std::vector<std::vector<size_t>> rows;
    int naturalWidth = 0;               // the widest row, its cells at their least width
    OscScope scope { synthProcessor.apvts };   // the three oscillators together, under their panels
    juce::Rectangle<int> scopeBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleSynthEditor)
};
