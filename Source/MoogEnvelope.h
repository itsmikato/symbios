#pragma once

#include <cmath>

// Analog-style ADSR. Every stage is an exponential (RC) curve, like a capacitor
// charging and discharging: fast at first, then easing into the target.
//
// Each sample the level moves a fixed fraction of the remaining distance:
//     level = base + level * coef
// The attack aims past 1.0 (a "target ratio" overshoot) and stops at 1.0, so it
// rises quickly instead of crawling over the last few percent - like a real Moog.
class MoogEnvelope
{
public:
    void setSampleRate (double sr) { sampleRate = sr; recalc(); }

    // Times in seconds, sustain 0..1.
    void setParameters (float attack, float decay, float sustain, float release)
    {
        attackTime = attack; decayTime = decay; sustainLevel = sustain; releaseTime = release;
        recalc();
    }

    // Retrigger from wherever the level is now (no click if the note was still sounding).
    void noteOn()  { stage = Stage::attack; }
    void noteOff() { if (stage != Stage::idle) stage = Stage::release; }
    void reset()   { level = 0.0f; stage = Stage::idle; }
    bool isActive() const { return stage != Stage::idle; }

    float getNextSample()
    {
        switch (stage)
        {
            case Stage::attack:
                level = attackBase + level * attackCoef;
                if (level >= 1.0f) { level = 1.0f; stage = Stage::decay; }
                break;

            case Stage::decay:
                level = decayBase + level * decayCoef;
                if (level <= sustainLevel + 1.0e-4f) { level = sustainLevel; stage = Stage::sustain; }
                break;

            case Stage::sustain:
                level += (sustainLevel - level) * 0.001f;   // follow sustain-knob moves smoothly
                break;

            case Stage::release:
                level = releaseBase + level * releaseCoef;
                if (level <= 1.0e-5f) { level = 0.0f; stage = Stage::idle; }
                break;

            case Stage::idle:
                break;
        }
        return level;
    }

private:
    enum class Stage { idle, attack, decay, sustain, release };

    // How far past the target the curve aims. Small ratio = strongly curved,
    // large ratio = closer to a straight line.
    static constexpr float attackRatio = 0.3f;
    static constexpr float decayReleaseRatio = 1.0e-4f;

    static float coefFor (double seconds, double sr, float ratio)
    {
        const double samples = seconds * sr;
        if (samples <= 0.0)
            return 0.0f;
        return (float) std::exp (-std::log ((1.0 + ratio) / ratio) / samples);
    }

    void recalc()
    {
        attackCoef  = coefFor (attackTime,  sampleRate, attackRatio);
        attackBase  = (1.0f + attackRatio) * (1.0f - attackCoef);

        decayCoef   = coefFor (decayTime,   sampleRate, decayReleaseRatio);
        decayBase   = (sustainLevel - decayReleaseRatio) * (1.0f - decayCoef);

        releaseCoef = coefFor (releaseTime, sampleRate, decayReleaseRatio);
        releaseBase = -decayReleaseRatio * (1.0f - releaseCoef);
    }

    double sampleRate = 44100.0;
    float attackTime = 0.01f, decayTime = 0.3f, sustainLevel = 0.7f, releaseTime = 0.3f;
    float attackCoef = 0, attackBase = 0, decayCoef = 0, decayBase = 0, releaseCoef = 0, releaseBase = 0;
    float level = 0.0f;
    Stage stage = Stage::idle;
};
