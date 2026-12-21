#pragma once

#include "SectionPanel.h"
#include "engine/EngineTypes.h"

namespace resona::gui
{
/** ENSEMBLE page: quality and CPU load, Violins I/II division, and per
    section the number of players and their ensemble behaviour. */
class EnsemblePage final : public juce::Component, private juce::Timer
{
public:
    EnsemblePage (juce::AudioProcessorValueTreeState& state, std::function<int()> activeStringQuery);
    ~EnsemblePage() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    juce::AudioProcessorValueTreeState& state;
    std::function<int()> stringQuery;
    int lastStrings = -1, lastBudget = -1;

    std::unique_ptr<ParameterChoice> quality, violins2Channel;
    juce::ToggleButton divideButton { "VIOLINS I / II" };
    juce::AudioProcessorValueTreeState::ButtonAttachment divideAttachment;
    juce::Rectangle<int> meterArea;

    struct Column
    {
        juce::String title;
        std::unique_ptr<ParameterKnob> players, tightness, timing, spread;
        std::unique_ptr<ParameterChoice> mode;
        juce::Rectangle<int> area;
    };
    std::array<Column, kNumSections> columns;
};
} // namespace resona::gui
