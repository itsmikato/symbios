#include "PluginProcessor.h"
#include "PluginEditor.h"

SimpleSynthProcessor::SimpleSynthProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Params", createLayout())
{
    auto p = [this] (const char* id) { return apvts.getRawParameterValue (id); };

    voiceParams.osc1Wave   = p ("osc1Wave");
    voiceParams.osc1Oct    = p ("osc1Oct");
    voiceParams.osc2Wave   = p ("osc2Wave");
    voiceParams.osc2Oct    = p ("osc2Oct");
    voiceParams.osc2Semi   = p ("osc2Semi");
    voiceParams.osc2Fine   = p ("osc2Fine");
    voiceParams.osc3Wave   = p ("osc3Wave");
    voiceParams.osc3Oct    = p ("osc3Oct");
    voiceParams.osc3Semi   = p ("osc3Semi");
    voiceParams.osc3Fine   = p ("osc3Fine");
    voiceParams.pulseWidth = p ("pulseWidth");
    voiceParams.osc1Level  = p ("osc1Level");
    voiceParams.osc2Level  = p ("osc2Level");
    voiceParams.osc3Level  = p ("osc3Level");
    voiceParams.noiseLevel = p ("noiseLevel");
    voiceParams.cutoff     = p ("cutoff");
    voiceParams.resonance  = p ("resonance");
    voiceParams.drive      = p ("drive");
    voiceParams.envAmount  = p ("envAmount");
    voiceParams.keyTrack   = p ("keyTrack");
    voiceParams.attack     = p ("attack");
    voiceParams.decay      = p ("decay");
    voiceParams.sustain    = p ("sustain");
    voiceParams.release    = p ("release");
    voiceParams.filterEnvMode = p ("filterEnvMode");
    voiceParams.fAttack    = p ("fAttack");
    voiceParams.fDecay     = p ("fDecay");
    voiceParams.fSustain   = p ("fSustain");
    voiceParams.fRelease   = p ("fRelease");
    voiceParams.lfoPitch   = p ("lfoPitch");
    voiceParams.lfoFilter  = p ("lfoFilter");
    voiceParams.glide      = p ("glide");

    modeParam    = p ("mode");
    lfoRateParam = p ("lfoRate");
    lfoWaveParam = p ("lfoWave");
    reverbParam  = p ("reverb");
    gainParam    = p ("gain");

    synth.addSound (new SynthSound());
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new SynthVoice (voiceParams, sharedMod));
}

