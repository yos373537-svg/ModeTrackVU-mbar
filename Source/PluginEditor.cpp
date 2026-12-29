#include "PluginEditor.h"

namespace
{
const juce::Colour amber (0xffffb02e), amberHi (0xffffd27a), ivory (0xffe8e2d6), dim (0xff8d877d), panel (0xff151515), red (0xffb52a12);
constexpr float pi = juce::MathConstants<float>::pi;
using R = juce::Rectangle<int>;

juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }

void text (juce::Graphics& g, const juce::String& s, float cx, float cy, float h, juce::Colour c = ivory, bool bold = false)
{
    g.setColour (c);
    g.setFont (font (h, bold));
    g.drawText (s, juce::Rectangle<float> (cx - 200, cy - h, 400, h * 2), juce::Justification::centred, false);
}

juce::Point<float> polar (float cx, float cy, float r, float degrees)
{
    const float a = degrees * pi / 180.0f;
    return { cx + r * std::sin (a), cy - r * std::cos (a) };
}

void box (juce::Graphics& g, R r, float corner = 6.0f, juce::Colour fill = juce::Colour (0x22000000))
{
    g.setColour (fill);                      g.fillRoundedRectangle (r.toFloat(), corner);
    g.setColour (juce::Colour (0xff3a3a3a)); g.drawRoundedRectangle (r.toFloat(), corner, 1.2f);
}

void screw (juce::Graphics& g, float x, float y)
{
    g.setGradientFill ({ juce::Colour (0xff77746e), x - 14, y - 16, juce::Colour (0xff121212), x + 12, y + 16, false });
    g.fillEllipse (x - 19, y - 19, 38, 38);
    g.setColour (juce::Colour (0xff1b1b1b)); g.fillEllipse (x - 15, y - 15, 30, 30);
    g.setColour (juce::Colour (0xff8a857c));
    g.fillRoundedRectangle (x - 9, y - 2.5f, 18, 5, 2);
    g.fillRoundedRectangle (x - 2.5f, y - 9, 5, 18, 2);
}

void lamp (juce::Graphics& g, float x, float y, float r, float level)
{
    if (level > 0.05f)
    {
        g.setGradientFill ({ amber.withAlpha (0.55f * level), x, y, amber.withAlpha (0.0f), x + r * 2.3f, y, true });
        g.fillEllipse (x - r * 2.3f, y - r * 2.3f, r * 4.6f, r * 4.6f);
    }
    g.setColour (juce::Colour (0xff050505)); g.fillEllipse (x - r - 3, y - r - 3, r * 2 + 6, r * 2 + 6);
    g.setGradientFill ({ juce::Colour (0xff2a2a2a).interpolatedWith (amberHi, level), x - r * 0.3f, y - r * 0.4f,
                         juce::Colour (0xff0d0d0d).interpolatedWith (juce::Colour (0xffd97a00), level), x + r, y + r, true });
    g.fillEllipse (x - r, y - r, r * 2, r * 2);
}

// VU scale: dB value -> needle angle, matching the printed dial
const float vuDb[]    = { -40, -20,  -10,  -7,  -5, -3, -2,  -1,    0,    1,  2,    3,  4 };
const float vuAngle[] = { -30, -27.5f, -20.5f, -15, -10, -4, 1.4f, 6.7f, 11.6f, 17.4f, 23, 28.8f, 31 };
float angleFor (float db)
{
    for (int i = 1; i < 13; ++i)
        if (db <= vuDb[i])
            return juce::jmap (juce::jmax (db, vuDb[0]), vuDb[i - 1], vuDb[i], vuAngle[i - 1], vuAngle[i]);
    return 31.0f;
}
}

AmbarLook::AmbarLook()
{
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff3a2c12));
    setColour (juce::PopupMenu::textColourId, ivory);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, ivory);
}

void AmbarLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const float cx = x + w * 0.5f, cy = y + h * 0.5f, r = w * 0.5f - 9.0f;   // margin for the shadow
    const float angle = start + pos * (end - start);
    const bool big = r > 60;

    g.setColour (juce::Colour (0x99000000)); g.fillEllipse (cx - r + 2, cy - r + 7, r * 2, r * 2);   // soft shadow
    g.setGradientFill ({ juce::Colour (0xff4a4a4a), cx - r * 0.6f, cy - r, juce::Colour (0xff050505), cx + r * 0.4f, cy + r, false });
    g.fillEllipse (cx - r, cy - r, r * 2, r * 2);
    g.setColour (juce::Colour (0xff0a0a0a));
    for (int i = 0; i < (big ? 60 : 32); ++i)                                                        // knurling
    {
        const float a = i * 2 * pi / (big ? 60 : 32);
        g.drawLine (cx + r * 0.86f * std::sin (a), cy - r * 0.86f * std::cos (a),
                    cx + r * 0.98f * std::sin (a), cy - r * 0.98f * std::cos (a), 1.6f);
    }
    const float cap = r * 0.82f;
    g.setGradientFill ({ juce::Colour (0xff303030), cx - cap * 0.6f, cy - cap, juce::Colour (0xff101010), cx + cap * 0.3f, cy + cap, false });
    g.fillEllipse (cx - cap, cy - cap, cap * 2, cap * 2);
    g.setColour (juce::Colour (0x30ffffff)); g.drawEllipse (cx - cap, cy - cap, cap * 2, cap * 2, 1.0f);

    juce::Path p;
    p.startNewSubPath (cx + cap * 0.55f * std::sin (angle), cy - cap * 0.55f * std::cos (angle));
    p.lineTo (cx + cap * 0.95f * std::sin (angle), cy - cap * 0.95f * std::cos (angle));
    g.setColour (juce::Colour (0xffded8cc));
    g.strokePath (p, juce::PathStrokeType (big ? 3.0f : 3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (big) lamp (g, cx + cap * 0.6f * std::sin (angle), cy - cap * 0.6f * std::cos (angle), 6.0f, 0.95f);
    if (s.isMouseOverOrDragging())
    {
        g.setColour (amber.withAlpha (0.35f));
        g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.5f);
    }
}

// ---------------------------------------------------------------------------
Canvas::Canvas (AmbarProcessor& p) : proc (p)
{
    setLookAndFeel (&look);
    setSize (1536, 1024);
    addKnob ("input", 126, 243, 42);   addKnob ("output", 1410, 243, 42);
    for (int ch = 1; ch <= 2; ++ch)
    {
        const bool left = ch == 1;
        addKnob ("hpf", left ? 123 : 1410, 404, 42, ch);
        addKnob ("schpf", left ? 123 : 1410, 560, 42, ch);
        addKnob ("thresh", left ? 422 : 1111, 505, 82, ch);
        addKnob ("attack", left ? 263 : 958, 724, 40, ch);
        addKnob ("release", left ? 410 : 1107, 724, 40, ch);
        addKnob ("ratio", left ? 565 : 1262, 730, 32, ch);
        addKnob ("mix", left ? 121 : 1411, 724, 42, ch);
    }
    addKnob ("lookahead", 335, 918, 30);
    addKnob ("scfreq", 557, 918, 30);
    bind();

    auto hit = [this] (R r, std::function<void()> f) { hits.push_back ({ r, std::move (f) }); };
    auto step = [this] (int d) { proc.loadPreset (proc.presetIndex + d); };
    hit ({ 14, 22, 44, 42 },   [this] { mainMenu(); });
    hit ({ 403, 22, 41, 42 },  [step] { step (-1); });
    hit ({ 447, 22, 40, 42 },  [step] { step (1); });
    hit ({ 497, 22, 306, 42 }, [this]
    {
        juce::PopupMenu m;
        const auto names = proc.presetNames();
        for (int i = 0; i < names.size(); ++i) m.addItem (i + 1, names[i], true, names[i] == proc.presetName);
        m.addSeparator();
        m.addItem (1000, "Guardar preset...");
        juce::Component::SafePointer<Canvas> safe (this);   // MSVC rejects this as an init-capture in nested lambdas
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (R (497, 22, 306, 42))),
                         [safe] (int id)
                         {
                             if (safe == nullptr || id == 0) return;
                             if (id == 1000) safe->askPresetName(); else safe->proc.loadPreset (id - 1);
                         });
    });
    hit ({ 827, 22, 42, 42 },  [this] { askPresetName(); });
    hit ({ 876, 22, 40, 42 },  [this] { proc.selectSlot (0); });
    hit ({ 924, 22, 41, 42 },  [this] { proc.selectSlot (1); });
    hit ({ 980, 22, 62, 42 },  [this] { proc.copyAtoB(); });
    hit ({ 1055, 22, 38, 42 }, [this] { proc.undo.undo(); });
    hit ({ 1100, 22, 38, 42 }, [this] { proc.undo.redo(); });
    hit ({ 1233, 24, 133, 38 }, [this]
    {
        juce::PopupMenu m;
        for (int v : { 50, 75, 100, 125, 150 }) m.addItem (v, juce::String (v) + "%", true, v == proc.uiScale);
        juce::Component::SafePointer<Canvas> safe (this);   // MSVC rejects this as an init-capture in nested lambdas
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (R (1233, 24, 133, 38))),
                         [safe] (int v) { if (safe != nullptr && v > 0 && safe->onScale) safe->onScale (v); });
    });
    hit ({ 1398, 22, 79, 42 }, [this] { set ("bypass", value ("bypass") > 0.5f ? 0.0f : 1.0f); });
    hit ({ 1481, 22, 42, 42 }, [this] { set ("power", value ("power") > 0.5f ? 0.0f : 1.0f); });
    hit ({ 740, 316, 56, 46 }, [this] { set ("link", value ("link") > 0.5f ? 0.0f : 1.0f); });
    hit ({ 712, 374, 110, 19 }, [this] { set ("stereo", 0); });
    hit ({ 712, 393, 110, 19 }, [this] { set ("stereo", 1); });
    for (int i = 0; i < 3; ++i) hit ({ 712, 477 + 32 * i, 110, 30 }, [this, i] { set ("mode", (float) i); });
    hit ({ 692, 634, 48, 36 }, [this] { set ("vucal", 0); });
    hit ({ 745, 628, 46, 52 }, [this] { set ("vucal", 1); });
    hit ({ 796, 634, 50, 36 }, [this] { set ("vucal", 2); });
    hit ({ 700, 795, 140, 42 }, [this] { menu ("os", { 700, 795, 140, 42 }); });
    hit ({ 68, 906, 75, 34 },  [this] { set ("scext", 0); });
    hit ({ 143, 906, 62, 34 }, [this] { set ("scext", 1); });
    hit ({ 243, 192, 366, 158 }, [this] { showGr = ! showGr; });
    hit ({ 929, 192, 366, 158 }, [this] { showGr = ! showGr; });
    hit ({ 1455, 910, 42, 30 }, [this] { proc.clipped = false; });
    startTimerHz (30);
}

