#include "Editor.h"
#include "Processor.h"
#include "GuiControls.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace VSTGUI;
using namespace Steinberg;
using namespace Steinberg::Vst;

namespace PolyPlugin
{
namespace
{
// ---------------------------------------------------------------- colours
const CColor kWood (0x5b, 0x3a, 0x21);
const CColor kWoodDark (0x3c, 0x25, 0x14);
const CColor kWoodLight (0x7a, 0x52, 0x30);
const CColor kPanel (0x1e, 0x18, 0x14);
const CColor kPanelLight (0x2a, 0x21, 0x1a);
const CColor kPanelEdge (0x4a, 0x38, 0x2a);
const CColor kCream (0xe8, 0xdf, 0xc8);
const CColor kDim (0xa8, 0x9a, 0x80);
const CColor kAccent (0xe0, 0x8a, 0x2e);
const CColor kInk (0x1a, 0x14, 0x10);

// Fonts are static, so the panel does not create one on each frame.
CFontDesc& fontNormal()
{
    static CFontDesc font ("Helvetica", 10, 0);
    return font;
}

CFontDesc& fontBold()
{
    static CFontDesc font ("Helvetica", 10, 1);
    return font;
}

// ---------------------------------------------------------------- layout
// The tables live in GuiControls.h, so the offline test reads the same ones
// and can check that every parameter has a control.
using gui::KnobDef;
using gui::SliderDef;
using gui::TabDef;
using gui::kKnobs;
using gui::kSliders;
using gui::kTabs;

const char* const kPresetNames[] = {
    "Italosynth dry", "Strings", "Strings + chorus", "Vocal chorus",
    "Percussive piano", "Small Stone strings", "Ensemble animato"
};

constexpr int kNumPresets = 7;

// Keyboard: 61 keys, C2 (MIDI 36) to C7 (MIDI 96).
constexpr int kFirstKey = 36;
constexpr int kLastKey = 96;
constexpr float kKeyX = 40.f;
constexpr float kKeyY = 418.f;
constexpr float kKeyW = 1040.f;
constexpr float kKeyH = 176.f;
constexpr int kWhiteKeys = 36;

bool isWhiteKey (int pitch)
{
    const int pc = pitch % 12;
    return pc == 0 || pc == 2 || pc == 4 || pc == 5 || pc == 7 || pc == 9 || pc == 11;
}

int whiteIndex (int pitch)
{
    int n = 0;
    for (int p = kFirstKey; p < pitch; ++p)
        if (isWhiteKey (p))
            ++n;
    return n;
}
}

// ---------------------------------------------------------------- panel
class PanelView : public CView
{
public:
    PanelView (const CRect& size, PolyEditor* editor)
        : CView (size), editor (editor)
    {
        for (int i = 0; i < 128; ++i)
            pressed[i] = false;
    }

    void draw (CDrawContext* c) override;
    CMouseEventResult onMouseDown (CPoint& where, const CButtonState& buttons) override;
    CMouseEventResult onMouseMoved (CPoint& where, const CButtonState& buttons) override;
    CMouseEventResult onMouseUp (CPoint& where, const CButtonState& buttons) override;
    CMouseEventResult onMouseCancel () override;

private:
    void updateScale();
    float X (float x) const { return ox + x * s; }
    float Y (float y) const { return oy + y * s; }
    CRect R (float x, float y, float w, float h) const
    {
        return CRect (X (x), Y (y), X (x + w), Y (y + h));
    }

    void fill (CDrawContext* c, float x, float y, float w, float h, const CColor& color);
    void stroke (CDrawContext* c, float x, float y, float w, float h, const CColor& color, float width);
    void text (CDrawContext* c, const char* str, float x, float y, float w, float h,
               float size, const CColor& color, CHoriTxtAlign align = kLeftText, bool bold = false);
    void group (CDrawContext* c, float x, float y, float w, float h, const char* title);
    void knob (CDrawContext* c, const KnobDef& k, double value, bool active);
    void slider (CDrawContext* c, const SliderDef& sl, double value, bool active);
    void tab (CDrawContext* c, const TabDef& t, bool on);
    void keyboard (CDrawContext* c);
    void presetBar (CDrawContext* c);

