#pragma once
#include "PluginProcessor.h"

// All drawing uses the 1536x1024 coordinate space of the reference artwork.
struct AmbarLook : juce::LookAndFeel_V4
{
    AmbarLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
};

class Canvas : public juce::Component, private juce::Timer
{
public:
    explicit Canvas (AmbarProcessor&);
    ~Canvas() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    std::function<void (int)> onScale;

private:
    struct Knob { juce::Slider slider; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> link;
                  juce::String id, boundTo; int channel = 0; };
    AmbarProcessor& proc;
    AmbarLook look;
    juce::OwnedArray<Knob> knobs;
    std::vector<std::pair<juce::Rectangle<int>, std::function<void()>>> hits;
    juce::Image background;
    juce::TooltipWindow tooltips { this };
    std::unique_ptr<juce::AlertWindow> dialog;
    float needle[2] { -30, -30 };
    bool showGr = false, wasLinked = false;

    void addKnob (const juce::String& id, int cx, int cy, int radius, int channel = 0);
    void bind();
    void timerCallback() override;
    float value (const juce::String& id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    void set (const juce::String& id, float v);
    void menu (const juce::String& id, juce::Rectangle<int> area);
    void paintBackground (juce::Graphics&);
    void paintMeter (juce::Graphics&, int channel);
    void paintBar (juce::Graphics&);
    void paintFooterDynamics (juce::Graphics&);
    void mainMenu();
    void askPresetName();
};

class AmbarEditor : public juce::AudioProcessorEditor
{
public:
    explicit AmbarEditor (AmbarProcessor&);
    void resized() override;
private:
    void applyScale (int percent);
    AmbarProcessor& proc;
    Canvas canvas;
};
