#pragma once

#include "SectionPanel.h"
#include "engine/EngineTypes.h"

namespace resona::gui
{
/** All modeling controls of one section: bow, string & body, spectral residual. */
class SectionDetail final : public juce::Component
{
public:
    SectionDetail (juce::AudioProcessorValueTreeState& state, int sectionIndex);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    std::vector<std::unique_ptr<ParameterKnob>> bowKnobs, stringKnobs, residualKnobs;
    std::unique_ptr<ParameterChoice> mode;
    juce::Rectangle<int> bowArea, stringArea, residualArea;
};

/** PHYSICAL page: section selector (backlit buttons) + the selected
    section's SectionDetail. Showing one section at a time keeps the page
    uncluttered while every parameter stays reachable. */
class PhysicalPage final : public juce::Component
{
public:
    explicit PhysicalPage (juce::AudioProcessorValueTreeState& state);

    void resized() override;
    void selectSection (int index);

private:
    std::array<juce::ToggleButton, kNumSections> selectors;
    std::array<std::unique_ptr<SectionDetail>, kNumSections> details;
    int selected = 0;
};
} // namespace resona::gui
