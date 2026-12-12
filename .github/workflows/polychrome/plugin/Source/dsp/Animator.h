#pragma once
#include <cmath>
#include <vector>
#include <algorithm>
#include "Math.h"

namespace poly
{
// Animator of the Siel Orchestra 2: a short analog delay line with a slow LFO,
// so the sound moves without becoming a chorus. Range 0.5 to 20 ms, LFO 0.05
// to 3 Hz, feedback for the metallic edge.

class Animator
{
public:
    void prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
        maxSamples = (int) (0.030 * sampleRate);
        line.assign ((size_t) maxSamples + 2, 0.0f);
        reset();
    }

    void reset() noexcept
    {
        std::fill (line.begin(), line.end(), 0.0f);
        writeIndex = 0;
        phase = 0.0;
        feedbackState = 0.0;
    }

    void setRate (double hz) noexcept { rate = clampd (hz, 0.05, 3.0); }
    void setDepth (double d) noexcept { depth = clampd (d, 0.0, 1.0); }
    void setFeedback (double f) noexcept { feedback = clampd (f, 0.0, 0.85); }
    void setMix (double m) noexcept { mix = clampd (m, 0.0, 1.0); }

    void process (float* bufferIn, int numSamples) noexcept
    {
        if (mix <= 0.0)
            return;

        for (int s = 0; s < numSamples; ++s)
        {
            const double dry = (double) bufferIn[s];

            const double lfo = std::sin (2.0 * kPi * phase);
            const double delayMs = 4.0 + depth * 6.0 * lfo;     // 4 ms +- 6 ms
            const double delaySamples = clampd (delayMs * 0.001 * sampleRate,
                                                1.0, (double) maxSamples - 2.0);

            line[(size_t) writeIndex] = (float) (dry + feedback * feedbackState);
            writeIndex = (writeIndex + 1) % maxSamples;

            double readPos = (double) writeIndex - delaySamples;
            while (readPos < 0.0)
                readPos += (double) maxSamples;

            const int i0 = (int) readPos;
            const double frac = readPos - (double) i0;
            const int i1 = (i0 + 1) % maxSamples;

            const double a = (double) line[(size_t) i0];
            const double b = (double) line[(size_t) i1];
            const double wet = a + (b - a) * frac;
            feedbackState = wet;

            bufferIn[s] = (float) ((1.0 - mix) * dry + mix * wet);

            phase += rate / sampleRate;
            if (phase >= 1.0)
                phase -= 1.0;
        }
    }

private:
    double sampleRate = 48000.0;
    int maxSamples = 1440;
    double rate = 0.5;
    double depth = 0.5;
    double feedback = 0.2;
    double mix = 0.5;
    double phase = 0.0;
    double feedbackState = 0.0;
    int writeIndex = 0;
    std::vector<float> line;
};
}
