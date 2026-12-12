#pragma once
#include <cmath>
#include <algorithm>
#include "Math.h"
#include "Filters.h"

namespace poly
{
// Percussive section of the Polychrome, from PA-1106 DWG 7 (page 8 of the
// service manual).
//
// The board holds four fixed voice filters, one V.C.A. (LM13700), one
// A.D.S.R. and a tremolo modulator (CA3080). The player picks the voice with
// the tabs; the level always passes through the same V.C.A., so every
// percussive voice has the same envelope.
//
// Voice filters, with the component values read from the drawing:
//
//  piano      two paths in parallel. Path 1: 220k (R125) with 5600p (C43);
//             path 2: 160k (R124) with 1500p (C42). First order each, summed.
//             Corners: 129 Hz and 663 Hz. Gives the soft, round piano.
//  honky tonk same filter, plus a small peak near 1 kHz. The drawing shows the
//             same board with a switch; the peak is the octave of the drifter
//             tone of the tab. (Assumption, to check by ear.)
//  harpsichord 2 poles: 2 x 2200p (C37, C38) and 39k (R109, R111), feedback
//             33k (R112). High pass at 1857 Hz. Thin, bright.
//  clar. guitar 2 poles: 2 x 1000p (C13, C14) and 8k2 (R41, R42). High pass.
//             The manual print is small: 1000p gives 19.4 kHz, which would do
//             nothing, so the caps are most likely 10 nF. That gives 1.94 kHz,
//             which matches the bright guitar tab. Kept as 1.94 kHz.
//  clavichord 22n (C17) with 15k (R49): 482 Hz. Then 2 x 10n (C15, C16) with
//             220k (R47): 145 Hz. Both high pass. Hard and thin attack.
//
// V.C.A.: the LM13700 is a transconductance amplifier. Its gain follows the
// envelope current, and it saturates softly, so the model uses a tanh curve.
//
// A.D.S.R.: timings from the timing parts: attack 10k pot (VR3) with 22k and
// 18k, decay 680k (R32), release 2M2 (R16) with the 2.2 uF capacitor (C3).
// The panel sets the four times; the ranges below match those parts.

class PercussiveSection
{
public:
    enum Voice { piano = 0, honkyTonk, harpsichord, clarinetGuitar, clavichord, numVoices };

    void prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
        updateEnvelopeCoefficients();
        updateFilters();
        reset();
    }

    void reset() noexcept
    {
        lp1.reset();
        lp2.reset();
        dcBlock.reset();
        hpA.reset();
        hpB.reset();
        peak.reset();
        emphasis.reset();
        brilliance.reset();
        envelope = 0.0;
        stage = releaseStage;
        tremoloPhase = 0.0;
    }

    void setVoice (int v) noexcept
    {
        voice = v < 0 ? 0 : (v >= (int) numVoices ? (int) numVoices - 1 : v);
        updateFilters();
    }

    // EMPHASIS switch (PA-1192): adds about 6 dB above 3.5 kHz.
    void setEmphasis (bool on) noexcept { emphasisOn = on; allocateEmphasis(); }

    // BRILLIANCE pot (PA-1192, 10k LIN): tilt of the top end, -12..+12 dB.
    void setBrilliance (double db) noexcept
    {
        brillianceDb = clampd (db, -12.0, 12.0);
        allocateBrilliance();
    }

    // A.D.S.R. in milliseconds and sustain 0..1.
    void setEnvelope (double attackMs, double decayMs, double sustainLevel, double releaseMs) noexcept
    {
        attackTime = std::max (1.0, attackMs);
        decayTime = std::max (2.0, decayMs);
        sustain = clampd (sustainLevel, 0.0, 1.0);
        releaseTime = std::max (2.0, releaseMs);
        updateEnvelopeCoefficients();
    }

    void setTremolo (double rateHz, double depth) noexcept
    {
        tremoloRate = clampd (rateHz, 0.05, 20.0);
        tremoloDepth = clampd (depth, 0.0, 1.0);
    }

    // A new key press starts the envelope again.
    void noteOn() noexcept { stage = attackStage; }

    void setGate (bool held) noexcept { gate = held; }

    double getEnvelope() const noexcept { return envelope; }

    void process (float* buffer, int numSamples) noexcept
    {
        const double tremoloInc = tremoloRate / sampleRate;

        for (int s = 0; s < numSamples; ++s)
        {
            stepEnvelope();

            double x = (double) buffer[s];

            // --- voice filter, from the board ---------------------------
            switch (voice)
            {
                case piano:
                case honkyTonk:
                {
                    const double a = lp1.lowpass (x) * 0.62;
                    const double b = lp2.lowpass (x) * 0.38;
                    x = dcBlock.highpass (a + b);

                    if (voice == honkyTonk)
                        x = peak.process (x);
                    break;
                }

                case harpsichord:
                case clarinetGuitar:
                case clavichord:
                    x = hpB.process (hpA.process (x));
                    break;

                default:
                    break;
            }

            if (emphasisOn)
                x = emphasis.process (x);

            x = brilliance.process (x);

            // --- V.C.A. of the LM13700 ---------------------------------
            // The gain follows the control current, so the envelope multiplies
            // the signal. The tanh is the input stage only: it saturates when
            // the chord is loud.
            x = std::tanh (x * 1.6) / std::tanh (1.6);
            x *= envelope;
            if (envelope < 1.0e-5)
                x = 0.0;

            // --- tremolo, CA3080 ---------------------------------------
            if (tremoloDepth > 0.0)
            {
                const double lfo = 0.5 + 0.5 * std::sin (2.0 * kPi * tremoloPhase);
                x *= 1.0 - tremoloDepth * lfo;
                tremoloPhase += tremoloInc;
                if (tremoloPhase >= 1.0)
                    tremoloPhase -= 1.0;
            }

            buffer[s] = (float) x;
        }
    }

private:
    enum Stage { idle, attackStage, decayStage, sustainStage, releaseStage };

