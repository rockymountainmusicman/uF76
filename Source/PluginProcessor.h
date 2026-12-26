#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "dsp/FetComp.h"
#include "bookends/Bookends.h"

class Uf76Processor : public juce::AudioProcessor
{
public:
    Uf76Processor();
    ~Uf76Processor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "The Black and Blue"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    umberfield::Bookends bookends { *this, apvts };   // the pedal's booster and Fetzer Valve, around the whole plugin

    // factory presets (applied by the editor)
    int getNumPresets() const;
    juce::String getPresetName (int index) const;
    void applyPreset (int index);

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // read by the editor's meter
    std::atomic<float> meterGrDb { 0.0f };
    std::atomic<float> meterOutDb { -100.0f };

private:

    uf76::Params readParams() const;
    uf76::FetParams readFetParams() const;

    uf76::BlackAndBlue comp;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Uf76Processor)
};
