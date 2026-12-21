#include "ArticulationPage.h"
#include "engine/SectionDefinitions.h"
#include "params/ParameterLayout.h"

namespace resona::gui
{
namespace
{
    constexpr int kSectionGroup = 4811;

    const ArticulationFamily kGroupFamilies[4] = { ArticulationFamily::Sustained, ArticulationFamily::Short,
                                                   ArticulationFamily::Plucked, ArticulationFamily::Special };
    const char* kGroupNames[4] = { "SUSTAINED", "SHORT", "PLUCKED", "SPECIAL" };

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

    void gridLayout (juce::Rectangle<int> area, std::vector<std::unique_ptr<ParameterKnob>>& knobs, int columns)
    {
        const int rows = (static_cast<int> (knobs.size()) + columns - 1) / columns;
        const int w = area.getWidth() / columns, h = area.getHeight() / std::max (1, rows);
        for (size_t i = 0; i < knobs.size(); ++i)
            knobs[i]->setBounds (juce::Rectangle<int> (area.getX() + static_cast<int> (i) % columns * w,
                                                       area.getY() + static_cast<int> (i) / columns * h, w, h).reduced (3));
    }
}

ArticulationPage::ArticulationPage (juce::AudioProcessorValueTreeState& s,
                                    std::function<int (int)> activeArticulationQuery,
                                    std::function<void (int, int)> articulationRequest)
    : state (s), activeQuery (std::move (activeArticulationQuery)), request (std::move (articulationRequest))
{
    using namespace params;

    for (int i = 0; i < kNumSections; ++i)
    {
        auto& b = sectionButtons[static_cast<size_t> (i)];
        b.setButtonText (juce::String (getSectionDefinition (i).name).toUpperCase());
        b.setRadioGroupId (kSectionGroup);
        b.setClickingTogglesState (true);
        b.onClick = [this, i] { selectSection (i); };
        addAndMakeVisible (b);
    }

    for (int a = 0; a < kNumArticulations; ++a)
    {
        auto& b = articulationButtons[static_cast<size_t> (a)];
        b.setButtonText (articulation::name (static_cast<Articulation> (a)));
        b.setClickingTogglesState (false);
        b.onClick = [this, a] { chooseArticulation (a); };
        b.setColour (juce::TextButton::buttonColourId, palette::cream.withMultipliedBrightness (0.62f));
        b.setColour (juce::TextButton::buttonOnColourId, palette::cream.interpolatedWith (palette::warmGlow, 0.35f));
        b.setColour (juce::TextButton::textColourOffId, palette::anthracite);
        b.setColour (juce::TextButton::textColourOnId, palette::anthraciteDeep);
        addAndMakeVisible (b);
    }

    auto knob = [&] (std::vector<std::unique_ptr<ParameterKnob>>& group, const char* pidName, const char* label,
                     KnobStyle style = KnobStyle::MatteBlack)
    {
        group.push_back (std::make_unique<ParameterKnob> (state, pidName, label, style));
        addAndMakeVisible (*group.back());
    };
    knob (spiccatoKnobs, id::spiccatoIntensity, "Intensity", KnobStyle::Pearl);
    knob (spiccatoKnobs, id::spiccatoLength, "Length");
    knob (spiccatoKnobs, id::spiccatoBounce, "Bounce");
    knob (spiccatoKnobs, id::spiccatoAttack, "Attack");
    knob (spiccatoKnobs, id::spiccatoRelease, "Release");
    knob (spiccatoKnobs, id::spiccatoHumanize, "Humanize");
    knob (spiccatoKnobs, id::spiccatoVariation, "Variation");

    knob (behaviourKnobs, id::legatoTime, "Legato Time");
    knob (behaviourKnobs, id::shortNoteTime, "Short Note");
    addAndMakeVisible (autoLegatoButton);
    addAndMakeVisible (shortNoteButton);
    autoLegatoAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, id::autoLegato, autoLegatoButton);
    shortNoteAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, id::shortNoteDetect, shortNoteButton);
    autoLegatoButton.setTooltip ("Sustained bowings connect overlapping notes into legato lines (monophonic)");
    shortNoteButton.setTooltip ("Fast repetitions become detache strokes; very short notes end crisply");

    knob (tremoloKnobs, id::tremoloRate, "Trem Rate");
    knob (tremoloKnobs, id::trillRate, "Trill Rate");
    division = std::make_unique<ParameterChoice> (state, id::measuredDivision, "MEASURED",
                                                  juce::StringArray { "1/8", "1/8 T", "1/16", "1/16 T", "1/32" });
    trillInterval = std::make_unique<ParameterChoice> (state, id::trillInterval, "TRILL",
                                                       juce::StringArray { "Half Step", "Whole Step" });
    juce::StringArray ccItems { "Off" };
    for (int cc = 1; cc <= 119; ++cc)
        ccItems.add ("CC " + juce::String (cc));
    articulationCC = std::make_unique<ParameterChoice> (state, id::articulationCC, "ART CC", ccItems);
    for (auto* c : { division.get(), trillInterval.get(), articulationCC.get() })
        addAndMakeVisible (*c);

    juce::StringArray notes { "None" };
    for (int n = 0; n <= 127; ++n)
        notes.add (juce::MidiMessage::getMidiNoteName (n, true, true, 3));
    for (int a = 0; a < kNumArticulations; ++a)
    {
        keyswitchChoices[static_cast<size_t> (a)] = std::make_unique<ParameterChoice> (
            state, keyswitchParamId (a), articulation::name (static_cast<Articulation> (a)), notes);
        addAndMakeVisible (*keyswitchChoices[static_cast<size_t> (a)]);
    }
    layoutLow.onClick = [this] { applyKeyswitchLayout (0); };
    layoutMid.onClick = [this] { applyKeyswitchLayout (12); };
    layoutHigh.onClick = [this] { applyKeyswitchLayout (24); };
    for (auto* b : { &layoutLow, &layoutMid, &layoutHigh })
    {
        b->setTooltip ("Lay out all keyswitches upward from this note");
        addAndMakeVisible (*b);
    }

    selectSection (0);
    startTimerHz (15);
}

