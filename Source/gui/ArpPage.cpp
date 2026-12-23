#include "ArpPage.h"
#include "engine/SectionDefinitions.h"
#include "params/ParameterLayout.h"

namespace resona::gui
{
namespace
{
    constexpr int kBlockGroup = 5011;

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

// --- Custom pattern grid ----------------------------------------------------------

ArpPatternGrid::ArpPatternGrid()
{
    setTooltip ("Click a cell: that chord note plays on the step (click again: rest). "
                "Rows below: octave (click to cycle -1..+2), accent, tie.");
    startTimerHz (10);
}

juce::Rectangle<float> ArpPatternGrid::cell (int column, int row) const
{
    const auto b = getLocalBounds().toFloat().withTrimmedLeft (46.0f);
    const float w = b.getWidth() / 16.0f;
    const float h = b.getHeight() / static_cast<float> (kRows);
    return { b.getX() + column * w, b.getY() + row * h, w, h };
}

void ArpPatternGrid::paint (juce::Graphics& g)
{
    g.setColour (palette::anthraciteDeep);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
    if (pattern == nullptr)
        return;

    g.setFont (juce::Font (juce::FontOptions (10.0f)));
    for (int r = 0; r < kRows; ++r)
    {
        const auto label = r < kDegreeRows ? "Note " + juce::String (kDegreeRows - r)
                                           : juce::String (r == kDegreeRows ? "Oct" : (r == kDegreeRows + 1 ? "Acc" : "Tie"));
        g.setColour (palette::textDim);
        g.drawText (label, juce::Rectangle<float> (2.0f, cell (0, r).getY(), 42.0f, cell (0, r).getHeight()),
                    juce::Justification::centredLeft);
    }

    for (int c = 0; c < 16; ++c)
    {
        const auto& s = pattern->steps[static_cast<size_t> (c)];
        const bool on = s.on.load();
        const int degree = s.degree.load();
        for (int r = 0; r < kRows; ++r)
        {
            auto box = cell (c, r).reduced (1.5f);
            bool lit = false;
            juce::String text;
            if (r < kDegreeRows)
                lit = on && degree == kDegreeRows - 1 - r;
            else if (r == kDegreeRows)
            {
                const int o = s.octave.load();
                text = o == 0 ? "0" : (o > 0 ? "+" + juce::String (o) : juce::String (o));
                lit = o != 0;
            }
            else if (r == kDegreeRows + 1)
                lit = s.accent.load();
            else
                lit = s.tie.load();

            g.setColour (lit ? palette::warmGlow.withAlpha (0.85f) : (c % 4 == 0 ? palette::panel.brighter (0.08f) : palette::panel));
            g.fillRoundedRectangle (box, 2.0f);
            if (text.isNotEmpty())
            {
                g.setColour (lit ? palette::anthraciteDeep : palette::textDim);
                g.drawText (text, box, juce::Justification::centred);
            }
        }
    }
}

void ArpPatternGrid::mouseDown (const juce::MouseEvent& e)
{
    if (pattern == nullptr)
        return;
    for (int c = 0; c < 16; ++c)
        for (int r = 0; r < kRows; ++r)
            if (cell (c, r).contains (e.position))
            {
                auto& s = pattern->steps[static_cast<size_t> (c)];
                if (r < kDegreeRows)
                {
                    const int degree = kDegreeRows - 1 - r;
                    if (s.on.load() && s.degree.load() == degree)
                        s.on = false;
                    else
                    {
                        s.degree = degree;
                        s.on = true;
                    }
                }
                else if (r == kDegreeRows)
                    s.octave = s.octave.load() >= 2 ? -1 : s.octave.load() + 1;
                else if (r == kDegreeRows + 1)
                    s.accent = ! s.accent.load();
                else
                    s.tie = ! s.tie.load();
                repaint();
                return;
            }
}

// --- Page -----------------------------------------------------------------------

ArpPage::ArpPage (juce::AudioProcessorValueTreeState& s, std::function<perf::ArpCustomPattern& (int)> custom,
                  std::function<bool (int)> arpeggiatedQuery)
    : state (s), customPattern (std::move (custom)), arpeggiated (std::move (arpeggiatedQuery))
{
    using namespace params;
    routing = std::make_unique<ParameterChoice> (state, perfid::arpRouting, "ROUTING", juce::StringArray { "Global", "Independent", "Selective" });
    clock = std::make_unique<ParameterChoice> (state, perfid::clockSource, "CLOCK", juce::StringArray { "Internal", "Host", "MIDI Clock" });
    tempo = std::make_unique<ParameterKnob> (state, perfid::internalTempo, "Int. Tempo", KnobStyle::MatteBlack);
    addAndMakeVisible (*routing);
    addAndMakeVisible (*clock);
    addAndMakeVisible (*tempo);

    attachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, arpParamId (0, perfid::arpEnabled), masterButton));
    masterButton.setTooltip ("Master switch for the arpeggiator");
    addAndMakeVisible (masterButton);
    for (int i = 0; i < kNumSections; ++i)
    {
        auto& b = sectionButtons[static_cast<size_t> (i)];
        b.setButtonText (juce::String (getSectionDefinition (i).name).toUpperCase());
        b.setTooltip ("Selective / Independent routing: this section is arpeggiated (otherwise it plays the held notes)");
        attachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, arpParamId (i + 1, perfid::arpEnabled), b));
        addAndMakeVisible (b);
    }

    const juce::StringArray directions { "Forward", "Reverse" };
    for (int bIndex = 0; bIndex < kNumArpBlocks; ++bIndex)
    {
        auto& blk = blocks[static_cast<size_t> (bIndex)];
        auto& sel = blockSelectors[static_cast<size_t> (bIndex)];
        sel.setButtonText (bIndex == 0 ? juce::String ("GLOBAL") : juce::String (getSectionDefinition (bIndex - 1).name).toUpperCase());
        sel.setRadioGroupId (kBlockGroup);
        sel.setClickingTogglesState (true);
        sel.onClick = [this, bIndex] { selectBlock (bIndex); };
        addAndMakeVisible (sel);

        auto id = [bIndex] (const char* x) { return arpParamId (bIndex, x); };
        blk.mode = std::make_unique<ParameterChoice> (state, id (perfid::arpMode), "MODE", arpModeNames());
        blk.rate = std::make_unique<ParameterChoice> (state, id (perfid::arpRate), "RATE", divisionNames());
        blk.direction = std::make_unique<ParameterChoice> (state, id (perfid::arpDirection), "DIRECTION", directions);
        for (auto* c : { blk.mode.get(), blk.rate.get(), blk.direction.get() })
            addChildComponent (*c);
        auto knob = [&] (const char* x, const char* label, KnobStyle style = KnobStyle::MatteBlack)
        {
            blk.knobs.push_back (std::make_unique<ParameterKnob> (state, id (x), label, style));
            addChildComponent (*blk.knobs.back());
        };
        knob (perfid::arpOctaves, "Octaves", KnobStyle::Pearl);
        knob (perfid::arpGate, "Gate");
        knob (perfid::arpLength, "Note Length");
        knob (perfid::arpSwing, "Swing");
        knob (perfid::arpVelocity, "Velocity");
        knob (perfid::arpAccent, "Accent");
        knob (perfid::arpPatternLength, "Pattern Len");
        knob (perfid::arpHumanize, "Humanize");
        knob (perfid::arpProbability, "Probability", KnobStyle::BrushedMetal);
        const char* toggleIds[3] = { perfid::arpLatch, perfid::arpHold, perfid::arpRetrigger };
        const char* toggleNames[3] = { "LATCH", "HOLD", "RETRIGGER" };
        for (int t = 0; t < 3; ++t)
        {
            auto& tb = blk.toggles[static_cast<size_t> (t)];
            tb.setButtonText (toggleNames[t]);
            blk.attachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, id (toggleIds[t]), tb));
            addChildComponent (tb);
        }
    }
    addAndMakeVisible (grid);
    selectBlock (0);
    startTimerHz (8);
}

