#include "SequencerPage.h"
#include "engine/Articulation.h"
#include "engine/SectionDefinitions.h"
#include "params/ParameterLayout.h"

namespace resona::gui
{
namespace
{
    constexpr int kSlotGroup = 5101, kTargetGroup = 5102, kModeGroup = 5103, kLaneGroup = 5104;
    const char* kLaneNames[kNumSeqLanes] = { "VELOCITY", "GATE", "PRESSURE", "SPEED", "EXPRESSION", "VIBRATO",
                                             "PITCH", "PROBABILITY", "SPREAD", "RATCHET", "ARTIC." };
    const char* kSlotIds[4] = { params::perfid::seqPatternA, params::perfid::seqPatternB, params::perfid::seqPatternC,
                                params::perfid::seqPatternD };

    struct LaneInfo
    {
        std::atomic<float> perf::SeqStep::* field;
        float lo, hi, neutral;
    };

    LaneInfo laneInfo (SeqLane l)
    {
        using S = perf::SeqStep;
        switch (l)
        {
            case SeqLane::Velocity:    return { &S::velocity, 0.0f, 1.5f, 0.0f };
            case SeqLane::Gate:        return { &S::gate, 0.05f, 1.0f, 0.05f };
            case SeqLane::Pressure:    return { &S::pressure, -1.0f, 1.0f, 0.0f };
            case SeqLane::Speed:       return { &S::speed, -1.0f, 1.0f, 0.0f };
            case SeqLane::Expression:  return { &S::expression, -1.0f, 1.0f, 0.0f };
            case SeqLane::Vibrato:     return { &S::vibrato, -1.0f, 1.0f, 0.0f };
            case SeqLane::Pitch:       return { &S::pitch, -12.0f, 12.0f, 0.0f };
            case SeqLane::Probability: return { &S::probability, 0.0f, 1.0f, 0.0f };
            case SeqLane::Spread:      return { &S::spread, -1.0f, 1.0f, 0.0f };
            default:                   return { nullptr, 0.0f, 1.0f, 0.0f };
        }
    }

    void drawPanel (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& caption)
    {
        if (area.isEmpty())
            return;
        const auto b = area.toFloat();
        g.setColour (palette::panel);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (palette::hairline);
        g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);
        g.setColour (palette::textDim);
        g.setFont (juce::Font (juce::FontOptions (11.0f)).withExtraKerningFactor (0.15f));
        g.drawText (caption, b.reduced (10.0f, 4.0f).withHeight (16.0f), juce::Justification::centredLeft);
    }
}

// --- Step grid -----------------------------------------------------------------------

juce::Rectangle<float> StepGrid::column (int step) const
{
    const auto b = getLocalBounds().toFloat();
    const float w = b.getWidth() / perf::kNumSeqSteps;
    return { b.getX() + step * w, b.getY(), w, b.getHeight() };
}

juce::Rectangle<float> StepGrid::laneArea() const
{
    return getLocalBounds().toFloat().withTrimmedTop (40.0f);
}

int StepGrid::stepAt (float x) const
{
    return juce::jlimit (0, perf::kNumSeqSteps - 1, static_cast<int> (x / (static_cast<float> (getWidth()) / perf::kNumSeqSteps)));
}

