// Loads the plugin class directly, sends MIDI notes and measures the output.
// This checks the whole path: parameters, events, buffers, output.
// Build target: poly_smoke (see CMakeLists.txt).
//
// Measurements:
//   1. pitch, peak and RMS of one note (C4 = 261.63 Hz)
//   2. attack, decay and release of the percussive A.D.S.R.
//   3. spectrum of the five percussive voices, to see the filter of each one
//   4. section routing: percussive alone, percussive with the other sections
//   5. full-scale samples (must be 0)
//   6. every parameter registered by the processor has a control on the panel
//
// The test writes no audio file on purpose: the measurements say if the block
// works, and the listening happens in the host.

#include "Processor.h"
#include "ParamIds.h"
#include "GuiControls.h"

#include "public.sdk/source/vst/hosting/eventlist.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsthostapplication.h"

#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>
#include <string>

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace
{
struct Measure
{
    double peak = 0.0;
    double rms = 0.0;
    double hz = 0.0;
    int fullScale = 0;
};

Measure measure (const std::vector<float>& data, double fs, size_t start, size_t end)
{
    Measure m;

    if (end <= start + 1 || end > data.size())
        return m;

    int crossings = 0;
    double energy = 0.0;

    for (size_t i = start; i < end; ++i)
    {
        const double v = (double) data[i];
        m.peak = std::max (m.peak, std::fabs (v));
        energy += v * v;
        if (std::fabs (v) >= 0.999)
            ++m.fullScale;
        if (i > start && data[i - 1] <= 0.0f && data[i] > 0.0f)
            ++crossings;
    }

    const double count = (double) (end - start);
    m.rms = std::sqrt (energy / count);
    m.hz = (double) crossings / (count / fs);
    return m;
}

// Amplitude of one frequency in a block: Goertzel, no library needed.
double goertzel (const std::vector<float>& data, size_t start, size_t count,
                 double freq, double fs)
{
    const double w = 2.0 * 3.14159265358979323846 * freq / fs;
    const double c = 2.0 * std::cos (w);
    double s0 = 0.0, s1 = 0.0, s2 = 0.0;

    for (size_t i = 0; i < count; ++i)
    {
        s0 = (double) data[start + i] + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }

    const double real = s1 - s2 * std::cos (w);
    const double imag = s2 * std::sin (w);
    return 2.0 * std::sqrt (real * real + imag * imag) / (double) count;
}

// Envelope of the rectified signal, one value for each 2 ms window.
std::vector<double> envelope (const std::vector<float>& data, double fs,
                              size_t start, size_t end, double windowMs = 2.0)
{
    const size_t win = (size_t) (windowMs * 0.001 * fs);
    std::vector<double> env;

    for (size_t i = start; i + win <= end && i + win <= data.size(); i += win)
    {
        double p = 0.0;
        for (size_t j = 0; j < win; ++j)
            p = std::max (p, (double) std::fabs (data[i + j]));
        env.push_back (p);
    }

    return env;
}

// RMS in short windows. Used where a filter rings at note start and the plain
// peak of the signal would point at the ringing, not at the envelope.
std::vector<double> rmsEnvelope (const std::vector<float>& data, double fs,
                                 size_t start, size_t end, double windowMs = 20.0)
{
    const size_t win = (size_t) (windowMs * 0.001 * fs);
    std::vector<double> env;

    for (size_t i = start; i + win <= end && i + win <= data.size(); i += win)
    {
        double energy = 0.0;
        for (size_t j = 0; j < win; ++j)
            energy += (double) data[i + j] * (double) data[i + j];
        env.push_back (std::sqrt (energy / (double) win));
    }

    return env;
}

size_t indexOfPeak (const std::vector<double>& env)
{
    size_t best = 0;
    for (size_t i = 1; i < env.size(); ++i)
        if (env[i] > env[best])
            best = i;
    return best;
}

size_t firstBelowFrom (const std::vector<double>& env, size_t from, double level)
{
    for (size_t i = from; i < env.size(); ++i)
        if (env[i] <= level)
            return i;
    return env.size();
}
}

