#include "ConductorPage.h"
#include "engine/SectionDefinitions.h"
#include "params/ParameterLayout.h"

namespace resona::gui
{
namespace
{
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

    void row (juce::Rectangle<int> area, std::vector<std::unique_ptr<ParameterKnob>>& knobs)
    {
        const int w = area.getWidth() / std::max (1, static_cast<int> (knobs.size()));
        for (auto& k : knobs)
            k->setBounds (area.removeFromLeft (w).reduced (3));
    }
}

ConductorPage::ConductorPage (juce::AudioProcessorValueTreeState& s, std::function<void (int)> request, std::function<float()> query)
    : state (s), requestHairpin (std::move (request)), hairpinQuery (std::move (query))
{
    using namespace params;
    auto knob = [&] (std::vector<std::unique_ptr<ParameterKnob>>& group, const char* id, const char* label, KnobStyle style)
    {
        group.push_back (std::make_unique<ParameterKnob> (state, id, label, style));
        addAndMakeVisible (*group.back());
    };
    knob (coordination, condid::sharedDynamics, "Shared Dyn.", KnobStyle::Pearl);
    knob (coordination, condid::sharedExpression, "Shared Expr.", KnobStyle::MatteBlack);
    knob (coordination, condid::phrasing, "Phrasing", KnobStyle::MatteBlack);
    knob (coordination, condid::commonAttack, "Common Attack", KnobStyle::MatteBlack);
    knob (coordination, condid::phraseEnding, "Phrase Ends", KnobStyle::MatteBlack);
    knob (coordination, condid::interTiming, "Section Timing", KnobStyle::MatteBlack);
    knob (gesture, condid::swell, "Swell", KnobStyle::BrushedMetal);
    knob (gesture, condid::hairpinBeats, "Hairpin", KnobStyle::MatteBlack);

    crescendo.setTooltip ("Crescendo over the hairpin length (tempo-synced)");
    diminuendo.setTooltip ("Diminuendo over the hairpin length");
    neutral.setTooltip ("Return to the written dynamics over the hairpin length");
    crescendo.onClick = [this] { requestHairpin (1); };
    diminuendo.onClick = [this] { requestHairpin (-1); };
    neutral.onClick = [this] { requestHairpin (0); };
    for (auto* b : { &crescendo, &diminuendo, &neutral })
        addAndMakeVisible (*b);

    attachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, condid::articulationLink, linkButton));
    attachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, condid::divisiBassOctave, bassOctave));
    linkButton.setTooltip ("A keyswitch, articulation CC or articulation choice on any section applies to all sections");
    bassOctave.setTooltip ("Auto Voicing: the basses double the lowest note an octave below");
    addAndMakeVisible (linkButton);
    addAndMakeVisible (bassOctave);
    divisi = std::make_unique<ParameterChoice> (state, condid::divisiMode, "DIVISI", juce::StringArray { "Off", "By Channel", "Auto Voicing" });
    addAndMakeVisible (*divisi);

    for (int i = 0; i < kNumSections; ++i)
    {
        balance[static_cast<size_t> (i)] = std::make_unique<ParameterKnob> (state, sectionParamId (i, condid::balance), "Balance", KnobStyle::MatteBlack);
        timing[static_cast<size_t> (i)] = std::make_unique<ParameterKnob> (state, sectionParamId (i, condid::timingOffset), "Delay", KnobStyle::MatteBlack);
        addAndMakeVisible (*balance[static_cast<size_t> (i)]);
        addAndMakeVisible (*timing[static_cast<size_t> (i)]);
    }
    startTimerHz (20);
}

ConductorPage::~ConductorPage()
{
    stopTimer();
}

void ConductorPage::timerCallback()
{
    const float h = hairpinQuery();
    if (std::abs (h - hairpin) > 1.0e-4f)
    {
        hairpin = h;
        repaint (hairpinMeter);
    }
    const int m = juce::roundToInt (state.getRawParameterValue (params::condid::divisiMode)->load());
    if (m != divisiMode)
    {
        divisiMode = m;
        repaint (divisiText);
    }
}