void StepGrid::paint (juce::Graphics& g)
{
    g.setColour (palette::anthraciteDeep);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
    if (pattern == nullptr)
        return;

    const int length = juce::jlimit (1, perf::kNumSeqSteps, pattern->length.load());
    const auto lanes = laneArea();
    const auto info = laneInfo (lane);
    g.setFont (juce::Font (juce::FontOptions (10.0f)));

    for (int i = 0; i < perf::kNumSeqSteps; ++i)
    {
        const auto& st = pattern->steps[static_cast<size_t> (i)];
        const auto col = column (i).reduced (2.0f, 0.0f);
        const float alpha = i < length ? 1.0f : 0.3f;

        // Playhead and beat shading.
        if (i == playhead)
        {
            g.setColour (palette::warmGlow.withAlpha (0.18f));
            g.fillRect (col);
        }
        else if (i % 4 == 0)
        {
            g.setColour (palette::panel.withAlpha (0.6f));
            g.fillRect (col);
        }

        // On / off and skip rows.
        const auto onBox = col.withHeight (20.0f).reduced (1.0f, 2.0f);
        g.setColour ((st.on.load() ? palette::warmGlow : palette::hairline).withAlpha (alpha));
        g.fillRoundedRectangle (onBox, 2.0f);
        const auto skipBox = col.withY (col.getY() + 22.0f).withHeight (14.0f).reduced (1.0f, 1.0f);
        g.setColour ((st.skip.load() ? palette::cream.withMultipliedBrightness (0.8f) : palette::panel).withAlpha (alpha));
        g.fillRoundedRectangle (skipBox, 2.0f);
        if (st.skip.load())
        {
            g.setColour (palette::anthraciteDeep);
            g.drawText ("skip", skipBox, juce::Justification::centred);
        }

        // Lane value.
        const auto area = lanes.withX (col.getX()).withWidth (col.getWidth()).reduced (1.0f, 4.0f);
        g.setColour (palette::panel.withAlpha (alpha));
        g.fillRect (area);
        if (lane == SeqLane::Articulation)
        {
            const int a = st.articulation.load();
            g.setColour ((a >= 0 ? palette::text : palette::textDim).withAlpha (alpha));
            const juce::String text = a >= 0 ? juce::String (articulation::name (static_cast<Articulation> (a))) : juce::String ("-");
            g.saveState();
            g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, area.getCentreX(), area.getCentreY()));
            g.drawText (text, juce::Rectangle<float> (area.getHeight(), area.getWidth()).withCentre (area.getCentre()),
                        juce::Justification::centred);
            g.restoreState();
        }
        else
        {
            float v, lo, hi, base;
            if (lane == SeqLane::Ratchet)
            {
                v = static_cast<float> (st.ratchet.load());
                lo = 0.0f; hi = 4.0f; base = 0.0f;
            }
            else
            {
                v = (st.*(info.field)).load();
                lo = info.lo; hi = info.hi; base = info.neutral;
            }
            auto yOf = [&] (float x) { return area.getBottom() - (x - lo) / (hi - lo) * area.getHeight(); };
            const float y0 = yOf (juce::jlimit (lo, hi, base)), y1 = yOf (juce::jlimit (lo, hi, v));
            g.setColour (palette::warmGlow.withAlpha (0.75f * alpha));
            g.fillRect (juce::Rectangle<float> (area.getX() + 2.0f, std::min (y0, y1), area.getWidth() - 4.0f, std::max (1.5f, std::abs (y1 - y0))));
            g.setColour (palette::textDim.withAlpha (alpha));
            const juce::String label = lane == SeqLane::Ratchet ? juce::String (static_cast<int> (v)) + "x"
                                     : lane == SeqLane::Pitch ? juce::String (juce::roundToInt (v))
                                                              : juce::String (juce::roundToInt (v * 100.0f));
            g.drawText (label, area.withHeight (14.0f), juce::Justification::centred);
        }
    }
}

void StepGrid::setFromMouse (const juce::MouseEvent& e)
{
    if (pattern == nullptr)
        return;
    const int i = stepAt (e.position.x);
    auto& st = pattern->steps[static_cast<size_t> (i)];
    if (dragRow == 0) { st.on = dragValue; repaint(); return; }
    if (dragRow == 1) { st.skip = dragValue; repaint(); return; }
    if (lane == SeqLane::Articulation)
        return;
    const auto area = laneArea().reduced (0.0f, 4.0f);
    const float norm = juce::jlimit (0.0f, 1.0f, (area.getBottom() - e.position.y) / area.getHeight());
    if (lane == SeqLane::Ratchet)
        st.ratchet = juce::jlimit (1, 4, 1 + static_cast<int> (norm * 3.999f));
    else
    {
        const auto info = laneInfo (lane);
        float v = info.lo + norm * (info.hi - info.lo);
        if (lane == SeqLane::Pitch)
            v = std::round (v);
        else if (std::abs (v - info.neutral) < 0.03f * (info.hi - info.lo))
            v = info.neutral; // easy to draw back to neutral
        (st.*(info.field)).store (v);
    }
    repaint();
}

