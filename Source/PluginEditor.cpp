#include "PluginEditor.h"

namespace
{
    constexpr int margin = 12, gap = 10, titleH = 44, headerH = 22, cellW = 72, cellH = 96, pad = 6;
}

SimpleSynthEditor::SimpleSynthEditor (SimpleSynthProcessor& p)
    : AudioProcessorEditor (&p), synthProcessor (p)
{
    const juce::Colour red (0xffd9483b), orange (0xffe8a33d), teal (0xff3fa7a3), blue (0xff4a7fc1), purple (0xff9b6bc4);

    // Laid out in signal-flow order, like a Minimoog panel.
    addSection (0, "OSC 1", orange, { { "osc1Wave", "Wave" }, { "osc1Oct", "Octave" }, { "pulseWidth", "Pulse W" } });
    addSection (0, "OSC 2", orange, { { "osc2Wave", "Wave" }, { "osc2Oct", "Octave" },
                                      { "osc2Semi", "Semi" }, { "osc2Fine", "Fine" } });
    addSection (0, "OSC 3", orange, { { "osc3Wave", "Wave" }, { "osc3Oct", "Octave" },
                                      { "osc3Semi", "Semi" }, { "osc3Fine", "Fine" } });

    addSection (1, "MIXER", orange, { { "osc1Level", "Osc 1" }, { "osc2Level", "Osc 2" },
                                      { "osc3Level", "Osc 3" }, { "noiseLevel", "Noise" } });
    addSection (1, "LADDER FILTER", red, { { "cutoff", "Cutoff" }, { "resonance", "Reso" }, { "drive", "Drive" },
                                           { "envAmount", "Env Amt" }, { "keyTrack", "Key Trk" } });

    addSection (2, "FILTER ENV", red, { { "filterEnvMode", "Mode" }, { "fAttack", "Attack" }, { "fDecay", "Decay" },
                                        { "fSustain", "Sustain" }, { "fRelease", "Release" } });
    addSection (2, "LOUDNESS ENV", teal, { { "attack", "Attack" }, { "decay", "Decay" },
                                           { "sustain", "Sustain" }, { "release", "Release" } });

    addSection (3, "LFO", blue, { { "lfoRate", "Rate" }, { "lfoWave", "Wave" },
                                  { "lfoPitch", "> Pitch" }, { "lfoFilter", "> Filter" } });
    addSection (3, "VOICE", purple, { { "mode", "Mode" }, { "glide", "Glide" } });
    addSection (3, "OUTPUT", purple, { { "reverb", "Reverb" }, { "gain", "Gain" } });

    int width = 0;
    for (auto& row : rows)
    {
        int w = margin * 2 + gap * ((int) row.size() - 1);
        for (auto idx : row)
            w += (int) sections[idx].controls.size() * cellW + pad * 2;
        width = juce::jmax (width, w);
    }

    setSize (width, titleH + (int) rows.size() * (headerH + cellH + pad + gap) + margin - gap);
}

void SimpleSynthEditor::addSection (int row, const juce::String& title, juce::Colour colour,
                                    std::initializer_list<std::pair<const char*, const char*>> params)
{
    Section section { title, colour, {}, {} };

    for (auto& [paramId, name] : params)
    {
        auto* c = controls.add (new Control());
        auto* param = synthProcessor.apvts.getParameter (paramId);

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
        {
            c->combo = std::make_unique<juce::ComboBox>();
            c->combo->addItemList (choice->choices, 1);
            addAndMakeVisible (*c->combo);
            c->comboAttachment = std::make_unique<ComboAttachment> (synthProcessor.apvts, paramId, *c->combo);
        }
        else
        {
            c->slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            c->slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, cellW - 8, 18);
            c->slider->setColour (juce::Slider::rotarySliderFillColourId, colour);
            c->slider->setColour (juce::Slider::thumbColourId, colour.brighter (0.4f));
            addAndMakeVisible (*c->slider);
            c->sliderAttachment = std::make_unique<SliderAttachment> (synthProcessor.apvts, paramId, *c->slider);
        }

        c->label.setText (name, juce::dontSendNotification);
        c->label.setJustificationType (juce::Justification::centred);
        c->label.setFont (juce::FontOptions (13.0f));
        addAndMakeVisible (c->label);

        section.controls.push_back (c);
    }

    if ((int) rows.size() <= row)
        rows.resize ((size_t) row + 1);

    rows[(size_t) row].push_back (sections.size());
    sections.push_back (std::move (section));
}

void SimpleSynthEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff17171a));

    auto titleArea = getLocalBounds().removeFromTop (titleH).reduced (margin, 0);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("SYMBIOS", titleArea, juce::Justification::centredLeft);
    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("3 osc  /  ladder filter  /  mono + glide", titleArea, juce::Justification::centredRight);

    for (auto& s : sections)
    {
        g.setColour (juce::Colour (0xff24252b));
        g.fillRoundedRectangle (s.bounds.toFloat(), 6.0f);

        auto header = s.bounds.withHeight (headerH);
        g.setColour (s.colour);
        g.fillRoundedRectangle (header.toFloat(), 6.0f);
        g.fillRect (header.withTrimmedTop (headerH / 2)); // square off the bottom corners

        g.setColour (juce::Colour (0xff17171a));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (s.title, header.reduced (8, 0), juce::Justification::centredLeft);
    }
}

void SimpleSynthEditor::resized()
{
    int y = titleH;

    for (auto& row : rows)
    {
        int x = margin;

        for (auto idx : row)
        {
            auto& s = sections[idx];
            const int w = (int) s.controls.size() * cellW + pad * 2;
            s.bounds = { x, y, w, headerH + cellH + pad };

            auto cells = s.bounds.withTrimmedTop (headerH + 2).reduced (pad, 0);
            for (auto* c : s.controls)
            {
                auto cell = cells.removeFromLeft (cellW);
                c->label.setBounds (cell.removeFromTop (18));

                if (c->combo != nullptr)
                    c->combo->setBounds (cell.withSizeKeepingCentre (cellW - 8, 24));
                else
                    c->slider->setBounds (cell.reduced (2, 0));
            }

            x += w + gap;
        }

        y += headerH + cellH + pad + gap;
    }
}
