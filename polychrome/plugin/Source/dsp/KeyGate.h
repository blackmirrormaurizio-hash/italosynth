#pragma once
#include <array>
#include <cmath>
#include <algorithm>

namespace poly
{
// Gate and envelope of the TDA1008 (Polychrome PA-1110, DWG 3).
//
// How the machine works: the key does not start an oscillator. The key tells
// the TDA1008 to open a CMOS switch on a tone that the dividers already make.
// So the note starts with a hard edge: no soft fade-in, no oscillator start
// transient. That edge is the "hard attack" of the chorus.
//
// The switch is not an instant gate: a small control capacitor charges and
// discharges, so the level rises in about one millisecond and falls in a few
// tens of milliseconds. A gate without any ramp would click.
//
// Each key has its own gate. The sections get their own switches one level up,
// in the processor, where the section filters live.

class KeyGate
{
public:
    static constexpr int numKeys = 61;

    void prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
        updateCoefficients();
        reset();
    }

    void reset() noexcept
    {
        level.fill (0.0);
        held.fill (false);
        hold = false;
    }

    // Attack and release of the control capacitor, in milliseconds.
    void setTimes (double attackMs, double releaseMs) noexcept
    {
        attackTime = std::max (0.05, attackMs);
        releaseTime = std::max (1.0, releaseMs);
        updateCoefficients();
    }

    double getAttackMs() const noexcept { return attackTime; }
    double getReleaseMs() const noexcept { return releaseTime; }

    void setKeyOn (int key, bool on) noexcept
    {
        if (key < 0 || key >= numKeys)
            return;

        // A new note starts from the level the gate has now: no click, and the
        // edge is as hard as the capacitor allows.
        held[(size_t) key] = on;
    }

    void allNotesOff() noexcept { held.fill (false); }

    // Keeps the gates open while a section envelope is still running. Without
    // this the tone would stop before the A.D.S.R. release, and the release
    // control of the panel would do nothing.
    void setHold (bool on) noexcept { hold = on; }

    bool isHeld (int key) const noexcept
    {
        return key >= 0 && key < numKeys && held[(size_t) key];
    }

    int numHeld() const noexcept
    {
        int n = 0;
        for (bool h : held)
            n += h ? 1 : 0;
        return n;
    }

    // One sample step. Call once per sample, before reading the levels.
    void advance() noexcept
    {
        for (int k = 0; k < numKeys; ++k)
        {
            const size_t i = (size_t) k;
            if (held[i] || (hold && level[i] > 0.0))
            {
                level[i] += (1.0 - level[i]) * attackCoeff;
                if (level[i] > 1.0)
                    level[i] = 1.0;
            }
            else
            {
                level[i] *= releaseCoeff;
                if (level[i] < 1.0e-6)
                    level[i] = 0.0;
            }
        }
    }

    double getLevel (int key) const noexcept
    {
        return (key < 0 || key >= numKeys) ? 0.0 : level[(size_t) key];
    }

private:
    void updateCoefficients() noexcept
    {
        // The time constant is a third of the stated time: the level reaches
        // about 95 % after that time.
        const double tauA = attackTime * 0.001 / 3.0;
        const double tauR = releaseTime * 0.001 / 3.0;
        attackCoeff = 1.0 - std::exp (-1.0 / (tauA * sampleRate));
        releaseCoeff = std::exp (-1.0 / (tauR * sampleRate));
    }

    double sampleRate = 48000.0;
    double attackTime = 1.5;
    double releaseTime = 30.0;
    double attackCoeff = 0.5;
    double releaseCoeff = 0.99;
    bool hold = false;

    std::array<double, numKeys> level {};
    std::array<bool, numKeys> held {};
};
}