Canvas::~Canvas() { setLookAndFeel (nullptr); }

void Canvas::addKnob (const juce::String& id, int cx, int cy, int r, int ch)
{
    auto* k = knobs.add (new Knob());
    k->id = id; k->channel = ch;
    auto& s = k->slider;
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (1.25f * pi, 2.75f * pi, true);
    s.setPopupDisplayEnabled (true, false, this);
    s.setVelocityModeParameters (1.0, 1, 0.09, false, juce::ModifierKeys::shiftModifier);  // shift = fine
    s.setBounds (cx - r - 9, cy - r - 9, r * 2 + 18, r * 2 + 18);
    addAndMakeVisible (s);
}

// With Link on, the right-hand knobs edit the left-hand (shared) parameters.
void Canvas::bind()
{
    wasLinked = value ("link") > 0.5f;
    for (auto* k : knobs)
    {
        const auto target = k->channel == 0 ? k->id : k->id + juce::String (wasLinked ? 1 : k->channel);
        if (target == k->boundTo) continue;
        k->link.reset();
        k->boundTo = target;
        k->link = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, target, k->slider);
        if (auto* param = proc.apvts.getParameter (target))
        {
            k->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
            k->slider.textFromValueFunction = [param] (double v)
            { return param->getText (param->convertTo0to1 ((float) v), 16) + " " + param->getLabel(); };
        }
    }
}

void Canvas::set (const juce::String& id, float v)
{
    if (auto* param = proc.apvts.getParameter (id))
    {
        proc.undo.beginNewTransaction();
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (v));
        param->endChangeGesture();
    }
}

void Canvas::menu (const juce::String& id, R area)
{
    auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id));
    juce::PopupMenu m;
    for (int i = 0; i < c->choices.size(); ++i) m.addItem (i + 1, c->choices[i], true, i == c->getIndex());
    juce::Component::SafePointer<Canvas> safe (this);   // MSVC rejects this as an init-capture in nested lambdas
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (area)),
                     [safe, id] (int r) { if (safe != nullptr && r > 0) safe->set (id, (float) (r - 1)); });
}

