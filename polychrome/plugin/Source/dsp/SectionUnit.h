#pragma once
#include <cmath>
#include <algorithm>
#include "Math.h"
#include "Filters.h"
#include "Envelope.h"

namespace poly
{
// One sound section of the Polychrome: filter, A.D.S.R. and V.C.A.
//
// The three sections that are not Percussive share the same shape on the
// boards (PA-1106 DWG 5 and PA-1108 DWG 6): a tone filter, a brilliance
// control, one envelope, one transconductance V.C.A. (LM13600 / CA3080).
//
// This first version uses the same blocks with the voicing of each section.
// The corner frequencies are a first pass from the block diagram; they will be
// tuned against the real machine when we compare the sound.

class SectionUnit
{
public:
    struct Voicing
    {
        double highpassHz;
        double lowpassHz;
        double peakHz;
        double peakDb;
        double attackMs;
        double decayMs;
        double sustain;
        double releaseMs;
    };

    // Ensemble (accordion filter): warm, quick attack, keeps the middle.
    static Voicing ensembleVoicing() noexcept
    {
        return { 120.0, 5200.0, 1800.0, 3.0, 25.0, 500.0, 0.75, 250.0 };
    }

    // Strings: softer top end, slow "strings attack", long tail.
    static Voicing stringsVoicing() noexcept
    {
        return { 100.0, 3200.0, 900.0, 2.0, 350.0, 800.0, 0.85, 400.0 };
    }

    // Vocal chorus: nasal formant, medium attack. The three delays come with
    // the BBD block, so this is the tone and the envelope only.
    static Voicing vocalVoicing() noexcept
    {
        return { 180.0, 4500.0, 700.0, 4.0, 60.0, 400.0, 0.70, 300.0 };
    }

    void prepare (double newSampleRate, Voicing v) noexcept
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
        voicing = v;
        adsr.prepare (sampleRate);
        updateFilters();
        reset();
    }

    void reset() noexcept
    {
        adsr.reset();
        hp.reset();
        lp.reset();
        peak.reset();
        brilliance.reset();
    }

    void setAttack (double ms) noexcept
    {
        voicing.attackMs = std::max (1.0, ms);
        adsr.setTimes (voicing.attackMs, voicing.decayMs, voicing.sustain, voicing.releaseMs);
    }

    void setBrilliance (double db) noexcept
    {
        brillianceDb = clampd (db, -12.0, 12.0);
        brilliance.set (Biquad::highShelf, 2000.0, 0.707, brillianceDb, sampleRate);
    }

    void noteOn() noexcept { adsr.noteOn(); }
    void setGate (bool on) noexcept { adsr.setGate (on); }
    double getEnvelope() const noexcept { return adsr.getLevel(); }

    void process (float* buffer, int numSamples) noexcept
    {
        for (int s = 0; s < numSamples; ++s)
        {
            const double env = adsr.step();
            double x = (double) buffer[s];

            x = lp.process (hp.process (x));
            x = peak.process (x);
            x = brilliance.process (x);

            // V.C.A. of the section board (LM13600 / CA3080). The gain is
            // straight in the control current, so the envelope multiplies the
            // signal. The tanh is only the input stage, which saturates when
            // the sum of the voices is loud.
            x = std::tanh (x * 1.6) / std::tanh (1.6);
            x *= env;
            if (env < 1.0e-5)
                x = 0.0;

            buffer[s] = (float) x;
        }
    }

private:
    void updateFilters() noexcept
    {
        hp.set (Biquad::highpass, voicing.highpassHz, 0.707, 0.0, sampleRate);
        lp.set (Biquad::lowpass, voicing.lowpassHz, 0.707, 0.0, sampleRate);
        peak.set (Biquad::peak, voicing.peakHz, 1.0, voicing.peakDb, sampleRate);
        brilliance.set (Biquad::highShelf, 2000.0, 0.707, brillianceDb, sampleRate);
        adsr.setTimes (voicing.attackMs, voicing.decayMs, voicing.sustain, voicing.releaseMs);
    }

    double sampleRate = 48000.0;
    Voicing voicing = ensembleVoicing();
    double brillianceDb = 0.0;

    Biquad hp, lp, peak, brilliance;
    Adsr adsr;
};
}