ArpPage::~ArpPage()
{
    stopTimer();
}

void ArpPage::selectBlock (int block)
{
    selected = juce::jlimit (0, params::kNumArpBlocks - 1, block);
    for (int b = 0; b < params::kNumArpBlocks; ++b)
    {
        const bool v = b == selected;
        blockSelectors[static_cast<size_t> (b)].setToggleState (v, juce::dontSendNotification);
        auto& blk = blocks[static_cast<size_t> (b)];
        blk.mode->setVisible (v);
        blk.rate->setVisible (v);
        blk.direction->setVisible (v);
        for (auto& k : blk.knobs) k->setVisible (v);
        for (auto& t : blk.toggles) t.setVisible (v);
    }
    grid.setPattern (&customPattern (selected));
    timerCallback();
}

void ArpPage::timerCallback()
{
    // Explain which settings are in use with the current routing.
    const int r = juce::roundToInt (state.getRawParameterValue (params::perfid::arpRouting)->load());
    juce::String h;
    if (r == 1)
        h = selected == 0 ? "Independent routing: each section uses its own settings (select a section above)."
                          : "Independent routing: this section's settings are in use when its section button is on.";
    else
        h = selected == 0 ? (r == 0 ? "Global routing: all sections follow these settings."
                                    : "Selective routing: these settings drive the sections switched on above.")
                          : "Section settings apply with Independent routing only.";
    juce::String live;
    for (int s = 0; s < kNumSections; ++s)
        if (arpeggiated (s))
            live << (live.isEmpty() ? "  Arpeggiating: " : ", ") << getSectionDefinition (s).name;
    h << live;
    if (h != hint)
    {
        hint = h;
        repaint (settingsArea);
    }
}

