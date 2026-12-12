#pragma once
#include "ParamIds.h"
#include "pluginterfaces/vst/vsttypes.h"

namespace PolyPlugin
{
// Factory presets. They are plain parameter values, so they work in every
// host and the user can save his own sounds with the preset system of Bitwig.
//
// The first preset is the dry machine: every effect off, all four sections on.
// The others are starting points.

struct PresetValue
{
    Steinberg::Vst::ParamID id;
    Steinberg::Vst::ParamValue value;
};

struct Preset
{
    const char* name;
    const PresetValue* values;
    int count;
};

namespace detail
{
// Sections on or off.
static const PresetValue stringsOnly[] = {
    { kSectionPercussiveId, 0.0 }, { kSectionEnsembleId, 0.0 },
    { kSectionStringsId, 1.0 },    { kSectionVocalId, 0.0 }
};

static const PresetValue vocalOnly[] = {
    { kSectionPercussiveId, 0.0 }, { kSectionEnsembleId, 0.0 },
    { kSectionStringsId, 0.0 },    { kSectionVocalId, 1.0 }
};

static const PresetValue percussiveOnly[] = {
    { kSectionPercussiveId, 1.0 }, { kSectionEnsembleId, 0.0 },
    { kSectionStringsId, 0.0 },    { kSectionVocalId, 0.0 }
};

static const PresetValue ensembleOnly[] = {
    { kSectionPercussiveId, 0.0 }, { kSectionEnsembleId, 1.0 },
    { kSectionStringsId, 0.0 },    { kSectionVocalId, 0.0 }
};

// Chorus: rate 0.6 Hz on the plugin scale (0.05 to 9 Hz).
static const PresetValue chorusSlow[] = {
    { kChorusOnId, 1.0 }, { kChorusRateId, 0.479 }, { kChorusDepthId, 0.55 },
    { kChorusMixId, 0.45 }
};

static const PresetValue chorusWide[] = {
    { kChorusOnId, 1.0 }, { kChorusRateId, 0.60 }, { kChorusDepthId, 0.85 },
    { kChorusMixId, 0.60 }
};

// Small Stone: slow sweep, COLOR on, moderate mix.
static const PresetValue smallStone[] = {
    { kPhaserOnId, 1.0 }, { kPhaserModeId, 1.0 }, { kPhaserRateId, 0.42 },
    { kPhaserDepthId, 0.75 }, { kPhaserFeedbackId, 0.55 }, { kPhaserMixId, 0.55 }
};

// Animator: 0.5 Hz, gentle, plus a little top end from the equalizer.
static const PresetValue animatorLive[] = {
    { kAnimatorOnId, 1.0 }, { kAnimatorRateId, 0.5625 }, { kAnimatorDepthId, 0.45 },
    { kAnimatorFeedbackId, 0.25 }, { kAnimatorMixId, 0.35 },
    { kEqOnId, 1.0 }, { kEq4kId, 0.625 }, { kEq2kId, 0.583 }
};
}

// A preset is a list of overrides on top of the defaults.
inline const Preset* factoryPresets (int& count)
{
    using namespace detail;

    struct Combined
    {
        const char* name;
        const PresetValue* parts[3];
        int counts[3];
    };

    static const Combined combined[] = {
        { "Italosynth dry",   { nullptr, nullptr, nullptr }, { 0, 0, 0 } },
        { "Strings",          { stringsOnly, nullptr, nullptr }, { 4, 0, 0 } },
        { "Strings + chorus", { stringsOnly, chorusSlow, nullptr }, { 4, 4, 0 } },
        { "Vocal chorus",     { vocalOnly, chorusWide, nullptr }, { 4, 4, 0 } },
        { "Percussive piano", { percussiveOnly, nullptr, nullptr }, { 4, 0, 0 } },
        { "Small Stone strings", { stringsOnly, smallStone, nullptr }, { 4, 6, 0 } },
        { "Ensemble animato", { ensembleOnly, animatorLive, nullptr }, { 4, 7, 0 } }
    };

    static Preset presets[sizeof (combined) / sizeof (combined[0])];
    static PresetValue storage[sizeof (combined) / sizeof (combined[0])][16];

    const int n = (int) (sizeof (combined) / sizeof (combined[0]));

    for (int i = 0; i < n; ++i)
    {
        int k = 0;
        for (int p = 0; p < 3; ++p)
            for (int j = 0; j < combined[i].counts[p]; ++j)
                storage[i][k++] = combined[i].parts[p][j];

        presets[i].name = combined[i].name;
        presets[i].values = storage[i];
        presets[i].count = k;
    }

    count = n;
    return presets;
}
}