void Canvas::mainMenu()
{
    juce::PopupMenu det, knee, m;
    const int d = (int) value ("detector"), k = juce::roundToInt (value ("knee"));
    const char* names[] = { "Auto", "Peak", "RMS" };
    for (int i = 0; i < 3; ++i) det.addItem (10 + i, names[i], true, d == i);
    for (int v : { 0, 3, 6, 12, 18, 24 }) knee.addItem (100 + v, juce::String (v) + " dB", true, k == v);
    m.addSubMenu ("Detector", det);
    m.addSubMenu ("Knee", knee);
    m.addItem (1, "Guardar preset...");
    juce::Component::SafePointer<Canvas> safe (this);   // MSVC rejects this as an init-capture in nested lambdas
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (R (14, 22, 44, 42))),
                     [safe] (int id)
                     {
                         if (safe == nullptr) return;
                         if (id == 1) safe->askPresetName();
                         else if (id >= 100) safe->set ("knee", (float) (id - 100));
                         else if (id >= 10) safe->set ("detector", (float) (id - 10));
                     });
}

void Canvas::askPresetName()
{
    dialog = std::make_unique<juce::AlertWindow> ("Guardar preset", "Nombre del preset", juce::MessageBoxIconType::NoIcon);
    dialog->addTextEditor ("name", proc.presetName);
    dialog->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    dialog->setLookAndFeel (&look);
    addAndMakeVisible (*dialog);
    dialog->setCentrePosition (768, 512);
    juce::Component::SafePointer<Canvas> safe (this);   // MSVC rejects this as an init-capture in nested lambdas
    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int r)
    {
        if (safe == nullptr || safe->dialog == nullptr) return;
        if (r == 1) safe->proc.savePreset (safe->dialog->getTextEditorContents ("name"));
        safe->dialog->setVisible (false);
    }), false);
}

void Canvas::mouseDown (const juce::MouseEvent& e)
{
    for (auto& h : hits)
        if (h.first.contains (e.getPosition())) { h.second(); repaint(); return; }
}

void Canvas::timerCallback()
{
    if ((value ("link") > 0.5f) != wasLinked) bind();
    const float ref = std::array<float, 3> { -18.0f, 0.0f, 18.0f }[(size_t) value ("vucal")];
    for (int ch = 0; ch < 2; ++ch)
    {
        // average-rectified -> sine peak equivalent, relative to the calibration level
        const float level = juce::Decibels::gainToDecibels (proc.vu[ch].load() * pi * 0.5f, -100.0f) - ref;
        const float target = angleFor (showGr ? -proc.gr[ch].load() : level);
        needle[ch] += 0.55f * (target - needle[ch]);
    }
    repaint();
}