void ArpPage::paint (juce::Graphics& g)
{
    drawPanel (g, topArea, "ARPEGGIATOR  |  ROUTING  |  CLOCK");
    drawPanel (g, settingsArea, "SETTINGS");
    drawPanel (g, gridArea, "CUSTOM PATTERN (MODE = CUSTOM)");
    g.setColour (palette::textDim);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.drawText (hint, settingsArea.reduced (10, 4).removeFromBottom (16), juce::Justification::centredLeft);
}

void ArpPage::resized()
{
    auto b = getLocalBounds();
    const int gap = std::max (8, b.getWidth() / 110);
    topArea = b.removeFromTop (b.getHeight() * 22 / 100);
    b.removeFromTop (gap);
    gridArea = b.removeFromBottom (b.getHeight() * 40 / 100);
    b.removeFromBottom (gap);
    settingsArea = b;

    // Top: master, routing, clock, tempo | section switches | block selectors.
    auto t = topArea.withTrimmedTop (18).reduced (10, 4);
    auto row1 = t.removeFromTop (t.getHeight() / 2);
    masterButton.setBounds (row1.removeFromLeft (row1.getWidth() / 8).reduced (2, 6));
    routing->setBounds (row1.removeFromLeft (row1.getWidth() * 2 / 7).reduced (6, 6));
    clock->setBounds (row1.removeFromLeft (row1.getWidth() * 2 / 5).reduced (6, 6));
    tempo->setBounds (row1.removeFromLeft (std::min (row1.getWidth(), 80)).expanded (0, 6));
    const int sectionW = row1.getWidth() / kNumSections;
    for (auto& sb : sectionButtons)
        sb.setBounds (row1.removeFromLeft (sectionW).reduced (3, 8));
    const int selW = t.getWidth() / params::kNumArpBlocks;
    for (auto& sel : blockSelectors)
        sel.setBounds (t.removeFromLeft (selW).reduced (3, 4));

    // Settings: three choices + toggles on the left, knob grid on the right.
    auto s = settingsArea.withTrimmedTop (18).withTrimmedBottom (18).reduced (10, 2);
    auto left = s.removeFromLeft (s.getWidth() * 30 / 100);
    for (auto& blk : blocks)
    {
        auto l = left;
        const int h = l.getHeight() / 5;
        blk.mode->setBounds (l.removeFromTop (h).reduced (0, 3));
        blk.rate->setBounds (l.removeFromTop (h).reduced (0, 3));
        blk.direction->setBounds (l.removeFromTop (h).reduced (0, 3));
        auto tr = l.removeFromTop (h).reduced (0, 3);
        const int toggleW = tr.getWidth() / static_cast<int> (blk.toggles.size());
        for (auto& tb : blk.toggles)
            tb.setBounds (tr.removeFromLeft (toggleW).reduced (2, 0));
        const int columns = 5;
        const int rows = (static_cast<int> (blk.knobs.size()) + columns - 1) / columns;
        const int w = s.getWidth() / columns, kh = s.getHeight() / rows;
        for (size_t i = 0; i < blk.knobs.size(); ++i)
            blk.knobs[i]->setBounds (juce::Rectangle<int> (s.getX() + static_cast<int> (i) % columns * w,
                                                           s.getY() + static_cast<int> (i) / columns * kh, w, kh).reduced (3));
    }
    grid.setBounds (gridArea.withTrimmedTop (18).reduced (10, 6));
}
} // namespace resona::gui
