// Draws the panels to PNG and checks the plugin itself: sessions and presets from uF76, state, presets, mono.   PluginTest <folder>
#include "PluginEditor.h"
#include <cstdio>

static int fails = 0;
#define CHECK(c, m) do { if (! (c)) { std::printf ("FAIL: %s\n", juce::String (m).toRawUTF8()); ++fails; } } while (0)

static float value (Uf76Processor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); }
static void set (Uf76Processor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }

static float feed (Uf76Processor& p, int channels, int blocks = 40)
{
    juce::MidiBuffer midi; juce::AudioBuffer<float> b (channels, 512); float peak = 0;
    for (int k = 0; k < blocks; ++k)
    {
        for (int i = 0; i < 512; ++i) for (int c = 0; c < channels; ++c) b.setSample (c, i, (float) (0.3 * std::sin (0.13 * (k * 512 + i))));
        p.processBlock (b, midi); peak = b.getMagnitude (0, 0, 512);
        CHECK (std::isfinite (peak), "finite");
    }
    return peak;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "panels"); dir.createDirectory();

    {   // a session saved by uF76 0.1.0: none of the new parameters in it
        juce::XmlElement old ("STATE");
        for (auto& v : std::initializer_list<std::pair<const char*, double>> { { "active", 1 }, { "link", 0 }, { "input", 12.5 }, { "output", -3 }, { "attack", 0.7 }, { "release", 0.2 }, { "ratio", 2 }, { "color", 0.3 }, { "meter", 1 } })
        { auto* e = old.createNewChildElement ("PARAM"); e->setAttribute ("id", v.first); e->setAttribute ("value", v.second); }
        juce::MemoryBlock data; juce::AudioProcessor::copyXmlToBinary (old, data);
        Uf76Processor p; set (p, "allbuttons", 1); set (p, "coloronly", 1); p.setStateInformation (data.getData(), (int) data.getSize());
        CHECK (value (p, "model") == uf76::modelOpto, "a uF76 session opens on the optical circuit");
        CHECK (value (p, "ratio") == 2 && std::abs (value (p, "input") - 12.5f) < 0.01f && value (p, "link") == 0 && std::abs (value (p, "color") - 0.3f) < 1e-4f, "with its settings");
        CHECK (value (p, "allbuttons") == 0 && value (p, "coloronly") == 0, "and the new switches off");
        CHECK (p.apvts.getParameter ("ratio")->convertTo0to1 (2.0f) == 2.0f / 3.0f, "ratio automation from uF76 still fits");
    }
    {   // a new instance starts on the black circuit; state goes from one to another
        Uf76Processor a; CHECK (value (a, "model") == uf76::modelBlack, "starts on black");
        set (a, "model", 1); set (a, "allbuttons", 1); set (a, "input", 9);
        juce::MemoryBlock s; a.getStateInformation (s); Uf76Processor b; b.setStateInformation (s.getData(), (int) s.getSize());
        CHECK (value (b, "model") == 1 && value (b, "allbuttons") == 1 && std::abs (value (b, "input") - 9) < 0.01f, "state survives");
    }
    {   // every factory preset plays at a sane level; mono, and mono into stereo
        Uf76Processor p; p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512);
        for (int i = 0; i < p.getNumPresets(); ++i)
        {
            p.applyPreset (i); const float peak = feed (p, 2);
            std::printf ("%-28s out %5.1f dBFS, reduction %4.1f dB\n", p.getPresetName (i).toRawUTF8(), juce::Decibels::gainToDecibels (peak), p.meterGrDb.load());
            CHECK (peak > 0.1f && peak < 1.0f, "level of " + p.getPresetName (i));
        }
        Uf76Processor m; m.setPlayConfigDetails (1, 1, 44100, 64); m.prepareToPlay (44100, 64); feed (m, 1);
        juce::AudioProcessor::BusesLayout l; l.inputBuses.add (juce::AudioChannelSet::mono()); l.outputBuses.add (juce::AudioChannelSet::stereo());
        Uf76Processor w; CHECK (w.setBusesLayout (l), "mono into stereo"); w.prepareToPlay (96000, 512); feed (w, 2);
    }
    {   // the panels
        Uf76Processor p; p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        static const char* names[] = { "black", "blue", "opto" };
        for (int m = 0; m < 3; ++m)
        {
            set (p, "model", (float) m); set (p, "input", 10); set (p, "output", -2); set (p, "ratio", (float) m); set (p, "allbuttons", 0); feed (p, 2);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (600);
            auto f = dir.getChildFile (juce::String (names[m]) + ".png"); f.deleteFile(); juce::FileOutputStream o (f);
            juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.6f), o);
        }
    }
    std::printf (fails ? "%d FAILURES\n" : "All plugin tests passed\n", fails);
    return fails ? 1 : 0;
}
