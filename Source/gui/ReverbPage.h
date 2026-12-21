#pragma once

#include "GuiHelpers.h"

namespace resona::gui
{
/** REVERB page: ROOM / CHAMBER / LUSH HALL, the space controls, GRIT and
    GRIT TONE, and the four section sends. */
class ReverbPage final : public juce::Component, private juce::Timer
{
public:
    ReverbPage (juce::AudioProcessorValueTreeState& state, std::function<juce::String (const juce::File&)> loadIr,
                std::function<void()> clearIr, std::function<juce::String()> irName);
    ~ReverbPage() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    juce::AudioProcessorValueTreeState& state;
    std::array<juce::ToggleButton, 3> modeButtons;
    std::vector<std::unique_ptr<ParameterKnob>> space, sends;
    std::unique_ptr<ParameterKnob> grit, gritTone, mix, convLevel;
    juce::TextButton loadButton { "LOAD IR" }, clearButton { "CLEAR IR" };
    std::function<juce::String (const juce::File&)> loadIr;
    std::function<void()> clearIr;
    std::function<juce::String()> irName;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String irLabel, irError;
    juce::Rectangle<int> convArea, irText;
    int mode = -1;
    juce::Rectangle<int> modeArea, spaceArea, gritArea, sendArea, modeText;
};
} // namespace resona::gui
