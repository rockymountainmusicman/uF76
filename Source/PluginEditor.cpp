#include "PluginEditor.h"
#include "Fonts.h"
#include "Emblem.h"

namespace bnb
{
namespace
{
    using P = juce::Point<float>;
    const juce::Colour ink (0xff1e2126), paper (0xffe9e6dc), fog (0xffc7c9c4), light (0xffeebe52), blue (0xff3d5d80), sage (0xffa9beb2);
    constexpr float sweep = 2.35f;       // knobs turn about 135 degrees each way

    P turned (P c, float angle, float r) { return { c.x + std::sin (angle) * r, c.y - std::cos (angle) * r }; }

    // a hand-cut line: thick in the middle and pointed at the ends
    void cutLine (juce::Graphics& g, P a, P b, float w)
    {
        const auto d = b - a;
        const float len = std::max (0.01f, d.getDistanceFromOrigin());
        const P n (-d.y / len * w * 0.5f, d.x / len * w * 0.5f), mid = a + d * 0.5f;
        juce::Path p;
        p.startNewSubPath (a); p.quadraticTo (mid + n * 2.0f, b); p.quadraticTo (mid - n * 2.0f, a); p.closeSubPath();
        g.fillPath (p);
    }

    // a boxing glove, thumb to the right, in a 100 x 100 box
    void drawGlove (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour fill, juce::Colour line, bool mirrored)
    {
        juce::Graphics::ScopedSaveState save (g);
        const float s = std::min (box.getWidth(), box.getHeight()) / 100.0f;
        auto t = juce::AffineTransform::translation (-50.0f, -50.0f);
        if (mirrored) t = t.scaled (-1.0f, 1.0f);
        g.addTransform (t.scaled (s).translated (box.getCentreX(), box.getCentreY()));

        juce::Path fist;
        fist.startNewSubPath (30, 68); fist.cubicTo (14, 54, 12, 12, 42, 8); fist.cubicTo (68, 4, 76, 24, 73, 42);
        fist.cubicTo (72, 54, 68, 60, 66, 68); fist.closeSubPath();
        juce::Path thumb;
        thumb.startNewSubPath (62, 66); thumb.cubicTo (60, 50, 58, 36, 70, 31); thumb.cubicTo (86, 27, 90, 44, 82, 54);
        thumb.cubicTo (77, 61, 71, 66, 66, 70); thumb.closeSubPath();
        juce::Path cuff;
        cuff.startNewSubPath (28, 70); cuff.lineTo (68, 70); cuff.lineTo (72, 95); cuff.lineTo (25, 95); cuff.closeSubPath();

        for (auto* p : { &fist, &thumb, &cuff })
        {
            g.setColour (p == &cuff ? paper : fill); g.fillPath (*p);
            g.setColour (line); g.strokePath (*p, juce::PathStrokeType (4.2f, juce::PathStrokeType::curved));
        }
        g.setColour (line);
        for (int i = 0; i < 4; ++i) cutLine (g, { 38, 74.0f + 5.5f * (float) i }, { 58, 76.0f + 5.5f * (float) i }, 2.2f);
        g.setColour (paper.withAlpha (0.75f));
        for (int i = 0; i < 6; ++i) cutLine (g, { 25.0f + 0.5f * (float) i, 24.0f + 5.0f * (float) i }, { 40.0f - 1.5f * (float) i, 20.0f + 5.0f * (float) i }, 2.0f);
    }