// ---- static artwork (cached) ----------------------------------------------
void Canvas::paintBackground (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0b0b0b));
    box (g, { 16, 103, 1504, 743 }, 14, panel);
    juce::Random rnd (7);
    for (int i = 0; i < 2600; ++i)                                        // brushed metal
    {
        const float y = 105 + rnd.nextFloat() * 738, x = 18 + rnd.nextFloat() * 1300;
        g.setColour (juce::Colours::white.withAlpha (0.008f + 0.028f * rnd.nextFloat()));
        g.fillRect (x, y, juce::jmin (60 + rnd.nextFloat() * 260, 1516 - x), 1.0f);
    }
    g.setGradientFill ({ juce::Colour (0x14ffffff), 768, 103, juce::Colour (0x55000000), 768, 846, false });
    g.fillRoundedRectangle (16, 103, 1504, 743, 14);
    screw (g, 51, 137); screw (g, 1482, 140); screw (g, 50, 813); screw (g, 1483, 813);

    auto ticks = [&g] (float cx, float cy, float r, float len, int n)
    {
        g.setColour (dim);
        for (int i = 0; i < n; ++i)
        {
            const float a = -135.0f + 270.0f * i / (n - 1);
            g.drawLine ({ polar (cx, cy, r, a), polar (cx, cy, r + len, a) }, 1.5f);
        }
    };
    const float cols[] = { 126, 123, 123, 1410, 1410, 1410 }, rows[] = { 243, 404, 560, 243, 404, 560 };
    for (int i = 0; i < 6; ++i) ticks (cols[i], rows[i], 47, 7, 15);
    for (float x : { 121.f, 263.f, 410.f, 958.f, 1107.f, 1411.f }) ticks (x, 724, 45, 6, 15);
    ticks (335, 918, 33, 4, 13); ticks (557, 918, 33, 4, 13);

    text (g, "INPUT", 127, 184, 15, ivory, true);    text (g, "OUTPUT", 1410, 184, 15, ivory, true);
    for (float x : { 123.f, 1410.f })
    {
        text (g, "HIGH PASS", x, 344, 15, ivory, true);  text (g, "SIDECHAIN HPF", x, 498, 15, ivory, true);
        text (g, "20", x - 57, 446, 14);  text (g, "500", x + 52, 446, 14);  text (g, "Hz", x, 463, 14, dim);
        text (g, "20", x - 57, 602, 14);  text (g, "500", x + 52, 602, 14);  text (g, "Hz", x, 619, 14, dim);
    }
    for (float x : { 126.f, 1410.f }) { text (g, "-24", x - 50, 292, 14); text (g, "+24", x + 46, 292, 14); text (g, "dB", x, 307, 14, dim); }

    const char* th[] = { "-20", "-15", "-10", "-5", "0", "+5", "+10" };
    const char* ra[] = { "1:1", "1.5:1", "2:1", "3:1", "4:1", "6:1", "10:1", "INF" };
    for (int ch = 0; ch < 2; ++ch)
    {
        const float o = ch == 0 ? 0.0f : 689.0f, ro = ch == 0 ? 0.0f : 697.0f;
        text (g, juce::String (ch + 1), 423 + 695.0f * ch, 143, 36, ivory, true);
        text (g, ch == 0 ? "LEFT" : "RIGHT", 423 + 695.0f * ch, 172, 14, ivory, true);
        text (g, "THRESHOLD", 422 + o, 382, 15, ivory, true);
        for (int i = 0; i < 7; ++i)
        {
            const float a = -135.0f + 45.0f * i;
            g.setColour (dim); g.drawLine ({ polar (422 + o, 505, 86, a), polar (422 + o, 505, 95, a) }, 2.0f);
            const auto pt = polar (422 + o, 505, 112, a);
            text (g, th[i], pt.x, pt.y, 15);
        }
        text (g, "dB", 422 + o, 616, 15, dim);
        text (g, "MIX", ch == 0 ? 121.f : 1411.f, 661, 15, ivory, true);
        const float mx = ch == 0 ? 121.f : 1411.f;
        text (g, "DRY", mx - 47, 767, 13);  text (g, "WET", mx + 45, 767, 13);
        text (g, "ATTACK", 265 + ro - (ch ? 4 : 0), 661, 15, ivory, true);
        text (g, "RELEASE", 410 + ro, 661, 15, ivory, true);
        text (g, "RATIO", 565 + ro, 661, 15, ivory, true);
        const float ax = ch == 0 ? 263.f : 958.f, rx = ch == 0 ? 410.f : 1107.f, qx = ch == 0 ? 565.f : 1262.f;
        text (g, "0.1", ax - 48, 767, 13); text (g, "30", ax + 47, 767, 13); text (g, "ms", ax, 784, 13, dim);
        text (g, "0.1", rx - 49, 767, 13); text (g, "30", rx + 47, 767, 13); text (g, "s", rx, 784, 13, dim);
        for (int i = 0; i < 8; ++i)
        {
            const auto pt = polar (qx, 730, 56, -135.0f + 270.0f * i / 7.0f);
            text (g, ra[i], pt.x + (i > 4 ? 4.f : i < 3 ? -4.f : 0.f), pt.y, 13);
        }
    }

    text (g, "ModeTackVU", 768, 178, 34, ivory, true);
    g.setColour (amber); g.setFont (juce::Font (juce::FontOptions (27.0f, juce::Font::bold | juce::Font::italic)));
    g.drawText (juce::String::fromUTF8 ("\xc3\x81mbar"), R (568, 194, 400, 36), juce::Justification::centred);
    text (g, "ANALOG COMPRESSOR", 768, 241, 14);
    box (g, { 702, 286, 131, 135 });  box (g, { 702, 447, 131, 130 });  box (g, { 691, 614, 154, 70 });
    text (g, "LINK", 768, 299, 13);   text (g, "MODE", 768, 460, 13);
    g.setColour (panel); g.fillRect (715, 608, 106, 12);
    text (g, "VU CALIBRATION", 768, 616, 12);
    text (g, "-18dB", 714, 652, 12);  text (g, "+18dB", 821, 652, 12);
    text (g, "IN", 732, 789, 13);     text (g, "OUT", 803, 789, 13);
    text (g, "OVERSAMPLING", 768, 809, 13, ivory, true);

    box (g, { 16, 851, 1504, 119 }, 8, panel);
    g.setColour (juce::Colour (0xff333333));
    for (int x : { 243, 457, 1034 }) g.fillRect (x, 862, 1, 97);
    text (g, "SIDECHAIN", 131, 877, 14);  text (g, "LOOKAHEAD", 335, 870, 14);  text (g, "SC FILTER", 557, 870, 14);
    text (g, "0", 296, 951, 13);  text (g, "5 ms", 381, 951, 13);  text (g, "20Hz", 516, 951, 13);  text (g, "20kHz", 603, 951, 13);
    box (g, { 652, 862, 320, 100 }, 4, juce::Colour (0xff0a0806));
    const float fx[] = { 665, 747, 837, 920, 963 };
    const char* fl[] = { "20", "100", "1k", "10k", "20k" };
    for (int i = 0; i < 5; ++i) text (g, fl[i], fx[i], 953, 12, dim);
    text (g, "OUTPUT", 1218, 871, 14);  text (g, "dB", 1264, 950, 14);  text (g, "CLIP", 1473, 893, 14);
    const char* ol[] = { "-24", "-12", "-6", "-3", "-1", "0", "+1", "+3" };
    const float ox[] = { 1097, 1141, 1184, 1227, 1271, 1317, 1364, 1414 };
    for (int i = 0; i < 8; ++i) text (g, ol[i], ox[i], 895, 13);
    box (g, { 1077, 911, 374, 26 }, 4, juce::Colour (0xff060606));

    g.setFont (font (14));  g.setColour (dim);
    g.drawText ("Powered by ModeTack DSP Engine", R (22, 978, 400, 28), juce::Justification::centredLeft);
    g.drawText ("v1.0.0", R (668, 978, 200, 28), juce::Justification::centred);
    const int wave[] = { 4, 10, 18, 24, 12, 20, 6 };
    for (int i = 0; i < 7; ++i) g.fillRect (1302 + i * 5, 992 - wave[i] / 2, 2, wave[i]);
    g.setFont (font (16));
    g.drawText ("ModeTack Audio 2024", R (1114, 978, 400, 28), juce::Justification::centredRight);
}

