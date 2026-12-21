#pragma once

#include "ResonaLookAndFeel.h"
#include "SectionPanel.h"
#include "engine/EngineTypes.h"

namespace resona::gui
{
/** Shared drawing and layout helpers for the pages. */
inline void drawPanel (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& caption)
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

inline void layoutRow (juce::Rectangle<int> area, std::vector<std::unique_ptr<ParameterKnob>>& knobs, int padding = 3)
{
    const int w = area.getWidth() / std::max (1, static_cast<int> (knobs.size()));
    for (auto& k : knobs)
        k->setBounds (area.removeFromLeft (w).reduced (padding));
}

inline void layoutGrid (juce::Rectangle<int> area, std::vector<std::unique_ptr<ParameterKnob>>& knobs, int columns, int padding = 3)
{
    const int rows = (static_cast<int> (knobs.size()) + columns - 1) / columns;
    const int w = area.getWidth() / columns, h = area.getHeight() / std::max (1, rows);
    for (size_t i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (juce::Rectangle<int> (area.getX() + static_cast<int> (i) % columns * w,
                                                   area.getY() + static_cast<int> (i) / columns * h, w, h).reduced (padding));
}

/** Sets a parameter from the GUI as one undoable host gesture. */
inline void setParameterValue (juce::AudioProcessorValueTreeState& state, const juce::String& id, float value)
{
    if (auto* p = state.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

inline float parameterValue (juce::AudioProcessorValueTreeState& state, const juce::String& id)
{
    auto* v = state.getRawParameterValue (id);
    return v != nullptr ? v->load() : 0.0f;
}
} // namespace resona::gui
