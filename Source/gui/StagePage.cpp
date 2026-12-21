#include "StagePage.h"
#include "engine/SectionDefinitions.h"
#include "mix/MixTypes.h"
#include "params/MixParameters.h"
#include "params/ParameterLayout.h"

namespace resona::gui
{
namespace
{
    constexpr int kSectionGroup = 5301;
    const char* kShort[kNumSections] = { "VLN", "VLA", "VLC", "CB" };
}

// --- Stage view ------------------------------------------------------------------------

StageView::StageView (juce::AudioProcessorValueTreeState& s) : state (s)
{
    setTooltip ("Drag a section: left-right = stereo position, up-down = depth on the stage");
    startTimerHz (15);
}

StageView::~StageView()
{
    stopTimer();
}

juce::Rectangle<float> StageView::stageArea() const
{
    return getLocalBounds().toFloat().reduced (24.0f, 18.0f).withTrimmedBottom (26.0f);
}

juce::Point<float> StageView::positionOf (int section) const
{
    const auto a = stageArea();
    const float pan = parameterValue (const_cast<juce::AudioProcessorValueTreeState&> (state), params::sectionParamId (section, params::id::pan));
    const float depth = parameterValue (const_cast<juce::AudioProcessorValueTreeState&> (state), params::sectionParamId (section, params::mixid::depth));
    return { a.getCentreX() + pan * a.getWidth() * 0.5f, a.getBottom() - depth * a.getHeight() };
}

void StageView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (palette::anthraciteDeep);
    g.fillRoundedRectangle (b, 6.0f);

    // Stage outline (a shallow arc) and the listener.
    const auto a = stageArea();
    juce::Path stage;
    stage.addCentredArc (a.getCentreX(), a.getBottom() + a.getHeight() * 0.35f, a.getWidth() * 0.55f, a.getHeight() * 1.3f, 0.0f,
                         -1.05f, 1.05f, true);
    g.setColour (palette::hairline);
    g.strokePath (stage, juce::PathStrokeType (1.0f));
    for (int r = 1; r <= 3; ++r)
        g.drawHorizontalLine (juce::roundToInt (a.getBottom() - a.getHeight() * r / 4.0f), a.getX() + 30.0f, a.getRight() - 30.0f);
    g.setColour (palette::textDim);
    g.setFont (juce::Font (juce::FontOptions (10.0f)));
    g.drawText ("LISTENER", juce::Rectangle<float> (a.getCentreX() - 40.0f, b.getBottom() - 22.0f, 80.0f, 16.0f), juce::Justification::centred);
    g.drawText ("FRONT", juce::Rectangle<float> (a.getX(), a.getBottom() - 14.0f, 50.0f, 12.0f), juce::Justification::centredLeft);
    g.drawText ("BACK", juce::Rectangle<float> (a.getX(), a.getY(), 50.0f, 12.0f), juce::Justification::centredLeft);

    for (int s = 0; s < kNumSections; ++s)
    {
        const auto p = positionOf (s);
        const float width = parameterValue (state, params::sectionParamId (s, params::mixid::stageWidth));
        const float distance = parameterValue (state, params::sectionParamId (s, params::mixid::distance));
        const bool on = parameterValue (state, params::sectionParamId (s, params::id::enabled)) >= 0.5f;
        const float w = 34.0f + 40.0f * width, h = 26.0f;
        const auto disc = juce::Rectangle<float> (w, h).withCentre (p);
        const auto base = s == selected ? palette::cream.interpolatedWith (palette::warmGlow, 0.35f) : palette::cream.withMultipliedBrightness (0.62f);
        if (s == selected)
        {
            g.setColour (palette::warmGlow.withAlpha (0.25f));
            g.fillRoundedRectangle (disc.expanded (3.0f), h * 0.5f + 3.0f);
        }
        g.setColour (base.withAlpha (on ? 1.0f - 0.5f * distance : 0.25f));
        g.fillRoundedRectangle (disc, h * 0.5f);
        g.setColour (palette::anthraciteDeep);
        g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        g.drawText (kShort[s], disc, juce::Justification::centred);
    }
}

void StageView::mouseDown (const juce::MouseEvent& e)
{
    dragging = -1;
    float best = 1.0e9f;
    for (int s = 0; s < kNumSections; ++s)
    {
        const float d = positionOf (s).getDistanceFrom (e.position);
        if (d < 40.0f && d < best)
        {
            best = d;
            dragging = s;
        }
    }
    if (dragging >= 0)
    {
        selected = dragging;
        if (onSelect)
            onSelect (dragging);
        for (const char* id : { params::id::pan, params::mixid::depth })
            if (auto* p = state.getParameter (params::sectionParamId (dragging, id)))
                p->beginChangeGesture();
    }
}

void StageView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0)
        return;
    const auto a = stageArea();
    const float pan = juce::jlimit (-1.0f, 1.0f, (e.position.x - a.getCentreX()) / (a.getWidth() * 0.5f));
    const float depth = juce::jlimit (0.0f, 1.0f, (a.getBottom() - e.position.y) / a.getHeight());
    if (auto* p = state.getParameter (params::sectionParamId (dragging, params::id::pan)))
        p->setValueNotifyingHost (p->convertTo0to1 (pan));
    if (auto* p = state.getParameter (params::sectionParamId (dragging, params::mixid::depth)))
        p->setValueNotifyingHost (p->convertTo0to1 (depth));
    repaint();
}