// ---- moving parts ----------------------------------------------------------
void Canvas::paintMeter (juce::Graphics& g, int ch)
{
    const float o = 686.0f * ch, cx = 430 + o, cy = 530, glow = value ("power") > 0.5f ? 1.0f : 0.25f;
    const R outer (239 + (int) o, 189, 373, 164), face (255 + (int) o, 205, 342, 136);
    box (g, outer, 14, juce::Colour (0xff090909));
    g.setGradientFill ({ juce::Colour (0xffffd166).withMultipliedBrightness (glow), cx, 300,
                         juce::Colour (0xffb4650a).withMultipliedBrightness (glow), cx - 200, 190, true });
    g.fillRoundedRectangle (face.toFloat(), 6);

    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (face);
    const juce::Colour ink (0xff1a0f02);
    auto arc = [&] (float r, float a, float b, float thick, juce::Colour c)
    {
        juce::Path p;
        p.addCentredArc (cx, cy, r, r, 0, a * pi / 180, b * pi / 180, true);
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (thick));
    };
    arc (272, -28, 11.6f, 2.0f, ink);
    arc (269, 11.6f, 29, 9.0f, red);
    const char* labels[] = { "20", "10", "7", "5", "3", "2", "1", "0", "1", "2", "3" };
    for (int i = 0; i < 11; ++i)
    {
        const float a = vuAngle[i + 1];
        const auto c = i > 7 ? red : ink;
        g.setColour (c); g.drawLine ({ polar (cx, cy, 273, a), polar (cx, cy, 286, a) }, 2.0f);
        const auto pt = polar (cx, cy, 299, a);
        text (g, labels[i], pt.x, pt.y, 17, c, true);
    }
    text (g, "-", 311 + o, 305, 22, ink, true);   text (g, "+", 554 + o, 306, 20, red, true);
    text (g, showGr ? "GR" : "VU", 425 + o, 316, 23, ink, true);
    g.setColour (juce::Colour (0xff120a00));
    g.drawLine ({ polar (cx, cy, 160, needle[ch]), polar (cx, cy, 291, needle[ch]) }, 2.6f);
    g.setGradientFill ({ juce::Colour (0x66000000), cx, 205, juce::Colour (0x00000000), cx, 232, false });
    g.fillRect (face);
}

