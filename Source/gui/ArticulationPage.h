#pragma once

#include "SectionPanel.h"
#include "engine/Articulation.h"

namespace resona::gui
{
/** ARTICULATION page: per-section articulation selection (backlit =
    playing, including keyswitch changes), spiccato and legato behaviour,
    tremolo / trill settings, articulation CC, and the keyswitch map. */
class ArticulationPage final : public juce::Component, private juce::Timer
{
public:
    ArticulationPage (juce::AudioProcessorValueTreeState& state,
                      std::function<int (int section)> activeArticulationQuery,
                      std::function<void (int section, int articulation)> articulationRequest);
    ~ArticulationPage() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void selectSection (int index);
    void chooseArticulation (int articulationIndex);
    void applyKeyswitchLayout (int baseNote);
    void refreshButtons();

    juce::AudioProcessorValueTreeState& state;
    std::function<int (int)> activeQuery;
    std::function<void (int, int)> request;
    int selectedSection = 0;
    int lastActive = -1;

    std::array<juce::ToggleButton, kNumSections> sectionButtons;
    std::array<juce::TextButton, kNumArticulations> articulationButtons;
    juce::Rectangle<int> groupAreas[4], spiccatoArea, behaviourArea, tremoloArea, mapArea;

    std::vector<std::unique_ptr<ParameterKnob>> spiccatoKnobs, behaviourKnobs, tremoloKnobs;
    juce::ToggleButton autoLegatoButton { "AUTO LEGATO" }, shortNoteButton { "SHORT NOTES" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoLegatoAttachment, shortNoteAttachment;
    std::unique_ptr<ParameterChoice> division, trillInterval, articulationCC;

    std::array<std::unique_ptr<ParameterChoice>, kNumArticulations> keyswitchChoices;
    juce::TextButton layoutLow { "C-1" }, layoutMid { "C0" }, layoutHigh { "C1" };
};
} // namespace resona::gui
