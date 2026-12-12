#include "public.sdk/source/main/pluginfactory.h"
#include "Processor.h"
#include "pluginterfaces/base/fplatform.h"

// The name of the plugin. It does not use the Farfisa trademark.
#define stringPluginName "Italosynth"
#define stringCompanyName "Freebuff Audio"
#define stringCompanyWeb "https://example.com"
#define stringCompanyEmail "mailto:info@example.com"
#define stringPluginVersion "0.1.0"

static const Steinberg::FUID kProcessorUID (0x506f6c79, 0x6368726f, 0x6d650001, 0x00000001);

using namespace Steinberg;
using namespace Steinberg::Vst;

BEGIN_FACTORY_DEF (stringCompanyName, stringCompanyWeb, stringCompanyEmail)

    DEF_CLASS2 (INLINE_UID_FROM_FUID (kProcessorUID),
                PClassInfo::kManyInstances,
                kVstAudioEffectClass,
                stringPluginName,
                Vst::kDistributable,
                "Instrument|Synth",
                stringPluginVersion,
                kVstVersionString,
                PolyPlugin::Processor::createInstance)

END_FACTORY
