#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "MoogEnvelope.h"

struct SynthSound : juce::SynthesiserSound
{
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

// Raw parameter pointers shared by all voices (owned by the processor's APVTS).
struct VoiceParams
{
    std::atomic<float>* osc1Wave   = nullptr;
    std::atomic<float>* osc1Oct    = nullptr;
    std::atomic<float>* osc2Wave   = nullptr;
    std::atomic<float>* osc2Oct    = nullptr;
    std::atomic<float>* osc2Semi   = nullptr;
    std::atomic<float>* osc2Fine   = nullptr;
    std::atomic<float>* osc3Wave   = nullptr;
    std::atomic<float>* osc3Oct    = nullptr;
    std::atomic<float>* osc3Semi   = nullptr;
    std::atomic<float>* osc3Fine   = nullptr;
    std::atomic<float>* pulseWidth = nullptr;
    std::atomic<float>* osc1Level  = nullptr;
    std::atomic<float>* osc2Level  = nullptr;
    std::atomic<float>* osc3Level  = nullptr;
    std::atomic<float>* noiseLevel = nullptr;
    std::atomic<float>* cutoff     = nullptr;
    std::atomic<float>* resonance  = nullptr;
    std::atomic<float>* drive      = nullptr;
    std::atomic<float>* envAmount  = nullptr;
    std::atomic<float>* keyTrack   = nullptr;
    std::atomic<float>* attack     = nullptr;
    std::atomic<float>* decay      = nullptr;
    std::atomic<float>* sustain    = nullptr;
    std::atomic<float>* release    = nullptr;
    std::atomic<float>* filterEnvMode = nullptr;  // 0 = linked to amp envelope, 1 = separate
    std::atomic<float>* fAttack    = nullptr;
    std::atomic<float>* fDecay     = nullptr;
    std::atomic<float>* fSustain   = nullptr;
    std::atomic<float>* fRelease   = nullptr;
    std::atomic<float>* lfoPitch   = nullptr;
    std::atomic<float>* lfoFilter  = nullptr;
    std::atomic<float>* glide      = nullptr;
};

// Per-block state the processor fills in before the voices render.
struct SharedMod
{
    const float* lfo = nullptr; // one LFO value (-1..1) per sample of the current block
    bool mono = true;
};

// 4-pole Moog-style ladder low-pass: four zero-delay-feedback one-pole stages
// with resonance feedback and tanh saturation at the input.
class MoogLadder
{
public:
    void setSampleRate (double sr) { sampleRate = sr; reset(); }
    void reset() { std::fill (std::begin (s), std::end (s), 0.0f); }

    // k: feedback amount (~4 self-oscillates), drive: input gain into the saturator.
    float process (float x, float cutoffHz, float k, float drive)
    {
        const float g = (float) std::tan (juce::MathConstants<double>::pi * cutoffHz / sampleRate);
        const float G = g / (1.0f + g);
        const float oneMinusG = 1.0f - G;

        // Solve the feedback loop linearly to estimate the output, then saturate the input.
        const float G2 = G * G, G3 = G2 * G, G4 = G3 * G;
        const float sigma = G3 * s[0] * oneMinusG + G2 * s[1] * oneMinusG
                          + G  * s[2] * oneMinusG +      s[3] * oneMinusG;
        const float comp = 1.0f + 0.5f * k; // give back some of the bass that resonance eats
        const float yEst = (G4 * x * comp + sigma) / (1.0f + k * G4);

        float in = std::tanh (drive * (x * comp - k * yEst)) / std::pow (drive, 0.7f);

        for (auto& state : s)
        {
            const float v = (in - state) * G;
            const float y = v + state;
            state = y + v;
            in = y;
        }

        return in;
    }

private:
    double sampleRate = 44100.0;
    float s[4] {};
};

class SynthVoice : public juce::SynthesiserVoice
{
public:
    SynthVoice (const VoiceParams& p, const SharedMod& m) : params (p), mod (m) {}

    void prepare (double sampleRate)
    {
        ampEnv.setSampleRate (sampleRate);
        filterEnv.setSampleRate (sampleRate);
        filter.setSampleRate (sampleRate);
    }