void ConductorPage::paint (juce::Graphics& g)
{
    drawPanel (g, coordArea, "ENSEMBLE COORDINATION");
    drawPanel (g, gestureArea, "DYNAMICS GESTURE");
    drawPanel (g, divisiArea, "DIVISI  |  ARTICULATION");
    drawPanel (g, balanceArea, "SECTION BALANCE  |  ENTRY DELAY");

    // Hairpin meter: centre = written dynamics.
    const auto m = hairpinMeter.toFloat();
    g.setColour (palette::anthraciteDeep);
    g.fillRoundedRectangle (m, 3.0f);
    const float x0 = m.getCentreX(), x1 = m.getCentreX() + hairpin / 0.4f * m.getWidth() * 0.5f;
    g.setColour (palette::warmGlow.withAlpha (0.8f));
    g.fillRect (juce::Rectangle<float> (std::min (x0, x1), m.getY() + 2.0f, std::max (1.5f, std::abs (x1 - x0)), m.getHeight() - 4.0f));
    g.setColour (palette::hairline);
    g.drawVerticalLine (juce::roundToInt (x0), m.getY(), m.getBottom());

    // What the divisi mode does.
    g.setColour (palette::textDim);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    const char* text[3] = {
        "Every section plays the notes in its range (and on its own MIDI channel).",
        "Ch 1 Violins I  |  Ch 2 Violins II  |  Ch 3 Violas  |  Ch 4 Cellos  |  Ch 5 Basses",
        "Chords are voiced: top note Violins I, then Violins II, Violas, Cellos; lowest note Basses (20 ms gather)." };
    g.drawFittedText (text[juce::jlimit (0, 2, divisiMode)], divisiText, juce::Justification::centredLeft, 2);

    // Section names over the balance columns.
    const int w = balanceArea.getWidth() / kNumSections;
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    for (int i = 0; i < kNumSections; ++i)
    {
        g.setColour (palette::text);
        g.drawText (juce::String (getSectionDefinition (i).name).toUpperCase(),
                    juce::Rectangle<int> (balanceArea.getX() + i * w, balanceArea.getY() + 18, w, 16), juce::Justification::centred);
    }
}

void ConductorPage::resized()
{
    auto b = getLocalBounds();
    const int gap = std::max (8, b.getWidth() / 110);
    auto top = b.removeFromTop (b.getHeight() * 48 / 100);
    b.removeFromTop (gap);
    coordArea = top.removeFromLeft (top.getWidth() * 58 / 100);
    top.removeFromLeft (gap);
    gestureArea = top;
    divisiArea = b.removeFromLeft (b.getWidth() * 42 / 100);
    b.removeFromLeft (gap);
    balanceArea = b;

    row (coordArea.withTrimmedTop (22).reduced (8, 10), coordination);

    auto ga = gestureArea.withTrimmedTop (22).reduced (8, 6);
    row (ga.removeFromTop (ga.getHeight() * 55 / 100), gesture);
    hairpinMeter = ga.removeFromTop (14).reduced (10, 0);
    ga.removeFromTop (6);
    const int bw = ga.getWidth() / 3;
    crescendo.setBounds (ga.removeFromLeft (bw).reduced (3, 4));
    diminuendo.setBounds (ga.removeFromLeft (bw).reduced (3, 4));
    neutral.setBounds (ga.reduced (3, 4));

    auto da = divisiArea.withTrimmedTop (22).reduced (10, 6);
    divisi->setBounds (da.removeFromTop (30));
    divisiText = da.removeFromTop (40);
    auto toggles = da.removeFromTop (30);
    bassOctave.setBounds (toggles.removeFromLeft (toggles.getWidth() / 2).reduced (3, 2));
    linkButton.setBounds (toggles.reduced (3, 2));

    auto ba = balanceArea.withTrimmedTop (38).reduced (6, 4);
    const int w = ba.getWidth() / kNumSections;
    for (int i = 0; i < kNumSections; ++i)
    {
        auto col = ba.removeFromLeft (w);
        balance[static_cast<size_t> (i)]->setBounds (col.removeFromTop (col.getHeight() / 2).reduced (4));
        timing[static_cast<size_t> (i)]->setBounds (col.reduced (4));
    }
}
} // namespace resona::gui