    void drawKnob (juce::Graphics& g, P c, float r, float angle)
    {
        juce::Path body;
        const int lobes = 14;
        for (int i = 0; i <= lobes * 8; ++i)
        {
            const float t = juce::MathConstants<float>::twoPi * (float) i / (float) (lobes * 8);
            const auto pt = turned (c, t + angle, r * (0.965f + 0.035f * std::cos (t * (float) lobes)));
            if (i == 0) body.startNewSubPath (pt); else body.lineTo (pt);
        }
        body.closeSubPath();
        g.setColour (ink); g.fillPath (body, juce::AffineTransform::translation (r * 0.05f, r * 0.08f));
        g.setColour (paper); g.fillPath (body);
        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (body); g.setColour (ink);
            const float gap = std::max (1.9f, r * 0.075f);
            for (float y = -r; y < r; y += gap)      // hatching: heavier towards the lower right
            {
                const float half = std::sqrt (std::max (0.0f, r * r - y * y)), low = (y / r + 1.0f) * 0.5f;
                cutLine (g, { c.x - half * (0.15f + low * 0.85f) + (1.0f - low) * half * 0.9f, c.y + y },
                            { c.x + half * 1.05f, c.y + y + r * 0.05f }, gap * (0.35f + low * 0.75f));
            }
        }
        g.setColour (ink); g.strokePath (body, juce::PathStrokeType (std::max (1.3f, r * 0.055f)));
        const float cap = r * 0.62f;
        g.setColour (paper); g.fillEllipse (c.x - cap, c.y - cap, cap * 2, cap * 2);
        g.setColour (ink);   g.drawEllipse (c.x - cap, c.y - cap, cap * 2, cap * 2, std::max (1.0f, r * 0.04f));
        for (float q : { 0.80f, 0.60f, 0.40f }) g.drawEllipse (c.x - cap * q, c.y - cap * q, cap * q * 2, cap * q * 2, 0.7f);

