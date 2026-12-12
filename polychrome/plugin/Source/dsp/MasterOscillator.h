#pragma once
#include <cmath>
#include <cstdint>
#include "Math.h"

namespace poly
{
// Master oscillator of the Polychrome (PA-1110, DWG 3).
//
// In the machine this is a discrete oscillator (FET + Schmitt inverter) locked
// by a 4046 PLL. It runs far above audio rate and feeds the divider counters.
// Here the clock is not generated sample by sample: the divider chain asks for
// its frequency and derives every note from it, exactly like the counters do.
//
// Controls found on the board:
//   - TUNING, trimmer R43
//   - PITCH BEND, lever on the left of the keyboard
//   - PEDAL VIBRATO MODULATOR, CA3080 driven by the swell pedal socket
//   - slow thermal drift (the machine is never perfectly steady)

class MasterOscillator
{
public:
    // Chosen so that the 12 fixed divider ratios land within a few cents of
    // equal temperament (see DividerChain). The real circuit value is not
    // readable from the scanned board; this one matches its behaviour.
    static constexpr double defaultClockHz = 1000000.0;

    void prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
        reset();
    }

    void reset() noexcept
    {
        driftCents = 0.0;
        driftTarget = 0.0;
        driftTimer = 0.0;
        driftPhase = 0.0;
        vibratoPhase = 0.0;
        rngState = 0x1234567u;
    }

    void setClockHz (double hz) noexcept
    {
        baseClockHz = hz > 100.0 ? hz : 100.0;
    }

    double getClockHz() const noexcept { return baseClockHz; }

    // TUNING trimmer, in cents.
    void setTuningCents (double cents) noexcept { tuningCents = clampd (cents, -100.0, 100.0); }

    // Pitch bend lever: -1 .. +1.
    void setPitchBend (double normalised) noexcept { bend = clampd (normalised, -1.0, 1.0); }
    void setPitchBendRangeCents (double cents) noexcept { bendRangeCents = clampd (cents, 0.0, 1200.0); }

    // Vibrato of the machine (pedal modulator and internal LFO).
    void setVibrato (double rateHz, double depthCents) noexcept
    {
        vibratoHz = clampd (rateHz, 0.05, 12.0);
        vibratoDepthCents = clampd (depthCents, 0.0, 100.0);
    }

    // Slow drift of the analog oscillator. 0 disables it.
    void setDriftCents (double cents) noexcept { driftAmount = clampd (cents, 0.0, 20.0); }

    // Current clock frequency, including tuning, bend, vibrato and drift.
    // Advances the modulation phases by one sample.
    double nextClockHz() noexcept
    {
        const double dt = 1.0 / sampleRate;

        vibratoPhase += vibratoHz * dt;
        if (vibratoPhase >= 1.0)
            vibratoPhase -= 1.0;

        driftPhase += 0.37 * dt;
        if (driftPhase >= 1.0)
            driftPhase -= 1.0;

        driftTimer += dt;
        if (driftTimer >= 0.25)
        {
            driftTimer = 0.0;
            rngState = rngState * 1664525u + 1013904223u;
            const double r = (double) ((rngState >> 8) & 0xFFFF) / 32767.5 - 1.0;
            driftTarget = driftAmount * r;
        }

        driftCents += (driftTarget - driftCents) * 0.0002;

        double cents = tuningCents + bend * bendRangeCents + driftCents;
        if (vibratoDepthCents > 0.0)
            cents += vibratoDepthCents * std::sin (2.0 * kPi * vibratoPhase);

        return baseClockHz * centsToRatio (cents);
    }

private:
    double sampleRate = 48000.0;
    double baseClockHz = defaultClockHz;
    double tuningCents = 0.0;
    double bend = 0.0;
    double bendRangeCents = 100.0;
    double vibratoHz = 5.0;
    double vibratoDepthCents = 0.0;
    double vibratoPhase = 0.0;
    double driftAmount = 0.0;
    double driftCents = 0.0;
    double driftTarget = 0.0;
    double driftTimer = 0.0;
    double driftPhase = 0.0;
    std::uint32_t rngState = 0x1234567u;
};
}
