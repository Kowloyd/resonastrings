#pragma once

#include "GuiHelpers.h"

namespace resona::gui
{
/** MIXER page: four section channels (meter, volume, pan, width, reverb
    send, mute / solo / FX bypass, output), the selected channel's effects,
    and the master effects (delay, spectral shaper, compressor, limiter). */
class MixerPage final : public juce::Component, private juce::Timer
{
public:
    MixerPage (juce::AudioProcessorValueTreeState& state, std::function<float (int)> peakQuery, std::function<float()> reductionQuery);
    ~MixerPage() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void selectChannel (int s);
    void selectMaster (int m);

    struct Channel
    {
        std::vector<std::unique_ptr<ParameterKnob>> knobs;   // volume, pan, width, send
        std::array<juce::ToggleButton, 3> toggles;           // mute, solo, fx bypass
        std::unique_ptr<ParameterChoice> output;
        juce::ToggleButton select;
        std::vector<std::unique_ptr<ParameterKnob>> fx;      // effect knobs (shown when selected)
        juce::Rectangle<int> meter;
        float level = 0.0f;
    };

    juce::AudioProcessorValueTreeState& state;
    std::function<float (int)> peakQuery;
    std::function<float()> reductionQuery;
    std::array<Channel, kNumSections> channels;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> attachments;
    std::array<juce::ToggleButton, 3> masterTabs;
    std::array<std::vector<std::unique_ptr<ParameterKnob>>, 3> masterKnobs;
    std::array<std::vector<juce::ToggleButton*>, 3> masterToggles;
    std::array<juce::ToggleButton, 5> masterToggleButtons;
    std::unique_ptr<ParameterChoice> delayDivision;
    int selected = 0, masterTab = 0;
    float reduction = 0.0f;
    juce::Rectangle<int> channelArea, fxArea, masterArea, reductionMeter;
};
} // namespace resona::gui
