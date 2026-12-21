#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ResonaLookAndFeel.h"

namespace resona::gui
{
/** A labelled rotary control bound to one parameter. */
class ParameterKnob final : public juce::Component
{
public:
    ParameterKnob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId,
                   const juce::String& labelText, KnobStyle style);

    void resized() override;
    void parentHierarchyChanged() override;
    /** Right-click: MIDI Learn / clear mapping. */
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::String parameterId;
    juce::Slider slider;
    juce::Label label;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

/** A labelled combo box bound to a choice or integer parameter. */
class ParameterChoice final : public juce::Component
{
public:
    ParameterChoice (juce::AudioProcessorValueTreeState& state, const juce::String& paramId,
                     const juce::String& labelText, const juce::StringArray& items);

    void resized() override;

private:
    juce::ComboBox box;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

/** Main-page module for one section: on/off, MIDI channel, level, pan,
    sound mode and residual mix, plus an activity lamp. */
class SectionModule final : public juce::Component, private juce::Timer
{
public:
    SectionModule (juce::AudioProcessorValueTreeState& state, int sectionIndex,
                   std::function<int()> activeVoiceQuery);
    ~SectionModule() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    juce::String title;
    std::function<int()> voiceQuery;
    int lastVoices = -1;

    juce::ToggleButton enableButton { "ON" };
    juce::AudioProcessorValueTreeState::ButtonAttachment enableAttachment;

    std::unique_ptr<ParameterChoice> channel, mode;
    std::unique_ptr<ParameterKnob> volume, pan, residualMix;
};
} // namespace resona::gui