void StepGrid::chooseArticulation (int step)
{
    juce::PopupMenu menu;
    menu.addItem (1, "- (section's own)");
    for (int a = 0; a < kNumArticulations; ++a)
    {
        const auto art = static_cast<Articulation> (a);
        menu.addItem (a + 2, juce::String (articulation::name (art))
                                 + (articulation::isLiveSwitchable (art) ? "" : "  (new strokes only)"));
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [safe = juce::Component::SafePointer<StepGrid> (this), step] (int result)
                        {
                            if (safe == nullptr || safe->pattern == nullptr || result == 0)
                                return;
                            safe->pattern->steps[static_cast<size_t> (step)].articulation = result - 2;
                            safe->repaint();
                        });
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    if (pattern == nullptr)
        return;
    const int i = stepAt (e.position.x);
    auto& st = pattern->steps[static_cast<size_t> (i)];
    if (e.position.y < 21.0f)
    {
        dragRow = 0;
        dragValue = ! st.on.load();
    }
    else if (e.position.y < 38.0f)
    {
        dragRow = 1;
        dragValue = ! st.skip.load();
    }
    else
    {
        dragRow = 2;
        if (lane == SeqLane::Articulation)
        {
            chooseArticulation (i);
            return;
        }
    }
    setFromMouse (e);
}

void StepGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (lane != SeqLane::Articulation || dragRow < 2)
        setFromMouse (e);
}

// --- Page ----------------------------------------------------------------------------

