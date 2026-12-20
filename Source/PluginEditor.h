#pragma once

#include "PluginProcessor.h"
#include "Look.h"
#include "UserPresets.h"

// Simple segmented bar meter used for gain reduction / output level.
class MeterBar : public juce::Component
{
public:
    void setReading (float newFill, const juce::String& newText, bool isEnabled)
    {
        fill = juce::jlimit (0.0f, 1.0f, newFill);
        text = newText;
        enabled = isEnabled;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff0b0c10));
        g.fillRoundedRectangle (r, 6.0f);

        auto bar = r.reduced (8.0f, 8.0f);
        bar.removeFromBottom (14.0f);
        const int segments = 40;
        const float segW = bar.getWidth() / (float) segments;
        for (int i = 0; i < segments; ++i)
        {
            const float pos = (float) i / (float) segments;
            const bool lit = enabled && pos < fill;
            auto colour = pos < 0.7f ? juce::Colour (0xff5ec2b7)
                        : pos < 0.9f ? juce::Colour (0xffe8b04a)
                                     : juce::Colour (0xffd8483c);
            g.setColour (lit ? colour : juce::Colour (0xff1c1e25));
            g.fillRect (bar.getX() + (float) i * segW + 1.0f, bar.getY(), segW - 2.0f, bar.getHeight());
        }

        g.setColour (juce::Colours::lightgrey);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (enabled ? text : juce::String ("meter off"),
                    getLocalBounds().removeFromBottom (18).reduced (8, 0), juce::Justification::centredRight);
    }

private:
    float fill = 0.0f;
    juce::String text;
    bool enabled = true;
};

class Uf76Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Uf76Editor (Uf76Processor&);
    ~Uf76Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void timerCallback() override;
    void layout();
    void setupKnob (juce::Slider&, juce::Label&, const juce::String& name, const juce::String& suffix);
    void setupBar (juce::Slider&, juce::Label&, const juce::String& name);

    PedalLookAndFeel look { juce::Colour (0xff5ec2b7) };   // must stay the first member

    Uf76Processor& processor;

    juce::Component content;   // all controls live here and are scaled to the window size
    static constexpr int baseW = 640, baseH = 460;

    juce::Rectangle<int> panelMeter, panelMain;
    MeterBar meter;
    juce::ToggleButton active { "On" }, link { "Link" };
    juce::ComboBox ratio, meterMode;
    std::unique_ptr<ufx::PresetBar> presets;   // factory presets + your own (Save / Delete)
    juce::Label ratioL, meterModeL;
    juce::Slider input, attack, release, output, color;
    juce::Label inputL, attackL, releaseL, outputL, colorL;

    std::unique_ptr<BA> aActive, aLink;
    std::unique_ptr<CA> aRatio, aMeter;
    std::unique_ptr<SA> aInput, aAttack, aRelease, aOutput, aColor;

    float shown = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Uf76Editor)
};
