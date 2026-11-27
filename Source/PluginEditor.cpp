#include "PluginEditor.h"

namespace
{
    constexpr int margin = 12, gap = 10, headerH = 28, cellW = 78, cellH = 96, pad = 8, scopeH = 156;
}

SimpleSynthEditor::SimpleSynthEditor (SimpleSynthProcessor& p)
    : AudioProcessorEditor (&p), synthProcessor (p)
{
    using namespace mikato;      // orange, red, teal, blue, purple: one colour per part of the signal path
    setLookAndFeel (&look);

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

    naturalWidth = width;
    addAndMakeVisible (scope);
    addAndMakeVisible (splash);      // above everything, until it has faded
    setSize (width, margin * 2 + (int) rows.size() * (headerH + cellH + pad + gap) - gap + scopeH + gap);
    sendLookAndFeelChange();     // the controls made above take the look's colours and type
}

SimpleSynthEditor::~SimpleSynthEditor()
{
    setLookAndFeel (nullptr);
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
            addAndMakeVisible (*c->slider);
            c->sliderAttachment = std::make_unique<SliderAttachment> (synthProcessor.apvts, paramId, *c->slider);

            // the value under the knob in as few digits as say it: 0.25, 7.0, 700 (whole steps: no decimals)
            auto* s = c->slider.get();
            s->textFromValueFunction = [s] (double v)
            {
                const double a = std::abs (v);
                return juce::String (v, s->getInterval() >= 1.0 || a >= 100.0 ? 0 : a >= 10.0 ? 1 : 2);
            };
            s->updateText();
        }

        c->label.setText (name, juce::dontSendNotification);
        c->label.setJustificationType (juce::Justification::centred);
        c->label.setFont (mikato::font (12.5f));
        c->label.setColour (juce::Label::textColourId, mikato::text);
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
    g.fillAll (mikato::ground);

    for (auto& s : sections)
    {
        mikato::drawPanel (g, s.bounds.toFloat());
        mikato::drawPanelTitle (g, s.bounds.withHeight (headerH).reduced (pad + 4, 0).toFloat(), s.title, s.colour);
    }

    // the three oscillators together (OscScope draws the waves): which line is which, on the right
    mikato::drawPanel (g, scopeBounds.toFloat());
    auto head = scopeBounds.withHeight (headerH).reduced (pad + 4, 0).toFloat();
    mikato::drawPanelTitle (g, head, "Together", mikato::orange);
    g.setFont (mikato::font (12.0f));
    const char* names[] = { "mix", "3", "2", "1" };
    for (int i = 0; i < 4; ++i)
    {
        auto item = head.removeFromRight (i == 0 ? 44.0f : 30.0f);
        g.setColour (i == 0 ? mikato::text : OscScope::colourOf (3 - i));
        g.fillRoundedRectangle (item.getX(), item.getCentreY() - 1.5f, 10.0f, 3.0f, 1.5f);
        g.setColour (mikato::dim);
        g.drawText (names[i], item.withTrimmedLeft (14.0f), juce::Justification::centredLeft);
    }
}

void SimpleSynthEditor::resized()
{
    splash.setBounds (getLocalBounds());
    int y = margin;

    for (auto& row : rows)
    {
        // every row runs from edge to edge: what a row has to spare is shared out among its knobs
        int cells = 0;
        for (auto idx : row)
            cells += (int) sections[idx].controls.size();
        const int fixed = margin * 2 + gap * ((int) row.size() - 1) + pad * 2 * (int) row.size();
        const float cw = (float) (getWidth() - fixed) / (float) juce::jmax (1, cells);

        float x = (float) margin;
        for (size_t k = 0; k < row.size(); ++k)
        {
            auto& s = sections[row[k]];
            const float w = (float) s.controls.size() * cw + (float) pad * 2.0f;
            const int left = juce::roundToInt (x);
            const int right = k + 1 == row.size() ? getWidth() - margin : juce::roundToInt (x + w);
            s.bounds = { left, y, right - left, headerH + cellH + pad };

            auto cells_ = s.bounds.withTrimmedTop (headerH).reduced (pad, 0).toFloat();
            const float each = cells_.getWidth() / (float) s.controls.size();
            for (auto* c : s.controls)
            {
                auto cell = cells_.removeFromLeft (each).toNearestInt();
                c->label.setBounds (cell.removeFromTop (18));

                if (c->combo != nullptr)
                    c->combo->setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth() - 6, 110), 26));
                else
                    c->slider->setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth() - 4, cellW + 8), cell.getHeight()));
            }

            x += w + (float) gap;
        }

        y += headerH + cellH + pad + gap;

        if (&row == &rows.front())       // under the three oscillators: what they are together
        {
            scopeBounds = { margin, y, getWidth() - margin * 2, scopeH };
            scope.setBounds (scopeBounds.withTrimmedTop (headerH - 4).reduced (pad + 4, 0).withTrimmedBottom (pad));
            y += scopeH + gap;
        }
    }
}
