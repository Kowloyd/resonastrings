#include "PerformancePage.h"
#include "engine/SectionDefinitions.h"
#include "params/ParameterLayout.h"

namespace resona::gui
{
namespace
{
    constexpr int kSelectorGroup = 4911;

    void drawPanel (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& caption)
    {
        const auto b = area.toFloat();
        g.setColour (palette::panel);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (palette::hairline);
        g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);
        g.setColour (palette::textDim);
        g.setFont (juce::Font (juce::FontOptions (11.0f)).withExtraKerningFactor (0.15f));
        g.drawText (caption, b.reduced (10.0f, 4.0f).withHeight (16.0f), juce::Justification::centredLeft);
    }

    void grid (juce::Rectangle<int> area, std::vector<std::unique_ptr<ParameterKnob>>& knobs, int columns)
    {
        const int rows = (static_cast<int> (knobs.size()) + columns - 1) / columns;
        const int w = area.getWidth() / columns, h = area.getHeight() / std::max (1, rows);
        for (size_t i = 0; i < knobs.size(); ++i)
            knobs[i]->setBounds (juce::Rectangle<int> (area.getX() + static_cast<int> (i) % columns * w,
                                                       area.getY() + static_cast<int> (i) / columns * h, w, h).reduced (4));
    }
}

PerformancePage::PerformancePage (juce::AudioProcessorValueTreeState& state)
{
    using namespace params;
    for (int i = 0; i < kNumSections; ++i)
    {
        auto& b = selectors[static_cast<size_t> (i)];
        b.setButtonText (juce::String (getSectionDefinition (i).name).toUpperCase());
        b.setRadioGroupId (kSelectorGroup);
        b.setClickingTogglesState (true);
        b.onClick = [this, i] { selectSection (i); };
        addAndMakeVisible (b);

        auto& c = controls[static_cast<size_t> (i)];
        auto pidFor = [i] (const char* suffix) { return sectionParamId (i, suffix); };
        auto make = [&] (std::vector<std::unique_ptr<ParameterKnob>>& group, const char* suffix, const char* label,
                         KnobStyle style = KnobStyle::MatteBlack)
        {
            group.push_back (std::make_unique<ParameterKnob> (state, pidFor (suffix), label, style));
            addChildComponent (*group.back());
        };
        make (c.vibrato, id::vibDepth, "Depth", KnobStyle::Pearl);
        make (c.vibrato, id::vibRate, "Rate");
        make (c.vibrato, id::vibDelay, "Delay");
        make (c.vibrato, id::vibAttack, "Attack");
        make (c.vibrato, id::vibIrregularity, "Irregular");
        make (c.vibrato, id::vibDrift, "Pitch Drift");
        make (c.vibrato, id::vibTimbre, "Timbre");
        make (c.vibrato, id::vibSpread, "Ens. Spread", KnobStyle::BrushedMetal);

        c.legatoType = std::make_unique<ParameterChoice> (state, pidFor (id::legatoType), "TYPE",
                                                          juce::StringArray { "Natural", "Expressive", "Portamento", "Glissando" });
        addChildComponent (*c.legatoType);
        make (c.legato, id::portamentoTime, "Portamento");
        make (c.legato, id::glissandoTime, "Glissando");
        make (c.legato, id::legatoBowChange, "Bow Change");
        make (c.legato, id::glideSpread, "Glide Spread", KnobStyle::BrushedMetal);
        make (c.legato, id::glideTimbre, "Glide Timbre");
    }

    pressureTarget = std::make_unique<ParameterChoice> (state, id::pressureTarget, "AFTERTOUCH",
                                                        juce::StringArray { "Off", "Vibrato Depth", "Dynamics", "Brightness" });
    timbreAmount = std::make_unique<ParameterKnob> (state, id::timbreAmount, "CC74 Bright", KnobStyle::MatteBlack);
    mpeRange = std::make_unique<ParameterKnob> (state, id::mpeBendRange, "MPE Bend", KnobStyle::MatteBlack);
    mpeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, id::mpeEnabled, mpeButton);
    mpeButton.setTooltip ("MPE lower zone: master channel 1, notes on channels 2-16 with per-note bend, pressure and timbre");
    for (juce::Component* c : { static_cast<juce::Component*> (pressureTarget.get()), static_cast<juce::Component*> (timbreAmount.get()),
                                static_cast<juce::Component*> (mpeRange.get()), static_cast<juce::Component*> (&mpeButton) })
        addAndMakeVisible (*c);

    selectSection (0);
}

void PerformancePage::selectSection (int index)
{
    selected = juce::jlimit (0, kNumSections - 1, index);
    for (int i = 0; i < kNumSections; ++i)
    {
        selectors[static_cast<size_t> (i)].setToggleState (i == selected, juce::dontSendNotification);
        auto& c = controls[static_cast<size_t> (i)];
        const bool visible = i == selected;
        for (auto& k : c.vibrato) k->setVisible (visible);
        for (auto& k : c.legato) k->setVisible (visible);
        c.legatoType->setVisible (visible);
    }
}

void PerformancePage::paint (juce::Graphics& g)
{
    drawPanel (g, vibratoArea, "VIBRATO");
    drawPanel (g, legatoArea, "LEGATO & GLIDE");
    drawPanel (g, expressionArea, "EXPRESSION  (ALL SECTIONS)");
}

void PerformancePage::resized()
{
    auto b = getLocalBounds();
    auto bar = b.removeFromTop (std::max (24, b.getHeight() / 14));
    const int w = std::min (170, bar.getWidth() / kNumSections);
    for (auto& s : selectors)
        s.setBounds (bar.removeFromLeft (w).reduced (4, 2));
    const int gap = std::max (8, b.getWidth() / 100);
    b.removeFromTop (gap);

    expressionArea = b.removeFromBottom (b.getHeight() * 26 / 100);
    b.removeFromBottom (gap);
    vibratoArea = b.removeFromLeft (b.getWidth() * 55 / 100);
    b.removeFromLeft (gap);
    legatoArea = b;

    for (auto& c : controls)
    {
        grid (vibratoArea.withTrimmedTop (18).reduced (6), c.vibrato, 4);
        auto leg = legatoArea.withTrimmedTop (18).reduced (6);
        c.legatoType->setBounds (leg.removeFromTop (std::max (22, leg.getHeight() / 8)).reduced (0, 2));
        grid (leg, c.legato, 3);
    }

    auto ex = expressionArea.withTrimmedTop (18).reduced (10, 6);
    const int cw = ex.getWidth() / 5;
    pressureTarget->setBounds (ex.removeFromLeft (cw * 2).withSizeKeepingCentre (cw * 2 - 10, std::min (30, ex.getHeight())));
    timbreAmount->setBounds (ex.removeFromLeft (cw).reduced (4));
    mpeButton.setBounds (ex.removeFromLeft (cw).withSizeKeepingCentre (cw - 20, std::min (30, ex.getHeight())));
    mpeRange->setBounds (ex.reduced (4));
}
} // namespace resona::gui
