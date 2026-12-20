#include "PluginEditor.h"

namespace
{
    const juce::Colour accent { 0xff5ec2b7 };
}

static void tenScale (juce::Slider& sl)
{
    sl.textFromValueFunction = [] (double v) { return juce::String (v * 10.0, 1); };
    sl.valueFromTextFunction = [] (const juce::String& t) { return t.getDoubleValue() / 10.0; };
    sl.updateText();
}

Uf76Editor::Uf76Editor (Uf76Processor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&look);
    auto& s = processor.apvts;

    content.addAndMakeVisible (meter);
    content.addAndMakeVisible (active);
    content.addAndMakeVisible (link);
    aActive = std::make_unique<BA> (s, "active", active);
    aLink   = std::make_unique<BA> (s, "link", link);

    ratio.addItemList ({ "4:1", "8:1", "12:1", "20:1" }, 1);
    content.addAndMakeVisible (ratio);
    aRatio = std::make_unique<CA> (s, "ratio", ratio);
    ratioL.setText ("RATIO", juce::dontSendNotification);
    ratioL.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    content.addAndMakeVisible (ratioL);

    meterMode.addItemList ({ "Gain Reduction", "Output", "Off" }, 1);
    content.addAndMakeVisible (meterMode);
    aMeter = std::make_unique<CA> (s, "meter", meterMode);
    meterModeL.setText ("METER", juce::dontSendNotification);
    meterModeL.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    content.addAndMakeVisible (meterModeL);

    setupKnob (input,   inputL,   "INPUT",   " dB");
    setupKnob (attack,  attackL,  "ATTACK",  "");
    setupKnob (release, releaseL, "RELEASE", "");
    setupKnob (output,  outputL,  "OUTPUT",  " dB");
    setupBar  (color,   colorL,   "COLOUR");

    aInput   = std::make_unique<SA> (s, "input",   input);
    aAttack  = std::make_unique<SA> (s, "attack",  attack);
    aRelease = std::make_unique<SA> (s, "release", release);
    aOutput  = std::make_unique<SA> (s, "output",  output);
    aColor   = std::make_unique<SA> (s, "color",   color);

    for (auto* sl : { &attack, &release, &color })
        tenScale (*sl);

    {

        juce::StringArray factory;

        for (int i = 0; i < processor.getNumPresets(); ++i) factory.add (processor.getPresetName (i));

        presets = std::make_unique<ufx::PresetBar> (processor, "uF76", factory, [this] (int i) { processor.applyPreset (i); });

        content.addAndMakeVisible (*presets);

    }

    addAndMakeVisible (content);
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

void Uf76Editor::setupKnob (juce::Slider& sl, juce::Label& lb, const juce::String& name, const juce::String& suffix)
{
    sl.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    sl.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    sl.setTextValueSuffix (suffix);
    content.addAndMakeVisible (sl);

    lb.setText (name, juce::dontSendNotification);
    lb.setJustificationType (juce::Justification::centred);
    lb.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    content.addAndMakeVisible (lb);
}

void Uf76Editor::setupBar (juce::Slider& sl, juce::Label& lb, const juce::String& name)
{
    sl.setSliderStyle (juce::Slider::LinearHorizontal);
    sl.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 18);
    content.addAndMakeVisible (sl);

    lb.setText (name, juce::dontSendNotification);
    lb.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    content.addAndMakeVisible (lb);
}

void Uf76Editor::timerCallback()
{
    const int mode = (int) processor.apvts.getRawParameterValue ("meter")->load();

    float target = 0.0f;
    float fill = 0.0f;
    juce::String text;

    if (mode == 0)          // gain reduction, 0..20 dB
    {
        target = processor.meterGrDb.load();
        shown += (target - shown) * (target > shown ? 0.6f : 0.15f);
        fill = shown / 20.0f;
        text = "GR  " + juce::String (shown, 1) + " dB";
    }
    else if (mode == 1)     // output peak, -40..+6 dBFS
    {
        target = processor.meterOutDb.load();
        shown += (target - shown) * (target > shown ? 0.6f : 0.15f);
        fill = (shown + 40.0f) / 46.0f;
        text = "OUT  " + juce::String (shown, 1) + " dBFS";
    }

    meter.setReading (fill, text, mode != 2);
}

void Uf76Editor::paint (juce::Graphics& g)
{
    g.addTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseW));

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff171d20), 0.0f, 0.0f,
                                             juce::Colour (0xff0b0e10), 0.0f, (float) baseH, false));
    g.fillAll();

    auto header = juce::Rectangle<int> (0, 0, baseW, baseH).reduced (20).removeFromTop (44);
    g.setColour (accent);
    g.setFont (juce::FontOptions (32.0f, juce::Font::bold));
    g.drawText ("uF76", header.removeFromLeft (110), juce::Justification::centredLeft);
    g.setColour (juce::Colours::lightgrey.withAlpha (0.7f));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("OPTICAL COMPRESSOR", header.removeFromLeft (220), juce::Justification::centredLeft);

    for (const auto& r : { panelMeter, panelMain })
    {
        g.setColour (juce::Colour (0x14ffffff));
        g.fillRoundedRectangle (r.toFloat(), 10.0f);
        g.setColour (accent.withAlpha (0.25f));
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);
    }
}

void Uf76Editor::resized()
{
    const float s = (float) getWidth() / (float) baseW;
    content.setTransform (juce::AffineTransform::scale (s));
    content.setBounds (0, 0, baseW, baseH);
    layout();
}

void Uf76Editor::layout()
{
    auto area = juce::Rectangle<int> (0, 0, baseW, baseH).reduced (20);
    auto header = area.removeFromTop (44);
    presets->setBounds (header.removeFromRight (330).withSizeKeepingCentre (330, 28));
    area.removeFromTop (8);

    panelMeter = area.removeFromTop (84);
    {
        auto inner = panelMeter.reduced (14, 12);
        auto right = inner.removeFromRight (160);
        meterModeL.setBounds (right.removeFromTop (20));
        meterMode.setBounds (right.removeFromTop (28));
        inner.removeFromRight (14);
        meter.setBounds (inner);
    }
    area.removeFromTop (10);

    panelMain = area.removeFromTop (236);
    {
        auto inner = panelMain.reduced (14, 10);
        auto head = inner.removeFromTop (30);
        active.setBounds (head.removeFromLeft (70));
        link.setBounds (head.removeFromLeft (70));
        ratio.setBounds (head.removeFromRight (110));
        ratioL.setBounds (head.removeFromRight (70));

        const int w = inner.getWidth() / 4;
        juce::Slider* sl[] { &input, &attack, &release, &output };
        juce::Label*  lb[] { &inputL, &attackL, &releaseL, &outputL };
        for (int k = 0; k < 4; ++k)
        {
            auto cell = inner.removeFromLeft (w);
            lb[k]->setBounds (cell.removeFromTop (18));
            sl[k]->setBounds (cell);
        }
    }
    area.removeFromTop (10);

    auto row = area.removeFromTop (28);
    colorL.setBounds (row.removeFromLeft (110));
    color.setBounds (row);
}
