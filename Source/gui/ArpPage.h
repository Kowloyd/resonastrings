#pragma once

#include "SectionPanel.h"
#include "params/PerformanceParameters.h"

namespace resona::gui
{
/** 16-step editor for an arpeggiator's custom pattern: click a cell to set
    the step's chord degree (click it again to rest), and the rows below for
    octave, accent and tie. Writes the lock-free pattern directly. */
class ArpPatternGrid final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    ArpPatternGrid();
    void setPattern (perf::ArpCustomPattern* p) { pattern = p; repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override { repaint(); }
    juce::Rectangle<float> cell (int column, int row) const;
    perf::ArpCustomPattern* pattern = nullptr;
    static constexpr int kDegreeRows = 8, kRows = kDegreeRows + 3; // + octave, accent, tie
};

/** ARPEGGIATOR page: routing, clock, the global block and one block per
    section (used with Independent routing), section selection, and the
    custom-pattern editor. */
class ArpPage final : public juce::Component, private juce::Timer
{
public:
    ArpPage (juce::AudioProcessorValueTreeState& state, std::function<perf::ArpCustomPattern& (int)> customPattern,
             std::function<bool (int)> arpeggiatedQuery);
    ~ArpPage() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void selectBlock (int block);

    struct Block
    {
        std::unique_ptr<ParameterChoice> mode, rate, direction;
        std::vector<std::unique_ptr<ParameterKnob>> knobs;
        std::array<juce::ToggleButton, 3> toggles; // latch, hold, retrigger
        std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> attachments;
    };

    juce::AudioProcessorValueTreeState& state;
    std::function<perf::ArpCustomPattern& (int)> customPattern;
    std::function<bool (int)> arpeggiated;

    std::unique_ptr<ParameterChoice> routing, clock;
    std::unique_ptr<ParameterKnob> tempo;
    juce::ToggleButton masterButton { "ARP ON" };
    std::array<juce::ToggleButton, kNumSections> sectionButtons;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> attachments;
    std::array<juce::ToggleButton, params::kNumArpBlocks> blockSelectors;
    std::array<Block, params::kNumArpBlocks> blocks;
    ArpPatternGrid grid;
    int selected = 0;
    juce::String hint;

    juce::Rectangle<int> topArea, settingsArea, gridArea;
};
} // namespace resona::gui
