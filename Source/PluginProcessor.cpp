#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "bookends/BookendsStrip.h"

using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;

juce::AudioProcessorValueTreeState::ParameterLayout Uf76Processor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<APB> (juce::ParameterID { "active", 1 }, "On", true));
    layout.add (std::make_unique<APB> (juce::ParameterID { "link", 1 }, "Stereo Link", true));
    layout.add (std::make_unique<APF> (juce::ParameterID { "input", 1 }, "Input",
                                       juce::NormalisableRange<float> (-12.f, 24.f, 0.1f), 6.f));
    layout.add (std::make_unique<APF> (juce::ParameterID { "output", 1 }, "Output",
                                       juce::NormalisableRange<float> (-24.f, 24.f, 0.1f), 0.f));
    layout.add (std::make_unique<APF> (juce::ParameterID { "attack", 1 }, "Attack",
                                       juce::NormalisableRange<float> (0.f, 1.f), 0.5f));
    layout.add (std::make_unique<APF> (juce::ParameterID { "release", 1 }, "Release",
                                       juce::NormalisableRange<float> (0.f, 1.f), 0.5f));
    layout.add (std::make_unique<APC> (juce::ParameterID { "ratio", 1 }, "Ratio",
                                       juce::StringArray { "4:1", "8:1", "12:1", "20:1" }, 0));
    layout.add (std::make_unique<APF> (juce::ParameterID { "color", 1 }, "Colour",
                                       juce::NormalisableRange<float> (0.f, 1.f), 0.3f));
    layout.add (std::make_unique<APC> (juce::ParameterID { "meter", 1 }, "Meter",
                                       juce::StringArray { "Gain Reduction", "Output", "Off" }, 0));
    return layout;
}

Uf76Processor::Uf76Processor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", umberfield::Bookends::with (createLayout()))
{
}

bool Uf76Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    if (out != mono && out != stereo) return false;
    // mono -> mono, stereo -> stereo, or mono -> stereo (one input feeds both channels)
    return in == out || (in == mono && out == stereo);
}

uf76::Params Uf76Processor::readParams() const
{
    auto get = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); };
    uf76::Params p;
    p.active     = get ("active") > 0.5;
    p.link       = get ("link") > 0.5;
    p.inputDb    = get ("input");
    p.outputDb   = get ("output");
    p.attack     = get ("attack");
    p.release    = get ("release");
    p.ratioIndex = (int) get ("ratio");
    p.color      = get ("color");
    return p;
}

void Uf76Processor::prepareToPlay (double sampleRate, int)
{
    bookends.prepare (sampleRate);
    // No oversampling: the colour stage is alias-suppressed with ADAA (dsp/Adaa.h), so there is no latency either.
    setLatencySamples (0);
    comp.setTarget (readParams());
    comp.prepare (sampleRate);
}

void Uf76Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const auto bookended = bookends.around (buffer);
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), 2);

    // mono in, stereo out: feed the same signal to both channels
    if (getTotalNumInputChannels() == 1 && numCh == 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());

    comp.setTarget (readParams());

    float maxGr = 0.0f;
    if (numCh == 0)
        return;

    const int n = buffer.getNumSamples();
    for (int i = 0; i < n; ++i)
    {
        double frame[2] = { 0.0, 0.0 };
        for (int c = 0; c < numCh; ++c)
            frame[c] = (double) buffer.getReadPointer (c)[i];

        comp.processFrame (frame, numCh);

        for (int c = 0; c < numCh; ++c)
            buffer.getWritePointer (c)[i] = (float) frame[c];

        maxGr = juce::jmax (maxGr, (float) comp.getGainReductionDb());
    }

    float peak = 0.0f;
    for (int c = 0; c < numCh; ++c)
        peak = juce::jmax (peak, buffer.getMagnitude (c, 0, buffer.getNumSamples()));
    meterGrDb.store (maxGr);
    meterOutDb.store (juce::Decibels::gainToDecibels (peak, -100.0f));
}

namespace
{
    struct Preset { juce::String name; std::vector<std::pair<juce::String, float>> values; };

    Preset makeUf (const char* name, float input, float output, float attack, float release,
                   int ratio, float colour, bool link)
    {
        return { name, { { "input", input }, { "output", output }, { "attack", attack },
                         { "release", release }, { "ratio", (float) ratio },
                         { "color", colour }, { "link", link ? 1.0f : 0.0f } } };
    }

    // ratio: 0 = 4:1, 1 = 8:1, 2 = 12:1, 3 = 20:1
    const std::vector<Preset>& presetTable()
    {
        static const std::vector<Preset> t {
            makeUf ("Default",         6.0f,  0.0f, 0.50f, 0.50f, 0, 0.30f, true),
            makeUf ("Vocal Leveler",   8.0f,  2.0f, 0.40f, 0.35f, 0, 0.40f, true),
            makeUf ("Drum Smash",     18.0f, -4.0f, 0.85f, 0.75f, 3, 0.50f, true),
            makeUf ("Bass Glue",       6.0f,  1.0f, 0.45f, 0.30f, 1, 0.30f, true),
            makeUf ("Gentle Mix Bus",  3.0f,  0.0f, 0.30f, 0.20f, 0, 0.20f, true),
            makeUf ("Guitar Sustain", 12.0f, -2.0f, 0.55f, 0.45f, 2, 0.40f, true),
        };
        return t;
    }
}

int Uf76Processor::getNumPresets() const { return (int) presetTable().size(); }

juce::String Uf76Processor::getPresetName (int index) const
{
    const auto& t = presetTable();
    return juce::isPositiveAndBelow (index, (int) t.size()) ? t[(size_t) index].name : juce::String();
}

void Uf76Processor::applyPreset (int index)
{
    const auto& t = presetTable();
    if (! juce::isPositiveAndBelow (index, (int) t.size())) return;
    for (const auto& kv : t[(size_t) index].values)
        if (auto* p = apvts.getParameter (kv.first))
            p->setValueNotifyingHost (p->convertTo0to1 (kv.second));
}

juce::AudioProcessorEditor* Uf76Processor::createEditor() { return umberfield::withBookends (new Uf76Editor (*this), apvts); }

void Uf76Processor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void Uf76Processor::setStateInformation (const void* data, int size)
{
    bookends.off();   // songs from before Bookends open without it
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Uf76Processor(); }
