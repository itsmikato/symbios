#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "SynthVoice.h"

class SimpleSynthProcessor : public juce::AudioProcessor
{
public:
    SimpleSynthProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override    { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void renderLfo (int numSamples);

    static constexpr int numVoices = 8;
    MonoPolySynth synth;
    VoiceParams voiceParams;
    SharedMod sharedMod;

    std::atomic<float>* modeParam    = nullptr;
    std::atomic<float>* lfoRateParam = nullptr;
    std::atomic<float>* lfoWaveParam = nullptr;
    std::atomic<float>* reverbParam  = nullptr;
    std::atomic<float>* gainParam    = nullptr;

    std::vector<float> lfoBuffer;
    double lfoPhase = 0.0;
    float lfoHeld = 0.0f;
    juce::Random random;

    juce::Reverb reverb;
    float lastGain = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleSynthProcessor)
};