int main()
{
    constexpr double fs = 48000.0;
    constexpr int blockSize = 512;

    auto* processor = new PolyPlugin::Processor();

    if (processor->initialize (nullptr) != kResultOk)
    {
        std::printf ("initialize failed\n");
        return 1;
    }

    ProcessSetup setup {};
    setup.processMode = kRealtime;
    setup.symbolicSampleSize = kSample32;
    setup.maxSamplesPerBlock = blockSize;
    setup.sampleRate = fs;

    processor->setupProcessing (setup);
    processor->setActive (true);

    // ---------------------------------------------------------------
    // 0: every parameter has one control on the panel
    // ---------------------------------------------------------------
    // The panel draws from the tables of GuiControls.h, and this test reads the
    // same tables. A parameter added to the processor without a knob, a slider
    // or a tab fails here.
    const int parameterCount = (int) processor->getParameterCount();

    auto isRegistered = [&] (ParamID id)
    {
        for (int i = 0; i < parameterCount; ++i)
        {
            ParameterInfo info {};
            if (processor->getParameterInfo (i, info) == kResultOk && info.id == id)
                return true;
        }
        return false;
    };

    int missingControls = 0;
    int unknownControls = 0;

    for (int i = 0; i < parameterCount; ++i)
    {
        ParameterInfo info {};
        if (processor->getParameterInfo (i, info) != kResultOk)
            continue;

        if (PolyPlugin::gui::controlKind (info.id) != PolyPlugin::gui::ControlKind::none)
            continue;

        // Parameter names are ASCII, so one byte for each character is enough.
        char name[64];
        int n = 0;
        for (; n < 63 && info.title[n] != 0; ++n)
            name[n] = (char) info.title[n];
        name[n] = 0;

        std::printf ("  no control on the panel: id %u, %s\n", (unsigned) info.id, name);
        ++missingControls;
    }

    // The other way round: a control that points at an id nobody registers
    // would move nothing.
    auto checkControl = [&] (ParamID id, const char* where)
    {
        if (! isRegistered (id))
        {
            std::printf ("  control with unknown id: %u in %s\n", (unsigned) id, where);
            ++unknownControls;
        }
    };

    for (const PolyPlugin::gui::KnobDef& k : PolyPlugin::gui::kKnobs)
        checkControl (k.id, "knob");
    for (const PolyPlugin::gui::SliderDef& sl : PolyPlugin::gui::kSliders)
        checkControl (sl.id, "slider");
    for (const PolyPlugin::gui::TabDef& t : PolyPlugin::gui::kTabs)
        checkControl (t.id, "tab");
    for (ParamID id : PolyPlugin::gui::kPresetBarIds)
        checkControl (id, "preset bar");

    const int numPresetBarIds = (int) (sizeof (PolyPlugin::gui::kPresetBarIds)
                                       / sizeof (PolyPlugin::gui::kPresetBarIds[0]));

    std::printf ("panel: %d knobs, %d sliders, %d tabs, %d preset bar; "
                 "%d parameters, %d without a control, %d with an unknown id\n",
                 PolyPlugin::gui::numKnobs, PolyPlugin::gui::numSliders,
                 PolyPlugin::gui::numTabs, numPresetBarIds,
                 parameterCount, missingControls, unknownControls);

    const bool guiOk = missingControls == 0 && unknownControls == 0;

    std::vector<float> left;

    EventList events;

    auto renderBlock = [&] (int numSamples)
    {
        std::vector<float> a ((size_t) numSamples, 0.0f);
        std::vector<float> b ((size_t) numSamples, 0.0f);

        float* channels[2] = { a.data(), b.data() };

        ProcessData data {};
        data.processMode = kRealtime;
        data.symbolicSampleSize = kSample32;
        data.numSamples = numSamples;
        data.numInputs = 0;
        data.inputs = nullptr;
        data.numOutputs = 1;
        data.outputs = new AudioBusBuffers[1];
        data.outputs[0].numChannels = 2;
        data.outputs[0].silenceFlags = 0;
        data.outputs[0].channelBuffers32 = channels;
        data.inputEvents = &events;
        data.inputParameterChanges = nullptr;
        data.outputParameterChanges = nullptr;

        processor->process (data);

        delete[] data.outputs;

        left.insert (left.end(), a.begin(), a.end());
        events.clear();
    };

    auto noteOn = [&] (int pitch)
    {
        Event e {};
        e.type = Event::kNoteOnEvent;
        e.noteOn.channel = 0;
        e.noteOn.pitch = (int16) pitch;
        e.noteOn.velocity = 0.8f;
        e.noteOn.noteId = -1;
        events.addEvent (e);
    };

    auto noteOff = [&] (int pitch)
    {
        Event e {};
        e.type = Event::kNoteOffEvent;
        e.noteOff.channel = 0;
        e.noteOff.pitch = (int16) pitch;
        e.noteOff.velocity = 0.0f;
        e.noteOff.noteId = -1;
        events.addEvent (e);
    };

    auto renderSeconds = [&] (double seconds)
    {
        const int blocks = (int) (fs * seconds / blockSize + 0.5);
        for (int i = 0; i < blocks; ++i)
            renderBlock (blockSize);
    };

    auto setParam = [&] (ParamID id, double v)
    {
        processor->setParamNormalized (id, v);
    };

    // Ranges of the parameters, as in Processor.cpp.
    auto attackNorm = [] (double ms) { return std::log (ms / 1.0) / std::log (300.0); };
    auto decayNorm = [] (double ms) { return std::log (ms / 20.0) / std::log (400.0); };
    auto releaseNorm = [] (double ms) { return std::log (ms / 20.0) / std::log (400.0); };

    // ---------------------------------------------------------------
    // 1 + 2: one note, percussive voice at its default (piano)
    // ---------------------------------------------------------------
    setParam (PolyPlugin::kAttackId, attackNorm (50.0));
    setParam (PolyPlugin::kDecayId, decayNorm (300.0));
    setParam (PolyPlugin::kSustainId, 0.4);
    setParam (PolyPlugin::kReleaseId, releaseNorm (400.0));
    setParam (PolyPlugin::kBrillianceId, 0.5);
    setParam (PolyPlugin::kEmphasisId, 0.0);
    setParam (PolyPlugin::kVoiceId, 0.0);

    // Measure the percussive section alone: the other three are not built yet
    // and would pass the bare tone through.
    setParam (PolyPlugin::kSectionEnsembleId, 0.0);
    setParam (PolyPlugin::kSectionStringsId, 0.0);
    setParam (PolyPlugin::kSectionVocalId, 0.0);

    const size_t aStart = left.size();
    noteOn (60);
    renderSeconds (1.5);
    const size_t aHeld = left.size();
    noteOff (60);
    renderSeconds (1.0);
    const size_t aEnd = left.size();

    // Skip the start: measure the sustain part.
    const Measure a = measure (left, fs, aStart + (size_t) (0.6 * fs), aStart + (size_t) (1.4 * fs));

    const std::vector<double> env = envelope (left, fs, aStart, aEnd);
    const size_t peakIndex = indexOfPeak (env);
    const double envPeak = env.empty() ? 0.0 : env[peakIndex];
    const size_t heldIndex = (aHeld - aStart) / (size_t) (0.002 * fs);

    // Sustain level measured from the signal itself: the V.C.A. is not a
    // straight line, so 0.4 on the envelope is not 0.4 of the peak.
    double sustainLevel = 0.0;
    {
        const size_t from = heldIndex > 75 ? heldIndex - 75 : 0;
        size_t count = 0;
        for (size_t i = from; i < heldIndex && i < env.size(); ++i)
        {
            sustainLevel += env[i];
            ++count;
        }
        sustainLevel = count > 0 ? sustainLevel / (double) count : 0.0;
    }

    const size_t decayEnd = firstBelowFrom (env, peakIndex, sustainLevel * 1.05);
    const size_t releaseEnd = firstBelowFrom (env, heldIndex, sustainLevel * 0.1);

    const double attackMs2 = (double) peakIndex * 2.0;
    const double decayMs2 = (double) (decayEnd - peakIndex) * 2.0;
    const double releaseMs2 = (double) (releaseEnd - heldIndex) * 2.0;

    std::printf ("one note C4 : %.2f Hz, peak %.3f, rms %.3f, full scale %d\n",
                 a.hz, a.peak, a.rms, a.fullScale);
    std::printf ("A.D.S.R.    : attack %.0f ms (set 50), decay %.0f ms (set 300), "
                 "release %.0f ms (set 400), sustain %.2f of peak\n",
                 attackMs2, decayMs2, releaseMs2,
                 envPeak > 0.0 ? sustainLevel / envPeak : 0.0);

    // ---------------------------------------------------------------
    // 3: spectrum of the five voices, at C4
    // ---------------------------------------------------------------
    const char* voiceName[] = { "piano", "honky tonk", "harpsichord", "clar. guitar", "clavichord" };
    // A square wave has only odd harmonics: 3f, 5f, 9f say how the filter
    // treats the top end.
    const double f0 = 261.63;
    const double harmonics[] = { 3.0, 5.0, 9.0 };

    std::printf ("\nvoice spectrum at C4: absolute level of each harmonic (dB, full scale = 0)\n");
    std::printf ("%-14s %8s %8s %8s %8s\n", "voice", "3f", "5f", "9f", "peak");

    double h9OfVoice[5] = { 0, 0, 0, 0, 0 };

    bool spectraOk = true;

    for (int v = 0; v < (int) poly::PercussiveSection::numVoices; ++v)
    {
        setParam (PolyPlugin::kVoiceId, (double) v / 4.0);

        const size_t start = left.size();
        noteOn (60);
        renderSeconds (0.9);
        noteOff (60);
        renderSeconds (0.6);
        const size_t end = left.size();

        const size_t s = start + (size_t) (0.3 * fs);
        const size_t n = (size_t) (0.5 * fs);

        const Measure mv = measure (left, fs, s, s + n);

        std::printf ("%-14s", voiceName[v]);

        for (int h = 0; h < 3; ++h)
        {
            const double mh = goertzel (left, s, n, f0 * harmonics[h], fs);
            std::printf (" %8.1f", 20.0 * std::log10 (std::max (1.0e-12, mh)));
            if (h == 2)
                h9OfVoice[v] = 20.0 * std::log10 (std::max (1.0e-12, mh));
        }

        std::printf (" %8.3f\n", mv.peak);

        if (mv.fullScale != 0)
            spectraOk = false;
    }

    // The piano keeps much less top end than the harpsichord, as on the board:
    // the first is a two-path low pass, the second a two-pole high pass.
    std::printf ("\ntop end (9f) piano vs harpsichord: %.1f dB\n", h9OfVoice[2] - h9OfVoice[0]);
    spectraOk = spectraOk && (h9OfVoice[0] < h9OfVoice[2] - 6.0);

    // ---------------------------------------------------------------
    // 4: strings attack (slow, as on the board), then section routing
    // ---------------------------------------------------------------
    setParam (PolyPlugin::kSectionPercussiveId, 0.0);
    setParam (PolyPlugin::kSectionStringsId, 1.0);
    renderSeconds (0.3);

    const size_t sStart = left.size();
    noteOn (60);
    renderSeconds (1.6);
    const size_t sHeld = left.size();
    noteOff (60);
    renderSeconds (0.8);
    const size_t sEnd = left.size();
    (void) sEnd;

    // Steady level from the last 100 ms before the note-off, then the first
    // window that reaches 90 % of it.
    const std::vector<double> sEnv = rmsEnvelope (left, fs, sStart, sHeld);
    const size_t steadyFrom = sEnv.size() > 5 ? sEnv.size() - 5 : 0;
    double steady = 0.0;
    for (size_t i = steadyFrom; i < sEnv.size(); ++i)
        steady += sEnv[i];
    steady /= (double) std::max<size_t> (1, sEnv.size() - steadyFrom);

    size_t sNinety = 0;
    for (size_t i = 0; i < sEnv.size(); ++i)
        if (sEnv[i] >= 0.9 * steady)
        {
            sNinety = i;
            break;
        }

    // The curve is exponential and the set time is the time to finish the
    // stage, so 90 % of the level arrives at about half of the set time.
    const double stringsAttackMs = (double) sNinety * 20.0;
    std::printf ("strings attack: %.0f ms to 90 %% of the level (set 350, full in 350)\n",
                 stringsAttackMs);

    setParam (PolyPlugin::kSectionStringsId, 0.0);
    setParam (PolyPlugin::kSectionPercussiveId, 1.0);

    // ---------------------------------------------------------------
    // 5: section routing
    // ---------------------------------------------------------------
    setParam (PolyPlugin::kVoiceId, 0.0);
    setParam (PolyPlugin::kSustainId, 0.6);
    renderSeconds (0.3);

    const ParamID sectionIds[4] = { PolyPlugin::kSectionPercussiveId,
                                    PolyPlugin::kSectionEnsembleId,
                                    PolyPlugin::kSectionStringsId,
                                    PolyPlugin::kSectionVocalId };

    auto levelWith = [&] (bool perc, bool others)
    {
        setParam (sectionIds[0], perc ? 1.0 : 0.0);
        for (int i = 1; i < 4; ++i)
            setParam (sectionIds[(size_t) i], others ? 1.0 : 0.0);

        renderSeconds (0.3);
        const size_t start = left.size();
        noteOn (60);
        renderSeconds (1.0);
        noteOff (60);
        renderSeconds (0.6);
        return measure (left, fs, start + (size_t) (0.6 * fs), start + (size_t) (0.95 * fs));
    };

    const Measure percOnly = levelWith (true, false);
    const Measure allSections = levelWith (true, true);
    const Measure othersOnly = levelWith (false, true);
    const Measure silent = levelWith (false, false);

    std::printf ("\nsections: percussive only peak %.3f, percussive + others %.3f, "
                 "others only %.3f, all off %.3f\n",
                 percOnly.peak, allSections.peak, othersOnly.peak, silent.peak);

    // Each section has its own level. With the percussive level at zero the
    // percussive board is silent although its switch is on.
    setParam (PolyPlugin::kPercussiveLevelId, 0.0);
    const Measure percMuted = levelWith (true, false);
    setParam (PolyPlugin::kPercussiveLevelId, 0.7);

    std::printf ("percussive level 0: peak %.3f (was %.3f)\n", percMuted.peak, percOnly.peak);

    // ---------------------------------------------------------------
    // 6: effects on and off, and a factory preset
    // ---------------------------------------------------------------
    auto noteRms = [&] ()
    {
        renderSeconds (0.3);
        const size_t start = left.size();
        noteOn (60);
        renderSeconds (1.0);
        noteOff (60);
        renderSeconds (0.5);
        const Measure m = measure (left, fs, start + (size_t) (0.6 * fs),
                                   start + (size_t) (0.95 * fs));
        return m.rms;
    };

    setParam (PolyPlugin::kPresetId, 0.0);            // dry machine
    const double rmsDry = noteRms();

    setParam (PolyPlugin::kChorusOnId, 1.0);
    const double rmsChorus = noteRms();
    setParam (PolyPlugin::kChorusOnId, 0.0);

    setParam (PolyPlugin::kPhaserOnId, 1.0);
    const double rmsPhaser = noteRms();
    setParam (PolyPlugin::kPhaserOnId, 0.0);

    setParam (PolyPlugin::kAnimatorOnId, 1.0);
    const double rmsAnimator = noteRms();
    setParam (PolyPlugin::kAnimatorOnId, 0.0);

    setParam (PolyPlugin::kEqOnId, 1.0);
    setParam (PolyPlugin::kEq4kId, 0.75);             // +6 dB
    const double rmsEq = noteRms();
    setParam (PolyPlugin::kEqOnId, 0.0);

    // Parallel effects: with the amount at zero the effect adds nothing.
    setParam (PolyPlugin::kChorusOnId, 1.0);
    setParam (PolyPlugin::kChorusMixId, 0.0);
    const double rmsChorusZero = noteRms();
    setParam (PolyPlugin::kChorusMixId, 0.45);
    setParam (PolyPlugin::kChorusOnId, 0.0);

    // Two effects at the same time: both are in the mix, and the amount of
    // one does not change the other.
    setParam (PolyPlugin::kChorusOnId, 1.0);
    setParam (PolyPlugin::kEqOnId, 1.0);
    setParam (PolyPlugin::kEq4kId, 0.75);
    const double rmsBoth = noteRms();
    setParam (PolyPlugin::kEqDoseId, 0.0);
    const double rmsChorusOnly = noteRms();
    setParam (PolyPlugin::kEqDoseId, 1.0);
    setParam (PolyPlugin::kChorusOnId, 0.0);
    setParam (PolyPlugin::kEqOnId, 0.0);

    std::printf ("\neffects rms: dry %.3f, chorus %.3f, phaser %.3f, animator %.3f, eq %.3f\n",
                 rmsDry, rmsChorus, rmsPhaser, rmsAnimator, rmsEq);
    std::printf ("parallel: chorus amount 0 %.3f, chorus + eq %.3f, eq amount 0 %.3f\n",
                 rmsChorusZero, rmsBoth, rmsChorusOnly);

    // Preset 2 is "Strings + chorus".
    setParam (PolyPlugin::kPresetId, 2.0 / 6.0);
    const double presetPercussive = processor->getParamNormalized (PolyPlugin::kSectionPercussiveId);
    const double presetStrings = processor->getParamNormalized (PolyPlugin::kSectionStringsId);
    const double presetChorus = processor->getParamNormalized (PolyPlugin::kChorusOnId);
    const double presetRms = noteRms();

    std::printf ("preset 2: percussive %.0f, strings %.0f, chorus %.0f, rms %.3f\n",
                 presetPercussive, presetStrings, presetChorus, presetRms);

    const bool fxOk = std::fabs (rmsChorus - rmsDry) > 0.005
                      && std::fabs (rmsPhaser - rmsDry) > 0.005
                      && std::fabs (rmsAnimator - rmsDry) > 0.005
                      && rmsEq > rmsDry
                      && std::fabs (rmsChorusZero - rmsDry) < 0.002
                      && rmsBoth > rmsChorus + 0.05
                      && std::fabs (rmsChorusOnly - rmsChorus) < 0.05
                      && presetPercussive < 0.5 && presetStrings > 0.5 && presetChorus > 0.5;

    processor->setActive (false);
    processor->terminate();

    const bool routingOk = percOnly.peak > 0.15 && allSections.peak < 0.98
                           && allSections.peak > percOnly.peak
                           && othersOnly.peak > 0.0 && silent.peak < 0.001
                           && percMuted.peak < 0.01;

    // Attack and decay run to the set time; the release is measured to 10 %,
    // which is about half of the set time.
    const bool adsrOk = attackMs2 > 25.0 && attackMs2 < 110.0
                        && decayMs2 > 80.0 && decayMs2 < 450.0
                        && releaseMs2 > 100.0 && releaseMs2 < 450.0;

    const bool stringsOk = stringsAttackMs > 40.0 && stringsAttackMs < 300.0;

    const bool ok = a.fullScale == 0 && std::fabs (a.hz - 261.63) < 2.0
                    && a.peak > 0.05 && a.peak < 0.98
                    && adsrOk && spectraOk && routingOk && stringsOk && fxOk && guiOk;

    std::printf ("\ncheck: %s\n", ok ? "pass" : "FAIL");

    return ok ? 0 : 1;
}
