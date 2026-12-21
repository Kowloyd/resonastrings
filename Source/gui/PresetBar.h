#pragma once

#include "GuiHelpers.h"

class PresetManager;

namespace resona::gui
{
/** Header preset browser: previous / next, the current preset (click for
    the bank menu: categories, user presets, Save As, Rename, Delete, Init). */
class PresetBar final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit PresetBar (PresetManager& manager);
    ~PresetBar() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void showMenu();
    void askName (const juce::String& title, const juce::String& initial, std::function<void (const juce::String&)> done);

    PresetManager& presets;
    juce::TextButton prev { "<" }, next { ">" }, save { "SAVE" };
    juce::Rectangle<int> nameArea;
    juce::String shown, message;
    std::unique_ptr<juce::AlertWindow> dialog;
};

/** Status row of the MAIN page: each section's playing articulation and
    whether it is arpeggiated / sequenced, plus the reverb mode and GRIT. */
class MainStatus final : public juce::Component, private juce::Timer
{
public:
    MainStatus (juce::AudioProcessorValueTreeState& state, std::function<int (int)> articulationQuery,
                std::function<bool (int)> arpQuery, std::function<int (int)> sequencerStepQuery);
    ~MainStatus() override;
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override { repaint(); }
    juce::AudioProcessorValueTreeState& state;
    std::function<int (int)> articulationQuery;
    std::function<bool (int)> arpQuery;
    std::function<int (int)> stepQuery;
};
} // namespace resona::gui