    int pitchAt (float x, float y) const;
    void pressKey (int pitch);
    void releaseKey();
    void changePreset (int delta);
    void setSliderValue (const SliderDef& sl, float y);
    void tabPressed (const TabDef& t);

    PolyEditor* editor = nullptr;
    float s = 1.f, ox = 0.f, oy = 0.f;

    const KnobDef* activeKnob = nullptr;
    const SliderDef* activeSlider = nullptr;
    float dragStartY = 0.f;
    double dragStartValue = 0.0;

    bool pressed[128];
    int pressedKey = -1;
};

void PanelView::updateScale()
{
    const float w = (float) getWidth();
    const float h = (float) getHeight();
    s = std::min (w / PolyEditor::baseWidth, h / PolyEditor::baseHeight);
    if (s <= 0.f)
        s = 1.f;
    ox = (w - PolyEditor::baseWidth * s) * 0.5f;
    oy = (h - PolyEditor::baseHeight * s) * 0.5f;
}

void PanelView::fill (CDrawContext* c, float x, float y, float w, float h, const CColor& color)
{
    c->setFillColor (color);
    c->setFrameColor (color);
    c->setLineWidth (1.f);
    c->drawRect (R (x, y, w, h), kDrawFilled);
}

void PanelView::stroke (CDrawContext* c, float x, float y, float w, float h,
                        const CColor& color, float width)
{
    c->setFrameColor (color);
    c->setLineWidth (width * s);
    c->drawRect (R (x, y, w, h), kDrawStroked);
}

void PanelView::text (CDrawContext* c, const char* str, float x, float y, float w, float h,
                      float size, const CColor& color, CHoriTxtAlign align, bool bold)
{
    c->setFont (bold ? &fontBold() : &fontNormal(), size * s);
    c->setFontColor (color);
    c->drawString (str, R (x, y, w, h), align);
}

void PanelView::group (CDrawContext* c, float x, float y, float w, float h, const char* title)
{
    fill (c, x, y, w, h, kPanelLight);
    stroke (c, x, y, w, h, kPanelEdge, 1.f);
    text (c, title, x + 10, y + 4, w - 20, 14, 9, kAccent, kLeftText, true);
}

void PanelView::knob (CDrawContext* c, const KnobDef& k, double value, bool active)
{
    const float r = k.r;

    c->setFillColor (CColor (0x33, 0x28, 0x1f));
    c->setFrameColor (active ? kAccent : CColor (0x7a, 0x63, 0x4a));
    c->setLineWidth (1.2f * s);
    c->drawEllipse (R (k.x - r, k.y - r, 2.f * r, 2.f * r), kDrawFilledAndStroked);

    // Scale marks, three around the knob, as on the panel.
    for (int i = 0; i < 3; ++i)
    {
        const double a = (-135.0 + 135.0 * (double) i) * 3.14159265358979 / 180.0;
        c->setFrameColor (kDim);
        c->setLineWidth (1.f * s);
        c->drawLine (CPoint (X (k.x + (float) std::cos (a) * (r + 2.f)),
                             Y (k.y + (float) std::sin (a) * (r + 2.f))),
                     CPoint (X (k.x + (float) std::cos (a) * (r + 5.f)),
                             Y (k.y + (float) std::sin (a) * (r + 5.f))));
    }

    const double angle = (-135.0 + 270.0 * value) * 3.14159265358979 / 180.0;
    c->setFrameColor (kCream);
    c->setLineWidth (2.f * s);
    c->drawLine (CPoint (X (k.x), Y (k.y)),
                 CPoint (X (k.x + (float) std::cos (angle) * r * 0.72f),
                         Y (k.y + (float) std::sin (angle) * r * 0.72f)));

    if (k.label[0] != '\0')
    {
        const float lw = k.r < 12 ? 40.f : 64.f;
        text (c, k.label, k.x - lw * 0.5f, k.y + r + 3, lw, 12,
              k.r < 12 ? 7 : 8, kDim, kCenterText);
    }
}

void PanelView::slider (CDrawContext* c, const SliderDef& sl, double value, bool active)
{
    fill (c, sl.x, sl.y, sl.w, sl.h, CColor (0x14, 0x10, 0x0d));
    stroke (c, sl.x, sl.y, sl.w, sl.h, active ? kAccent : CColor (0x5a, 0x48, 0x36), 1.f);

    const float inner = sl.h - 6.f;
    const float top = sl.y + 3.f;
    const float handleY = top + (1.f - (float) value) * inner;

    // The part under the handle is the level that is open.
    fill (c, sl.x + 2.f, handleY, sl.w - 4.f, top + inner - handleY, CColor (0x6a, 0x50, 0x30));
    fill (c, sl.x - 5.f, handleY - 4.f, sl.w + 10.f, 8.f, kCream);
    stroke (c, sl.x - 5.f, handleY - 4.f, sl.w + 10.f, 8.f, kInk, 1.f);

    text (c, sl.label, sl.x - 22.f, sl.y + sl.h + 2.f, sl.w + 44.f, 11, 7, kDim, kCenterText);
}

void PanelView::tab (CDrawContext* c, const TabDef& t, bool on)
{
    // The table keeps the colour as A.R.G.B., a plain number the test can read
    // without VSTGUI.
    const CColor onColor ((uint8_t) ((t.color >> 16) & 0xff), (uint8_t) ((t.color >> 8) & 0xff),
                          (uint8_t) (t.color & 0xff), (uint8_t) ((t.color >> 24) & 0xff));

    c->setFillColor (on ? onColor : CColor (0x2a, 0x20, 0x19));
    c->setFrameColor (on ? CColor (0xf0, 0xe6, 0xd0) : CColor (0x5a, 0x48, 0x36));
    c->setLineWidth (1.f * s);
    c->drawRect (R (t.x, t.y, t.w, t.h), kDrawFilledAndStroked);

    text (c, t.label, t.x + 2, t.y + 3, t.w - 4, t.h, 8,
          on ? kInk : kDim, kCenterText, on);
}

void PanelView::keyboard (CDrawContext* c)
{
    const float whiteW = kKeyW / (float) kWhiteKeys;

    // Red felt strip above the keys, as on the machine.
    fill (c, kKeyX, kKeyY - 8, kKeyW, 8, CColor (0x7a, 0x1f, 0x1a));

    for (int p = kFirstKey; p <= kLastKey; ++p)
    {
        if (! isWhiteKey (p))
            continue;

        const int i = whiteIndex (p);
        const float x = kKeyX + (float) i * whiteW;

        fill (c, x, kKeyY, whiteW - 1.f, kKeyH,
              pressed[p] ? CColor (0xd9, 0xc4, 0x96) : CColor (0xef, 0xe9, 0xda));
        stroke (c, x, kKeyY, whiteW - 1.f, kKeyH, CColor (0x8a, 0x83, 0x78), 0.8f);
    }

    for (int p = kFirstKey; p <= kLastKey; ++p)
    {
        if (isWhiteKey (p))
            continue;

        const float cx = kKeyX + (float) (whiteIndex (p - 1) + 1) * whiteW;
        const float bw = whiteW * 0.62f;
        const float bh = kKeyH * 0.62f;

        fill (c, cx - bw * 0.5f, kKeyY, bw, bh,
              pressed[p] ? CColor (0x4a, 0x36, 0x22) : CColor (0x16, 0x13, 0x0f));
    }

    for (int p = kFirstKey; p <= kLastKey; p += 12)
    {
        char label[8];
        std::snprintf (label, sizeof (label), "C%d", p / 12 - 1);
        text (c, label, kKeyX + (float) whiteIndex (p) * whiteW, kKeyY + kKeyH - 16,
              whiteW, 12, 8, CColor (0x6a, 0x5a, 0x48), kCenterText);
    }
}

void PanelView::presetBar (CDrawContext* c)
{
    const double value = editor->getParam (kPresetId);
    int index = (int) std::lround (value * (double) (kNumPresets - 1));
    index = std::max (0, std::min (kNumPresets - 1, index));

    fill (c, 40, 708, 60, 26, kPanelLight);
    stroke (c, 40, 708, 60, 26, kPanelEdge, 1.f);
    text (c, "<", 40, 713, 60, 18, 12, kCream, kCenterText, true);

    fill (c, 440, 708, 60, 26, kPanelLight);
    stroke (c, 440, 708, 60, 26, kPanelEdge, 1.f);
    text (c, ">", 440, 713, 60, 18, 12, kCream, kCenterText, true);

    char line[96];
    std::snprintf (line, sizeof (line), "PRESET  %d/%d    %s", index + 1, kNumPresets, kPresetNames[index]);
    text (c, line, 112, 713, 316, 18, 9, kCream, kLeftText, true);

    text (c, "drag a corner to zoom  ·  click the keys to play  ·  save your own sound with Bitwig",
          510, 713, 570, 18, 8, kDim, kRightText);
}

void PanelView::draw (CDrawContext* c)
{
    updateScale();

    // Wood case.
    fill (c, 0, 0, PolyEditor::baseWidth, PolyEditor::baseHeight, kWood);
    for (int i = 0; i < 28; ++i)
    {
        const float y = 6.f + (float) i * 27.f;
        c->setFrameColor ((i % 3 == 0) ? kWoodDark : kWoodLight);
        c->setLineWidth (1.f * s);
        c->drawLine (CPoint (X (0), Y (y)), CPoint (X (PolyEditor::baseWidth), Y (y + 3)));
    }

    // Front panel.
    fill (c, 16, 14, PolyEditor::baseWidth - 32, 374, kPanel);
    stroke (c, 16, 14, PolyEditor::baseWidth - 32, 374, kPanelEdge, 1.5f);

    // Brand.
    text (c, "ITALOSYNTH", 32, 18, 400, 34, 28, kCream, kLeftText, true);
    text (c, "POLYCHROME  1978  ·  CIRCUIT MODEL  ·  61 KEYS", 32, 50, 460, 14, 8, kDim, kLeftText, true);
    text (c, "4 sections sum  ·  4 effects in parallel", 690, 22, 396, 14, 8, kDim, kRightText);
    text (c, "each control has its own knob or slider", 690, 38, 396, 14, 8, kDim, kRightText);

    // Groups.
    group (c, 28, 66, 352, 306, "PERCUSSIVE");
    group (c, 392, 66, 332, 306, "ENSEMBLE · STRINGS · VOCAL");
    group (c, 736, 66, 352, 306, "MASTER · GATE");

    text (c, "the five voices are one at a time", 38, 292, 330, 12, 7, kDim);
    text (c, "each level adds up to the mix", 402, 262, 200, 12, 7, kDim);

    // Effects.
    group (c, 28, 606, 1060, 94, "EFFECTS · PARALLEL · EACH WITH ITS OWN AMOUNT");

    // Tabs.
    for (const TabDef& t : kTabs)
    {
        const double value = editor->getParam (t.id);
        const bool on = t.radio ? std::fabs (value - (double) t.value) < 0.02
                                : value >= 0.5;
        tab (c, t, on);
    }

    // Knobs.
    for (const KnobDef& k : kKnobs)
    {
        const double value = editor->getParam (k.id);
        const bool active = value > 0.001 && value < 0.999;
        knob (c, k, value, active);
    }

    // Section levels.
    for (const SliderDef& sl : kSliders)
        slider (c, sl, editor->getParam (sl.id), activeSlider == &sl);

    keyboard (c);
    presetBar (c);

    setDirty (false);
}

int PanelView::pitchAt (float x, float y) const
{
    const float whiteW = kKeyW / (float) kWhiteKeys;
    const float blackH = kKeyH * 0.62f;

    if (y <= kKeyY + blackH)
    {
        for (int p = kFirstKey; p <= kLastKey; ++p)
        {
            if (isWhiteKey (p))
                continue;

            const float cx = kKeyX + (float) (whiteIndex (p - 1) + 1) * whiteW;
            if (std::fabs (x - cx) <= whiteW * 0.31f)
                return p;
        }
    }

    const int i = (int) ((x - kKeyX) / whiteW);
    if (i < 0 || i >= kWhiteKeys)
        return -1;

    int count = 0;
    for (int p = kFirstKey; p <= kLastKey; ++p)
        if (isWhiteKey (p))
        {
            if (count == i)
                return p;
            ++count;
        }

    return -1;
}

void PanelView::pressKey (int pitch)
{
    if (pitch == pressedKey)
        return;

    releaseKey();

    if (pitch < kFirstKey || pitch > kLastKey)
        return;

    pressed[pitch] = true;
    pressedKey = pitch;
    editor->noteOn (pitch);
    invalid();
}

void PanelView::releaseKey()
{
    if (pressedKey < 0)
        return;

    pressed[pressedKey] = false;
    editor->noteOff (pressedKey);
    pressedKey = -1;
    invalid();
}

void PanelView::changePreset (int delta)
{
    const double value = editor->getParam (kPresetId);
    int index = (int) std::lround (value * (double) (kNumPresets - 1));
    index = std::max (0, std::min (kNumPresets - 1, index + delta));

    editor->beginEdit ((int32) kPresetId);
    editor->setParam (kPresetId, (double) index / (double) (kNumPresets - 1));
    editor->endEdit ((int32) kPresetId);
    invalid();
}

void PanelView::setSliderValue (const SliderDef& sl, float y)
{
    double value = (double) ((sl.y + sl.h) - y) / (double) sl.h;
    value = std::max (0.0, std::min (1.0, value));
    editor->setParam (sl.id, value);
    invalid();
}

void PanelView::tabPressed (const TabDef& t)
{
    const double current = editor->getParam (t.id);
    const double next = t.radio ? (double) t.value
                                : (current >= 0.5 ? 0.0 : 1.0);

    editor->beginEdit ((int32) t.id);
    editor->setParam (t.id, next);
    editor->endEdit ((int32) t.id);
    invalid();
}

CMouseEventResult PanelView::onMouseDown (CPoint& where, const CButtonState& buttons)
{
    if (! buttons.isLeftButton())
        return kMouseEventNotImplemented;

    updateScale();

    const float x = (float) ((where.x - ox) / s);
    const float y = (float) ((where.y - oy) / s);

    // Keyboard.
    if (y >= kKeyY && y <= kKeyY + kKeyH && x >= kKeyX && x <= kKeyX + kKeyW)
    {
        pressKey (pitchAt (x, y));
        return kMouseEventHandled;
    }

    // Section levels.
    for (const SliderDef& sl : kSliders)
    {
        if (x >= sl.x - 8.f && x <= sl.x + sl.w + 8.f
            && y >= sl.y - 6.f && y <= sl.y + sl.h + 6.f)
        {
            activeSlider = &sl;
            editor->beginEdit ((int32) sl.id);
            setSliderValue (sl, y);
            return kMouseEventHandled;
        }
    }

    // Knobs.
    for (const KnobDef& k : kKnobs)
    {
        if (std::hypot (x - k.x, y - k.y) <= k.r + 5.f)
        {
            activeKnob = &k;
            dragStartY = y;
            dragStartValue = editor->getParam (k.id);
            editor->beginEdit ((int32) k.id);
            return kMouseEventHandled;
        }
    }

    // Tabs.
    for (const TabDef& t : kTabs)
    {
        if (x < t.x || x > t.x + t.w || y < t.y || y > t.y + t.h)
            continue;

        tabPressed (t);
        return kMouseEventHandled;
    }

    // Preset arrows.
    if (y >= 708 && y <= 734)
    {
        if (x >= 40 && x <= 100)
        {
            changePreset (-1);
            return kMouseEventHandled;
        }

        if (x >= 440 && x <= 500)
        {
            changePreset (1);
            return kMouseEventHandled;
        }
    }

    return kMouseEventHandled;
}

CMouseEventResult PanelView::onMouseMoved (CPoint& where, const CButtonState& buttons)
{
    updateScale();

    const float x = (float) ((where.x - ox) / s);
    const float y = (float) ((where.y - oy) / s);

    if (activeSlider != nullptr && buttons.isLeftButton())
    {
        setSliderValue (*activeSlider, y);
        return kMouseEventHandled;
    }

    if (activeKnob != nullptr && buttons.isLeftButton())
    {
        const double delta = (double) (dragStartY - y) / 160.0;
        const double value = std::max (0.0, std::min (1.0, dragStartValue + delta));
        editor->setParam (activeKnob->id, value);
        invalid();
        return kMouseEventHandled;
    }

    if (pressedKey >= 0 && buttons.isLeftButton())
    {
        if (y >= kKeyY && y <= kKeyY + kKeyH && x >= kKeyX && x <= kKeyX + kKeyW)
            pressKey (pitchAt (x, y));
        else
            releaseKey();

        return kMouseEventHandled;
    }

    return kMouseEventNotImplemented;
}

CMouseEventResult PanelView::onMouseUp (CPoint& where, const CButtonState& buttons)
{
    (void) where;
    (void) buttons;

    if (activeKnob != nullptr)
    {
        editor->endEdit ((int32) activeKnob->id);
        activeKnob = nullptr;
    }

    if (activeSlider != nullptr)
    {
        editor->endEdit ((int32) activeSlider->id);
        activeSlider = nullptr;
    }

    releaseKey();
    return kMouseEventHandled;
}

CMouseEventResult PanelView::onMouseCancel()
{
    if (activeKnob != nullptr)
    {
        editor->endEdit ((int32) activeKnob->id);
        activeKnob = nullptr;
    }

    if (activeSlider != nullptr)
    {
        editor->endEdit ((int32) activeSlider->id);
        activeSlider = nullptr;
    }

    releaseKey();
    return kMouseEventHandled;
}

// ---------------------------------------------------------------- editor
PolyEditor::PolyEditor (Processor* processor)
    : VSTGUIEditor (processor), processor (processor)
{
}

bool PLUGIN_API PolyEditor::open (void* parent, const PlatformType& platformType)
{
    if (frame != nullptr)
        return true;

    frame = new CFrame (CRect (0, 0, baseWidth, baseHeight), this);
    frame->setBackgroundColor (CColor (0x14, 0x10, 0x0c));

    panel = new PanelView (CRect (0, 0, baseWidth, baseHeight), this);
    frame->addView (panel);

    if (! frame->open (parent, platformType))
    {
        frame->forget();
        frame = nullptr;
        panel = nullptr;
        return false;
    }

    return true;
}

void PLUGIN_API PolyEditor::close()
{
    if (frame != nullptr)
    {
        frame->close();
        frame->forget();
        frame = nullptr;
    }

    panel = nullptr;
}

tresult PLUGIN_API PolyEditor::checkSizeConstraint (ViewRect* rect)
{
    if (rect == nullptr)
        return kResultFalse;

    const float aspect = baseWidth / baseHeight;
    float w = (float) (rect->right - rect->left);
    float h = (float) (rect->bottom - rect->top);

    if (w < 560.f)
        w = 560.f;
    if (h < 350.f)
        h = 350.f;

    if (w / h > aspect)
        w = h * aspect;
    else
        h = w / aspect;

    rect->right = rect->left + (int32) w;
    rect->bottom = rect->top + (int32) h;
    return kResultTrue;
}

tresult PLUGIN_API PolyEditor::onSize (ViewRect* newSize)
{
    const tresult result = VSTGUIEditor::onSize (newSize);

    if (frame != nullptr && panel != nullptr)
    {
        const CRect area (0, 0, frame->getWidth(), frame->getHeight());
        panel->setViewSize (area);
        panel->setMouseableArea (area);
    }

    return result;
}

double PolyEditor::getParam (ParamID id) const
{
    return processor != nullptr ? processor->getParamNormalized (id) : 0.0;
}

void PolyEditor::setParam (ParamID id, double value)
{
    if (processor == nullptr)
        return;

    processor->setParamNormalized (id, value);
    processor->performEdit (id, value);
}

void PolyEditor::noteOn (int pitch)
{
    if (processor != nullptr)
        processor->guiNoteOn (pitch);
}

void PolyEditor::noteOff (int pitch)
{
    if (processor != nullptr)
        processor->guiNoteOff (pitch);
}
}
