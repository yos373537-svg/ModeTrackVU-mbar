#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "DSP.h"

class AmbarProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    AmbarProcessor();
    ~AmbarProcessor() override { stopTimer(); }

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "ModeTackVU Ambar"; }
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
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    // presets and A/B (message thread only)
    juce::StringArray presetNames() const;
    void loadPreset (int index);
    void savePreset (const juce::String& name);
    void selectSlot (int slot);
    void copyAtoB();
    static juce::File presetFolder();

    juce::UndoManager undo;
    juce::AudioProcessorValueTreeState apvts;
    int presetIndex = 0, slot = 0, uiScale = 100;
    juce::String presetName { "Default Preset" };

    // meters, written by the audio thread
    std::atomic<float> vu[2] {}, gr[2] {}, inPeak { 0 }, outPeak { 0 };
    std::atomic<bool> clipped { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    float p (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }
    void timerCallback() override;
    void applyState (const juce::ValueTree&);

    struct Channel
    {
        mt::Filter hp, scHp, scBell;
        mt::Envelope env;
        mt::Delay audio, detector;
        float inGain = 1, outGain = 1, mix = 1, threshold = 0, dcX = 0, dcY = 0, vuState = 0;
        mt::Delay bypass;
        void reset();
    } channel[2];

    juce::ValueTree slots[2];
    std::unique_ptr<juce::dsp::Oversampling<float>> os[4];
    juce::AudioBuffer<float> work;
    double sampleRate = 48000;
    int maxBlock = 512, activeOs = -1;
    float bypassFade = 0;
    std::atomic<int> latency { 0 };
    void processChunk (juce::AudioBuffer<float>& main, juce::AudioBuffer<float>& side, int start, int n);
    int latencyFor (int index) const;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AmbarProcessor)
};
