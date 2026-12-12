#pragma once
#include <cmath>
#include <algorithm>
#include "Math.h"

namespace poly
{
// Two phasers, one at a time:
//  - Polychrome (PA-1109 DWG 10): six all-pass stages around LM324, no feedback,
//    gentle sweep, own scanning oscillator.
//  - Small Stone (Issue J, 1977): four all-pass stages with CA3094 OTA, 6.8 nF,
//    COLOR closes a feedback loop that makes the sweep deeper and slower.
//
// The all-pass stage is the same in both: one capacitor, one resistor that the
// LFO changes. The stage is built here as a first order all-pass in the
// digital domain, with the corner from the LFO.

class Phaser
{
public:
    enum Mode { polychrome = 0, smallStone = 1 };

    void prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
        reset();
    }

    void reset() noexcept
    {
        for (int i = 0; i < maxStages; ++i)
            stageState[i] = 0.0;
        feedbackState = 0.0;
        phase = 0.0;
    }

    void setMode (int m) noexcept { mode = (m == smallStone) ? smallStone : polychrome; }
    void setRate (double hz) noexcept { rate = clampd (hz, 0.02, 10.0); }
    void setDepth (double d) noexcept { depth = clampd (d, 0.0, 1.0); }
    void setFeedback (double f) noexcept { feedback = clampd (f, 0.0, 0.9); }
    void setMix (double m) noexcept { mix = clampd (m, 0.0, 1.0); }

    void process (float* bufferIn, int numSamples) noexcept
    {
        if (mix <= 0.0)
            return;

        const int stages = (mode == smallStone) ? 4 : 6;
        const double lowHz = (mode == smallStone) ? 200.0 : 260.0;
        const double highHz = (mode == smallStone) ? 1600.0 : 1500.0;
        const double rateScale = (mode == smallStone) ? 0.55 : 1.0;   // COLOR slows the sweep
        const double fb = (mode == smallStone) ? feedback : feedback * 0.4;

        for (int s = 0; s < numSamples; ++s)
        {
            const double dry = (double) bufferIn[s];

            // Triangle sweep of the scanning oscillator.
            const double tri = 2.0 * std::fabs (2.0 * (phase - std::floor (phase + 0.5))) - 1.0;
            const double center = std::sqrt (lowHz * highHz);
            const double hz = center * std::pow (highHz / lowHz, depth * tri);
            const double corner = clampd (hz, 40.0, 0.45 * sampleRate);

            // First order all-pass coefficient of one RC stage.
            const double t = std::tan (kPi * corner / sampleRate);
            const double a = (t - 1.0) / (t + 1.0);

            double x = dry + fb * feedbackState;

            for (int i = 0; i < stages; ++i)
            {
                const double y = a * x + stageState[i];
                stageState[i] = x - a * y;
                x = y;
            }

            feedbackState = x;

            bufferIn[s] = (float) ((1.0 - mix) * dry + mix * x);

            phase += rate * rateScale / sampleRate;
            if (phase >= 1.0)
                phase -= 1.0;
        }
    }

private:
    static constexpr int maxStages = 6;

    double sampleRate = 48000.0;
    int mode = polychrome;
    double rate = 0.4;
    double depth = 1.0;
    double feedback = 0.0;
    double mix = 0.5;
    double phase = 0.0;
    double stageState[maxStages] {};
    double feedbackState = 0.0;
};
}
