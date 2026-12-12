#pragma once
#include <cmath>
#include <algorithm>

namespace poly
{
inline constexpr double kPi = 3.14159265358979323846;

inline double centsToRatio (double cents) noexcept
{
    return std::exp (cents * (0.6931471805599453 / 1200.0));
}

inline double midiNoteToHz (double note) noexcept
{
    return 440.0 * std::pow (2.0, (note - 69.0) / 12.0);
}

inline double hzToMidi (double hz) noexcept
{
    return 69.0 + 12.0 * std::log2 (hz / 440.0);
}

inline double clampd (double v, double lo, double hi) noexcept
{
    return v < lo ? lo : (v > hi ? hi : v);
}

// PolyBLEP correction: removes most of the aliasing of a hard square edge.
inline double polyBlep (double t, double dt) noexcept
{
    if (dt <= 0.0)
        return 0.0;

    if (t < dt)
    {
        const double x = t / dt;
        return x + x - x * x - 1.0;
    }

    if (t > 1.0 - dt)
    {
        const double x = (t - 1.0) / dt;
        return x * x + x + x + 1.0;
    }

    return 0.0;
}

// Band-limited square wave, 50 % duty, like the output of a divider flip-flop.
inline double squareBlep (double t, double dt) noexcept
{
    double v = (t < 0.5) ? 1.0 : -1.0;
    v += polyBlep (t, dt);

    double t2 = t + 0.5;
    if (t2 >= 1.0)
        t2 -= 1.0;

    v -= polyBlep (t2, dt);
    return v;
}
}