        juce::Path line;
        line.startNewSubPath (turned (c, angle, r * 0.22f)); line.lineTo (turned (c, angle, r * 0.93f));
        const float w = std::max (2.2f, r * 0.10f);
        g.setColour (ink);   g.strokePath (line, juce::PathStrokeType (w * 2.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (light); g.strokePath (line, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

Fonts::Fonts()
{
    using namespace fontdata;
    title = juce::Typeface::createSystemTypefaceFor (abril, sizeof abril);
    caps  = juce::Typeface::createSystemTypefaceFor (spectral, sizeof spectral);
    label = juce::Typeface::createSystemTypefaceFor (barlow, sizeof barlow);
}

Look::Look (const Fonts& f) : fonts (f)
{
    setDefaultSansSerifTypeface (f.label);
    using C = juce::ComboBox; using B = juce::TextButton; using M = juce::PopupMenu; using T = juce::TooltipWindow; using A = juce::AlertWindow; using E = juce::TextEditor;
    setColour (C::backgroundColourId, paper); setColour (C::textColourId, ink); setColour (C::outlineColourId, ink); setColour (C::arrowColourId, ink);
    setColour (B::buttonColourId, paper); setColour (B::textColourOffId, ink); setColour (B::textColourOnId, ink);
    setColour (M::backgroundColourId, paper); setColour (M::textColourId, ink); setColour (M::headerTextColourId, ink.withAlpha (0.6f));
    setColour (M::highlightedBackgroundColourId, ink); setColour (M::highlightedTextColourId, paper);
    setColour (T::backgroundColourId, ink); setColour (T::textColourId, paper); setColour (T::outlineColourId, ink);
    setColour (A::backgroundColourId, paper); setColour (A::textColourId, ink); setColour (A::outlineColourId, ink);
    setColour (E::backgroundColourId, juce::Colours::white); setColour (E::textColourId, ink); setColour (E::outlineColourId, ink);
    setColour (juce::CaretComponent::caretColourId, ink);
}

Theme themeOf (int model)
{
    if (model == uf76::modelBlue) return { juce::Colour (0xffd0d2cc), blue, ink, paper };
    if (model == uf76::modelOpto) return { sage, juce::Colour (0xffb2968a), ink, ink };
    return { juce::Colour (0xff2a2e35), juce::Colour (0xff14161a), paper, paper };
}

// ---------------------------------------------------------------- controls
Knob::Knob (const juce::String& name, const juce::String& help, float diameter, const Fonts& f) : letters (ink), d (diameter), fonts (f)
{
    setSliderStyle (RotaryHorizontalVerticalDrag);
    setTextBoxStyle (NoTextBox, false, 0, 0);
    setMouseDragSensitivity (220);
    setName (name); setTitle (name); setTooltip (help);
    setWantsKeyboardFocus (true);
}

void Knob::placeAt (float cx, float cy)
{
    const float w = d + 44.0f, h = d + 62.0f;
    setBounds (juce::Rectangle<float> (cx - w * 0.5f, cy - d * 0.5f - 14.0f, w, h).toNearestInt());
}

bool Knob::hitTest (int x, int y) { return centre().getDistanceFrom ({ (float) x, (float) y }) <= d * 0.5f + 6.0f; }

void Knob::paint (juce::Graphics& g)
{
    const auto c = centre();
    const float r = d * 0.5f;
    g.setColour (letters);
    for (int i = 0; i <= 10; ++i)
    {
        const float a = ((float) i / 5.0f - 1.0f) * sweep;
        g.drawLine ({ turned (c, a, r + 5.0f), turned (c, a, r + (i % 5 == 0 ? 12.0f : 9.0f)) }, i % 5 == 0 ? 2.0f : 1.2f);
    }
    drawKnob (g, c, r, ((float) valueToProportionOfLength (getValue()) * 2.0f - 1.0f) * sweep);
    auto words = getLocalBounds().toFloat().withTop (c.y + r + 8.0f);
    g.setColour (letters); g.setFont (Fonts::of (fonts.title, d > 80.0f ? 20.0f : 15.0f));
    g.drawText (getName(), words.removeFromTop (d > 80.0f ? 22.0f : 18.0f), juce::Justification::centred, false);
    g.setColour (letters.withAlpha (over || hasKeyboardFocus (false) ? 1.0f : 0.8f)); g.setFont (Fonts::of (fonts.label, 15.0f));
    g.drawText (getTextFromValue (getValue()), words.removeFromTop (16.0f), juce::Justification::centred, false);
}

Push::Push (Kind k, const juce::String& words, const juce::String& help, const Fonts& f, int m)
    : juce::Button (words), letters (ink), kind (k), model (m), fonts (f)
{
    setTooltip (help); setTitle (words);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Push::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat();
    const bool lit = getToggleState();
    const float dim = isEnabled() ? 1.0f : 0.35f;

    if (kind == lamp)
    {
        const P c (12.0f, r.getCentreY());
        g.setColour (lit ? light : ink.brighter (0.25f)); g.fillEllipse (c.x - 8, c.y - 8, 16, 16);
        g.setColour (letters == ink ? ink : paper); g.drawEllipse (c.x - 8, c.y - 8, 16, 16, 2.0f);
        g.setColour (letters.withAlpha (over ? 1.0f : 0.9f)); g.setFont (Fonts::of (fonts.title, 15.0f));
        g.drawText (getName(), r.withTrimmedLeft (27), juce::Justification::centredLeft, false);
        return;
    }
    if (kind == key)
    {
        auto k = r.reduced (2.0f);
        g.setColour (ink.withMultipliedAlpha (dim)); if (! down && ! lit) g.fillRoundedRectangle (k.translated (1.5f, 2.0f), 4.0f);
        if (down || lit) k = k.translated (1.0f, 1.5f);
        g.setColour ((lit ? light : over ? paper.brighter (0.3f) : paper).withMultipliedAlpha (dim)); g.fillRoundedRectangle (k, 4.0f);
        g.setColour (ink.withMultipliedAlpha (dim)); g.drawRoundedRectangle (k, 4.0f, 1.8f);
        g.setFont (Fonts::of (fonts.title, 15.0f)); g.drawText (getName(), k, juce::Justification::centred, false);
        return;
    }
    // a corner of the ring
    r = r.reduced (1.5f);
    const auto t = themeOf (model);
    g.setColour (lit ? t.band : over ? paper.brighter (0.3f) : paper); g.fillRoundedRectangle (r, 5.0f);
    g.setColour (ink); g.drawRoundedRectangle (r, 5.0f, lit ? 3.0f : 1.8f);
    const auto words = lit ? t.lettersOnBand : ink;
    auto inside = r.reduced (10.0f, 5.0f);
    if (model != uf76::modelOpto)
        drawGlove (g, inside.removeFromLeft (46.0f), model == uf76::modelBlue ? (lit ? blue.brighter (0.35f) : blue) : (lit ? ink.brighter (0.3f) : ink), lit ? paper : ink, false);
    else
    {
        auto c = inside.removeFromLeft (46.0f).getCentre();     // the cell's little light
        g.setColour (ink); g.fillRoundedRectangle (c.x - 15, c.y - 20, 30, 40, 14.0f);
        g.setColour (light); g.fillEllipse (c.x - 9, c.y - 12, 18, 18);
        g.setColour (paper); g.fillRect (c.x - 3.5f, c.y + 5.0f, 7.0f, 14.0f);
    }
    inside.removeFromLeft (8.0f);
    g.setColour (words); g.setFont (Fonts::of (fonts.title, 23.0f));
    g.drawText (getName(), inside.removeFromTop (27.0f), juce::Justification::bottomLeft, false);
    g.setFont (Fonts::of (fonts.label, 14.5f)); g.drawText (line, inside, juce::Justification::centredLeft, false);
}

// ---------------------------------------------------------------- the meter
void Needle::show (int newMode, float db)
{
    // gain reduction reads from 0 on the right to 20 on the left; output from -40 on the left to +6 dBFS on the right
    const float pos = newMode == 0 ? 1.0f - juce::jlimit (0.0f, 1.0f, db / 20.0f) : newMode == 1 ? juce::jlimit (0.0f, 1.0f, (db + 40.0f) / 46.0f) : 0.0f;
    if (newMode == mode && std::abs (pos - at) < 0.0015f) return;
    mode = newMode; at = pos; repaint();
}

void Needle::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (ink); g.fillRoundedRectangle (r, 8.0f);
    r = r.reduced (6.0f);
    g.setColour (mode == 2 ? fog.darker (0.15f) : juce::Colour (0xfff1dfa9)); g.fillRoundedRectangle (r, 4.0f);
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (r.toNearestInt());

    const P pivot (r.getCentreX(), r.getBottom() + r.getHeight() * 0.42f);
    const float radius = r.getHeight() * 1.13f, span = 0.68f;
    auto angle = [&] (float t) { return (t * 2.0f - 1.0f) * span; };

    juce::Path arc; arc.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f, -span, span, true);
    g.setColour (ink); g.strokePath (arc, juce::PathStrokeType (2.0f));
    g.setFont (Fonts::of (fonts.label, 14.0f));
    auto mark = [&] (float t, const juce::String& s)
    {
        g.drawLine ({ turned (pivot, angle (t), radius), turned (pivot, angle (t), radius + (s.isEmpty() ? 5.0f : 9.0f)) }, s.isEmpty() ? 1.2f : 2.0f);
        if (s.isNotEmpty()) g.drawText (s, juce::Rectangle<float> (30, 14).withCentre (turned (pivot, angle (t), radius + 18.0f)), juce::Justification::centred, false);
    };
    if (mode == 1) for (int db = -40; db <= 6; db += 2) mark ((float) (db + 40) / 46.0f, db % 10 == 0 || db == 6 ? juce::String (db) : juce::String());
    else           for (int db = 0; db <= 20; ++db)     mark (1.0f - (float) db / 20.0f, db % 5 == 0 || db == 3 ? juce::String (db) : juce::String());
    g.setFont (Fonts::of (fonts.caps, 13.0f));
    g.drawText (mode == 1 ? "Output, dBFS" : mode == 0 ? "Gain Reduction, dB" : "Meter Off", r.withTrimmedTop (r.getHeight() * 0.62f), juce::Justification::centredTop, false);

    const auto tip = turned (pivot, angle (at), radius + 4.0f);
    g.setColour (ink.withAlpha (0.25f)); g.drawLine ({ pivot + P (3, 2), tip + P (3, 2) }, 2.2f);
    g.setColour (ink); g.drawLine ({ pivot, tip }, 2.4f);
}
}

// ---------------------------------------------------------------- the window
using namespace bnb;

Uf76Editor::Uf76Editor (Uf76Processor& p)
    : AudioProcessorEditor (&p), processor (p),
      input   ("Input",   "How hard the signal hits the compressor. The threshold is fixed, so more input means more compression", 124.0f, fonts),
      output  ("Output",  "Level into the output amplifier. The blue one starts to break up sooner", 124.0f, fonts),
      attack  ("Attack",  "Faster to the right. Black and Blue: 800 down to 20 microseconds. Opto: 40 down to 2 ms", 66.0f, fonts),
      release ("Release", "Faster to the right. Black and Blue: 1.1 s down to 50 ms, and slower after long passages", 66.0f, fonts),
      colour  ("Color",  "How much the circuit distorts. On Black and Blue, 5 is the circuit as modelled and 0 is nearly clean", 46.0f, fonts),
      needle (fonts),
      allIn (Push::key, "All", "Every ratio button pushed in at once: more distortion, a late attack and a hard squeeze", fonts),
      on (Push::lamp, "On", "Off passes the sound through untouched", fonts),
      link (Push::lamp, "Link", "Both channels follow the louder one, so the stereo picture stays put", fonts),
      colourOnly (Push::lamp, "Just the Color", "No compression at all: the sound only runs through the circuit", fonts)
{
    setLookAndFeel (&look);
    emblem = juce::Drawable::parseSVGPath (emblemPath);
    auto& s = processor.apvts;

    addAndMakeVisible (content);
    back.owner = this; back.setInterceptsMouseClicks (false, false); back.setBufferedToImage (true);
    content.addAndMakeVisible (back);

    juce::StringArray factory;
    for (int i = 0; i < processor.getNumPresets(); ++i) factory.add (processor.getPresetName (i));
    // "uF76" is the name the presets are filed under, so the ones already saved stay in the list
    presets = std::make_unique<ufx::PresetBar> (processor, "uF76", factory, [this] (int i) { processor.applyPreset (i); refresh(); });
    content.addAndMakeVisible (*presets);

    struct Bind { Knob& k; const char* id; };
    for (auto& b : { Bind { input, "input" }, Bind { output, "output" }, Bind { attack, "attack" }, Bind { release, "release" }, Bind { colour, "color" } })
    {
        content.addAndMakeVisible (b.k);
        attachments.push_back (std::make_unique<SA> (s, b.id, b.k));
        b.k.setDoubleClickReturnValue (true, s.getParameterRange (b.id).convertFrom0to1 (s.getParameter (b.id)->getDefaultValue()));
        const bool db = &b.k == &input || &b.k == &output;
        b.k.textFromValueFunction = [db] (double v) { return db ? (v > 0.04 ? "+" : "") + juce::String (std::abs (v) < 0.05 ? 0.0 : v, 1) + " dB" : juce::String (v * 10.0, 1); };
        b.k.updateText();
    }

    content.addAndMakeVisible (needle);
    static const char* names[] = { "The Black", "The Blue", "Opto" };
    static const char* lines[] = { "Later circuit: tight and clean", "First circuit: round and gritty", "Our own, slow and smooth" };
    for (int m = 0; m < 3; ++m)
    {
        auto* b = corners.add (new Push (Push::corner, names[m], m == 2 ? "The optical circuit of uF76, for sessions made with it" : "Switch circuits. The knobs stay where they are, so you can compare", fonts, m));
        b->line = lines[m];
        b->onClick = [this, m] { tap ("model", (float) m); };
        content.addAndMakeVisible (b);
    }
    for (int i = 3; i >= 0; --i)
    {
        auto* b = ratios.add (new Push (Push::key, juce::String (uf76::ratioValue (i), 0), "Ratio " + juce::String (uf76::ratioValue (i), 0) + ":1", fonts));
        b->onClick = [this, i] { tap ("ratio", (float) i); tap ("allbuttons", 0.0f); };
        content.addAndMakeVisible (b);
    }
    allIn.onClick      = [this] { tap ("allbuttons", get ("allbuttons") > 0.5f ? 0.0f : 1.0f); };
    on.onClick         = [this] { tap ("active", get ("active") > 0.5f ? 0.0f : 1.0f); };
    link.onClick       = [this] { tap ("link", get ("link") > 0.5f ? 0.0f : 1.0f); };
    colourOnly.onClick = [this] { tap ("coloronly", get ("coloronly") > 0.5f ? 0.0f : 1.0f); };
    for (auto* b : { &allIn, &on, &link, &colourOnly }) content.addAndMakeVisible (b);
    static const char* modes[] = { "GR", "Out", "Off" };
    for (int i = 0; i < 3; ++i)
    {
        auto* b = meters.add (new Push (Push::key, modes[i], i == 0 ? "The meter shows gain reduction" : i == 1 ? "The meter shows the output level" : "Meter off", fonts));
        b->onClick = [this, i] { tap ("meter", (float) i); };
        content.addAndMakeVisible (b);
    }

    refresh();
    setResizable (true, true);
    setResizeLimits (baseW * 2 / 3, baseH * 2 / 3, baseW * 2, baseH * 2);
    getConstrainer()->setFixedAspectRatio ((double) baseW / (double) baseH);
    setSize (baseW, baseH);
    startTimerHz (30);
}

Uf76Editor::~Uf76Editor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void Uf76Editor::tap (const char* id, float value)
{
    auto* p = processor.apvts.getParameter (id);
    const float v = p->convertTo0to1 (value);
    if (! juce::approximatelyEqual (v, p->getValue())) { p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture(); }
    refresh();
}

void Uf76Editor::refresh()
{
    const int m = (int) get ("model"), mode = (int) get ("meter");
    const bool opto = m == uf76::modelOpto, all = ! opto && get ("allbuttons") > 0.5f;
    if (m != model)
    {
        model = m;
        const auto t = themeOf (m);
        for (auto* k : { &input, &output, &attack, &release }) { k->letters = t.letters; k->repaint(); }
        back.repaint();
    }
    auto set = [] (Push& b, bool v) { b.setToggleState (v, juce::dontSendNotification); };
    for (int i = 0; i < 3; ++i) { set (*corners[i], i == m); set (*meters[i], i == mode); }
    for (int i = 0; i < 4; ++i) set (*ratios[i], all || (int) get ("ratio") == 3 - i);
    set (allIn, all); allIn.setEnabled (! opto);
    set (on, get ("active") > 0.5f); set (link, get ("link") > 0.5f); set (colourOnly, get ("coloronly") > 0.5f);
}

void Uf76Editor::timerCallback()
{
    refresh();
    const int mode = (int) get ("meter");
    const float target = mode == 1 ? juce::jlimit (-60.0f, 12.0f, processor.meterOutDb.load()) : processor.meterGrDb.load();
    shown += (target - shown) * (target > shown ? 0.6f : 0.2f);
    needle.show (mode, shown);
}

void Uf76Editor::paint (juce::Graphics& g) { g.fillAll (fog); }

void Uf76Editor::paintBack (juce::Graphics& g)
{
    const auto t = themeOf (model);
    g.fillAll (fog);
    juce::Random grain (76);
    g.setColour (ink.withAlpha (0.045f));
    for (int i = 0; i < 260; ++i) { const float x = grain.nextFloat() * baseW, y = grain.nextFloat() * baseH; cutLine (g, { x, y }, { x + 20 + grain.nextFloat() * 90, y + grain.nextFloat() }, 1.4f); }

    // the bill's heading
    g.setColour (ink); g.setFont (Fonts::of (fonts.title, 34.0f));
    g.drawText ("The Black and Blue", 22, 8, 330, 38, juce::Justification::centredLeft, false);

    // the panel, in the colours of the corner that was picked
    const juce::Rectangle<float> panel (20, 134, baseW - 40, 296);
    g.setColour (ink); g.fillRoundedRectangle (panel.translated (3, 4), 7.0f);
    g.setColour (t.panel); g.fillRoundedRectangle (panel, 7.0f);
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path clip; clip.addRoundedRectangle (panel, 7.0f); g.reduceClipRegion (clip);
        g.setColour ((t.letters == ink ? ink : paper).withAlpha (0.06f));
        for (int i = 0; i < 220; ++i) { const float x = panel.getX() + grain.nextFloat() * panel.getWidth(), y = panel.getY() + grain.nextFloat() * panel.getHeight(); cutLine (g, { x, y }, { x + 20 + grain.nextFloat() * 80, y }, 1.3f); }
        // the middle of the ring, where the meter and the ratio buttons are
        const juce::Rectangle<float> band (panel.getX() + 312, panel.getY(), 288, panel.getHeight());
        g.setColour (t.band); g.fillRect (band);
        g.setColour (t.letters == ink ? ink : paper.withAlpha (0.5f)); g.fillRect (band.getX() - 1.5f, band.getY(), 3.0f, band.getHeight()); g.fillRect (band.getRight() - 1.5f, band.getY(), 3.0f, band.getHeight());
        // the ropes
        for (int i = 0; i < 3; ++i)
        {
            const float y = panel.getBottom() - 30.0f + 9.0f * (float) i;
            for (auto x : { juce::Range<float> (panel.getX() + 26, band.getX() - 14), juce::Range<float> (band.getRight() + 14, panel.getRight() - 26) })
            {
                g.setColour (t.letters.withAlpha (0.75f)); g.fillRoundedRectangle (x.getStart(), y - 1.7f, x.getLength(), 3.4f, 1.7f);
            }
        }
    }
    g.setColour (ink); g.drawRoundedRectangle (panel, 7.0f, 3.0f);
    for (float x : { panel.getX() + 14, panel.getRight() - 14 }) for (float y : { panel.getY() + 14, panel.getBottom() - 14 })
    {
        g.setColour (paper); g.fillEllipse (x - 6, y - 6, 12, 12); g.setColour (ink); g.drawEllipse (x - 6, y - 6, 12, 12, 1.6f);
        g.drawLine ({ turned ({ x, y }, x + y, 5), turned ({ x, y }, x + y + 3.1416f, 5) }, 1.8f);
    }
    g.setColour (t.lettersOnBand); g.setFont (Fonts::of (fonts.title, 15.0f));
    g.drawText ("Ratio", 332, 344, 288, 18, juce::Justification::centred, false);

