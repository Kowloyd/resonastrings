#include "EnsemblePage.h"
#include "engine/EnsembleModel.h"
#include "engine/SectionDefinitions.h"
#include "params/ParameterLayout.h"

namespace resona::gui
{
EnsemblePage::EnsemblePage (juce::AudioProcessorValueTreeState& s, std::function<int()> activeStringQuery)
    : state (s), stringQuery (std::move (activeStringQuery)),
      divideAttachment (s, params::id::violinsDivided, divideButton)
{
    quality = std::make_unique<ParameterChoice> (state, params::id::quality, "QUALITY",
                                                 juce::StringArray { "ECO", "NORMAL", "HIGH", "ULTRA" });
    addAndMakeVisible (*quality);

    divideButton.setTooltip ("Split the violins into Violins I and Violins II (Violins II play on their own MIDI channel)");
    addAndMakeVisible (divideButton);

    juce::StringArray channels;
    for (int ch = 1; ch <= 16; ++ch)
        channels.add ("Ch " + juce::String (ch));
    violins2Channel = std::make_unique<ParameterChoice> (state, params::id::violins2Channel, "VN II", channels);
    addAndMakeVisible (*violins2Channel);

    for (int i = 0; i < kNumSections; ++i)
    {
        auto& c = columns[static_cast<size_t> (i)];
        auto pidFor = [i] (const char* suffix) { return params::sectionParamId (i, suffix); };
        c.title = juce::String (getSectionDefinition (i).name).toUpperCase();
        c.players = std::make_unique<ParameterKnob> (state, pidFor (params::id::players), "Players", KnobStyle::Pearl);
        c.mode = std::make_unique<ParameterChoice> (state, pidFor (params::id::ensembleMode), "MODE",
                                                    juce::StringArray { "Tight", "Natural", "Loose" });
        c.tightness = std::make_unique<ParameterKnob> (state, pidFor (params::id::tightness), "Tightness", KnobStyle::MatteBlack);
        c.timing = std::make_unique<ParameterKnob> (state, pidFor (params::id::timingVariation), "Timing", KnobStyle::MatteBlack);
        c.spread = std::make_unique<ParameterKnob> (state, pidFor (params::id::spread), "Spread", KnobStyle::BrushedMetal);
        for (juce::Component* comp : { static_cast<juce::Component*> (c.players.get()), static_cast<juce::Component*> (c.mode.get()),
                                       static_cast<juce::Component*> (c.tightness.get()), static_cast<juce::Component*> (c.timing.get()),
                                       static_cast<juce::Component*> (c.spread.get()) })
            addAndMakeVisible (*comp);
    }

    startTimerHz (10);
}

EnsemblePage::~EnsemblePage()
{
    stopTimer();
}

void EnsemblePage::timerCallback()
{
    const int strings = stringQuery ? stringQuery() : 0;
    int budget = 0;
    if (auto* q = state.getRawParameterValue (params::id::quality))
        budget = ensemble::stringBudget (static_cast<Quality> (juce::jlimit (0, 3, juce::roundToInt (q->load()))));
    if (strings != lastStrings || budget != lastBudget)
    {
        lastStrings = strings;
        lastBudget = budget;
        repaint (meterArea);
    }
}

void EnsemblePage::paint (juce::Graphics& g)
{
    // String meter: active modeled strings against the quality budget.
    if (! meterArea.isEmpty())
    {
        const auto b = meterArea.toFloat();
        const float fraction = lastBudget > 0 ? juce::jlimit (0.0f, 1.0f, static_cast<float> (lastStrings) / static_cast<float> (lastBudget)) : 0.0f;
        const auto bar = b.withTrimmedTop (b.getHeight() * 0.62f).reduced (0.0f, b.getHeight() * 0.08f);
        g.setColour (palette::anthraciteDeep);
        g.fillRoundedRectangle (bar, 2.0f);
        g.setColour (fraction > 0.9f ? palette::warmGlow : palette::warmGlow.withAlpha (0.6f));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * fraction), 2.0f);
        g.setColour (palette::textDim);
        g.setFont (juce::Font (juce::FontOptions (b.getHeight() * 0.36f)));
        g.drawText ("STRINGS  " + juce::String (std::max (0, lastStrings)) + " / " + juce::String (lastBudget),
                    b.withHeight (b.getHeight() * 0.6f), juce::Justification::centredLeft);
    }

    for (const auto& c : columns)
    {
        const auto b = c.area.toFloat();
        g.setColour (palette::panel);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (palette::hairline);
        g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);
        const float titleHeight = b.getHeight() * 0.09f;
        g.setColour (palette::text);
        g.setFont (juce::Font (juce::FontOptions (titleHeight * 0.42f, juce::Font::bold)).withExtraKerningFactor (0.12f));
        g.drawText (c.title, b.withHeight (titleHeight).reduced (titleHeight * 0.4f, 0.0f), juce::Justification::centredLeft);
    }
}

void EnsemblePage::resized()
{
    auto b = getLocalBounds();
    auto bar = b.removeFromTop (std::max (26, b.getHeight() / 12));
    const int unitW = bar.getWidth() / 12;

    quality->setBounds (bar.removeFromLeft (unitW * 3).reduced (4, 2));
    bar.removeFromLeft (unitW / 2);
    divideButton.setBounds (bar.removeFromLeft (unitW * 2).reduced (4, 2));
    violins2Channel->setBounds (bar.removeFromLeft (unitW * 2).reduced (4, 2));
    bar.removeFromLeft (unitW / 2);
    meterArea = bar.reduced (4, 0);

    b.removeFromTop (std::max (8, b.getHeight() / 40));
    const int gap = std::max (8, b.getWidth() / 80);
    const int w = (b.getWidth() - gap * (kNumSections - 1)) / kNumSections;
    for (auto& c : columns)
    {
        c.area = b.removeFromLeft (w);
        b.removeFromLeft (gap);

        auto inner = c.area.withTrimmedTop (c.area.getHeight() * 9 / 100).reduced (8, 6);
        const int knob = std::min (inner.getWidth(), inner.getHeight() / 4);
        c.players->setBounds (inner.removeFromTop (knob + knob / 3).withSizeKeepingCentre (knob + knob / 3, knob + knob / 3));
        inner.removeFromTop (6);
        c.mode->setBounds (inner.removeFromTop (std::max (22, knob / 3)));
        inner.removeFromTop (6);
        auto row = inner.removeFromTop (knob * 9 / 10);
        c.tightness->setBounds (row.removeFromLeft (row.getWidth() / 2).reduced (3));
        c.timing->setBounds (row.reduced (3));
        c.spread->setBounds (inner.removeFromTop (knob * 9 / 10).withSizeKeepingCentre (inner.getWidth() / 2, knob * 9 / 10).reduced (3));
    }
}
} // namespace resona::gui
