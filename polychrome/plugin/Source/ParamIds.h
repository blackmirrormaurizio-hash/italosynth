#pragma once
#include "pluginterfaces/vst/vsttypes.h"

namespace PolyPlugin
{
// Parameter tags. Ids keep growing with the blocks; the host stores only the
// values, so the order inside the enum does not matter as long as an id is
// never reused for a different meaning.
enum : Steinberg::Vst::ParamID
{
    kTuneCentsId = 100,
    kDoubleOctaveId,
    kDriftId,
    kVibratoRateId,
    kVibratoDepthId,
    kVolumeId,
    kGateAttackId,
    kGateReleaseId,
    kVoiceId,
    kEmphasisId,
    kBrillianceId,
    kAttackId,
    kDecayId,
    kSustainId,
    kReleaseId,
    kTremoloRateId,
    kTremoloDepthId,
    kEnsembleLevelId,
    kStringsLevelId,
    kVocalLevelId,
    kStringsAttackId,
    kPresetId,
    kChorusOnId,
    kChorusRateId,
    kChorusDepthId,
    kChorusMixId,
    kPhaserOnId,
    kPhaserModeId,
    kPhaserRateId,
    kPhaserDepthId,
    kPhaserFeedbackId,
    kPhaserMixId,
    kAnimatorOnId,
    kAnimatorRateId,
    kAnimatorDepthId,
    kAnimatorFeedbackId,
    kAnimatorMixId,
    kEqOnId,
    kEq250Id,
    kEq500Id,
    kEq1kId,
    kEq2kId,
    kEq4kId,
    kSectionPercussiveId,
    kSectionEnsembleId,
    kSectionStringsId,
    kSectionVocalId,
    kBypassId,
    kEqDoseId,
    kPercussiveLevelId
};
}