    bool canPlaySound (juce::SynthesiserSound* s) override
    {
        return dynamic_cast<SynthSound*> (s) != nullptr;
    }

    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel) override
    {
        const bool glideFromLast = mod.mono && hasPlayed && params.glide->load() > 0.0f;
        targetNote = (float) midiNote;
        if (! glideFromLast)
            currentNote = targetNote;

        pitchWheelMoved (pitchWheel);
        level = 0.6f + 0.4f * velocity;
        hasPlayed = true;
        filter.reset();
        updateEnvelope();
        ampEnv.noteOn();
        filterEnv.noteOn();
    }

    // Mono mode: change pitch while keeping the voice going. Legato notes don't
    // retrigger the envelope; a new note during the release tail does.
    void monoNoteOn (int midiNote, float velocity, bool legato)
    {
        targetNote = (float) midiNote;
        if (params.glide->load() <= 0.0f)
            currentNote = targetNote;

        if (! legato)
        {
            level = 0.6f + 0.4f * velocity;
            updateEnvelope();
            ampEnv.noteOn();
            filterEnv.noteOn();
        }
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff)
        {
            ampEnv.noteOff();
            filterEnv.noteOff();
        }
        else
        {
            ampEnv.reset();
            filterEnv.reset();
            clearCurrentNote();
        }
    }

    void pitchWheelMoved (int value) override
    {
        bendSemitones = 2.0f * (float) (value - 8192) / 8192.0f;
    }

    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int numSamples) override
    {
        if (! isVoiceActive())
            return;

        updateEnvelope();

        const double sr = getSampleRate();
        const int wave1 = (int) params.osc1Wave->load();
        const int wave2 = (int) params.osc2Wave->load();
        const int wave3 = (int) params.osc3Wave->load();
        const double pw = params.pulseWidth->load();
        const float ratio1 = std::exp2 ((params.osc1Oct->load() - 2.0f));
        const float ratio2 = std::exp2 ((params.osc2Oct->load() - 2.0f)
                                        + (params.osc2Semi->load() + params.osc2Fine->load() / 100.0f) / 12.0f);
        const float ratio3 = std::exp2 ((params.osc3Oct->load() - 2.0f)
                                        + (params.osc3Semi->load() + params.osc3Fine->load() / 100.0f) / 12.0f);
        const float lvl1 = params.osc1Level->load();
        const float lvl2 = params.osc2Level->load();
        const float lvl3 = params.osc3Level->load();
        const float lvlNoise = params.noiseLevel->load();

        const float cutoff = params.cutoff->load();
        const float k = params.resonance->load() * 4.3f;
        const float drive = 1.0f + 9.0f * juce::square (params.drive->load());
        const float envAmount = params.envAmount->load() * 7.0f;  // octaves
        const float keyTrack = params.keyTrack->load();
        const bool separateFilterEnv = params.filterEnvMode->load() >= 0.5f;
        const float lfoPitch = params.lfoPitch->load();            // semitones
        const float lfoFilter = params.lfoFilter->load() * 4.0f;   // octaves
        const float maxCutoff = (float) sr * 0.45f;

        const float glideTime = params.glide->load();
        const float glideCoef = glideTime > 0.0f ? 1.0f - std::exp (-1.0f / (glideTime * 0.25f * (float) sr)) : 1.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            currentNote += (targetNote - currentNote) * glideCoef;

            const float lfo = mod.lfo != nullptr ? mod.lfo[start + i] : 0.0f;
            const float pitch = currentNote + bendSemitones + lfo * lfoPitch;
            const double baseInc = 440.0 * std::exp2 ((pitch - 69.0f) / 12.0f) / sr;
            const double inc1 = baseInc * ratio1;
            const double inc2 = baseInc * ratio2;
            const double inc3 = baseInc * ratio3;

            const float mix = 0.5f * (lvl1 * oscillator (wave1, phase1, inc1, pw)
                                    + lvl2 * oscillator (wave2, phase2, inc2, pw)
                                    + lvl3 * oscillator (wave3, phase3, inc3, pw)
                                    + lvlNoise * (random.nextFloat() * 2.0f - 1.0f));

            const float env = ampEnv.getNextSample();
            const float fenv = separateFilterEnv ? filterEnv.getNextSample() : env;
            const float octaves = envAmount * fenv + lfoFilter * lfo + keyTrack * (currentNote - 60.0f) / 12.0f;
            const float fc = juce::jlimit (20.0f, maxCutoff, cutoff * std::exp2 (octaves));

            const float s = filter.process (mix, fc, k, drive) * env * level;

            for (int ch = 0; ch < out.getNumChannels(); ++ch)
                out.addSample (ch, start + i, s);

            phase1 += inc1; if (phase1 >= 1.0) phase1 -= 1.0;
            phase2 += inc2; if (phase2 >= 1.0) phase2 -= 1.0;
            phase3 += inc3; if (phase3 >= 1.0) phase3 -= 1.0;

            if (! ampEnv.isActive())
            {
                clearCurrentNote();
                break;
            }
        }
    }

