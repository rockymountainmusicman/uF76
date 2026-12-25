#pragma once

#include "PluginProcessor.h"
#include "UserPresets.h"

// The face of The Black and Blue: a prize-fight bill from the 1940s, printed in ink on paper. The corner you pick, black or
// blue, colours the panel. Everything is drawn in code.
namespace bnb
{
struct Fonts
{
    juce::Typeface::Ptr title, caps, label;
    Fonts();
    static juce::Font of (const juce::Typeface::Ptr& t, float h) { return juce::Font (juce::FontOptions (t).withHeight (h)); }
};

struct Look final : public juce::LookAndFeel_V4
{
    explicit Look (const Fonts&);
    juce::Font getComboBoxFont (juce::ComboBox&) override               { return Fonts::of (fonts.label, 16.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override      { return Fonts::of (fonts.label, 16.0f); }
    juce::Font getPopupMenuFont() override                              { return Fonts::of (fonts.label, 17.0f); }
    const Fonts& fonts;
};

struct Theme { juce::Colour panel, band, letters, lettersOnBand; };
Theme themeOf (int model);

class Knob final : public juce::Slider
{
public:
    Knob (const juce::String& name, const juce::String& help, float diameter, const Fonts&);
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseEnter (const juce::MouseEvent& e) override { over = true;  repaint(); juce::Slider::mouseEnter (e); }
    void mouseExit (const juce::MouseEvent& e) override  { over = false; repaint(); juce::Slider::mouseExit (e); }
    void placeAt (float cx, float cy);
    juce::Colour letters;
private:
    juce::Point<float> centre() const { return { (float) getWidth() * 0.5f, d * 0.5f + 14.0f }; }
    const float d;
    const Fonts& fonts;
    bool over = false;
};

// A push button (ratio, meter), a lamp with words beside it, or a corner card (circuit).
class Push final : public juce::Button
{
public:
    enum Kind { key, lamp, corner };
    Push (Kind, const juce::String& text, const juce::String& help, const Fonts&, int model = 0);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    juce::Colour letters;
    juce::String line;                   // corner: the words under the name
private:
    const Kind kind;
    const int model;
    const Fonts& fonts;
};

class Needle final : public juce::Component
{
public:
    explicit Needle (const Fonts& f) : fonts (f) {}
    void show (int mode, float db);
    void paint (juce::Graphics&) override;
private:
    const Fonts& fonts;
    int mode = -1;
    float at = 0.0f;                     // 0 left .. 1 right
};
}

class Uf76Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Uf76Editor (Uf76Processor&);
    ~Uf76Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();                      // the buttons and colours follow the parameters
    static constexpr int baseW = 900, baseH = 550;

private:
    void timerCallback() override;
    float get (const char* id) const { return processor.apvts.getRawParameterValue (id)->load(); }
    void tap (const char* id, float value);
    void paintBack (juce::Graphics&);

    struct Back final : juce::Component
    {
        Uf76Editor* owner = nullptr;
        void paint (juce::Graphics& g) override { owner->paintBack (g); }
    };

    Uf76Processor& processor;
    bnb::Fonts fonts;                    // before everything that draws with them
    bnb::Look look { fonts };
    juce::Component content;             // laid out at baseW x baseH and scaled to the window
    Back back;
    juce::Path emblem;
    std::unique_ptr<ufx::PresetBar> presets;
    bnb::Knob input, output, attack, release, colour;
    bnb::Needle needle;
    juce::OwnedArray<bnb::Push> corners, ratios, meters;
    bnb::Push allIn, on, link, colourOnly;
    juce::TooltipWindow tips { this, 600 };

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::vector<std::unique_ptr<SA>> attachments;

    int model = -1;
    float shown = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Uf76Editor)
};