ArticulationPage::~ArticulationPage()
{
    stopTimer();
}

void ArticulationPage::selectSection (int index)
{
    selectedSection = juce::jlimit (0, kNumSections - 1, index);
    for (int i = 0; i < kNumSections; ++i)
        sectionButtons[static_cast<size_t> (i)].setToggleState (i == selectedSection, juce::dontSendNotification);
    lastActive = -1;
    refreshButtons();
}

void ArticulationPage::chooseArticulation (int articulationIndex)
{
    // Store it in the parameter (sessions, automation) and request it
    // directly (the parameter may already hold this value).
    if (auto* p = state.getParameter (params::sectionParamId (selectedSection, params::id::articulation)))
        p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (articulationIndex)));
    if (request)
        request (selectedSection, articulationIndex);
}

void ArticulationPage::applyKeyswitchLayout (int baseNote)
{
    const auto layout = articulation::keyswitchLayout (baseNote);
    for (int a = 0; a < kNumArticulations; ++a)
        if (auto* p = state.getParameter (params::keyswitchParamId (a)))
            p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (layout[static_cast<size_t> (a)])));
}

void ArticulationPage::refreshButtons()
{
    const auto section = static_cast<SectionId> (selectedSection);
    const int active = activeQuery ? activeQuery (selectedSection) : -1;
    for (int a = 0; a < kNumArticulations; ++a)
    {
        auto& b = articulationButtons[static_cast<size_t> (a)];
        b.setEnabled (articulation::isAvailable (section, static_cast<Articulation> (a)));
        b.setToggleState (a == active, juce::dontSendNotification);
    }
    lastActive = active;
}

void ArticulationPage::timerCallback()
{
    const int active = activeQuery ? activeQuery (selectedSection) : -1;
    if (active != lastActive)
        refreshButtons();
}

void ArticulationPage::paint (juce::Graphics& g)
{
    for (int i = 0; i < 4; ++i)
        drawPanel (g, groupAreas[i], kGroupNames[i]);
    drawPanel (g, spiccatoArea, "SPICCATO");
    drawPanel (g, behaviourArea, "LEGATO & SHORT NOTES");
    drawPanel (g, tremoloArea, "TREMOLO / TRILL / CC");
    drawPanel (g, mapArea, "KEYSWITCH MAP");
}