juce::AudioProcessorValueTreeState::ParameterLayout SimpleSynthProcessor::createLayout()
{
    using namespace juce;
    using Float  = AudioParameterFloat;
    using Choice = AudioParameterChoice;

    auto skewed = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    };
    auto unit = [] { return NormalisableRange<float> (0.0f, 1.0f); };

    const StringArray waves   { "Triangle", "Saw", "Square", "Pulse" };
    const StringArray octaves { "32'", "16'", "8'", "4'", "2'" };

    AudioProcessorValueTreeState::ParameterLayout layout;

    // Oscillators
    layout.add (std::make_unique<Choice> (ParameterID { "osc1Wave", 1 }, "Osc 1 Wave", waves, 1));
    layout.add (std::make_unique<Choice> (ParameterID { "osc1Oct", 1 },  "Osc 1 Octave", octaves, 2));
    layout.add (std::make_unique<Choice> (ParameterID { "osc2Wave", 1 }, "Osc 2 Wave", waves, 1));
    layout.add (std::make_unique<Choice> (ParameterID { "osc2Oct", 1 },  "Osc 2 Octave", octaves, 1));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "osc2Semi", 1 }, "Osc 2 Semitones", -7, 7, 0));
    layout.add (std::make_unique<Float> (ParameterID { "osc2Fine", 1 },   "Osc 2 Fine", NormalisableRange<float> (-50.0f, 50.0f), 7.0f));
    layout.add (std::make_unique<Choice> (ParameterID { "osc3Wave", 1 }, "Osc 3 Wave", waves, 1));
    layout.add (std::make_unique<Choice> (ParameterID { "osc3Oct", 1 },  "Osc 3 Octave", octaves, 2));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "osc3Semi", 1 }, "Osc 3 Semitones", -7, 7, 0));
    layout.add (std::make_unique<Float> (ParameterID { "osc3Fine", 1 },   "Osc 3 Fine", NormalisableRange<float> (-50.0f, 50.0f), -5.0f));
    layout.add (std::make_unique<Float> (ParameterID { "pulseWidth", 1 }, "Pulse Width", NormalisableRange<float> (0.05f, 0.5f), 0.25f));

    // Mixer
    layout.add (std::make_unique<Float> (ParameterID { "osc1Level", 1 },  "Osc 1 Level", unit(), 0.8f));
    layout.add (std::make_unique<Float> (ParameterID { "osc2Level", 1 },  "Osc 2 Level", unit(), 0.6f));
    layout.add (std::make_unique<Float> (ParameterID { "osc3Level", 1 },  "Osc 3 Level", unit(), 0.0f)); // off: old patches unchanged
    layout.add (std::make_unique<Float> (ParameterID { "noiseLevel", 1 }, "Noise Level", unit(), 0.0f));

    // Ladder filter
    layout.add (std::make_unique<Float> (ParameterID { "cutoff", 1 },    "Cutoff", skewed (20.0f, 20000.0f, 1000.0f), 700.0f));
    layout.add (std::make_unique<Float> (ParameterID { "resonance", 1 }, "Resonance", unit(), 0.3f));
    layout.add (std::make_unique<Float> (ParameterID { "drive", 1 },     "Drive", unit(), 0.3f));
    layout.add (std::make_unique<Float> (ParameterID { "envAmount", 1 }, "Filter Env Amount", NormalisableRange<float> (-1.0f, 1.0f), 0.45f));
    layout.add (std::make_unique<Float> (ParameterID { "keyTrack", 1 },  "Key Tracking", unit(), 0.5f));

    // Loudness envelope (also drives the filter while Filter Env is "Linked")
    layout.add (std::make_unique<Float> (ParameterID { "attack", 1 },  "Attack",  skewed (0.001f, 5.0f, 0.3f), 0.005f));
    layout.add (std::make_unique<Float> (ParameterID { "decay", 1 },   "Decay",   skewed (0.001f, 5.0f, 0.3f), 0.4f));
    layout.add (std::make_unique<Float> (ParameterID { "sustain", 1 }, "Sustain", unit(), 0.4f));
    layout.add (std::make_unique<Float> (ParameterID { "release", 1 }, "Release", skewed (0.001f, 5.0f, 0.3f), 0.2f));

    // Filter envelope (Minimoog-style "filter contour"); Linked keeps old patches sounding as before
    layout.add (std::make_unique<Choice> (ParameterID { "filterEnvMode", 1 }, "Filter Env Mode", StringArray { "Linked", "Separate" }, 0));
    layout.add (std::make_unique<Float> (ParameterID { "fAttack", 1 },  "Filter Attack",  skewed (0.001f, 5.0f, 0.3f), 0.003f));
    layout.add (std::make_unique<Float> (ParameterID { "fDecay", 1 },   "Filter Decay",   skewed (0.001f, 5.0f, 0.3f), 0.35f));
    layout.add (std::make_unique<Float> (ParameterID { "fSustain", 1 }, "Filter Sustain", unit(), 0.15f));
    layout.add (std::make_unique<Float> (ParameterID { "fRelease", 1 }, "Filter Release", skewed (0.001f, 5.0f, 0.3f), 0.3f));

    // LFO
    layout.add (std::make_unique<Float> (ParameterID { "lfoRate", 1 },   "LFO Rate", skewed (0.05f, 30.0f, 4.0f), 5.0f));
    layout.add (std::make_unique<Choice> (ParameterID { "lfoWave", 1 }, "LFO Wave",
                                          StringArray { "Triangle", "Square", "Saw Up", "Saw Down", "S&H" }, 0));
    layout.add (std::make_unique<Float> (ParameterID { "lfoPitch", 1 },  "LFO > Pitch", skewed (0.0f, 12.0f, 1.0f), 0.0f));
    layout.add (std::make_unique<Float> (ParameterID { "lfoFilter", 1 }, "LFO > Filter", unit(), 0.0f));

    // Voicing
    layout.add (std::make_unique<Choice> (ParameterID { "mode", 1 }, "Voice Mode", StringArray { "Mono", "Poly" }, 0));
    layout.add (std::make_unique<Float> (ParameterID { "glide", 1 }, "Glide", skewed (0.0f, 2.0f, 0.2f), 0.0f));

    // Output
    layout.add (std::make_unique<Float> (ParameterID { "reverb", 1 }, "Reverb", unit(), 0.0f));
    layout.add (std::make_unique<Float> (ParameterID { "gain", 1 },   "Gain", NormalisableRange<float> (-48.0f, 6.0f), -6.0f));

    return layout;
}

void SimpleSynthProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* v = dynamic_cast<SynthVoice*> (synth.getVoice (i)))
            v->prepare (sampleRate);

    lfoBuffer.assign ((size_t) samplesPerBlock, 0.0f);
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    lastGain = juce::Decibels::decibelsToGain (gainParam->load());
}

bool SimpleSynthProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void SimpleSynthProcessor::renderLfo (int numSamples)
{
    const double inc = lfoRateParam->load() / getSampleRate();
    const int wave = (int) lfoWaveParam->load();

    for (int i = 0; i < numSamples; ++i)
    {
        const auto p = (float) lfoPhase;
        switch (wave)
        {
            case 0:  lfoBuffer[(size_t) i] = 1.0f - 4.0f * std::abs (p - 0.5f); break; // triangle
            case 1:  lfoBuffer[(size_t) i] = p < 0.5f ? 1.0f : -1.0f;           break; // square
            case 2:  lfoBuffer[(size_t) i] = 2.0f * p - 1.0f;                   break; // saw up
            case 3:  lfoBuffer[(size_t) i] = 1.0f - 2.0f * p;                   break; // saw down
            default: lfoBuffer[(size_t) i] = lfoHeld;                           break; // sample & hold
        }

        lfoPhase += inc;
        if (lfoPhase >= 1.0)
        {
            lfoPhase -= 1.0;
            lfoHeld = random.nextFloat() * 2.0f - 1.0f;
        }
    }
}

void SimpleSynthProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    const int numSamples = buffer.getNumSamples();

    const bool mono = modeParam->load() < 0.5f;
    if (mono != synth.mono)
    {
        synth.allNotesOff (0, false);
        synth.mono = mono;
        sharedMod.mono = mono;
    }

    if ((int) lfoBuffer.size() < numSamples)
        lfoBuffer.resize ((size_t) numSamples);
    renderLfo (numSamples);
    sharedMod.lfo = lfoBuffer.data();

    synth.renderNextBlock (buffer, midi, 0, numSamples);

    const float reverbMix = reverbParam->load();
    if (reverbMix > 0.001f)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.55f;
        rp.damping  = 0.45f;
        rp.width    = 1.0f;
        rp.wetLevel = reverbMix * 0.6f;
        rp.dryLevel = 1.0f - reverbMix * 0.4f;
        reverb.setParameters (rp);

        if (buffer.getNumChannels() >= 2)
            reverb.processStereo (buffer.getWritePointer (0), buffer.getWritePointer (1), numSamples);
        else
            reverb.processMono (buffer.getWritePointer (0), numSamples);
    }

    const float gain = juce::Decibels::decibelsToGain (gainParam->load());
    buffer.applyGainRamp (0, numSamples, lastGain, gain);
    lastGain = gain;
}

juce::AudioProcessorEditor* SimpleSynthProcessor::createEditor()
{
    return new SimpleSynthEditor (*this);
}

void SimpleSynthProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void SimpleSynthProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SimpleSynthProcessor();
}
