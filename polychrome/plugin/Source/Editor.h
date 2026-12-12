#pragma once

#include "public.sdk/source/vst/vstguieditor.h"
#include "vstgui/vstgui.h"
#include "ParamIds.h"

namespace PolyPlugin
{
class Processor;
class PanelView;

// Editor of the plugin: a drawing of the machine, not a grid of controls.
//
// Layout, from top to bottom:
//   - wood case, dark front panel with the groups of the Polychrome:
//     percussive, strings, ensemble, vocal chorus, master
//   - the four effects in parallel, each one with its own amount
//   - a five octave keyboard (61 keys, C2 to C7), playable with the mouse
//   - preset bar with the factory sounds
//
// The window keeps its shape when the user drags a corner: the panel is drawn
// with vector shapes, so it scales without getting soft.

class PolyEditor : public Steinberg::Vst::VSTGUIEditor
{
public:
    explicit PolyEditor (Processor* processor);
    ~PolyEditor() override = default;

    bool PLUGIN_API open (void* parent, const VSTGUI::PlatformType& platformType) SMTG_OVERRIDE;
    void PLUGIN_API close () SMTG_OVERRIDE;

    Steinberg::tresult PLUGIN_API canResize () SMTG_OVERRIDE { return Steinberg::kResultTrue; }
    Steinberg::tresult PLUGIN_API checkSizeConstraint (Steinberg::ViewRect* rect) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API onSize (Steinberg::ViewRect* newSize) SMTG_OVERRIDE;

    // Used by the panel.
    double getParam (Steinberg::Vst::ParamID id) const;
    void setParam (Steinberg::Vst::ParamID id, double value);
    void noteOn (int pitch);
    void noteOff (int pitch);

    static constexpr float baseWidth = 1120.f;
    static constexpr float baseHeight = 750.f;

private:
    Processor* processor = nullptr;
    PanelView* panel = nullptr;
};
}