private:
    // PolyBLEP correction to reduce aliasing on hard edges.
    static float polyBlep (double t, double dt)
    {
        if (t < dt)       { t /= dt;             return (float) (t + t - t * t - 1.0); }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt;  return (float) (t * t + t + t + 1.0); }
        return 0.0f;
    }

    static float pulse (double t, double dt, double width)
    {
        float v = t < width ? 1.0f : -1.0f;
        v += polyBlep (t, dt);
        v -= polyBlep (std::fmod (t + 1.0 - width, 1.0), dt);
        return v - (float) (2.0 * width - 1.0); // remove DC offset of narrow pulses
    }

    static float oscillator (int wave, double t, double dt, double pw)
    {
        switch (wave)
        {
            case 0:  return (float) (4.0 * std::abs (t - 0.5) - 1.0);       // triangle
            case 1:  return (float) (2.0 * t - 1.0) - polyBlep (t, dt);     // saw
            case 2:  return pulse (t, dt, 0.5);                             // square
            default: return pulse (t, dt, pw);                              // pulse
        }
    }

    void updateEnvelope()
    {
        ampEnv.setParameters (params.attack->load(), params.decay->load(),
                              params.sustain->load(), params.release->load());
        filterEnv.setParameters (params.fAttack->load(), params.fDecay->load(),
                                 params.fSustain->load(), params.fRelease->load());
    }

    const VoiceParams& params;
    const SharedMod& mod;
    MoogEnvelope ampEnv, filterEnv;   // loudness contour + filter contour, like a Minimoog
    MoogLadder filter;
    juce::Random random;
    double phase1 = 0.0, phase2 = 0.0, phase3 = 0.0;
    float currentNote = 60.0f, targetNote = 60.0f;
    float bendSemitones = 0.0f;
    float level = 0.0f;
    bool hasPlayed = false;
};

// Synthesiser that can switch to Moog-style mono mode: one voice, last-note
// priority, legato (no envelope retrigger while a key is still held).
class MonoPolySynth : public juce::Synthesiser
{
public:
    bool mono = true;

    void noteOn (int midiChannel, int midiNote, float velocity) override
    {
        if (! mono)
            return Synthesiser::noteOn (midiChannel, midiNote, velocity);

        const juce::ScopedLock sl (lock);
        heldNotes.removeFirstMatchingValue (midiNote);
        heldNotes.add (midiNote);

        auto* voice = dynamic_cast<SynthVoice*> (getVoice (0));
        if (voice == nullptr)
            return;

        if (voice->isVoiceActive())
            voice->monoNoteOn (midiNote, velocity, heldNotes.size() > 1);
        else
            startVoice (voice, getSound (0).get(), midiChannel, midiNote, velocity);
    }

    void noteOff (int midiChannel, int midiNote, float velocity, bool allowTailOff) override
    {
        if (! mono)
            return Synthesiser::noteOff (midiChannel, midiNote, velocity, allowTailOff);

        const juce::ScopedLock sl (lock);
        heldNotes.removeFirstMatchingValue (midiNote);

        auto* voice = dynamic_cast<SynthVoice*> (getVoice (0));
        if (voice == nullptr || ! voice->isVoiceActive())
            return;

        if (heldNotes.isEmpty())
            voice->stopNote (velocity, allowTailOff);
        else
            voice->monoNoteOn (heldNotes.getLast(), velocity, true); // fall back to the previous held key
    }

    void allNotesOff (int midiChannel, bool allowTailOff) override
    {
        heldNotes.clear();
        Synthesiser::allNotesOff (midiChannel, allowTailOff);
    }

private:
    juce::Array<int> heldNotes;
};
