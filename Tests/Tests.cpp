#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
    failures += ok ? 0 : 1;
}
static void set (AmbarProcessor& p, const char* id, float v)
{
    auto* q = p.apvts.getParameter (id);
    q->setValueNotifyingHost (q->convertTo0to1 (v));
}

// Runs a 1 kHz sine, returns output peak (dBFS) over the last quarter second.
static float run (AmbarProcessor& p, float peakDb, float rightDb = -200, float* rightOut = nullptr)
{
    p.prepareToPlay (48000, 480);
    juce::AudioBuffer<float> b (p.getTotalNumInputChannels(), 480);
    juce::MidiBuffer midi;
    float out[2] {};
    const float amp[2] = { juce::Decibels::decibelsToGain (peakDb, -150.0f),
                           juce::Decibels::decibelsToGain (rightDb <= -150 ? peakDb : rightDb, -150.0f) };
    for (int block = 0, n = 0; block < 300; ++block)
    {
        for (int i = 0; i < 480; ++i, ++n)
            for (int c = 0; c < 2; ++c)
                b.setSample (c, i, amp[c] * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * n / 48000.0));
        p.processBlock (b, midi);
        if (block >= 275) for (int c = 0; c < 2; ++c) out[c] = juce::jmax (out[c], b.getMagnitude (c, 0, 480));
    }
    if (rightOut != nullptr) *rightOut = juce::Decibels::gainToDecibels (out[1]);
    return juce::Decibels::gainToDecibels (out[0]);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    {
        AmbarProcessor p;
        set (p, "mode", 0); set (p, "schpf1", 20); set (p, "release1", 1); set (p, "knee", 0);
        float v = run (p, -30);
        check (std::abs (v + 30) < 0.2f, "unity below threshold: " + juce::String (v));
        // -6 dBFS in, threshold -18, 4:1 -> -15 dBFS
        v = run (p, -6);
        check (std::abs (v + 15) < 0.7f, "4:1 static curve, expected -15: " + juce::String (v));
        set (p, "ratio1", 0);
        v = run (p, -6);
        check (std::abs (v + 6) < 0.2f, "1:1 does not compress: " + juce::String (v));
        set (p, "ratio1", 4);

        float r = 0;
        run (p, -6, -30, &r);
        check (r < -37, "stereo link reduces quiet channel: " + juce::String (r));
        set (p, "stereo", 1);
        run (p, -6, -30, &r);
        check (std::abs (r + 30) < 0.3f, "dual mono leaves it alone: " + juce::String (r));
        set (p, "stereo", 0);

        for (int os = 0; os < 4; ++os)
            for (int mode = 0; mode < 3; ++mode)
            {
                set (p, "os", (float) os); set (p, "mode", (float) mode);
                v = run (p, 0);
                check (std::isfinite (v) && v < 0, "os " + juce::String (1 << os) + "x mode " + juce::String (mode) + ": " + juce::String (v));
            }

        // bypass must be a pure delay equal to the reported latency
        set (p, "bypass", 1); set (p, "os", 1);
        p.prepareToPlay (48000, 512);
        juce::AudioBuffer<float> b (p.getTotalNumInputChannels(), 512);
        juce::MidiBuffer midi;
        for (int i = 0; i < 4; ++i) { b.clear(); p.processBlock (b, midi); }
        b.clear(); b.setSample (0, 0, 0.5f); p.processBlock (b, midi);
        check (std::abs (b.getSample (0, p.getLatencySamples()) - 0.5f) < 1e-4f, "bypass latency " + juce::String (p.getLatencySamples()));
        set (p, "bypass", 0);

        set (p, "thresh1", -9);
        juce::MemoryBlock state;
        p.getStateInformation (state);
        AmbarProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        check (std::abs (q.apvts.getRawParameterValue ("thresh1")->load() + 9) < 0.01f, "state round trip");
    }
    if (argc > 1)
    {
        AmbarProcessor p;
        run (p, -14);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        e->setSize (1536, 1024);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (600);
        const auto image = e->createComponentSnapshot (e->getLocalBounds());
        juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat().writeImageToStream (image, stream);
    }
    return failures;
}
