#pragma once
#include <algorithm>
#include "Math.h"
#include "Filters.h"

namespace poly
{
// Five band equalizer of the Siel Orchestra 2: 250, 500, 1k, 2k, 4k Hz,
// about +-12 dB per band. It sits after the animator on that machine.

class Equalizer5
{
public:
    static constexpr int numBands = 5;
    static constexpr double bandHz[numBands] = { 250.0, 500.0, 1000.0, 2000.0, 4000.0 };

    void prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
        update();
        reset();
    }

    void reset() noexcept
    {
        for (int i = 0; i < numBands; ++i)
            band[i].reset();
    }

    void setGain (int index, double db) noexcept
    {
        if (index < 0 || index >= numBands)
            return;

        gainDb[index] = clampd (db, -12.0, 12.0);
        band[index].set (Biquad::peak, bandHz[index], 1.1, gainDb[index], sampleRate);
    }

    void process (float* bufferIn, int numSamples) noexcept
    {
        for (int s = 0; s < numSamples; ++s)
        {
            double x = (double) bufferIn[s];
            for (int i = 0; i < numBands; ++i)
                x = band[i].process (x);
            bufferIn[s] = (float) x;
        }
    }

private:
    void update() noexcept
    {
        for (int i = 0; i < numBands; ++i)
            band[i].set (Biquad::peak, bandHz[i], 1.1, gainDb[i], sampleRate);
    }

    double sampleRate = 48000.0;
    double gainDb[numBands] {};
    Biquad band[numBands];
};
}