void Canvas::paintBar (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff101010)); g.fillRect (0, 0, 1536, 88);
    g.setColour (juce::Colour (0xff2c2c2c)); g.fillRect (0, 87, 1536, 1);
    g.setColour (ivory);
    for (int i = 0; i < 3; ++i) g.fillRect (23, 35 + 8 * i, 26, 2);
    g.setFont (font (27, true));
    g.drawText ("ModeTackVU", R (90, 24, 180, 36), juce::Justification::centredLeft);
    g.setColour (amber); g.drawText (juce::String::fromUTF8 ("\xc3\x81mbar"), R (250, 24, 100, 36), juce::Justification::centredLeft);
    const juce::Colour chip (0xff1c1c1c);
    for (auto r : { R (403, 22, 41, 42), R (447, 22, 40, 42), R (497, 22, 306, 42), R (827, 22, 42, 42),
                    R (1233, 24, 133, 38), R (1398, 22, 79, 42), R (1481, 22, 42, 42) })
        box (g, r, 5, chip);
    box (g, proc.slot == 0 ? R (876, 22, 40, 42) : R (924, 22, 41, 42), 5, chip);
    text (g, "<", 423, 43, 24); text (g, ">", 467, 43, 24, dim); text (g, ">", 785, 43, 20, dim);
    g.setColour (ivory); g.setFont (font (18));
    g.drawText (proc.presetName, R (532, 22, 235, 42), juce::Justification::centredLeft);
    g.drawRect (840, 36, 16, 15, 2); g.fillRect (844, 36, 8, 6);                 // save icon
    text (g, "A", 896, 43, 20, proc.slot == 0 ? amber : dim, true);
    text (g, "B", 944, 43, 20, proc.slot == 1 ? amber : dim, true);
    text (g, juce::String::fromUTF8 ("A \xe2\x96\xb8 B"), 1011, 43, 17);
    text (g, juce::String::fromUTF8 ("\xe2\x86\xb6"), 1074, 42, 30, proc.undo.canUndo() ? ivory : dim);
    text (g, juce::String::fromUTF8 ("\xe2\x86\xb7"), 1119, 42, 30, proc.undo.canRedo() ? ivory : dim);
    text (g, "Size  " + juce::String (proc.uiScale) + "%", 1293, 43, 17);
    text (g, juce::String::fromUTF8 ("\xe2\x96\xbe"), 1347, 43, 15);
    text (g, "Bypass", 1437, 43, 17, value ("bypass") > 0.5f ? amber : ivory);
    const auto pc = value ("power") > 0.5f ? ivory : dim;
    juce::Path ring;
    ring.addCentredArc (1502, 44, 9, 9, 0, 0.6f, 2 * pi - 0.6f, true);
    g.setColour (pc); g.strokePath (ring, juce::PathStrokeType (2.2f)); g.fillRect (1501, 31, 2, 13);
}

void Canvas::paintFooterDynamics (juce::Graphics& g)
{
    const bool ext = value ("scext") > 0.5f;
    box (g, ext ? R (143, 908, 60, 30) : R (68, 908, 72, 30), 5, juce::Colour (0xff1d160a));
    text (g, "INT", 91, 923, 15, ext ? dim : amber, true);   text (g, "EXT", 180, 923, 15, ext ? amber : dim, true);
    lamp (g, ext ? 136.0f : 128.0f, 923, 6, 0.0f);

    // Real response of the left sidechain: HPF plus SC FILTER bell
    const float hpf = value ("schpf1"), freq = value ("scfreq");
    auto mag = [] (double f, double f0, double q, bool high, double gain)
    {
        const std::complex<double> s (0, f / f0);
        const auto den = s * s + s / q + 1.0;
        return std::abs (high ? s * s / den : (s * s + s * gain / q + 1.0) / den);
    };
    juce::Path curve;
    for (int i = 0; i <= 100; ++i)
    {
        const double f = 20.0 * std::pow (1000.0, i / 100.0);
        double m = mag (f, hpf, 0.7071, true, 1.0);
        if (freq > 20.5f) m *= mag (f, freq, 0.8, false, 2.0);
        const float x = 665 + 2.98f * i, y = juce::jlimit (868.0f, 938.0f, 902.0f - 2.6f * (float) juce::Decibels::gainToDecibels (m));
        if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
    }
    auto area = curve; area.lineTo (963, 940); area.lineTo (665, 940); area.closeSubPath();
    g.setColour (amber.withAlpha (0.14f)); g.fillPath (area);
    g.setColour (amber); g.strokePath (curve, juce::PathStrokeType (1.8f));

    const float db = juce::Decibels::gainToDecibels (proc.outPeak.load(), -100.0f);
    const float steps[] = { -24, -18, -12, -9, -6, -4.5f, -3, -2, -1, -0.5f, 0, 0.5f, 1, 2, 3, 4 };
    for (int i = 0; i < 16; ++i)
    {
        const bool on = db >= steps[i];
        g.setColour (on ? (steps[i] >= 0 ? juce::Colour (0xffff4a24) : amberHi) : juce::Colour (0xff2a241a));
        g.fillEllipse (1090 + 22.7f * i, 920, 8, 8);
    }
    const bool clip = proc.clipped.load();
    g.setColour (juce::Colour (0xff050505)); g.fillEllipse (1466, 914, 20, 20);
    g.setColour (juce::Colour (clip ? 0xffff3a1c : 0xff3a120c)); g.fillEllipse (1469, 917, 14, 14);
}

