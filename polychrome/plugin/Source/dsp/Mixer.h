#pragma once
#include <cmath>
#include <algorithm>

namespace poly
{
// Summing mixer of the Polychrome (PA-1110, DWG 3, output stage).
//
// On the machine the voices meet on fixed resistors: the level grows with the
// number of keys and, with a big chord, it can clip. In the plugin this does
// not work: one note at the same gain as ten notes is far too loud, and ten
// notes overflow.
//
// Here the mixer keeps the total level almost constant:
//
//     gain = peakTarget / N^0.9      N = keys held
//
// One note reaches peakTarget. Ten notes reach about the same level: the sum
// is at most 1.26 x peakTarget when all square waves line up, and much less in
// normal play. The gain moves over 30 ms, so a chord change does not click.
//
// A soft knee at kneeLevel catches the rare moment when many square waves are
// in phase. Below the knee the signal is untouched, so one note stays exactly
// as the divider chain made it.

class Mixer
{
public:
    static constexpr double peakTarget = 0.7;
    static constexpr double voiceExponent = 0.9;
    static constexpr double kneeLevel = 0.9;

    void prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
        smoothing = 1.0 - std::exp (-1.0 / (0.030 * sampleRate));   // 30 ms
        reset();
    }

    void reset() noexcept
    {
        gain = targetGain;
    }

    void setNumVoices (int voices) noexcept
    {
        const int n = voices < 1 ? 1 : voices;
        targetGain = peakTarget / std::pow ((double) n, voiceExponent);
    }

    double getGain() const noexcept { return gain; }

    void process (float* buffer, int numSamples) noexcept
    {
        for (int s = 0; s < numSamples; ++s)
        {
            gain += (targetGain - gain) * smoothing;
            buffer[s] = (float) softKnee ((double) buffer[s] * gain);
        }
    }

    // Below the knee the signal is unchanged. Above it the curve bends and
    // never goes over 1.0.
    static double softKnee (double v) noexcept
    {
        const double a = std::fabs (v);
        if (a <= kneeLevel)
            return v;

        const double range = 1.0 - kneeLevel;
        const double shaped = kneeLevel + range * std::tanh ((a - kneeLevel) / range);
        return v < 0.0 ? -shaped : shaped;
    }

private:
    double sampleRate = 48000.0;
    double smoothing = 0.001;
    double gain = peakTarget;
    double targetGain = peakTarget;
};
}
