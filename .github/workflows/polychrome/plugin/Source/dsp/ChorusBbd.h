#pragma once
#include <cmath>
#include <vector>
#include <algorithm>
#include "Math.h"
#include "Filters.h"

namespace poly
{
// Chorus of the Polychrome: three BBD lines TDA1022 (PA-1178 DWG 12), one fast,
// one slow, one in the middle, each with its own LFO and its own low-pass
// filter before and after. The BBD cuts the top end and adds a little noise,
// so the model keeps a low-pass inside the delay loop.
//
// The delay is short: the chorus is an ensemble, not an echo.

class ChorusBbd
{
public:
    static constexpr int numLines = 3;

    struct Line
    {
        double baseMs;      // delay with no modulation
        double sweepMs;     // depth of the modulation
        double rateHz;      // LFO rate
        double level;
    };

    // Fast line around 0.9 ms, middle 2.2 ms, slow 3.6 ms.
    static constexpr Line lines[numLines] = {
        { 0.9, 0.35, 5.0, 0.38 },
        { 2.2, 0.80, 0.6, 0.36 },
        { 3.6, 1.30, 0.42, 0.30 }
    };

    void prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
        maxSamples = (int) (0.010 * sampleRate);          // 10 ms per line

        for (int i = 0; i < numLines; ++i)
        {
            buffer[i].assign ((size_t) maxSamples + 2, 0.0f);
            writeIndex[i] = 0;
            phase[i] = (double) i * 0.33;
            preFilter[i].set (Biquad::lowpass, 6000.0, 0.707, 0.0, sampleRate);
            postFilter[i].set (Biquad::lowpass, 5000.0, 0.707, 0.0, sampleRate);
        }

        reset();
    }

    void reset() noexcept
    {
        for (int i = 0; i < numLines; ++i)
        {
            std::fill (buffer[i].begin(), buffer[i].end(), 0.0f);
            writeIndex[i] = 0;
            preFilter[i].reset();
            postFilter[i].reset();
        }
    }

    void setRate (double hz) noexcept { rateScale = clampd (hz, 0.05, 9.0) / 5.0; }
    void setDepth (double d) noexcept { depth = clampd (d, 0.0, 1.0); }
    void setMix (double m) noexcept { mix = clampd (m, 0.0, 1.0); }

    void process (float* bufferIn, int numSamples) noexcept
    {
        if (mix <= 0.0)
            return;

        for (int s = 0; s < numSamples; ++s)
        {
            const double dry = (double) bufferIn[s];
            double wet = 0.0;

            for (int i = 0; i < numLines; ++i)
            {
                const Line& line = lines[i];

                // The LFO moves the clock of the BBD, so the delay moves.
                const double lfo = std::sin (2.0 * kPi * phase[i]);
                const double delayMs = line.baseMs + depth * line.sweepMs * lfo;
                const double delaySamples = clampd (delayMs * 0.001 * sampleRate,
                                                    1.0, (double) maxSamples - 2.0);

                const int write = writeIndex[i];
                buffer[i][(size_t) write] = (float) preFilter[i].process (dry);
                writeIndex[i] = (write + 1) % maxSamples;

                // Fractional read of the delay line.
                double readPos = (double) write - delaySamples;
                while (readPos < 0.0)
                    readPos += (double) maxSamples;

                const int i0 = (int) readPos;
                const double frac = readPos - (double) i0;
                const int i1 = (i0 + 1) % maxSamples;

                const double a = (double) buffer[i][(size_t) i0];
                const double b = (double) buffer[i][(size_t) i1];
                const double tapped = a + (b - a) * frac;

                // The line output goes through its own low-pass, as on the board.
                wet += postFilter[i].process (tapped) * line.level;

                phase[i] += line.rateHz * rateScale / sampleRate;
                if (phase[i] >= 1.0)
                    phase[i] -= 1.0;
            }

            const double out = (1.0 - mix) * dry + mix * wet * 2.0;
            bufferIn[s] = (float) out;
        }
    }

private:
    double sampleRate = 48000.0;
    int maxSamples = 480;
    double rateScale = 1.0;
    double depth = 0.5;
    double mix = 0.5;

    std::vector<float> buffer[numLines];
    int writeIndex[numLines] {};
    double phase[numLines] {};
    Biquad preFilter[numLines];
    Biquad postFilter[numLines];
};
}
