#pragma once

// The list of the controls on the panel.
//
// Editor.cpp draws the panel from these tables. The offline test reads the same
// tables and checks that every parameter registered by the processor has one
// control here, so a new parameter cannot stay without a knob, a slider or a
// tab.
//
// No VSTGUI type here: the test builds without the GUI library.

#include "ParamIds.h"

#include <cstdint>

namespace PolyPlugin
{
namespace gui
{
using ParamID = Steinberg::Vst::ParamID;

struct KnobDef
{
    float x, y, r;
    ParamID id;
    const char* label;
};

struct SliderDef
{
    float x, y, w, h;
    ParamID id;
    const char* label;
};

struct TabDef
{
    float x, y, w, h;
    ParamID id;
    float value;        // value to set when the tab is pressed
    bool radio;         // true: the tab is one of a group
    const char* label;
    std::uint32_t color;  // A.R.G.B., as VSTGUI wants it
};

// Tab colours.
constexpr std::uint32_t kColorAmber = 0xffd9a13b;
constexpr std::uint32_t kColorRed = 0xffb8402f;
constexpr std::uint32_t kColorGreen = 0xff4f7a3a;
constexpr std::uint32_t kColorBlue = 0xff3a5f8a;
constexpr std::uint32_t kColorViolet = 0xff6a4a7a;

// Every parameter of the plugin has one control on this panel.
constexpr KnobDef kKnobs[] = {
    // Percussive board.
    {  52, 180, 13, kBrillianceId,     "brill" },
    { 116, 180, 13, kAttackId,         "attack" },
    { 180, 180, 13, kDecayId,          "decay" },
    { 244, 180, 13, kSustainId,        "sustain" },
    { 308, 180, 13, kReleaseId,        "release" },
    {  52, 250, 13, kTremoloRateId,    "trem rate" },
    { 132, 250, 13, kTremoloDepthId,   "trem depth" },

    // Strings and ensemble.
    { 650, 190, 13, kStringsAttackId,  "str attack" },

    // Master and gate.
    { 775, 185, 16, kTuneCentsId,     "tune" },
    { 841, 185, 16, kDriftId,         "drift" },
    { 907, 185, 16, kVibratoRateId,   "vib rate" },
    { 973, 185, 16, kVibratoDepthId,  "vib depth" },
    {1046, 185, 18, kVolumeId,        "volume" },
    { 800, 265, 16, kGateAttackId,    "gate att." },
    { 880, 265, 16, kGateReleaseId,   "gate rel." },

    // Effects, each one with its own amount.
    {  80, 666, 11, kChorusRateId,     "rate" },
    { 145, 666, 11, kChorusDepthId,    "depth" },
    { 210, 666, 11, kChorusMixId,      "amount" },
    { 290, 666, 11, kPhaserRateId,     "rate" },
    { 350, 666, 11, kPhaserDepthId,    "depth" },
    { 410, 666, 11, kPhaserFeedbackId, "color" },
    { 470, 666, 11, kPhaserMixId,      "amount" },
    { 560, 666, 11, kAnimatorRateId,   "rate" },
    { 620, 666, 11, kAnimatorDepthId,  "depth" },
    { 680, 666, 11, kAnimatorFeedbackId, "feedback" },
    { 740, 666, 11, kAnimatorMixId,    "amount" },
    { 810, 666, 10, kEq250Id,          "250" },
    { 854, 666, 10, kEq500Id,          "500" },
    { 898, 666, 10, kEq1kId,           "1k" },
    { 942, 666, 10, kEq2kId,           "2k" },
    { 986, 666, 10, kEq4kId,           "4k" },
    {1046, 666, 11, kEqDoseId,         "amount" }
};

// A level for each of the four sections. They sum, so the boards stack.
constexpr SliderDef kSliders[] = {
    { 298, 222, 18, 62, kPercussiveLevelId, "perc level" },
    { 420, 150, 18, 86, kEnsembleLevelId,   "ens level" },
    { 486, 150, 18, 86, kStringsLevelId,    "str level" },
    { 552, 150, 18, 86, kVocalLevelId,      "vocal level" }
};

constexpr TabDef kTabs[] = {
    // Percussive voices: one of five, as the rotary switch of the machine.
    {  38, 94, 60, 15, kVoiceId, 0.00f, true, "piano",      kColorAmber },
    { 104, 94, 60, 15, kVoiceId, 0.25f, true, "honky",      kColorRed },
    { 170, 94, 60, 15, kVoiceId, 0.50f, true, "harpsi",     kColorGreen },
    { 236, 94, 60, 15, kVoiceId, 0.75f, true, "clar.guit.", kColorBlue },
    { 302, 94, 60, 15, kVoiceId, 1.00f, true, "clavich.",   kColorViolet },
    {  38, 116, 86, 15, kEmphasisId, 1.0f, false, "emphasis",   kColorAmber },
    { 130, 116, 92, 15, kSectionPercussiveId, 1.0f, false, "percussive", kColorAmber },

    // The three other sections on or off.
    { 402, 94, 66, 15, kSectionEnsembleId, 1.0f, false, "ensemble", kColorGreen },
    { 472, 94, 66, 15, kSectionStringsId,  1.0f, false, "strings",  kColorBlue },
    { 542, 94, 66, 15, kSectionVocalId,    1.0f, false, "vocal",    kColorViolet },

    // Master.
    { 746, 94, 104, 15, kDoubleOctaveId, 1.0f, false, "double octave", kColorAmber },
    { 854, 94,  72, 15, kBypassId,       1.0f, false, "bypass",        kColorRed },

    // Effects on or off.
    {  38, 628, 60, 15, kChorusOnId,   1.0f, false, "chorus",   kColorGreen },
    { 146, 628, 54, 15, kPhaserOnId,   1.0f, false, "phaser",   kColorBlue },
    { 206, 628, 80, 15, kPhaserModeId, 1.0f, false, "small stone", kColorViolet },
    { 338, 628, 60, 15, kAnimatorOnId, 1.0f, false, "animator", kColorAmber },
    { 438, 628, 44, 15, kEqOnId,       1.0f, false, "eq 5",     kColorRed }
};

// Parameters the panel shows without a knob, a slider or a tab: the preset
// name with its two arrows.
constexpr ParamID kPresetBarIds[] = { kPresetId };

enum class ControlKind
{
    none,
    knob,
    slider,
    tab,
    presetBar
};

constexpr int numKnobs = (int) (sizeof (kKnobs) / sizeof (kKnobs[0]));
constexpr int numSliders = (int) (sizeof (kSliders) / sizeof (kSliders[0]));
constexpr int numTabs = (int) (sizeof (kTabs) / sizeof (kTabs[0]));

// How the panel shows one parameter. none: no control, the parameter is not
// reachable from the GUI.
inline ControlKind controlKind (ParamID id)
{
    for (int i = 0; i < numKnobs; ++i)
        if (kKnobs[i].id == id)
            return ControlKind::knob;

    for (int i = 0; i < numSliders; ++i)
        if (kSliders[i].id == id)
            return ControlKind::slider;

    for (int i = 0; i < numTabs; ++i)
        if (kTabs[i].id == id)
            return ControlKind::tab;

    for (ParamID presetId : kPresetBarIds)
        if (presetId == id)
            return ControlKind::presetBar;

    return ControlKind::none;
}

inline const char* controlKindName (ControlKind kind)
{
    switch (kind)
    {
        case ControlKind::knob:      return "knob";
        case ControlKind::slider:    return "slider";
        case ControlKind::tab:       return "tab";
        case ControlKind::presetBar: return "preset bar";
        default:                     return "none";
    }
}
}
}
