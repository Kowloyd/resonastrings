#pragma once

#include "GuiHelpers.h"

namespace resona::gui
{
/** Interactive stage: the four sections as discs; drag one to move it
    (left-right = stereo position, up-down = depth). The disc's size shows its
    width and its brightness its distance. */
class StageView final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit StageView (juce::AudioProcessorValueTreeState& state);
    ~StageView() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void (int)> onSelect;
    int selected = 0;

private:
    void timerCallback() override { repaint(); }
    juce::Point<float> positionOf (int section) const;
    juce::Rectangle<float> stageArea() const;
    juce::AudioProcessorValueTreeState& state;
    int dragging = -1;
};

/** STAGE page: stage view, layout presets, and the selected section's
    spatial controls. */
class StagePage final : public juce::Component
{
public:
    explicit StagePage (juce::AudioProcessorValueTreeState& state);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void selectSection (int s);
    void applyLayout (int layout);

    juce::AudioProcessorValueTreeState& state;
    StageView view;
    std::array<juce::TextButton, 6> layoutButtons;
    std::array<juce::ToggleButton, kNumSections> sectionButtons;
    std::array<std::vector<std::unique_ptr<ParameterKnob>>, kNumSections> knobs;
    int selected = 0;
    juce::Rectangle<int> viewArea, layoutArea, controlArea;
};
} // namespace resona::gui