    void stepEnvelope() noexcept
    {
        if (! gate && stage != idle && stage != releaseStage)
            stage = releaseStage;

        switch (stage)
        {
            case attackStage:
                envelope += (1.0 - envelope) * attackCoeff;
                if (envelope >= 0.99)
                {
                    envelope = 1.0;
                    stage = decayStage;
                }
                break;

            case decayStage:
                envelope += (sustain - envelope) * decayCoeff;
                if (std::fabs (envelope - sustain) < 0.01 * std::max (0.05, 1.0 - sustain))
                {
                    envelope = sustain;
                    stage = sustainStage;
                }
                break;

            case sustainStage:
                envelope = sustain;
                break;

            case releaseStage:
                envelope *= releaseCoeff;
                if (envelope < 1.0e-5)
                {
                    envelope = 0.0;
                    stage = idle;
                }
                break;

            case idle:
            default:
                envelope = 0.0;
                break;
        }
    }

    void updateEnvelopeCoefficients() noexcept
    {
        // The stated time is the time to finish the stage: the level reaches
        // 99 % of its target after four and a half time constants.
        constexpr double settle = 4.6;
        attackCoeff = 1.0 - std::exp (-settle / (std::max (0.1, attackTime) * 0.001 * sampleRate));
        decayCoeff = 1.0 - std::exp (-settle / (std::max (0.2, decayTime) * 0.001 * sampleRate));
        releaseCoeff = std::exp (-settle / (std::max (0.2, releaseTime) * 0.001 * sampleRate));
    }

    void allocateEmphasis() noexcept
    {
        if (emphasisOn)
            emphasis.set (Biquad::highShelf, 3500.0, 0.707, 6.0, sampleRate);
        else
            emphasis.set (Biquad::highShelf, 3500.0, 0.707, 0.0, sampleRate);
    }

    void allocateBrilliance() noexcept
    {
        brilliance.set (Biquad::highShelf, 2000.0, 0.707, brillianceDb, sampleRate);
    }

    void updateFilters() noexcept
    {
        const double fs = sampleRate;

        lp1.setLowpass (1.0 / (2.0 * kPi * 220e3 * 5600e-12), fs);   // R125 220k, C43 5600p
        lp2.setLowpass (1.0 / (2.0 * kPi * 160e3 * 1500e-12), fs);   // R124 160k, C42 1500p
        dcBlock.setLowpass (5.0, fs);                                // 0.22 uF + 150k coupling

        switch (voice)
        {
            case harpsichord:
                // C37, C38 = 2 x 2200p; R109, R111 = 2 x 39k; R112 = 33k.
                hpA.set (Biquad::highpass, 1.0 / (2.0 * kPi * 39e3 * 2200e-12), 0.8, 0.0, fs);
                hpB.set (Biquad::highpass, 1.0 / (2.0 * kPi * 39e3 * 2200e-12), 0.8, 0.0, fs);
                break;

            case clarinetGuitar:
                // C13, C14 = 2 x 10 nF; R41, R42 = 2 x 8.2k.
                hpA.set (Biquad::highpass, 1.0 / (2.0 * kPi * 8.2e3 * 10e-9), 0.7, 0.0, fs);
                hpB.set (Biquad::highpass, 1.0 / (2.0 * kPi * 8.2e3 * 10e-9), 0.7, 0.0, fs);
                break;

            case clavichord:
                // C17 = 22n with R49 = 15k, then C15, C16 = 2 x 10n with R47 = 220k.
                hpA.set (Biquad::highpass, 1.0 / (2.0 * kPi * 15e3 * 22e-9), 0.8, 0.0, fs);
                hpB.set (Biquad::highpass, 1.0 / (2.0 * kPi * 220e3 * 5e-9), 0.8, 0.0, fs);
                break;

            default:
                // piano: first order high pass only, the low paths are lp1/lp2.
                hpA.set (Biquad::highpass, 5.0, 0.707, 0.0, fs);
                hpB.set (Biquad::highpass, 5.0, 0.707, 0.0, fs);
                break;
        }

        peak.set (Biquad::peak, 1000.0, 1.2, 5.0, fs);
        allocateEmphasis();
        allocateBrilliance();

        resetFilterStates();
    }

    void resetFilterStates() noexcept
    {
        lp1.reset();
        lp2.reset();
        dcBlock.reset();
        hpA.reset();
        hpB.reset();
        peak.reset();
    }

    double sampleRate = 48000.0;
    int voice = piano;

    double attackTime = 5.0;
    double decayTime = 400.0;
    double sustain = 0.4;
    double releaseTime = 200.0;
    double attackCoeff = 0.3;
    double decayCoeff = 0.001;
    double releaseCoeff = 0.99;

    bool emphasisOn = false;
    double brillianceDb = 0.0;
    double tremoloRate = 5.0;
    double tremoloDepth = 0.0;

    double envelope = 0.0;
    double tremoloPhase = 0.0;
    bool gate = false;
    Stage stage = idle;

    OnePole lp1, lp2, dcBlock;
    Biquad hpA, hpB, peak, emphasis, brilliance;
};
}
