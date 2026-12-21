#pragma once

#include "SectionPanel.h"
#include "engine/EngineTypes.h"

namespace resona::gui
{
/** PERFORMANCE page: per-section vibrato and legato / glide, plus the
    global expression routing (aftertouch, CC74, MPE). Dynamics source,
    master and bend range stay in the header. */
class PerformancePage final : public juce::Component
{
public:
    explicit PerformancePage (juce::AudioProcessorValueTreeState& state);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void selectSection (int index);

    struct SectionControls
    {
        std::vector<std::unique_ptr<ParameterKnob>> vibrato, legato;
        std::unique_ptr<ParameterChoice> legatoType;
    };

    std::array<juce::ToggleButton, kNumSections> selectors;
    std::array<SectionControls, kNumSections> controls;
    int selected = 0;

    std::unique_ptr<ParameterChoice> pressureTarget;
    std::unique_ptr<ParameterKnob> timbreAmount, mpeRange;
    juce::ToggleButton mpeButton { "MPE" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> mpeAttachment;

    juce::Rectangle<int> vibratoArea, legatoArea, expressionArea;
};
} // namespace resona::gui