SequencerPage::SequencerPage (juce::AudioProcessorValueTreeState& s, perf::PatternBank& b, std::function<int (int)> query)
    : state (s), bank (b), stepQuery (std::move (query))
{
    using namespace params;
    enableAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, perfid::seqEnabled, enableButton);
    addAndMakeVisible (enableButton);

    const char* slotNames[4] = { "A", "B", "C", "D" };
    for (int i = 0; i < perf::kNumPatternSlots; ++i)
    {
        auto& sb = slotButtons[static_cast<size_t> (i)];
        sb.setButtonText (slotNames[i]);
        sb.setRadioGroupId (kSlotGroup);
        sb.setClickingTogglesState (true);
        sb.setTooltip ("Play slot " + juce::String (slotNames[i]));
        sb.onClick = [this, i] { setParam (perfid::seqSlot, static_cast<float> (i)); };
        addAndMakeVisible (sb);
        slotKnobs.push_back (std::make_unique<ParameterKnob> (state, kSlotIds[i], juce::String ("Pattern ") + slotNames[i], KnobStyle::MatteBlack));
        addAndMakeVisible (*slotKnobs.back());
    }
    slotKnobs.push_back (std::make_unique<ParameterKnob> (state, perfid::seqMorph, "Morph", KnobStyle::Pearl));
    addAndMakeVisible (*slotKnobs.back());
    morphTarget = std::make_unique<ParameterChoice> (state, perfid::seqMorphSlot, "MORPH TO", juce::StringArray { "A", "B", "C", "D" });
    addAndMakeVisible (*morphTarget);

    rate = std::make_unique<ParameterChoice> (state, perfid::seqRate, "RATE", divisionNames());
    groove = std::make_unique<ParameterChoice> (state, perfid::seqGroove, "GROOVE", juce::StringArray { "Straight", "Shuffle", "Laid Back", "Pulse", "Drive" });
    direction = std::make_unique<ParameterChoice> (state, perfid::seqDirection, "DIRECTION", juce::StringArray { "Forward", "Reverse", "Ping-Pong", "Random" });
    for (auto* c : { rate.get(), groove.get(), direction.get() })
        addAndMakeVisible (*c);
    for (auto [pidName, label] : { std::pair { perfid::seqSwing, "Swing" }, std::pair { perfid::seqHumanize, "Humanize" },
                                   std::pair { perfid::seqProbability, "Probability" } })
    {
        playKnobs.push_back (std::make_unique<ParameterKnob> (state, pidName, label, KnobStyle::MatteBlack));
        addAndMakeVisible (*playKnobs.back());
    }

    for (int sec = 0; sec < kNumSections; ++sec)
    {
        auto& row = sectionRows[static_cast<size_t> (sec)];
        row.routing = std::make_unique<ParameterChoice> (state, sectionParamId (sec, perfid::seqRouting),
                                                         juce::String (getSectionDefinition (sec).name).toUpperCase(),
                                                         juce::StringArray { "Off", "Shared", "Own Pattern" });
        addAndMakeVisible (*row.routing);
        for (auto [pidName, label] : { std::pair { perfid::seqPattern, "Own Pat." }, std::pair { perfid::seqDepth, "Depth" },
                                       std::pair { perfid::seqRotate, "Offset" } })
        {
            row.knobs.push_back (std::make_unique<ParameterKnob> (state, sectionParamId (sec, pidName), label, KnobStyle::MatteBlack));
            addAndMakeVisible (*row.knobs.back());
        }
    }

    const char* targetNames[8] = { "EDIT A", "EDIT B", "EDIT C", "EDIT D", "VLN OWN", "VLA OWN", "VLC OWN", "CB OWN" };
    for (int t = 0; t < static_cast<int> (editTargets.size()); ++t)
    {
        auto& tb = editTargets[static_cast<size_t> (t)];
        tb.setButtonText (targetNames[t]);
        tb.setRadioGroupId (kTargetGroup);
        tb.setClickingTogglesState (true);
        tb.onClick = [this, t] { selectEditTarget (t); };
        addAndMakeVisible (tb);
    }
    const char* modeNames[3] = { "TRIGGER", "MODULATION", "HYBRID" };
    for (int m = 0; m < 3; ++m)
    {
        auto& mb = modeButtons[static_cast<size_t> (m)];
        mb.setButtonText (modeNames[m]);
        mb.setRadioGroupId (kModeGroup);
        mb.setClickingTogglesState (true);
        mb.onClick = [this, m] { bank[editPatternIndex()].mode = m; };
        addAndMakeVisible (mb);
    }
    lengthSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    lengthSlider.setRange (1.0, perf::kNumSeqSteps, 1.0);
    lengthSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 36, 18);
    lengthSlider.setTooltip ("Pattern length (steps)");
    lengthSlider.onValueChange = [this] { bank[editPatternIndex()].length = static_cast<int> (lengthSlider.getValue()); grid.repaint(); };
    addAndMakeVisible (lengthSlider);

    randomizeButton.onClick = [this]
    {
        perf::PatternBank::randomize (bank[editPatternIndex()], static_cast<std::uint32_t> (juce::Random::getSystemRandom().nextInt()), 0.6f);
        grid.repaint();
    };
    clearButton.onClick = [this] { bank[editPatternIndex()].setInit(); grid.repaint(); };
    factoryButton.onClick = [this] { perf::PatternBank::makeFactoryPattern (editPatternIndex(), bank[editPatternIndex()]); grid.repaint(); };
    copyButton.onClick = [this] { clipboard.copyFrom (bank[editPatternIndex()]); hasClipboard = true; };
    pasteButton.onClick = [this] { if (hasClipboard) { bank[editPatternIndex()].copyFrom (clipboard); grid.repaint(); } };
    for (auto* tb : { &randomizeButton, &clearButton, &factoryButton, &copyButton, &pasteButton })
        addAndMakeVisible (*tb);

    for (int l = 0; l < kNumSeqLanes; ++l)
    {
        auto& lb = laneButtons[static_cast<size_t> (l)];
        lb.setButtonText (kLaneNames[l]);
        lb.setRadioGroupId (kLaneGroup);
        lb.setClickingTogglesState (true);
        lb.onClick = [this, l] { grid.setLane (static_cast<SeqLane> (l)); };
        addAndMakeVisible (lb);
    }
    laneButtons[0].setToggleState (true, juce::dontSendNotification);
    addAndMakeVisible (grid);

    selectEditTarget (0);
    startTimerHz (15);
}