void ArticulationPage::resized()
{
    auto b = getLocalBounds();
    const int gap = std::max (6, b.getWidth() / 120);

    // Section selector.
    auto bar = b.removeFromTop (std::max (24, b.getHeight() / 14));
    const int sw = std::min (150, bar.getWidth() / 7);
    for (auto& s : sectionButtons)
        s.setBounds (bar.removeFromLeft (sw).reduced (3, 2));
    b.removeFromTop (gap);

    auto left = b.removeFromLeft (b.getWidth() * 42 / 100);
    b.removeFromLeft (gap);
    auto right = b.removeFromRight (b.getWidth() * 36 / 100);
    b.removeFromRight (gap);
    auto middle = b;

    // Articulation groups (left): rows proportional to their button counts.
    int counts[4] = {};
    for (int a = 0; a < kNumArticulations; ++a)
        for (int gi = 0; gi < 4; ++gi)
            if (articulation::family (static_cast<Articulation> (a)) == kGroupFamilies[gi])
                ++counts[gi];
    constexpr int columns = 3;
    int totalRows = 0;
    for (int gi = 0; gi < 4; ++gi)
        totalRows += (counts[gi] + columns - 1) / columns + 1; // +1 for the caption row
    const int rowH = (left.getHeight() - gap * 3) / std::max (1, totalRows);
    for (int gi = 0; gi < 4; ++gi)
    {
        const int rows = (counts[gi] + columns - 1) / columns;
        groupAreas[gi] = left.removeFromTop (rowH * (rows + 1));
        left.removeFromTop (gap);
        auto inner = groupAreas[gi].withTrimmedTop (rowH * 3 / 4).reduced (6, 2);
        const int w = inner.getWidth() / columns;
        int k = 0;
        for (int a = 0; a < kNumArticulations; ++a)
            if (articulation::family (static_cast<Articulation> (a)) == kGroupFamilies[gi])
            {
                articulationButtons[static_cast<size_t> (a)].setBounds (
                    juce::Rectangle<int> (inner.getX() + (k % columns) * w, inner.getY() + (k / columns) * rowH, w, rowH).reduced (3));
                ++k;
            }
    }

    // Middle: spiccato, behaviour, tremolo.
    spiccatoArea = middle.removeFromTop (middle.getHeight() * 44 / 100);
    middle.removeFromTop (gap);
    behaviourArea = middle.removeFromTop (middle.getHeight() / 2);
    middle.removeFromTop (gap);
    tremoloArea = middle;

    gridLayout (spiccatoArea.withTrimmedTop (18).reduced (4), spiccatoKnobs, 4);

    auto beh = behaviourArea.withTrimmedTop (18).reduced (6, 4);
    auto toggles = beh.removeFromLeft (beh.getWidth() * 2 / 5);
    autoLegatoButton.setBounds (toggles.removeFromTop (toggles.getHeight() / 2).reduced (2, toggles.getHeight() / 10));
    shortNoteButton.setBounds (toggles.reduced (2, toggles.getHeight() / 5));
    gridLayout (beh, behaviourKnobs, 2);

    auto trem = tremoloArea.withTrimmedTop (18).reduced (6, 4);
    auto knobs = trem.removeFromLeft (trem.getWidth() * 2 / 5);
    gridLayout (knobs, tremoloKnobs, 1);
    const int choiceH = trem.getHeight() / 3;
    division->setBounds (trem.removeFromTop (choiceH).reduced (2, choiceH / 5));
    trillInterval->setBounds (trem.removeFromTop (choiceH).reduced (2, choiceH / 5));
    articulationCC->setBounds (trem.reduced (2, choiceH / 5));

    // Right: keyswitch map.
    mapArea = right;
    auto map = right.withTrimmedTop (18).reduced (6, 4);
    auto layoutRow = map.removeFromBottom (std::max (22, map.getHeight() / 14));
    const int lw = layoutRow.getWidth() / 3;
    layoutLow.setBounds (layoutRow.removeFromLeft (lw).reduced (2));
    layoutMid.setBounds (layoutRow.removeFromLeft (lw).reduced (2));
    layoutHigh.setBounds (layoutRow.reduced (2));
    const int kh = map.getHeight() / kNumArticulations;
    for (auto& k : keyswitchChoices)
        k->setBounds (map.removeFromTop (kh).reduced (0, 1));
}
} // namespace resona::gui
