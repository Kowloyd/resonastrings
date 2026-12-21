#pragma once

#include "SectionPanel.h"
#include "params/ConductorParameters.h"

namespace resona::gui
{
/** CONDUCTOR page: ensemble coordination, dynamics gestures (swell,
    crescendo / diminuendo), articulation link, divisi, section balance and
    timing. */
class ConductorPage final : public juce::Component, private juce::Timer
{
public:
    ConductorPage (juce::AudioProcessorValueTreeState& state, std::function<void (int)> hairpinRequest,
                   std::function<float()> hairpinQuery);
    ~ConductorPage() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    juce::AudioProcessorValueTreeState& state;
    std::function<void (int)> requestHairpin;
    std::function<float()> hairpinQuery;

    std::vector<std::unique_ptr<ParameterKnob>> coordination, gesture;
    juce::TextButton crescendo { "CRESCENDO" }, diminuendo { "DIMINUENDO" }, neutral { "NEUTRAL" };
    juce::ToggleButton linkButton { "ARTICULATION LINK" }, bassOctave { "BASS OCTAVE" };
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> attachments;
    std::unique_ptr<ParameterChoice> divisi;
    std::array<std::unique_ptr<ParameterKnob>, kNumSections> balance, timing;
    float hairpin = 0.0f;
    int divisiMode = -1;

    juce::Rectangle<int> coordArea, gestureArea, divisiArea, balanceArea, hairpinMeter, divisiText;
};
} // namespace resona::gui
