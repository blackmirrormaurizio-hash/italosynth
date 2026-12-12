#pragma once
#include <atomic>
#include <vector>
#include "public.sdk/source/vst/vstsinglecomponenteffect.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "dsp/DividerChain.h"
#include "dsp/MasterOscillator.h"
#include "dsp/Mixer.h"
#include "dsp/KeyGate.h"
#include "dsp/PercussiveSection.h"
#include "dsp/SectionUnit.h"
#include "dsp/ChorusBbd.h"
#include "dsp/Phaser.h"
#include "dsp/Animator.h"
#include "dsp/Equalizer5.h"

namespace PolyPlugin
{
// Single component: processor and edit controller in one class.
// Blocks done: master oscillator, divider chain, TDA1008 gate, mixer, and the
// percussive section (voice filters, A.D.S.R., V.C.A., tremolo).
// Still to come: ensemble, strings and vocal chorus sections, then the effects.
class Processor : public Steinberg::Vst::SingleComponentEffect
{
public:
    Processor();

    static Steinberg::FUnknown* createInstance (void* context)
    {
        (void) context;
        return static_cast<Steinberg::Vst::IAudioProcessor*> (new Processor());
    }

    Steinberg::tresult PLUGIN_API initialize (Steinberg::FUnknown* context) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setActive (Steinberg::TBool state) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setupProcessing (Steinberg::Vst::ProcessSetup& setup) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API process (Steinberg::Vst::ProcessData& data) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setState (Steinberg::IBStream* state) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API getState (Steinberg::IBStream* state) SMTG_OVERRIDE;

    Steinberg::tresult PLUGIN_API setParamNormalized (Steinberg::Vst::ParamID tag,
                                                      Steinberg::Vst::ParamValue value) SMTG_OVERRIDE;

    // Notes from the virtual keyboard of the editor. The editor runs on the
    // user interface thread, so the notes go through a small lock-free queue
    // and the audio thread plays them at the start of the next block.
    void guiNoteOn (int pitch);
    void guiNoteOff (int pitch);

#if POLY_HAS_GUI
    Steinberg::IPlugView* PLUGIN_API createView (const char* name) SMTG_OVERRIDE;
#endif

private:
    void applyParameter (Steinberg::Vst::ParamID tag, Steinberg::Vst::ParamValue value);
    void handleEvent (const Steinberg::Vst::Event& event);
    void applyEnvelopeParameters();
    void applyPreset (int index);

    poly::MasterOscillator master;
    poly::DividerChain chain;
    poly::Mixer mixer;
    poly::PercussiveSection percussive;
    poly::SectionUnit ensemble;
    poly::SectionUnit strings;
    poly::SectionUnit vocal;
    poly::ChorusBbd chorus;
    poly::Phaser phaser;
    poly::Animator animator;
    poly::Equalizer5 equalizer;

    std::vector<float> mono;
    std::vector<float> sectionBus;
    std::vector<float> dry;
    std::vector<float> fxDry;     // machine signal, the send of every effect
    std::vector<float> fxSend;    // copy for one effect

    double sampleRate = 48000.0;

    double attackMs = 5.0;        // gate attack of the TDA1008, milliseconds
    double releaseMs = 30.0;      // gate release, milliseconds

    // A.D.S.R. of the percussive board (PA-1106, DWG 7).
    double adsrAttackMs = 5.0;
    double adsrDecayMs = 400.0;
    double adsrSustain = 0.4;
    double adsrReleaseMs = 200.0;

    double tremoloRate = 5.0;
    double tremoloDepth = 0.0;

    // Level of the Ensemble, Strings and Vocal chorus at the section mixer.
    double percussiveLevel = 0.7;
    double ensembleLevel = 0.5;
    double stringsLevel = 0.5;
    double vocalLevel = 0.5;
    double stringsAttackMs = 350.0;

    // Effects. All off by default: the dry machine stays dry. They run in
    // parallel, each one with its own amount (dose) added to the dry signal.
    bool chorusOn = false;
    bool phaserOn = false;
    bool animatorOn = false;
    bool eqOn = false;
    double chorusRate = 0.6, chorusDepth = 0.5, chorusDose = 0.45;
    double phaserRate = 0.4, phaserDepth = 1.0, phaserFeedback = 0.2, phaserDose = 0.5;
    int phaserMode = 0;
    double animatorRate = 0.5, animatorDepth = 0.5, animatorFeedback = 0.2, animatorDose = 0.35;
    double eqGainDb[5] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
    double eqDose = 1.0;

    bool sectionOn[4] = { true, true, true, true };
    bool pendingNoteOn = false;
    bool applyingPreset = false;

    float outputGain = 1.0f;      // 0 dB, the default of the Volume parameter
    bool bypassed = false;

    // One slot for each note from the editor keyboard.
    struct GuiNote
    {
        int pitch = 0;
        bool on = false;
    };

    static constexpr int guiQueueSize = 128;
    GuiNote guiQueue[guiQueueSize];
    std::atomic<int> guiWrite { 0 };
    int guiRead = 0;

    static constexpr int maxBlock = 8192;
};
}
