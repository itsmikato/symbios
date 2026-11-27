#pragma once

// The three oscillators together, moving: each one's wave as the knobs set it (shape, octave, semitones,
// fine tuning, level), and on top the line they add up to, which is what goes into the filter. The picture
// stands still on the lowest oscillator; the others drift against it as fast as they would beat at a low A
// (110 Hz), so a few cents of detuning is a slow roll and an octave stands still.

#include <juce_audio_processors/juce_audio_processors.h>
#include "MikatoLook.h"

class OscScope : public juce::Component, private juce::Timer
{
public:
    explicit OscScope (juce::AudioProcessorValueTreeState& state) : apvts (state)
    {
        setInterceptsMouseClicks (false, false);
        startTimerHz (30);
    }

    // the three lines' colours, for a legend beside the picture: one family, as the three panels above
    static juce::Colour colourOf (int osc)
    {
        return osc == 0 ? mikato::orange : osc == 1 ? mikato::handle (mikato::orange) : juce::Colour (0xffd9762b);
    }

    void freezeAt (double seconds)        // an offline snapshot: no clock
    {
        stopTimer();
        frozen = seconds;
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (2.0f, 6.0f).withTrimmedRight (8.0f);
        const float mid = r.getCentreY(), amp = r.getHeight() * 0.5f;
        const double t = frozen >= 0.0 ? frozen : juce::Time::getMillisecondCounterHiRes() * 0.001;

        struct Osc { int wave; double ratio; float level; double drift; };
        auto value = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
        Osc o[3] = { { (int) value ("osc1Wave"), std::exp2 ((double) value ("osc1Oct") - 2.0), value ("osc1Level"), 0.0 },
                     { (int) value ("osc2Wave"), std::exp2 ((double) value ("osc2Oct") - 2.0 + value ("osc2Semi") / 12.0 + value ("osc2Fine") / 1200.0),
                       value ("osc2Level"), 0.0 },
                     { (int) value ("osc3Wave"), std::exp2 ((double) value ("osc3Oct") - 2.0 + value ("osc3Semi") / 12.0 + value ("osc3Fine") / 1200.0),
                       value ("osc3Level"), 0.0 } };
        const double pw = value ("pulseWidth");

        const double ref = juce::jmin (o[0].ratio, o[1].ratio, o[2].ratio);
        for (auto& osc : o)
        {
            // how far this one moves against the lowest, per second (in its own cycles)
            const double rel = osc.ratio / ref;
            double rate = (rel - std::round (rel)) * 110.0 * ref;
            if (std::abs (rate) > 4.0)                     // an interval, not a detuning: too fast to follow, so a steady roll
                rate = rate > 0.0 ? 0.6 : -0.6;
            osc.drift = rate * t;
        }

        const int n = juce::jmax (2, (int) r.getWidth());
        const double cycles = 2.0;                         // of the lowest oscillator across the picture
        juce::Path line[3], sum;
        for (int i = 0; i < n; ++i)
        {
            const double u = (double) i / (double) (n - 1);
            const float x = r.getX() + (float) u * r.getWidth();
            float mix = 0.0f;
            for (int k = 0; k < 3; ++k)
            {
                double ph = o[k].ratio / ref * u * cycles + o[k].drift;
                ph -= std::floor (ph);
                const float v = shape (o[k].wave, ph, pw);
                mix += o[k].level * v;
                const float y = mid - v * amp * 0.62f;
                if (i == 0) line[k].startNewSubPath (x, y); else line[k].lineTo (x, y);
            }
            const float y = mid - juce::jlimit (-1.0f, 1.0f, 0.5f * mix) * amp * 0.95f;   // (0.5: as the voice mixes them)
            if (i == 0) sum.startNewSubPath (x, y); else sum.lineTo (x, y);
        }

        g.setColour (mikato::track);
        g.fillRect (r.getX(), mid - 0.5f, r.getWidth(), 1.0f);
        for (int k = 0; k < 3; ++k)
        {
            // a quiet oscillator is a faint line, a silent one hardly there
            g.setColour (colourOf (k).withAlpha (0.10f + 0.75f * juce::jlimit (0.0f, 1.0f, o[k].level)));
            g.strokePath (line[k], mikato::stroke (1.8f));
        }
        g.setColour (mikato::text);
        g.strokePath (sum, mikato::stroke (3.2f));
        const auto end = sum.getCurrentPosition();
        g.setColour (mikato::handle (mikato::orange));
        g.fillEllipse (end.x - 5.0f, end.y - 5.0f, 10.0f, 10.0f);
    }

private:
    // the waves as the voice makes them (SynthVoice.h oscillator), without its smoothing of the edges
    static float shape (int wave, double t, double pw)
    {
        switch (wave)
        {
            case 0:  return (float) (4.0 * std::abs (t - 0.5) - 1.0);
            case 1:  return (float) (2.0 * t - 1.0);
            case 2:  return t < 0.5 ? 1.0f : -1.0f;
            default: return (t < pw ? 1.0f : -1.0f) - (float) (2.0 * pw - 1.0);
        }
    }

    void timerCallback() override { repaint(); }

    juce::AudioProcessorValueTreeState& apvts;
    double frozen = -1.0;
};