void Canvas::paint (juce::Graphics& g)
{
    if (background.isNull())
    {
        background = juce::Image (juce::Image::ARGB, 2304, 1536, true);
        juce::Graphics bg (background);
        bg.addTransform (juce::AffineTransform::scale (1.5f));
        paintBackground (bg);
    }
    g.drawImage (background, getLocalBounds().toFloat());
    paintBar (g);
    paintMeter (g, 0);
    paintMeter (g, 1);
    paintFooterDynamics (g);

    const bool power = value ("power") > 0.5f, link = value ("link") > 0.5f;
    box (g, { 742, 318, 52, 42 }, 7, juce::Colour (link ? 0xff241704 : 0xff0c0c0c));
    text (g, "LINK", 768, 339, 15, link ? amberHi : dim, true);
    const int dual = (int) value ("stereo"), mode = (int) value ("mode"), cal = (int) value ("vucal");
    g.setColour (juce::Colour (0xff060606)); g.fillRoundedRectangle (719, 375, 19, 36, 9);
    g.setColour (juce::Colour (0xff6d6a64)); g.fillEllipse (721, dual ? 394.0f : 377.0f, 15, 15);
    g.setFont (font (12.5f));
    g.setColour (dual ? dim : ivory); g.drawText ("STEREO", R (751, 374, 90, 18), juce::Justification::centredLeft);
    g.setColour (dual ? ivory : dim); g.drawText ("DUAL MONO", R (751, 393, 90, 18), juce::Justification::centredLeft);
    const char* modes[] = { "CLEAN", "CLASSIC", "TUBE" };
    for (int i = 0; i < 3; ++i)
    {
        lamp (g, 728, 492.0f + 32 * i, 7, power && mode == i ? 1.0f : 0.0f);
        g.setColour (mode == i ? ivory : dim); g.setFont (font (12.5f));
        g.drawText (modes[i], R (751, 483 + 32 * i, 80, 18), juce::Justification::centredLeft);
    }
    text (g, "0dB", 768, 638, 12, cal == 1 ? amberHi : ivory, true);
    lamp (g, cal == 0 ? 748.0f : cal == 2 ? 788.0f : 768.0f, cal == 1 ? 658.0f : 652.0f, 7, power ? 0.8f : 0.0f);

    auto glow = [power] (float level) { return power ? juce::jlimit (0.08f, 1.0f, (juce::Decibels::gainToDecibels (level, -100.0f) + 50) / 40) : 0.0f; };
    lamp (g, 732, 743, 20, glow (proc.inPeak.load()));
    lamp (g, 803, 743, 20, glow (proc.outPeak.load()));
    text (g, juce::String (1 << (int) value ("os")) + "x", 768, 828, 14);
}

// ---------------------------------------------------------------------------
AmbarEditor::AmbarEditor (AmbarProcessor& p) : AudioProcessorEditor (p), proc (p), canvas (p)
{
    addAndMakeVisible (canvas);
    canvas.onScale = [this] (int v) { applyScale (v); };
    applyScale (proc.uiScale);
}

// 100 % = 1152 x 768, so the window fits a 1080p screen; 150 % gives 1:1 with the artwork.
void AmbarEditor::applyScale (int percent)
{
    proc.uiScale = percent;
    setSize (1152 * percent / 100, 768 * percent / 100);
    resized();
}

void AmbarEditor::resized()
{
    canvas.setTransform (juce::AffineTransform::scale ((float) getWidth() / 1536.0f));
}
