#pragma once
#include <array>
#include <cmath>
#include "Math.h"
#include "MasterOscillator.h"
#include "KeyGate.h"

namespace poly
{
// Tone generator and divider chain of the Polychrome (PA-1110, DWG 3).
//
// The master clock feeds 12 fixed counter ratios. They produce the top octave
// F1..F12 (C7..B7 on the keyboard). Each key then takes that square wave and
// divides it by 2, one flip-flop per octave, down to its own octave.
//
// A division by 2 of a 50 % square gives the same wave with half the
// frequency. The counters of the machine are continuous, so the model keeps
// one continuous counter per top octave tone, wrapped every 32 cycles: that
// covers the five divider stages down to the lowest key without losing the
// phase between octaves. A key takes the wave of its own stage, exactly like
// a chain of 4013 flip-flops.
//
// The divider ratios are fixed by the hardware: changing the tuning trimmer
// moves all pitches together and keeps the little tuning unevenness of the
// machine. That unevenness (a few cents) is part of the sound; it is kept.
//
// The gate of each key is the TDA1008 (see KeyGate.h): the tone is always
// running, the key only opens a switch with a hard edge.

class DividerChain
{
public:
    static constexpr int numTones = 12;    // top octave, C7..B7
    static constexpr int numKeys = 61;     // C2..C7, like the keyboard
    static constexpr int lowestMidiNote = 36;   // C2
    static constexpr int topMidiNote = 96;      // C7

    void prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
        computeFixedDivisors();
        gate.prepare (sampleRate);
        reset();
    }

    void reset() noexcept
    {
        counter.fill (0.0);
        gate.reset();
    }

    // Gate timing of the TDA1008 control capacitor.
    void setGateTimes (double attackMs, double releaseMs) noexcept
    {
        gate.setTimes (attackMs, releaseMs);
    }

    // DOUBLE OCTAVE CONTROL IN SPLIT (DWG 3): adds the tone one octave up.
    // The top octave keys have no higher divider, so they stay unchanged,
    // as on the machine.
    void setDoubleOctave (bool on) noexcept { doubleOctave = on; }

    void setKeyOn (int key, bool on) noexcept { gate.setKeyOn (key, on); }

    // Keeps the tone gates open while a section envelope still runs.
    void setGateHold (bool on) noexcept { gate.setHold (on); }

    void allNotesOff() noexcept { gate.allNotesOff(); }

    bool isKeyHeld (int key) const noexcept { return gate.isHeld (key); }

    // Number of keys held now. The mixer uses it for its level.
    int getNumHeldKeys() const noexcept { return gate.numHeld(); }

    // Frequency of a top octave tone, using fixed hardware ratios.
    double toneFrequency (int tone) const noexcept
    {
        return referenceClockHz / (double) divisors[(size_t) clampTone (tone)];
    }

    // Frequency of a key at the reference clock (before tuning).
    double keyFrequency (int key) const noexcept
    {
        const int tone = clampTone (keyPitchClass (key));
        return referenceClockHz / ((double) divisors[(size_t) tone] * (double) octaveFactor (key));
    }

    // Frequency of a key with the clock currently asked to the master.
    double keyFrequencyNow (int key, double clockHz) const noexcept
    {
        const int tone = clampTone (keyPitchClass (key));
        return clockHz / ((double) divisors[(size_t) tone] * (double) octaveFactor (key));
    }

    static int keyPitchClass (int key) noexcept { return ((key % 12) + 12) % 12; }

    // 0 = top octave (C7..B7), 5 = lowest octave (C2..B2).
    // A key takes the tone of its own pitch class from the top octave and
    // divides it once per octave, so F5 comes from F7 with two stages.
    static int keyOctaveShift (int key) noexcept
    {
        const int midi = lowestMidiNote + key;
        const int pc = ((key % 12) + 12) % 12;
        const int shift = (topMidiNote + pc - midi) / 12;
        return shift < 0 ? 0 : (shift > 5 ? 5 : shift);
    }

    static int midiToKey (int midiNote) noexcept
    {
        const int key = midiNote - lowestMidiNote;
        return (key < 0 || key >= numKeys) ? -1 : key;
    }

    // Add the divider output of all held keys to a mono buffer.
    // Each key is multiplied by its gate level.
    void addToBuffer (float* out, int numSamples, MasterOscillator& master) noexcept
    {
        const double fs = sampleRate;

        double toneInc[numTones];

        for (int s = 0; s < numSamples; ++s)
        {
            const double clockHz = master.nextClockHz();

            for (int t = 0; t < numTones; ++t)
                toneInc[t] = clockHz / ((double) divisors[(size_t) t] * fs);

            gate.advance();

            double sum = 0.0;
            {
                for (int k = 0; k < numKeys; ++k)
                {
                    const double gateLevel = gate.getLevel (k);
                    if (gateLevel <= 0.0)
                        continue;

                    const int tone = keyPitchClass (k);
                    const int shift = keyOctaveShift (k);

                    // Phase of this divider stage: the counter divided by 2^shift.
                    double phase = counter[(size_t) tone] * std::ldexp (1.0, -shift);
                    phase -= std::floor (phase);

                    const double dt = toneInc[tone] * std::ldexp (1.0, -shift);

                    double v = squareBlep (phase, dt);

                    if (doubleOctave && shift > 0)
                    {
                        const double scale2 = std::ldexp (1.0, -(shift - 1));
                        double phase2 = counter[(size_t) tone] * scale2;
                        phase2 -= std::floor (phase2);
                        v += squareBlep (phase2, toneInc[tone] * scale2);
                        v *= 0.5;
                    }

                    sum += gateLevel * v;
                }
            }

            for (int t = 0; t < numTones; ++t)
            {
                counter[(size_t) t] += toneInc[t];
                if (counter[(size_t) t] >= (double) counterRange)
                    counter[(size_t) t] -= (double) counterRange;
            }

            out[s] += (float) (sum * keyGain);
        }
    }

    // Input gain of the summing bus. One wave is +/-1.0, as from the divider.
    // The loudness of the bus is set by the Mixer stage after it, so that one
    // note and ten notes stay in range.
    static constexpr double keyGain = 1.0;

private:
    static int clampTone (int t) noexcept { return t < 0 ? 0 : (t > 11 ? 11 : t); }

    // Number of divider stages between the top octave and this key: 2^shift.
    static int octaveFactor (int key) noexcept { return 1 << keyOctaveShift (key); }

    void computeFixedDivisors() noexcept
    {
        for (int t = 0; t < numTones; ++t)
        {
            const double f = midiNoteToHz ((double) (topMidiNote + t));
            const long long d = (long long) std::llround (referenceClockHz / f);
            divisors[(size_t) t] = (int) (d < 1 ? 1 : d);
        }
    }

    double sampleRate = 48000.0;
    bool doubleOctave = false;

    std::array<int, numTones> divisors {};
    std::array<double, numTones> counter {};   // continuous, wrapped at counterRange
    KeyGate gate;

    // 32 top octave cycles: enough for five divider stages (32 = 2^5).
    static constexpr int counterRange = 32;

    // Clock the divider ratios were computed from. Hardware fixed.
    static constexpr double referenceClockHz = MasterOscillator::defaultClockHz;
};
}
