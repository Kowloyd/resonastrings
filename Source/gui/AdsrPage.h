#pragma once

#include "SectionPanel.h"
#include "engine/EngineTypes.h"

namespace resona::gui
{
/** One section's envelope: live graphic plus all ADSR controls. */
class EnvelopeModule final : public juce::Component, private juce::Timer
{
public:
    EnvelopeModule (juce::AudioProcessorValueTreeState& state, int sectionIndex);
    ~EnvelopeModule() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void resetToDefaults();
    float value (const char* suffix) const;

    juce::AudioProcessorValueTreeState& state;
    int section;
    juce::String title;
    juce::Rectangle<int> displayArea;
    std::array<float, 10> lastValues {};

    std::vector<std::unique_ptr<ParameterKnob>> mainKnobs, curveKnobs, extraKnobs;
    std::unique_ptr<ParameterChoice> legatoChoice, retriggerChoice;
    juce::ToggleButton bypassButton { "BYPASS" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    juce::TextButton resetButton { "RESET" };
};

/** ADSR page: four independent envelope modules. */
class AdsrPage final : public juce::Component
{
public:
    explicit AdsrPage (juce::AudioProcessorValueTreeState& state);
    void resized() override;

private:
    std::array<std::unique_ptr<EnvelopeModule>, kNumSections> modules;
};
} // namespace resona::gui
