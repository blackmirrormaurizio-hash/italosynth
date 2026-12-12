#pragma once
#include <cmath>
#include <algorithm>
#include "Math.h"

namespace poly
{
// Small filter blocks, in the form the Polychrome uses: one-pole RC sections
// around op-amps, and second order sections around a single op-amp (TL084,
// UA741). The coefficients come from the component values of the service
// manual, not from a taste table.

// One pole, 6 dB per octave. Digital form of one RC around an op-amp.
class OnePole
{
public:
    void setLowpass (double fc, double fs) noexcept
    {
        const double f = clampd (fc, 0.5, 0.45 * fs);
        coeff = 1.0 - std::exp (-2.0 * kPi * f / fs);
    }

    void reset() noexcept { state = 0.0; }

    double lowpass (double x) noexcept
    {
        state += coeff * (x - state);
        return state;
    }

    double highpass (double x) noexcept { return x - lowpass (x); }

private:
    double coeff = 0.1;
    double state = 0.0;
};

// Second order section, RBJ form. Used for the two-pole RC networks that the
// manual draws around one op-amp (Sallen-Key style).
class Biquad
{
public:
    enum Type { lowpass, highpass, peak, highShelf, lowShelf };

    void reset() noexcept
    {
        z1 = 0.0;
        z2 = 0.0;
    }

    void set (Type type, double fc, double q, double gainDb, double fs) noexcept
    {
        const double f = clampd (fc, 1.0, 0.45 * fs);
        const double w0 = 2.0 * kPi * f / fs;
        const double cw = std::cos (w0);
        const double sw = std::sin (w0);
        const double alpha = sw / (2.0 * std::max (0.2, q));

        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a0 = 1.0, a1 = 0.0, a2 = 0.0;

        switch (type)
        {
            case lowpass:
                b0 = (1.0 - cw) * 0.5;
                b1 = 1.0 - cw;
                b2 = b0;
                a0 = 1.0 + alpha;
                a1 = -2.0 * cw;
                a2 = 1.0 - alpha;
                break;

            case highpass:
                b0 = (1.0 + cw) * 0.5;
                b1 = -(1.0 + cw);
                b2 = b0;
                a0 = 1.0 + alpha;
                a1 = -2.0 * cw;
                a2 = 1.0 - alpha;
                break;

            case peak:
            {
                const double A = std::pow (10.0, gainDb / 40.0);
                b0 = 1.0 + alpha * A;
                b1 = -2.0 * cw;
                b2 = 1.0 - alpha * A;
                a0 = 1.0 + alpha / A;
                a1 = -2.0 * cw;
                a2 = 1.0 - alpha / A;
                break;
            }

            case highShelf:
            case lowShelf:
            {
                const double A = std::pow (10.0, gainDb / 40.0);
                const double beta = 2.0 * std::sqrt (A) * alpha;

                if (type == highShelf)
                {
                    b0 = A * ((A + 1.0) + (A - 1.0) * cw + beta);
                    b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cw);
                    b2 = A * ((A + 1.0) + (A - 1.0) * cw - beta);
                    a0 = (A + 1.0) - (A - 1.0) * cw + beta;
                    a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cw);
                    a2 = (A + 1.0) - (A - 1.0) * cw - beta;
                }
                else
                {
                    b0 = A * ((A + 1.0) - (A - 1.0) * cw + beta);
                    b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cw);
                    b2 = A * ((A + 1.0) - (A - 1.0) * cw - beta);
                    a0 = (A + 1.0) + (A - 1.0) * cw + beta;
                    a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cw);
                    a2 = (A + 1.0) + (A - 1.0) * cw - beta;
                }
                break;
            }
        }

        nb0 = b0 / a0;
        nb1 = b1 / a0;
        nb2 = b2 / a0;
        na1 = a1 / a0;
        na2 = a2 / a0;
    }

    double process (double x) noexcept
    {
        const double y = nb0 * x + z1;
        z1 = nb1 * x - na1 * y + z2;
        z2 = nb2 * x - na2 * y;
        return y;
    }

private:
    double nb0 = 1.0, nb1 = 0.0, nb2 = 0.0, na1 = 0.0, na2 = 0.0;
    double z1 = 0.0, z2 = 0.0;
};
}