void StageView::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
        for (const char* id : { params::id::pan, params::mixid::depth })
            if (auto* p = state.getParameter (params::sectionParamId (dragging, id)))
                p->endChangeGesture();
    dragging = -1;
}

// --- Page ----------------------------------------------------------------------------------

StagePage::StagePage (juce::AudioProcessorValueTreeState& s) : state (s), view (s)
{
    using namespace params;
    addAndMakeVisible (view);
    view.onSelect = [this] (int sec) { selectSection (sec); };
    for (int l = 0; l < mix::kNumStageLayouts; ++l)
    {
        auto& b = layoutButtons[static_cast<size_t> (l)];
        b.setButtonText (mix::stageLayoutName (static_cast<mix::StageLayout> (l)));
        b.setTooltip ("Place the four sections as in this layout (then drag them for manual placement)");
        b.onClick = [this, l] { applyLayout (l); };
        addAndMakeVisible (b);
    }
    for (int sec = 0; sec < kNumSections; ++sec)
    {
        auto& b = sectionButtons[static_cast<size_t> (sec)];
        b.setButtonText (juce::String (getSectionDefinition (sec).name).toUpperCase());
        b.setRadioGroupId (kSectionGroup);
        b.setClickingTogglesState (true);
        b.onClick = [this, sec] { selectSection (sec); };
        addAndMakeVisible (b);
        auto knob = [&] (const char* x, const char* label, KnobStyle style = KnobStyle::MatteBlack)
        {
            knobs[static_cast<size_t> (sec)].push_back (std::make_unique<ParameterKnob> (state, sectionParamId (sec, x), label, style));
            addChildComponent (*knobs[static_cast<size_t> (sec)].back());
        };
        knob (id::pan, "Position", KnobStyle::Pearl);
        knob (mixid::depth, "Depth");
        knob (mixid::distance, "Distance");
        knob (mixid::stageWidth, "Width");
        knob (id::spread, "Spread");
        knob (mixid::early, "Early Refl.");
        knob (mixid::direct, "Direct");
        knob (mixid::reverbSend, "Room Send", KnobStyle::BrushedMetal);
    }
    selectSection (0);
}

void StagePage::selectSection (int s)
{
    selected = juce::jlimit (0, kNumSections - 1, s);
    view.selected = selected;
    for (int i = 0; i < kNumSections; ++i)
    {
        sectionButtons[static_cast<size_t> (i)].setToggleState (i == selected, juce::dontSendNotification);
        for (auto& k : knobs[static_cast<size_t> (i)])
            k->setVisible (i == selected);
    }
    view.repaint();
}

void StagePage::applyLayout (int layout)
{
    using namespace params;
    for (int s = 0; s < kNumSections; ++s)
    {
        const auto p = mix::stagePlacement (static_cast<mix::StageLayout> (layout), s);
        setParameterValue (state, sectionParamId (s, id::pan), p.pan);
        setParameterValue (state, sectionParamId (s, mixid::stageWidth), p.width);
        setParameterValue (state, sectionParamId (s, mixid::depth), p.depth);
        setParameterValue (state, sectionParamId (s, mixid::distance), p.distance);
        setParameterValue (state, sectionParamId (s, mixid::early), p.early);
        setParameterValue (state, sectionParamId (s, mixid::reverbSend), p.reverbSend);
        setParameterValue (state, sectionParamId (s, id::spread), p.spread);
    }
    view.repaint();
}

void StagePage::paint (juce::Graphics& g)
{
    drawPanel (g, layoutArea, "STAGE LAYOUTS");
    drawPanel (g, controlArea, "SECTION PLACEMENT");
}

void StagePage::resized()
{
    auto b = getLocalBounds();
    const int gap = std::max (8, b.getWidth() / 110);
    viewArea = b.removeFromLeft (b.getWidth() * 58 / 100);
    b.removeFromLeft (gap);
    view.setBounds (viewArea);
    layoutArea = b.removeFromTop (b.getHeight() * 38 / 100);
    b.removeFromTop (gap);
    controlArea = b;

    auto la = layoutArea.withTrimmedTop (20).reduced (8, 4);
    const int h = la.getHeight() / 3, w = la.getWidth() / 2;
    for (int i = 0; i < static_cast<int> (layoutButtons.size()); ++i)
        layoutButtons[static_cast<size_t> (i)].setBounds (juce::Rectangle<int> (la.getX() + (i % 2) * w, la.getY() + (i / 2) * h, w, h).reduced (3));

    auto ca = controlArea.withTrimmedTop (20).reduced (8, 4);
    auto row = ca.removeFromTop (26);
    const int bw = row.getWidth() / kNumSections;
    for (auto& sb : sectionButtons)
        sb.setBounds (row.removeFromLeft (bw).reduced (2, 1));
    ca.removeFromTop (4);
    for (auto& k : knobs)
        layoutGrid (ca, k, 4);
}
} // namespace resona::gui
