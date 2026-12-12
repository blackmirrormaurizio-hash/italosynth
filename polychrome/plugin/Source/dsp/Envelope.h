#pragma once
#include <cmath>
#include <algorithm>

namespace poly
{
// A.D.S.R. used by the sections of the Polychrome. Each section board has its
// own envelope; the times come from the panel controls.
//
// The stated time is the time to finish the stage: the level covers 99 % of
// the way to its target in that time, like a capacitor charging.

class Adsr
{
public:
    enum Stage { idle, attack, decay, sustain, release };

    void prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
        updateCoefficients();
        reset();
    }

    void reset() noexcept
    {
        level = 0.0;
        stage = idle;
        gateOpen = false;
    }

    void setTimes (double attackMs, double decayMs, double sustainLevel, double releaseMs) noexcept
    {
        attackTime = std::max (0.5, attackMs);
        decayTime = std::max (2.0, decayMs);
        sustainLevel = std::min (1.0, std::max (0.0, sustainLevel));
        releaseTime = std::max (2.0, releaseMs);
        updateCoefficients();
    }

    void noteOn() noexcept { stage = attack; }

    void setGate (bool on) noexcept
    {
        gateOpen = on;
    }

    double getLevel() const noexcept { return level; }

    bool isIdle() const noexcept { return stage == idle; }

    double step() noexcept
    {
        if (! gateOpen && stage != idle && stage != release)
            stage = release;

        switch (stage)
        {
            case attack:
                level += (1.0 - level) * attackCoeff;
                if (level >= 0.99)
                {
                    level = 1.0;
                    stage = decay;
                }
                break;

            case decay:
                level += (sustainLevel - level) * decayCoeff;
                if (std::fabs (level - sustainLevel) < 0.01 * std::max (0.05, 1.0 - sustainLevel))
                {
                    level = sustainLevel;
                    stage = sustain;
                }
                break;

            case sustain:
                level = sustainLevel;
                break;

            case release:
                level *= releaseCoeff;
                if (level < 1.0e-5)
                {
                    level = 0.0;
                    stage = idle;
                }
                break;

            case idle:
            default:
                level = 0.0;
                break;
        }

        return level;
    }

private:
    void updateCoefficients() noexcept
    {
        constexpr double settle = 4.6;
        attackCoeff = 1.0 - std::exp (-settle / (attackTime * 0.001 * sampleRate));
        decayCoeff = 1.0 - std::exp (-settle / (decayTime * 0.001 * sampleRate));
        releaseCoeff = std::exp (-settle / (releaseTime * 0.001 * sampleRate));
    }

    double sampleRate = 48000.0;
    double attackTime = 20.0;
    double decayTime = 500.0;
    double sustainLevel = 0.7;
    double releaseTime = 300.0;
    double attackCoeff = 0.1;
    double decayCoeff = 0.001;
    double releaseCoeff = 0.99;
    double level = 0.0;
    Stage stage = idle;
    bool gateOpen = false;
};
}
