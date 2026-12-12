#include "Processor.h"
#include "ParamIds.h"
#include "Presets.h"

#if POLY_HAS_GUI
#include "Editor.h"
#endif

#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ustring.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include "base/source/fstreamer.h"

#include <algorithm>
#include <cmath>
#include <cstring>

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace PolyPlugin
{
namespace
{
// Level of each section at the mixer of the machine. Every section has its own
// level parameter, so the four boards can be layered in any balance. With
// everything open the sum stays below full scale.
constexpr double sectionLevel = 0.50;   // multiplied by the level parameter

// Parameter ranges, in the units of the panel.
constexpr double attackMinMs = 1.0, attackMaxMs = 300.0;
constexpr double decayMinMs = 20.0, decayMaxMs = 8000.0;
constexpr double releaseMinMs = 20.0, releaseMaxMs = 8000.0;
constexpr double tremoloMinHz = 0.5, tremoloMaxHz = 12.0;
constexpr double stringsAttackMinMs = 20.0, stringsAttackMaxMs = 2000.0;
constexpr double chorusRateMin = 0.05, chorusRateMax = 9.0;
constexpr double phaserRateMin = 0.02, phaserRateMax = 10.0;
constexpr double animatorRateMin = 0.05, animatorRateMax = 3.0;
}

Processor::Processor()
{
    mono.assign ((size_t) maxBlock, 0.0f);
    sectionBus.assign ((size_t) maxBlock, 0.0f);
    dry.assign ((size_t) maxBlock, 0.0f);
    fxDry.assign ((size_t) maxBlock, 0.0f);
    fxSend.assign ((size_t) maxBlock, 0.0f);
}

tresult PLUGIN_API Processor::initialize (FUnknown* context)
{
    tresult result = SingleComponentEffect::initialize (context);
    if (result != kResultOk)
        return result;

    addAudioOutput (STR16 ("Main Out"), SpeakerArr::kStereo);
    addEventInput (STR16 ("MIDI In"), 16);

    parameters.addParameter (USTRING ("Tune"), USTRING ("ct"), 0, 0.5,
                             ParameterInfo::kCanAutomate, kTuneCentsId);
    parameters.addParameter (USTRING ("Double Octave"), nullptr, 1, 0.0,
                             ParameterInfo::kCanAutomate, kDoubleOctaveId);
    parameters.addParameter (USTRING ("Drift"), USTRING ("ct"), 0, 0.0,
                             ParameterInfo::kCanAutomate, kDriftId);
    parameters.addParameter (USTRING ("Vibrato Rate"), USTRING ("Hz"), 0, 0.3,
                             ParameterInfo::kCanAutomate, kVibratoRateId);
    parameters.addParameter (USTRING ("Vibrato Depth"), USTRING ("ct"), 0, 0.0,
                             ParameterInfo::kCanAutomate, kVibratoDepthId);
    parameters.addParameter (USTRING ("Volume"), USTRING ("dB"), 0, 0.909091,
                             ParameterInfo::kCanAutomate, kVolumeId);

    parameters.addParameter (USTRING ("Gate Attack"), USTRING ("ms"), 0, 0.2978,
                             ParameterInfo::kCanAutomate, kGateAttackId);
    parameters.addParameter (USTRING ("Gate Release"), USTRING ("ms"), 0, 0.4376,
                             ParameterInfo::kCanAutomate, kGateReleaseId);

    // Percussive section: voice, emphasis, brilliance and the A.D.S.R.
    parameters.addParameter (USTRING ("Voice"), nullptr, 4, 0.0,
                             ParameterInfo::kCanAutomate, kVoiceId);
    parameters.addParameter (USTRING ("Emphasis"), nullptr, 1, 0.0,
                             ParameterInfo::kCanAutomate, kEmphasisId);
    parameters.addParameter (USTRING ("Brilliance"), USTRING ("dB"), 0, 0.5,
                             ParameterInfo::kCanAutomate, kBrillianceId);
    parameters.addParameter (USTRING ("Attack"), USTRING ("ms"), 0, 0.282,
                             ParameterInfo::kCanAutomate, kAttackId);
    parameters.addParameter (USTRING ("Decay"), USTRING ("ms"), 0, 0.5,
                             ParameterInfo::kCanAutomate, kDecayId);
    parameters.addParameter (USTRING ("Sustain"), nullptr, 0, 0.4,
                             ParameterInfo::kCanAutomate, kSustainId);
    parameters.addParameter (USTRING ("Release"), USTRING ("ms"), 0, 0.3843,
                             ParameterInfo::kCanAutomate, kReleaseId);
    parameters.addParameter (USTRING ("Tremolo Rate"), USTRING ("Hz"), 0, 0.7246,
                             ParameterInfo::kCanAutomate, kTremoloRateId);
    parameters.addParameter (USTRING ("Tremolo Depth"), nullptr, 0, 0.0,
                             ParameterInfo::kCanAutomate, kTremoloDepthId);

    // The other three sections.
    parameters.addParameter (USTRING ("Percussive Level"), nullptr, 0, 0.7,
                             ParameterInfo::kCanAutomate, kPercussiveLevelId);
    parameters.addParameter (USTRING ("Ensemble Level"), nullptr, 0, 0.5,
                             ParameterInfo::kCanAutomate, kEnsembleLevelId);
    parameters.addParameter (USTRING ("Strings Level"), nullptr, 0, 0.5,
                             ParameterInfo::kCanAutomate, kStringsLevelId);
    parameters.addParameter (USTRING ("Vocal Level"), nullptr, 0, 0.5,
                             ParameterInfo::kCanAutomate, kVocalLevelId);
    parameters.addParameter (USTRING ("Strings Attack"), USTRING ("ms"), 0, 0.6215,
                             ParameterInfo::kCanAutomate, kStringsAttackId);

    // Effects. Off by default: the machine alone stays the machine.
    parameters.addParameter (USTRING ("Preset"), nullptr, 6, 0.0,
                             ParameterInfo::kCanAutomate, kPresetId);
    parameters.addParameter (USTRING ("Chorus"), nullptr, 1, 0.0,
                             ParameterInfo::kCanAutomate, kChorusOnId);
    parameters.addParameter (USTRING ("Chorus Rate"), USTRING ("Hz"), 0, 0.479,
                             ParameterInfo::kCanAutomate, kChorusRateId);
    parameters.addParameter (USTRING ("Chorus Depth"), nullptr, 0, 0.5,
                             ParameterInfo::kCanAutomate, kChorusDepthId);
    parameters.addParameter (USTRING ("Chorus Amount"), nullptr, 0, 0.45,
                             ParameterInfo::kCanAutomate, kChorusMixId);
    parameters.addParameter (USTRING ("Phaser"), nullptr, 1, 0.0,
                             ParameterInfo::kCanAutomate, kPhaserOnId);
    parameters.addParameter (USTRING ("Phaser Mode"), nullptr, 1, 0.0,
                             ParameterInfo::kCanAutomate, kPhaserModeId);
    parameters.addParameter (USTRING ("Phaser Rate"), USTRING ("Hz"), 0, 0.482,
                             ParameterInfo::kCanAutomate, kPhaserRateId);
    parameters.addParameter (USTRING ("Phaser Depth"), nullptr, 0, 1.0,
                             ParameterInfo::kCanAutomate, kPhaserDepthId);
    parameters.addParameter (USTRING ("Phaser Feedback"), nullptr, 0, 0.2,
                             ParameterInfo::kCanAutomate, kPhaserFeedbackId);
    parameters.addParameter (USTRING ("Phaser Amount"), nullptr, 0, 0.5,
                             ParameterInfo::kCanAutomate, kPhaserMixId);
    parameters.addParameter (USTRING ("Animator"), nullptr, 1, 0.0,
                             ParameterInfo::kCanAutomate, kAnimatorOnId);
    parameters.addParameter (USTRING ("Animator Rate"), USTRING ("Hz"), 0, 0.5625,
                             ParameterInfo::kCanAutomate, kAnimatorRateId);
    parameters.addParameter (USTRING ("Animator Depth"), nullptr, 0, 0.5,
                             ParameterInfo::kCanAutomate, kAnimatorDepthId);
    parameters.addParameter (USTRING ("Animator Feedback"), nullptr, 0, 0.2,
                             ParameterInfo::kCanAutomate, kAnimatorFeedbackId);
    parameters.addParameter (USTRING ("Animator Amount"), nullptr, 0, 0.35,
                             ParameterInfo::kCanAutomate, kAnimatorMixId);
    parameters.addParameter (USTRING ("EQ"), nullptr, 1, 0.0,
                             ParameterInfo::kCanAutomate, kEqOnId);
    parameters.addParameter (USTRING ("EQ 250"), USTRING ("dB"), 0, 0.5,
                             ParameterInfo::kCanAutomate, kEq250Id);
    parameters.addParameter (USTRING ("EQ 500"), USTRING ("dB"), 0, 0.5,
                             ParameterInfo::kCanAutomate, kEq500Id);
    parameters.addParameter (USTRING ("EQ 1k"), USTRING ("dB"), 0, 0.5,
                             ParameterInfo::kCanAutomate, kEq1kId);
    parameters.addParameter (USTRING ("EQ 2k"), USTRING ("dB"), 0, 0.5,
                             ParameterInfo::kCanAutomate, kEq2kId);
    parameters.addParameter (USTRING ("EQ 4k"), USTRING ("dB"), 0, 0.5,
                             ParameterInfo::kCanAutomate, kEq4kId);
    parameters.addParameter (USTRING ("EQ Amount"), nullptr, 0, 1.0,
                             ParameterInfo::kCanAutomate, kEqDoseId);

    parameters.addParameter (USTRING ("Percussive"), nullptr, 1, 1.0,
                             ParameterInfo::kCanAutomate, kSectionPercussiveId);
    parameters.addParameter (USTRING ("Ensemble"), nullptr, 1, 1.0,
                             ParameterInfo::kCanAutomate, kSectionEnsembleId);
    parameters.addParameter (USTRING ("Strings"), nullptr, 1, 1.0,
                             ParameterInfo::kCanAutomate, kSectionStringsId);
    parameters.addParameter (USTRING ("Vocal Chorus"), nullptr, 1, 1.0,
                             ParameterInfo::kCanAutomate, kSectionVocalId);

    parameters.addParameter (USTRING ("Bypass"), nullptr, 1, 0.0,
                             ParameterInfo::kCanAutomate | ParameterInfo::kIsBypass, kBypassId);

    // Copy the default of every parameter into the DSP, so the sound does not
    // depend on the host sending the defaults back.
    applyParameter (kTuneCentsId, 0.5);
    applyParameter (kDoubleOctaveId, 0.0);
    applyParameter (kDriftId, 0.0);
    applyParameter (kVibratoRateId, 0.3);
    applyParameter (kVibratoDepthId, 0.0);
    applyParameter (kVolumeId, 0.909091);
    applyParameter (kGateAttackId, 0.2978);
    applyParameter (kGateReleaseId, 0.4376);
    applyParameter (kVoiceId, 0.0);
    applyParameter (kEmphasisId, 0.0);
    applyParameter (kBrillianceId, 0.5);
    applyParameter (kAttackId, 0.282);
    applyParameter (kDecayId, 0.5);
    applyParameter (kSustainId, 0.4);
    applyParameter (kReleaseId, 0.3843);
    applyParameter (kTremoloRateId, 0.7246);
    applyParameter (kTremoloDepthId, 0.0);
    applyParameter (kPercussiveLevelId, 0.7);
    applyParameter (kEnsembleLevelId, 0.5);
    applyParameter (kStringsLevelId, 0.5);
    applyParameter (kVocalLevelId, 0.5);
    applyParameter (kStringsAttackId, 0.6215);
    applyParameter (kPresetId, 0.0);
    applyParameter (kChorusOnId, 0.0);
    applyParameter (kChorusRateId, 0.479);
    applyParameter (kChorusDepthId, 0.5);
    applyParameter (kChorusMixId, 0.45);
    applyParameter (kPhaserOnId, 0.0);
    applyParameter (kPhaserModeId, 0.0);
    applyParameter (kPhaserRateId, 0.482);
    applyParameter (kPhaserDepthId, 1.0);
    applyParameter (kPhaserFeedbackId, 0.2);
    applyParameter (kPhaserMixId, 0.5);
    applyParameter (kAnimatorOnId, 0.0);
    applyParameter (kAnimatorRateId, 0.5625);
    applyParameter (kAnimatorDepthId, 0.5);
    applyParameter (kAnimatorFeedbackId, 0.2);
    applyParameter (kAnimatorMixId, 0.35);
    applyParameter (kEqOnId, 0.0);
    applyParameter (kEq250Id, 0.5);
    applyParameter (kEq500Id, 0.5);
    applyParameter (kEq1kId, 0.5);
    applyParameter (kEq2kId, 0.5);
    applyParameter (kEq4kId, 0.5);
    applyParameter (kEqDoseId, 1.0);
    applyParameter (kSectionPercussiveId, 1.0);
    applyParameter (kSectionEnsembleId, 1.0);
    applyParameter (kSectionStringsId, 1.0);
    applyParameter (kSectionVocalId, 1.0);
    applyParameter (kBypassId, 0.0);

    return kResultOk;
}

tresult PLUGIN_API Processor::setActive (TBool state)
{
    chain.reset();
    master.reset();
    percussive.reset();
    ensemble.reset();
    strings.reset();
    vocal.reset();
    chorus.reset();
    phaser.reset();
    animator.reset();
    equalizer.reset();

    if (state)
    {
        master.prepare (sampleRate);
        chain.prepare (sampleRate);
        mixer.prepare (sampleRate);
        percussive.prepare (sampleRate);
        ensemble.prepare (sampleRate, poly::SectionUnit::ensembleVoicing());
        strings.prepare (sampleRate, poly::SectionUnit::stringsVoicing());
        vocal.prepare (sampleRate, poly::SectionUnit::vocalVoicing());
        strings.setAttack (stringsAttackMs);
        chorus.prepare (sampleRate);
        phaser.prepare (sampleRate);
        animator.prepare (sampleRate);
        equalizer.prepare (sampleRate);
        chorus.setRate (chorusRate);
        chorus.setDepth (chorusDepth);
        // The effects run in parallel: each one is fully wet here, and the
        // amount parameter decides how much of it comes back to the mix.
        chorus.setMix (1.0);
        phaser.setMix (1.0);
        animator.setMix (1.0);
    }

    return SingleComponentEffect::setActive (state);
}

tresult PLUGIN_API Processor::setupProcessing (ProcessSetup& setup)
{
    sampleRate = setup.sampleRate > 0.0 ? setup.sampleRate : 48000.0;
    master.prepare (sampleRate);
    chain.prepare (sampleRate);
    mixer.prepare (sampleRate);
    percussive.prepare (sampleRate);
    ensemble.prepare (sampleRate, poly::SectionUnit::ensembleVoicing());
    strings.prepare (sampleRate, poly::SectionUnit::stringsVoicing());
    vocal.prepare (sampleRate, poly::SectionUnit::vocalVoicing());
    strings.setAttack (stringsAttackMs);
    chorus.prepare (sampleRate);
    phaser.prepare (sampleRate);
    animator.prepare (sampleRate);
    equalizer.prepare (sampleRate);
    chorus.setRate (chorusRate);
    chorus.setDepth (chorusDepth);
    chorus.setMix (1.0);
    phaser.setMix (1.0);
    animator.setMix (1.0);

    const size_t block = (size_t) setup.maxSamplesPerBlock;

    if (mono.size() < block)
        mono.assign (block, 0.0f);

    if (sectionBus.size() < block)
        sectionBus.assign (block, 0.0f);

    if (dry.size() < block)
        dry.assign (block, 0.0f);

    if (fxDry.size() < block)
        fxDry.assign (block, 0.0f);

    if (fxSend.size() < block)
        fxSend.assign (block, 0.0f);

    return SingleComponentEffect::setupProcessing (setup);
}

void Processor::applyPreset (int index)
{
    if (applyingPreset)
        return;

    int count = 0;
    const Preset* presets = factoryPresets (count);

    if (index < 0 || index >= count)
        index = 0;

    applyingPreset = true;

    // Start from the defaults of every parameter, then add the preset.
    static const struct { ParamID id; ParamValue value; } base[] = {
        { kTuneCentsId, 0.5 }, { kDoubleOctaveId, 0.0 }, { kDriftId, 0.0 },
        { kVibratoRateId, 0.3 }, { kVibratoDepthId, 0.0 }, { kVolumeId, 0.909091 },
        { kGateAttackId, 0.2978 }, { kGateReleaseId, 0.4376 },
        { kVoiceId, 0.0 }, { kEmphasisId, 0.0 }, { kBrillianceId, 0.5 },
        { kAttackId, 0.282 }, { kDecayId, 0.5 }, { kSustainId, 0.4 }, { kReleaseId, 0.3843 },
        { kTremoloRateId, 0.7246 }, { kTremoloDepthId, 0.0 },
        { kPercussiveLevelId, 0.7 },
        { kEnsembleLevelId, 0.5 }, { kStringsLevelId, 0.5 }, { kVocalLevelId, 0.5 },
        { kStringsAttackId, 0.6215 },
        { kChorusOnId, 0.0 }, { kChorusRateId, 0.479 }, { kChorusDepthId, 0.5 }, { kChorusMixId, 0.45 },
        { kPhaserOnId, 0.0 }, { kPhaserModeId, 0.0 }, { kPhaserRateId, 0.482 },
        { kPhaserDepthId, 1.0 }, { kPhaserFeedbackId, 0.2 }, { kPhaserMixId, 0.5 },
        { kAnimatorOnId, 0.0 }, { kAnimatorRateId, 0.5625 }, { kAnimatorDepthId, 0.5 },
        { kAnimatorFeedbackId, 0.2 }, { kAnimatorMixId, 0.35 },
        { kEqOnId, 0.0 }, { kEq250Id, 0.5 }, { kEq500Id, 0.5 }, { kEq1kId, 0.5 },
        { kEq2kId, 0.5 }, { kEq4kId, 0.5 }, { kEqDoseId, 1.0 },
        { kSectionPercussiveId, 1.0 }, { kSectionEnsembleId, 1.0 },
        { kSectionStringsId, 1.0 }, { kSectionVocalId, 1.0 }
    };

    for (const auto& b : base)
        setParamNormalized (b.id, b.value);

    const Preset& p = presets[index];
    for (int i = 0; i < p.count; ++i)
        setParamNormalized (p.values[i].id, p.values[i].value);

    applyingPreset = false;
}

void Processor::applyEnvelopeParameters()
{
    percussive.setEnvelope (adsrAttackMs, adsrDecayMs, adsrSustain, adsrReleaseMs);
}

void Processor::applyParameter (ParamID tag, ParamValue value)
{
    const double v = (double) value;

    switch (tag)
    {
        case kTuneCentsId:        master.setTuningCents ((v - 0.5) * 100.0); break;
        case kDoubleOctaveId:     chain.setDoubleOctave (value >= 0.5); break;
        case kDriftId:            master.setDriftCents (v * 10.0); break;
        case kVibratoRateId:      master.setVibrato (0.1 + v * 9.9, 0.0); break;
        case kVibratoDepthId:     master.setVibrato (0.1, v * 50.0); break;
        case kVolumeId:           outputGain = (float) std::pow (10.0, (-60.0 + v * 66.0) / 20.0); break;

        case kGateAttackId:       attackMs = 0.5 * std::pow (40.0, v);
                                  chain.setGateTimes (attackMs, releaseMs); break;
        case kGateReleaseId:      releaseMs = 5.0 * std::pow (60.0, v);
                                  chain.setGateTimes (attackMs, releaseMs); break;

        case kVoiceId:            percussive.setVoice ((int) std::lround (v * (double) (poly::PercussiveSection::numVoices - 1))); break;
        case kEmphasisId:         percussive.setEmphasis (value >= 0.5); break;
        case kBrillianceId:       percussive.setBrilliance ((v - 0.5) * 24.0); break;

        case kAttackId:           adsrAttackMs = attackMinMs * std::pow (attackMaxMs / attackMinMs, v);
                                  applyEnvelopeParameters(); break;
        case kDecayId:            adsrDecayMs = decayMinMs * std::pow (decayMaxMs / decayMinMs, v);
                                  applyEnvelopeParameters(); break;
        case kSustainId:          adsrSustain = v;
                                  applyEnvelopeParameters(); break;
        case kReleaseId:          adsrReleaseMs = releaseMinMs * std::pow (releaseMaxMs / releaseMinMs, v);
                                  applyEnvelopeParameters(); break;

        case kTremoloRateId:      tremoloRate = tremoloMinHz * std::pow (tremoloMaxHz / tremoloMinHz, v);
                                  percussive.setTremolo (tremoloRate, tremoloDepth); break;
        case kTremoloDepthId:     tremoloDepth = v;
                                  percussive.setTremolo (tremoloRate, tremoloDepth); break;

        case kPercussiveLevelId:  percussiveLevel = v; break;
        case kEnsembleLevelId:    ensembleLevel = v; break;
        case kStringsLevelId:     stringsLevel = v; break;
        case kVocalLevelId:       vocalLevel = v; break;
        case kStringsAttackId:    stringsAttackMs = stringsAttackMinMs
                                      * std::pow (stringsAttackMaxMs / stringsAttackMinMs, v);
                                  strings.setAttack (stringsAttackMs); break;

        case kPresetId:           applyPreset ((int) std::lround (v * 6.0)); break;
        case kChorusOnId:         chorusOn = value >= 0.5; break;
        case kChorusRateId:       chorusRate = chorusRateMin * std::pow (chorusRateMax / chorusRateMin, v);
                                  chorus.setRate (chorusRate); break;
        case kChorusDepthId:      chorusDepth = v; chorus.setDepth (v); break;
        case kChorusMixId:        chorusDose = v; break;

        case kPhaserOnId:         phaserOn = value >= 0.5; break;
        case kPhaserModeId:       phaserMode = value >= 0.5 ? 1 : 0;
                                  phaser.setMode (phaserMode); break;
        case kPhaserRateId:       phaserRate = phaserRateMin * std::pow (phaserRateMax / phaserRateMin, v);
                                  phaser.setRate (phaserRate); break;
        case kPhaserDepthId:      phaserDepth = v; phaser.setDepth (v); break;
        case kPhaserFeedbackId:   phaserFeedback = v; phaser.setFeedback (v); break;
        case kPhaserMixId:        phaserDose = v; break;

        case kAnimatorOnId:       animatorOn = value >= 0.5; break;
        case kAnimatorRateId:     animatorRate = animatorRateMin * std::pow (animatorRateMax / animatorRateMin, v);
                                  animator.setRate (animatorRate); break;
        case kAnimatorDepthId:    animatorDepth = v; animator.setDepth (v); break;
        case kAnimatorFeedbackId: animatorFeedback = v; animator.setFeedback (v); break;
        case kAnimatorMixId:      animatorDose = v; break;

        case kEqOnId:             eqOn = value >= 0.5; break;
        case kEq250Id:            eqGainDb[0] = (v - 0.5) * 24.0; equalizer.setGain (0, eqGainDb[0]); break;
        case kEq500Id:            eqGainDb[1] = (v - 0.5) * 24.0; equalizer.setGain (1, eqGainDb[1]); break;
        case kEq1kId:             eqGainDb[2] = (v - 0.5) * 24.0; equalizer.setGain (2, eqGainDb[2]); break;
        case kEq2kId:             eqGainDb[3] = (v - 0.5) * 24.0; equalizer.setGain (3, eqGainDb[3]); break;
        case kEq4kId:             eqGainDb[4] = (v - 0.5) * 24.0; equalizer.setGain (4, eqGainDb[4]); break;
        case kEqDoseId:           eqDose = v; break;

        case kSectionPercussiveId: sectionOn[0] = value >= 0.5; break;
        case kSectionEnsembleId:   sectionOn[1] = value >= 0.5; break;
        case kSectionStringsId:    sectionOn[2] = value >= 0.5; break;
        case kSectionVocalId:      sectionOn[3] = value >= 0.5; break;

        case kBypassId:           bypassed = value >= 0.5; break;
        default: break;
    }
}

tresult PLUGIN_API Processor::setParamNormalized (ParamID tag, ParamValue value)
{
    const tresult result = SingleComponentEffect::setParamNormalized (tag, value);
    applyParameter (tag, value);
    return result;
}

void Processor::guiNoteOn (int pitch)
{
    if (pitch < 0 || pitch > 127)
        return;

    const int write = guiWrite.load (std::memory_order_relaxed);
    guiQueue[write % guiQueueSize] = GuiNote { pitch, true };
    guiWrite.store (write + 1, std::memory_order_release);
}

void Processor::guiNoteOff (int pitch)
{
    if (pitch < 0 || pitch > 127)
        return;

    const int write = guiWrite.load (std::memory_order_relaxed);
    guiQueue[write % guiQueueSize] = GuiNote { pitch, false };
    guiWrite.store (write + 1, std::memory_order_release);
}

void Processor::handleEvent (const Event& event)
{
    switch (event.type)
    {
        case Event::kNoteOnEvent:
        {
            const int key = poly::DividerChain::midiToKey (event.noteOn.pitch);
            if (key >= 0)
            {
                chain.setKeyOn (key, true);
                pendingNoteOn = true;
            }
            break;
        }

        case Event::kNoteOffEvent:
        {
            const int key = poly::DividerChain::midiToKey (event.noteOff.pitch);
            if (key >= 0)
                chain.setKeyOn (key, false);
            break;
        }

        case Event::kLegacyMIDICCOutEvent:
        {
            // Pitch bend arrives as legacy MIDI CC. kPitchBend = 129.
            const LegacyMIDICCOutEvent& cc = event.midiCCOut;
            if (cc.controlNumber == ControllerNumbers::kPitchBend)
            {
                const int value = ((int) cc.value2 << 7) | ((int) cc.value & 0x7F);
                master.setPitchBend ((double) (value - 8192) / 8192.0);
            }
            break;
        }

        default:
            break;
    }
}

tresult PLUGIN_API Processor::process (ProcessData& data)
{
    if (IParameterChanges* changes = data.inputParameterChanges)
    {
        const int32 count = changes->getParameterCount();
        for (int32 i = 0; i < count; ++i)
        {
            if (IParamValueQueue* queue = changes->getParameterData (i))
            {
                const int32 numPoints = queue->getPointCount();
                if (numPoints > 0)
                {
                    ParamValue value = 0.0;
                    int32 sampleOffset = 0;
                    if (queue->getPoint (numPoints - 1, sampleOffset, value) == kResultTrue)
                    {
                        applyParameter (queue->getParameterId(), value);
                        setParamNormalized (queue->getParameterId(), value);
                    }
                }
            }
        }
    }

    // Notes from the editor keyboard, played at the start of the block.
    {
        const int write = guiWrite.load (std::memory_order_acquire);
        while (guiRead != write)
        {
            const GuiNote note = guiQueue[guiRead % guiQueueSize];
            ++guiRead;

            const int key = poly::DividerChain::midiToKey (note.pitch);
            if (key >= 0)
            {
                chain.setKeyOn (key, note.on);
                if (note.on)
                    pendingNoteOn = true;
            }
        }
    }

    if (IEventList* events = data.inputEvents)
    {
        const int32 count = events->getEventCount();
        Event event;
        for (int32 i = 0; i < count; ++i)
            if (events->getEvent (i, event) == kResultTrue)
                handleEvent (event);
    }

    const int32 numSamples = data.numSamples;

    if (numSamples > 0 && (int) mono.size() >= (int) numSamples
        && (int) sectionBus.size() >= (int) numSamples
        && (int) dry.size() >= (int) numSamples
        && (int) fxDry.size() >= (int) numSamples
        && (int) fxSend.size() >= (int) numSamples)
    {
        std::fill (mono.begin(), mono.begin() + numSamples, 0.0f);

        if (! bypassed)
        {
            // One envelope for each section board, all driven by the keyboard.
            const bool held = chain.getNumHeldKeys() > 0;
            percussive.setGate (held);
            ensemble.setGate (held);
            strings.setGate (held);
            vocal.setGate (held);

            if (pendingNoteOn)
            {
                percussive.noteOn();
                ensemble.noteOn();
                strings.noteOn();
                vocal.noteOn();
                pendingNoteOn = false;
            }

            // The tone stays alive while a section envelope is still releasing,
            // so the release control of the panel works.
            const bool releasing = percussive.getEnvelope() > 1.0e-4
                                   || strings.getEnvelope() > 1.0e-4
                                   || ensemble.getEnvelope() > 1.0e-4
                                   || vocal.getEnvelope() > 1.0e-4;
            chain.setGateHold (held || releasing);

            chain.addToBuffer (mono.data(), numSamples, master);

            // Summing mixer: keeps one note and a full chord in the same range.
            mixer.setNumVoices (chain.getNumHeldKeys());
            mixer.process (mono.data(), numSamples);

            // Keep the dry tone: every section takes a copy of it.
            std::copy (mono.begin(), mono.begin() + numSamples, dry.begin());
            std::fill (mono.begin(), mono.begin() + numSamples, 0.0f);

            // Percussive: voice filters, A.D.S.R., V.C.A. and tremolo.
            if (sectionOn[0])
            {
                std::copy (dry.begin(), dry.begin() + numSamples, sectionBus.begin());
                percussive.process (sectionBus.data(), numSamples);

                for (int32 s = 0; s < numSamples; ++s)
                    mono[(size_t) s] += (float) ((double) sectionBus[(size_t) s] * percussiveLevel);
            }

            // Ensemble, Strings and Vocal chorus.
            poly::SectionUnit* units[3] = { &ensemble, &strings, &vocal };
            const double levels[3] = { ensembleLevel, stringsLevel, vocalLevel };

            for (int u = 0; u < 3; ++u)
            {
                if (! sectionOn[u + 1])
                    continue;

                std::copy (dry.begin(), dry.begin() + numSamples, sectionBus.begin());
                units[u]->process (sectionBus.data(), numSamples);

                const double gain = sectionLevel * levels[u];
                for (int32 s = 0; s < numSamples; ++s)
                    mono[(size_t) s] += (float) ((double) sectionBus[(size_t) s] * gain);
            }

            for (int32 s = 0; s < numSamples; ++s)
                mono[(size_t) s] = (float) poly::Mixer::softKnee ((double) mono[(size_t) s]);

            // Effects in parallel. Each one gets its own copy of the machine
            // signal and comes back with its own amount. The dry signal is
            // always in the mix, so the machine alone stays the machine.
            std::copy (mono.begin(), mono.begin() + numSamples, fxDry.begin());

            auto addEffect = [&] (auto& unit, double dose)
            {
                if (dose <= 0.0)
                    return;

                std::copy (fxDry.begin(), fxDry.begin() + numSamples, fxSend.begin());
                unit.process (fxSend.data(), numSamples);

                for (int32 s = 0; s < numSamples; ++s)
                    mono[(size_t) s] += (float) ((double) fxSend[(size_t) s] * dose);
            };

            if (chorusOn)
                addEffect (chorus, chorusDose);

            if (phaserOn)
                addEffect (phaser, phaserDose);

            if (animatorOn)
                addEffect (animator, animatorDose);

            if (eqOn)
                addEffect (equalizer, eqDose);

            // The sum of the dry signal and the effects can go over full
            // scale, so the same soft knee of the mixer closes the chain.
            for (int32 s = 0; s < numSamples; ++s)
                mono[(size_t) s] = (float) poly::Mixer::softKnee ((double) mono[(size_t) s]);
        }

        for (int32 bus = 0; bus < data.numOutputs; ++bus)
        {
            AudioBusBuffers& out = data.outputs[bus];

            if (out.numChannels == 0)
                continue;

            for (int32 ch = 0; ch < out.numChannels; ++ch)
            {
                if (data.symbolicSampleSize == kSample32)
                {
                    Sample32* dst = out.channelBuffers32[ch];
                    if (dst == nullptr)
                        continue;
                    for (int32 s = 0; s < numSamples; ++s)
                        dst[s] = mono[(size_t) s] * outputGain;
                }
                else
                {
                    Sample64* dst = out.channelBuffers64[ch];
                    if (dst == nullptr)
                        continue;
                    for (int32 s = 0; s < numSamples; ++s)
                        dst[s] = (Sample64) mono[(size_t) s] * (Sample64) outputGain;
                }
            }
        }
    }

    return kResultOk;
}

#if POLY_HAS_GUI
IPlugView* PLUGIN_API Processor::createView (const char* name)
{
    if (name != nullptr && std::strcmp (name, ViewType::kEditor) == 0)
        return new PolyEditor (this);

    return nullptr;
}
#endif

tresult PLUGIN_API Processor::setState (IBStream* state)
{
    if (state == nullptr)
        return kResultFalse;

    IBStreamer streamer (state, kLittleEndian);

    const ParamID ids[] = { kTuneCentsId, kDoubleOctaveId, kDriftId,
                            kVibratoRateId, kVibratoDepthId, kVolumeId,
                            kGateAttackId, kGateReleaseId,
                            kVoiceId, kEmphasisId, kBrillianceId,
                            kAttackId, kDecayId, kSustainId, kReleaseId,
                            kTremoloRateId, kTremoloDepthId,
                            kEnsembleLevelId, kStringsLevelId, kVocalLevelId,
                            kStringsAttackId, kPresetId, kChorusOnId, kChorusRateId,
                            kChorusDepthId, kChorusMixId, kPhaserOnId, kPhaserModeId,
                            kPhaserRateId, kPhaserDepthId, kPhaserFeedbackId, kPhaserMixId,
                            kAnimatorOnId, kAnimatorRateId, kAnimatorDepthId,
                            kAnimatorFeedbackId, kAnimatorMixId, kEqOnId, kEq250Id,
                            kEq500Id, kEq1kId, kEq2kId, kEq4kId,
                            kSectionPercussiveId, kSectionEnsembleId,
                            kSectionStringsId, kSectionVocalId,
                            kBypassId, kEqDoseId, kPercussiveLevelId };

    for (ParamID id : ids)
    {
        float saved = 0.0f;
        // A state saved by an older build can end before the last parameter.
        if (streamer.readFloat (saved) == false)
            break;
        setParamNormalized (id, (ParamValue) saved);
    }

    return kResultOk;
}

tresult PLUGIN_API Processor::getState (IBStream* state)
{
    if (state == nullptr)
        return kResultFalse;

    IBStreamer streamer (state, kLittleEndian);

    const ParamID ids[] = { kTuneCentsId, kDoubleOctaveId, kDriftId,
                            kVibratoRateId, kVibratoDepthId, kVolumeId,
                            kGateAttackId, kGateReleaseId,
                            kVoiceId, kEmphasisId, kBrillianceId,
                            kAttackId, kDecayId, kSustainId, kReleaseId,
                            kTremoloRateId, kTremoloDepthId,
                            kEnsembleLevelId, kStringsLevelId, kVocalLevelId,
                            kStringsAttackId, kPresetId, kChorusOnId, kChorusRateId,
                            kChorusDepthId, kChorusMixId, kPhaserOnId, kPhaserModeId,
                            kPhaserRateId, kPhaserDepthId, kPhaserFeedbackId, kPhaserMixId,
                            kAnimatorOnId, kAnimatorRateId, kAnimatorDepthId,
                            kAnimatorFeedbackId, kAnimatorMixId, kEqOnId, kEq250Id,
                            kEq500Id, kEq1kId, kEq2kId, kEq4kId,
                            kSectionPercussiveId, kSectionEnsembleId,
                            kSectionStringsId, kSectionVocalId,
                            kBypassId, kEqDoseId, kPercussiveLevelId };

    for (ParamID id : ids)
    {
        const float value = (float) getParamNormalized (id);
        if (streamer.writeFloat (value) == false)
            return kResultFalse;
    }

    return kResultOk;
}
}
