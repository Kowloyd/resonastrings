#include "PhysicalPage.h"
#include "engine/SectionDefinitions.h"
#include "params/ParameterLayout.h"

namespace resona::gui
{
namespace
{
    constexpr int kSelectorGroup = 4711;

    void layoutGrid (juce::Rectangle<int> area, std::vector<std::unique_ptr<ParameterKnob>>& knobs, int columns, int pad)
    {
        const int rows = (static_cast<int> (knobs.size()) + columns - 1) / columns;
        const int w = area.getWidth() / columns;
        const int h = area.getHeight() / std::max (1, rows);
        for (size_t i = 0; i < knobs.size(); ++i)
        {
            const int r = static_cast<int> (i) / columns, c = static_cast<int> (i) % columns;
            knobs[i]->setBounds (juce::Rectangle<int> (area.getX() + c * w, area.getY() + r * h, w, h).reduced (pad));
        }
    }

    void drawGroup (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& caption)
    {
        const auto b = area.toFloat();
        g.setColour (palette::panel);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (palette::hairline);
        g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);
        g.setColour (palette::textDim);
        const float captionHeight = std::max (10.0f, b.getHeight() * 0.06f);
        g.setFont (juce::Font (juce::FontOptions (captionHeight * 0.75f)).withExtraKerningFactor (0.15f));
        g.drawText (caption, b.reduced (captionHeight * 0.8f, captionHeight * 0.4f).withHeight (captionHeight),
                    juce::Justification::centredLeft);
    }
}

SectionDetail::SectionDetail (juce::AudioProcessorValueTreeState& state, int sectionIndex)
{
    using namespace params;
    auto make = [&] (std::vector<std::unique_ptr<ParameterKnob>>& group, const char* suffix, const char* text,
                     KnobStyle style = KnobStyle::MatteBlack)
    {
        group.push_back (std::make_unique<ParameterKnob> (state, sectionParamId (sectionIndex, suffix), text, style));
        addAndMakeVisible (*group.back());
    };

    make (bowKnobs, id::bowPressure, "Pressure", KnobStyle::Pearl);
    make (bowKnobs, id::bowSpeed, "Speed");
    make (bowKnobs, id::bowPosition, "Position");
    make (bowKnobs, id::bowFriction, "Rosin");
    make (bowKnobs, id::bowNoise, "Hair Noise");

    make (stringKnobs, id::damping, "Damping");
    make (stringKnobs, id::stiffness, "Stiffness");
    make (stringKnobs, id::body, "Body");
    make (stringKnobs, id::tune, "Tune");

    mode = std::make_unique<ParameterChoice> (state, sectionParamId (sectionIndex, id::soundMode), "ENGINE",
                                              juce::StringArray { "Physical", "Hybrid", "Spectral" });
    addAndMakeVisible (*mode);

    make (residualKnobs, id::residualMix, "Residual Mix", KnobStyle::Pearl);
    make (residualKnobs, id::physicalBlend, "Physical Blend", KnobStyle::BrushedMetal);
    make (residualKnobs, id::spectralMorph, "Morph");
    make (residualKnobs, id::dynamicResponse, "Dyn Response");
    make (residualKnobs, id::spectralDensity, "Density");
    make (residualKnobs, id::harmonicDetail, "Detail");
    make (residualKnobs, id::noiseLayer, "Bow Noise");
    make (residualKnobs, id::bodyLayer, "Body Layer");
    make (residualKnobs, id::attackResidual, "Attack");
    make (residualKnobs, id::sustainResidual, "Sustain");
    make (residualKnobs, id::releaseResidual, "Release");
}

void SectionDetail::paint (juce::Graphics& g)
{
    drawGroup (g, bowArea, "BOW");
    drawGroup (g, stringArea, "STRING & BODY");
    drawGroup (g, residualArea, "SPECTRAL RESIDUAL");
}

void SectionDetail::resized()
{
    auto b = getLocalBounds();
    const int gap = std::max (8, b.getWidth() / 80);
    const int pad = std::max (3, b.getWidth() / 220);

    auto left = b.removeFromLeft (b.getWidth() * 2 / 5);
    b.removeFromLeft (gap);
    bowArea = left.removeFromTop (left.getHeight() * 11 / 20);
    left.removeFromTop (gap);
    stringArea = left;
    residualArea = b;

    auto inner = [] (juce::Rectangle<int> r) { return r.withTrimmedTop (std::max (14, r.getHeight() / 9)).reduced (6, 4); };

    layoutGrid (inner (bowArea), bowKnobs, 3, pad);
    layoutGrid (inner (stringArea), stringKnobs, 4, pad);

    auto res = inner (residualArea);
    mode->setBounds (res.removeFromTop (std::max (22, res.getHeight() / 10)).withTrimmedLeft (res.getWidth() / 2));
    res.removeFromTop (gap / 2);
    layoutGrid (res, residualKnobs, 4, pad);
}

PhysicalPage::PhysicalPage (juce::AudioProcessorValueTreeState& state)
{
    for (int i = 0; i < kNumSections; ++i)
    {
        auto& b = selectors[static_cast<size_t> (i)];
        b.setButtonText (juce::String (getSectionDefinition (i).name).toUpperCase());
        b.setRadioGroupId (kSelectorGroup);
        b.setClickingTogglesState (true);
        b.onClick = [this, i] { selectSection (i); };
        addAndMakeVisible (b);

        details[static_cast<size_t> (i)] = std::make_unique<SectionDetail> (state, i);
        addChildComponent (*details[static_cast<size_t> (i)]);
    }
    selectSection (0);
}

void PhysicalPage::selectSection (int index)
{
    selected = juce::jlimit (0, kNumSections - 1, index);
    for (int i = 0; i < kNumSections; ++i)
    {
        selectors[static_cast<size_t> (i)].setToggleState (i == selected, juce::dontSendNotification);
        details[static_cast<size_t> (i)]->setVisible (i == selected);
    }
}

void PhysicalPage::resized()
{
    auto b = getLocalBounds();
    auto bar = b.removeFromTop (std::max (24, b.getHeight() / 14));
    const int w = std::min (170, bar.getWidth() / kNumSections);
    for (auto& s : selectors)
        s.setBounds (bar.removeFromLeft (w).reduced (4, 2));
    b.removeFromTop (std::max (8, b.getHeight() / 50));
    for (auto& d : details)
        d->setBounds (b);
}
} // namespace resona::gui
