// Standalone check of the master oscillator and the divider chain.
// No framework needed: g++ -std=c++17 -O2 tests/divider_chain_test.cpp -o test
//
// 1. measures the frequency of every key by zero crossings
// 2. checks the octave ratios
// 3. writes a WAV file to listen to and to analyse

#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <vector>
#include <string>
#include <algorithm>

#include "../Source/dsp/DividerChain.h"

namespace
{
void writeWav16 (const std::string& path, const std::vector<float>& data, int sampleRate)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr)
    {
        std::printf ("cannot write %s\n", path.c_str());
        return;
    }

    const std::uint32_t numSamples = (std::uint32_t) data.size();
    const std::uint32_t dataBytes = numSamples * 2u;
    const std::uint32_t chunkSize = 36u + dataBytes;

    auto u32 = [&] (std::uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [&] (std::uint16_t v) { std::fwrite (&v, 2, 1, f); };

    std::fwrite ("RIFF", 1, 4, f);
    u32 (chunkSize);
    std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16);
    u16 (1);
    u16 (1);
    u32 ((std::uint32_t) sampleRate);
    u32 ((std::uint32_t) (sampleRate * 2));
    u16 (2);
    u16 (16);
    std::fwrite ("data", 1, 4, f);
    u32 (dataBytes);

    for (float v : data)
    {
        const double c = std::max (-1.0, std::min (1.0, (double) v));
        const std::int16_t s = (std::int16_t) std::lround (c * 32767.0);
        std::fwrite (&s, 2, 1, f);
    }

    std::fclose (f);
    std::printf ("wrote %s (%.2f s)\n", path.c_str(), (double) numSamples / (double) sampleRate);
}

double measureFrequency (const std::vector<float>& data, int sampleRate)
{
    int crossings = 0;
    for (size_t i = 1; i < data.size(); ++i)
        if (data[i - 1] <= 0.0f && data[i] > 0.0f)
            ++crossings;

    const double seconds = (double) data.size() / (double) sampleRate;
    return crossings / seconds;
}
}

int main()
{
    constexpr double fs = 48000.0;
    constexpr double seconds = 2.0;

    poly::MasterOscillator master;
    poly::DividerChain chain;
    master.prepare (fs);
    chain.prepare (fs);

    std::printf ("clock = %.0f Hz, ratios:", poly::MasterOscillator::defaultClockHz);
    for (int t = 0; t < poly::DividerChain::numTones; ++t)
        std::printf (" %.3f", chain.toneFrequency (t));
    std::printf ("\n\n");

    std::printf ("key  midi   model Hz     measured Hz   cents vs ET\n");

    double worstCents = 0.0;
    std::vector<float> all;

    const int numSamples = (int) (fs * seconds);

    for (int k = 0; k < poly::DividerChain::numKeys; ++k)
    {
        chain.allNotesOff();
        chain.reset();
        chain.setKeyOn (k, true);

        std::vector<float> buf ((size_t) numSamples, 0.0f);

        // skip the ramp: render a short pre-roll, keep at least two silent
        std::vector<float> pre ((size_t) 2000, 0.0f);
        chain.addToBuffer (pre.data(), (int) pre.size(), master);
        chain.addToBuffer (buf.data(), numSamples, master);

        // The ramp is only at the start; measure on the second half.
        std::vector<float> tail (buf.begin() + numSamples / 2, buf.end());
        const double fMeasured = measureFrequency (tail, (int) fs);

        const int midi = poly::DividerChain::lowestMidiNote + k;
        const double fModel = chain.keyFrequency (k);
        const double fIdeal = poly::midiNoteToHz ((double) midi);
        const double cents = 1200.0 * std::log2 (fModel / fIdeal);
        worstCents = std::max (worstCents, std::fabs (cents));

        std::printf ("%3d  %3d  %10.3f  %12.3f  %+7.2f\n", k, midi, fModel, fMeasured, cents);
    }

    std::printf ("\nmax deviation from equal temperament: %.2f cents\n", worstCents);

    // Octave check: same note, octave apart, must be exactly 2:1.
    double worstRatio = 0.0;
    for (int k = 0; k + 12 < poly::DividerChain::numKeys; ++k)
    {
        const double r = chain.keyFrequency (k + 12) / chain.keyFrequency (k);
        worstRatio = std::max (worstRatio, std::fabs (r - 2.0));
    }
    std::printf ("max octave ratio error: %.12f\n", worstRatio);

    // Chromatic run, to listen to.
    {
        const double noteLen = 0.35;
        const int noteSamples = (int) (fs * noteLen);

        chain.allNotesOff();
        chain.reset();

        std::vector<float> out;
        out.reserve ((size_t) (noteSamples * poly::DividerChain::numKeys));

        for (int k = 0; k < poly::DividerChain::numKeys; ++k)
        {
            chain.setKeyOn (k, true);

            std::vector<float> note ((size_t) noteSamples, 0.0f);
            chain.addToBuffer (note.data(), noteSamples, master);
            chain.setKeyOn (k, false);

            std::vector<float> gap ((size_t) (fs * 0.03), 0.0f);
            chain.addToBuffer (gap.data(), (int) gap.size(), master);

            out.insert (out.end(), note.begin(), note.end());
            out.insert (out.end(), gap.begin(), gap.end());
        }

        // normalise for listening
        float peak = 0.0f;
        for (float v : out)
            peak = std::max (peak, std::fabs (v));

        if (peak > 0.0f)
            for (float& v : out)
                v = v * (0.7f / peak);

        writeWav16 ("build/scale_dividers.wav", out, (int) fs);
    }

    // One chord with double octave on and off.
    {
        const int len = (int) (fs * 2.0);
        std::vector<float> a ((size_t) len, 0.0f);

        chain.allNotesOff();
        chain.reset();
        chain.setDoubleOctave (false);

        for (int m : { 36, 40, 43, 48 })   // C2 E2 G2 C3
        {
            const int k = poly::DividerChain::midiToKey (m);
            if (k >= 0)
                chain.setKeyOn (k, true);
        }

        chain.addToBuffer (a.data(), len, master);

        std::vector<float> b ((size_t) len, 0.0f);
        chain.setDoubleOctave (true);
        chain.allNotesOff();
        chain.reset();
        for (int m : { 36, 40, 43, 48 })
        {
            const int k = poly::DividerChain::midiToKey (m);
            if (k >= 0)
                chain.setKeyOn (k, true);
        }
        chain.addToBuffer (b.data(), len, master);

        std::vector<float> both = a;
        both.insert (both.end(), b.begin(), b.end());

        float peak = 0.0f;
        for (float v : both)
            peak = std::max (peak, std::fabs (v));

        if (peak > 0.0f)
            for (float& v : both)
                v = v * (0.7f / peak);

        writeWav16 ("build/chord_double_octave.wav", both, (int) fs);
    }

    return 0;
}