SequencerPage::~SequencerPage()
{
    stopTimer();
}

int SequencerPage::paramInt (const juce::String& id) const
{
    auto* v = state.getRawParameterValue (id);
    return v != nullptr ? juce::roundToInt (v->load()) : 0;
}

void SequencerPage::setParam (const juce::String& id, float value)
{
    if (auto* p = state.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

int SequencerPage::editPatternIndex() const
{
    using namespace params;
    if (editTarget < perf::kNumPatternSlots)
        return juce::jlimit (0, perf::kNumPatterns - 1, paramInt (kSlotIds[editTarget]) - 1);
    return juce::jlimit (0, perf::kNumPatterns - 1, paramInt (sectionParamId (editTarget - perf::kNumPatternSlots, perfid::seqPattern)) - 1);
}

int SequencerPage::playheadSection() const
{
    using namespace params;
    if (editTarget >= perf::kNumPatternSlots)
    {
        const int sec = editTarget - perf::kNumPatternSlots;
        return paramInt (sectionParamId (sec, perfid::seqRouting)) == 2 ? sec : -1;
    }
    if (paramInt (perfid::seqSlot) != editTarget)
        return -1;
    for (int sec = 0; sec < kNumSections; ++sec)
        if (paramInt (sectionParamId (sec, perfid::seqRouting)) == 1 && stepQuery (sec) >= 0)
            return sec;
    return -1;
}

void SequencerPage::selectEditTarget (int target)
{
    editTarget = juce::jlimit (0, static_cast<int> (editTargets.size()) - 1, target);
    for (int t = 0; t < static_cast<int> (editTargets.size()); ++t)
        editTargets[static_cast<size_t> (t)].setToggleState (t == editTarget, juce::dontSendNotification);
    shownPattern = -1;
    timerCallback();
}

void SequencerPage::timerCallback()
{
    using namespace params;
    const int slot = paramInt (perfid::seqSlot);
    for (int i = 0; i < perf::kNumPatternSlots; ++i)
        slotButtons[static_cast<size_t> (i)].setToggleState (i == slot, juce::dontSendNotification);

    const int index = editPatternIndex();
    auto& p = bank[index];
    if (index != shownPattern)
    {
        shownPattern = index;
        grid.setPattern (&p);
        patternTitle = "PATTERN " + juce::String (index + 1) + (index < 4 ? juce::String ("  |  ") + perf::PatternBank::factoryName (index) : juce::String());
        repaint (editArea);
    }
    const int mode = juce::jlimit (0, 2, p.mode.load());
    for (int m = 0; m < 3; ++m)
        modeButtons[static_cast<size_t> (m)].setToggleState (m == mode, juce::dontSendNotification);
    lengthSlider.setValue (p.length.load(), juce::dontSendNotification);

    const int sec = playheadSection();
    grid.setPlayhead (sec >= 0 ? stepQuery (sec) : -1);
}

void SequencerPage::paint (juce::Graphics& g)
{
    drawPanel (g, slotArea, "PATTERN SLOTS");
    drawPanel (g, playArea, "PLAYBACK");
    drawPanel (g, sectionArea, "SECTIONS  (ROUTING | OWN PATTERN | DEPTH | STEP OFFSET)");
    drawPanel (g, editArea, patternTitle);
}

void SequencerPage::resized()
{
    auto b = getLocalBounds();
    const int gap = std::max (8, b.getWidth() / 110);
    auto top = b.removeFromTop (b.getHeight() * 30 / 100);
    b.removeFromTop (gap);
    editArea = b;
    slotArea = top.removeFromLeft (top.getWidth() * 36 / 100);
    top.removeFromLeft (gap);
    playArea = top.removeFromLeft (top.getWidth() * 34 / 100);
    top.removeFromLeft (gap);
    sectionArea = top;

    // Slots: enable + A-D buttons, then pattern knobs + morph.
    {
        auto a = slotArea.withTrimmedTop (18).reduced (8, 4);
        auto row = a.removeFromTop (a.getHeight() * 30 / 100);
        enableButton.setBounds (row.removeFromLeft (row.getWidth() / 4).reduced (2, 3));
        morphTarget->setBounds (row.removeFromRight (row.getWidth() * 2 / 5).reduced (4, 3));
        const int w = row.getWidth() / perf::kNumPatternSlots;
        for (auto& sb : slotButtons)
            sb.setBounds (row.removeFromLeft (w).reduced (2, 3));
        const int kw = a.getWidth() / static_cast<int> (slotKnobs.size());
        for (auto& k : slotKnobs)
            k->setBounds (a.removeFromLeft (kw).reduced (2));
    }
    // Playback.
    {
        auto a = playArea.withTrimmedTop (18).reduced (8, 4);
        auto choices = a.removeFromTop (a.getHeight() * 45 / 100);
        const int w = choices.getWidth() / 3;
        rate->setBounds (choices.removeFromLeft (w).reduced (3, 4));
        groove->setBounds (choices.removeFromLeft (w).reduced (3, 4));
        direction->setBounds (choices.reduced (3, 4));
        const int kw = a.getWidth() / static_cast<int> (playKnobs.size());
        for (auto& k : playKnobs)
            k->setBounds (a.removeFromLeft (kw).reduced (2));
    }
    // Sections: one row each.
    {
        auto a = sectionArea.withTrimmedTop (18).reduced (8, 2);
        const int h = a.getHeight() / kNumSections;
        for (auto& row : sectionRows)
        {
            auto r = a.removeFromTop (h);
            row.routing->setBounds (r.removeFromLeft (r.getWidth() * 40 / 100).reduced (2, 3));
            const int kw = r.getWidth() / static_cast<int> (row.knobs.size());
            for (auto& k : row.knobs)
                k->setBounds (r.removeFromLeft (kw).expanded (0, 2));
        }
    }
    // Editor.
    {
        auto a = editArea.withTrimmedTop (20).reduced (8, 4);
        auto targets = a.removeFromTop (24);
        const int tw = targets.getWidth() / static_cast<int> (editTargets.size());
        for (auto& tb : editTargets)
            tb.setBounds (targets.removeFromLeft (tw).reduced (2, 1));
        a.removeFromTop (4);
        auto tools = a.removeFromTop (26);
        for (auto& mb : modeButtons)
            mb.setBounds (tools.removeFromLeft (100).reduced (2, 1));
        tools.removeFromLeft (10);
        lengthSlider.setBounds (tools.removeFromLeft (180));
        for (auto* tb : { &pasteButton, &copyButton, &factoryButton, &clearButton, &randomizeButton })
            tb->setBounds (tools.removeFromRight (90).reduced (2, 1));
        a.removeFromTop (4);
        auto lanes = a.removeFromLeft (110);
        const int lh = lanes.getHeight() / kNumSeqLanes;
        for (auto& lb : laneButtons)
            lb.setBounds (lanes.removeFromTop (lh).reduced (2, 1));
        a.removeFromLeft (6);
        grid.setBounds (a);
    }
}
} // namespace resona::gui