    // the maker's mark
    g.setColour (ink);
    g.fillPath (emblem, emblem.getTransformToScaleToFit ({ baseW - 192, 458, 30, 50 }, true));
    g.setFont (Fonts::of (fonts.title, 19.0f)); g.drawText ("Umberfield", baseW - 156, 462, 130, 22, juce::Justification::centredLeft, false);
    g.setFont (Fonts::of (fonts.caps, 13.0f)); g.drawText ("Audio", baseW - 156, 484, 130, 18, juce::Justification::centredLeft, false);
}

void Uf76Editor::resized()
{
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseW));
    content.setBounds (0, 0, baseW, baseH);
    back.setBounds (content.getLocalBounds());
    presets->setBounds (390, 14, baseW - 410, 28);

    for (int m = 0; m < 3; ++m) corners[m]->setBounds (20 + m * 289, 58, 282, 66);

    input.placeAt (118, 244);   attack.placeAt (262, 264);
    release.placeAt (684, 264); output.placeAt (802, 244);
    needle.setBounds (346, 146, 260, 150);
    for (int i = 0; i < 3; ++i) meters[i]->setBounds (394 + i * 56, 304, 52, 28);
    for (int i = 0; i < 4; ++i) ratios[i]->setBounds (346 + i * 52, 366, 48, 40);
    allIn.setBounds (346 + 4 * 52, 366, 52, 40);

    on.setBounds (28, 472, 60, 26); link.setBounds (106, 472, 70, 26); colourOnly.setBounds (200, 472, 160, 26);
    colour.placeAt (450, 474);
}
