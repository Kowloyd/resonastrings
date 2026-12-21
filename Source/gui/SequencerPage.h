#pragma once

#include "SectionPanel.h"
#include "params/PerformanceParameters.h"

namespace resona::gui
{
/** Parameter lanes of the step editor. */
enum class SeqLane { Velocity = 0, Gate, Pressure, Speed, Expression, Vibrato, Pitch, Probability, Spread, Ratchet, Articulation };
inline constexpr int kNumSeqLanes = 11;

/** The 16-step grid: an on/off row, a skip row and one parameter lane at a
    time (drag across the steps to draw values). Writes the lock-free
    pattern data directly; the playhead shows the step being played. */
class StepGrid final : public juce::Component
{
public:
    void setPattern (perf::SeqPattern* p) { pattern = p; repaint(); }
    void setLane (SeqLane l) { lane = l; repaint(); }
    void setPlayhead (int step) { if (step != playhead) { playhead = step; repaint(); } }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> column (int step) const;
    juce::Rectangle<float> laneArea() const;
    int stepAt (float x) const;
    void setFromMouse (const juce::MouseEvent& e);
    void chooseArticulation (int step);

    perf::SeqPattern* pattern = nullptr;
    SeqLane lane = SeqLane::Velocity;
    int playhead = -1;
    int dragRow = -1; // 0 on/off, 1 skip, 2 lane
    bool dragValue = false;
};

/** SEQUENCER page: slots A-D, playback, section routing and deviations,
    and the step editor. */
class SequencerPage final : public juce::Component, private juce::Timer
{
public:
    SequencerPage (juce::AudioProcessorValueTreeState& state, perf::PatternBank& bank, std::function<int (int)> stepQuery);
    ~SequencerPage() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void selectEditTarget (int target);
    int editPatternIndex() const;
    int playheadSection() const;
    int paramInt (const juce::String& id) const;
    void setParam (const juce::String& id, float value);

    juce::AudioProcessorValueTreeState& state;
    perf::PatternBank& bank;
    std::function<int (int)> stepQuery;

    juce::ToggleButton enableButton { "SEQ ON" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enableAttachment;
    std::array<juce::ToggleButton, perf::kNumPatternSlots> slotButtons;
    std::vector<std::unique_ptr<ParameterKnob>> slotKnobs, playKnobs;
    std::unique_ptr<ParameterChoice> morphTarget, rate, groove, direction;

    struct SectionRow
    {
        std::unique_ptr<ParameterChoice> routing;
        std::vector<std::unique_ptr<ParameterKnob>> knobs; // own pattern, depth, offset
    };
    std::array<SectionRow, kNumSections> sectionRows;

    std::array<juce::ToggleButton, perf::kNumPatternSlots + kNumSections> editTargets;
    std::array<juce::ToggleButton, 3> modeButtons;
    juce::Slider lengthSlider;
    juce::TextButton randomizeButton { "RANDOMIZE" }, clearButton { "CLEAR" }, factoryButton { "FACTORY" },
                     copyButton { "COPY" }, pasteButton { "PASTE" };
    std::array<juce::ToggleButton, kNumSeqLanes> laneButtons;
    StepGrid grid;
    perf::SeqPattern clipboard;
    bool hasClipboard = false;
    int editTarget = 0;
    int shownPattern = -1;
    juce::String patternTitle;

    juce::Rectangle<int> slotArea, playArea, sectionArea, editArea;
};
} // namespace resona::gui
