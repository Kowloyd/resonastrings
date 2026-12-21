#include "AdsrPage.h"
#include "engine/SectionDefinitions.h"
#include "params/ParameterLayout.h"

namespace resona::gui
{
namespace
{
    /** Same segment shape as the engine (BowGesture::shape). */
    float segmentShape (float x, float curve)
    {
        x = juce::jlimit (0.0f, 1.0f, x);
        const float k = 1.0f + 3.0f * std::abs (juce::jlimit (-1.0f, 1.0f, curve));
        return curve >= 0.0f ? 1.0f - std::pow (1.0f - x, k) : std::pow (x, k);
    }

    const char* kValueIds[10] = { params::id::envAttack, params::id::envDecay, params::id::envSustain, params::id::envRelease,
                                  params::id::envAttackCurve, params::id::envDecayCurve, params::id::envReleaseCurve,
                                  params::id::envAmount, params::id::envBypass, params::id::envVelocity };
}

EnvelopeModule::EnvelopeModule (juce::AudioProcessorValueTreeState& s, int sectionIndex)
    : state (s), section (sectionIndex),
      title (juce::String (getSectionDefinition (sectionIndex).name).toUpperCase())
{
    using namespace params;
    auto pidFor = [this] (const char* suffix) { return sectionParamId (section, suffix); };
    auto make = [&] (std::vector<std::unique_ptr<ParameterKnob>>& group, const char* suffix, const char* label, KnobStyle style)
    {
        group.push_back (std::make_unique<ParameterKnob> (state, pidFor (suffix), label, style));
        addAndMakeVisible (*group.back());
    };
    make (mainKnobs, id::envAttack, "Attack", KnobStyle::MatteBlack);
    make (mainKnobs, id::envDecay, "Decay", KnobStyle::MatteBlack);
    make (mainKnobs, id::envSustain, "Sustain", KnobStyle::Pearl);
    make (mainKnobs, id::envRelease, "Release", KnobStyle::MatteBlack);
    make (curveKnobs, id::envAttackCurve, "A Curve", KnobStyle::MatteBlack);
    make (curveKnobs, id::envDecayCurve, "D Curve", KnobStyle::MatteBlack);
    make (curveKnobs, id::envReleaseCurve, "R Curve", KnobStyle::MatteBlack);
    make (extraKnobs, id::envVelocity, "Velocity", KnobStyle::MatteBlack);
    make (extraKnobs, id::envAmount, "Amount", KnobStyle::BrushedMetal);

    legatoChoice = std::make_unique<ParameterChoice> (state, pidFor (id::envLegato), "LEGATO", juce::StringArray { "Continue", "Retrigger" });
    retriggerChoice = std::make_unique<ParameterChoice> (state, pidFor (id::envRetrigger), "RETRIG", juce::StringArray { "From Current", "From Zero" });
    addAndMakeVisible (*legatoChoice);
    addAndMakeVisible (*retriggerChoice);

    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, pidFor (id::envBypass), bypassButton);
    bypassButton.setTooltip ("Bypass this section's envelope (natural bow gesture only)");
    addAndMakeVisible (bypassButton);

    resetButton.setTooltip ("Reset this section's envelope to its defaults");
    resetButton.onClick = [this] { resetToDefaults(); };
    addAndMakeVisible (resetButton);

    startTimerHz (15);
}

EnvelopeModule::~EnvelopeModule()
{
    stopTimer();
}

float EnvelopeModule::value (const char* suffix) const
{
    if (auto* v = state.getRawParameterValue (params::sectionParamId (section, suffix)))
        return v->load();
    return 0.0f;
}

void EnvelopeModule::resetToDefaults()
{
    using namespace params;
    const char* ids[] = { id::envAttack, id::envDecay, id::envSustain, id::envRelease, id::envAttackCurve, id::envDecayCurve,
                          id::envReleaseCurve, id::envVelocity, id::envAmount, id::envLegato, id::envRetrigger, id::envBypass };
    for (auto* suffix : ids)
        if (auto* p = state.getParameter (sectionParamId (section, suffix)))
            p->setValueNotifyingHost (p->getDefaultValue());
}

void EnvelopeModule::timerCallback()
{
    bool changed = false;
    for (int i = 0; i < 10; ++i)
    {
        const float v = value (kValueIds[i]);
        if (v != lastValues[static_cast<size_t> (i)])
        {
            lastValues[static_cast<size_t> (i)] = v;
            changed = true;
        }
    }
    if (changed)
        repaint (displayArea);
}

void EnvelopeModule::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (palette::panel);
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (palette::hairline);
    g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);

    const float titleH = std::max (18.0f, b.getHeight() * 0.06f);
    g.setColour (palette::text);
    g.setFont (juce::Font (juce::FontOptions (titleH * 0.6f, juce::Font::bold)).withExtraKerningFactor (0.12f));
    g.drawText (title, b.removeFromTop (titleH).reduced (10.0f, 0.0f), juce::Justification::centredLeft);

    // --- Envelope graphic (bow level over time) ----------------------------
    const auto d = displayArea.toFloat();
    g.setColour (palette::anthraciteDeep);
    g.fillRoundedRectangle (d, 4.0f);

    const float attack = value (params::id::envAttack), decay = value (params::id::envDecay);
    const float sustain = value (params::id::envSustain), release = value (params::id::envRelease);
    const float aCurve = value (params::id::envAttackCurve), dCurve = value (params::id::envDecayCurve);
    const float rCurve = value (params::id::envReleaseCurve);
    const bool bypass = value (params::id::envBypass) >= 0.5f;
    const float amount = bypass ? 0.0f : value (params::id::envAmount);

    // Time axis: attack + decay + a fixed hold + release, compressed (sqrt)
    // so very short and very long settings both stay readable.
    const float hold = 400.0f;
    const float total = attack + decay + hold + release;
    auto xAt = [&] (float ms) { return d.getX() + 6.0f + (d.getWidth() - 12.0f) * std::sqrt (ms / total); };
    auto yAt = [&] (float level) { return d.getBottom() - 6.0f - (d.getHeight() - 12.0f) * level; };

    juce::Path path;
    path.startNewSubPath (xAt (0.0f), yAt (0.0f));
    constexpr int steps = 24;
    for (int i = 1; i <= steps; ++i)
    {
        const float t = attack * static_cast<float> (i) / steps;
        path.lineTo (xAt (t), yAt (segmentShape (t / attack, aCurve)));
    }
    for (int i = 1; i <= steps; ++i)
    {
        const float t = decay * static_cast<float> (i) / steps;
        path.lineTo (xAt (attack + t), yAt (1.0f + (sustain - 1.0f) * segmentShape (t / decay, dCurve)));
    }
    path.lineTo (xAt (attack + decay + hold), yAt (sustain));
    for (int i = 1; i <= steps; ++i)
    {
        const float t = release * static_cast<float> (i) / steps;
        path.lineTo (xAt (attack + decay + hold + t), yAt (sustain * (1.0f - segmentShape (t / release, rCurve))));
    }

    g.setColour (palette::hairline);
    g.drawHorizontalLine (juce::roundToInt (yAt (sustain)), d.getX() + 4.0f, d.getRight() - 4.0f);
    // Brightness of the curve shows how much of the gesture it shapes.
    g.setColour (palette::warmGlow.withAlpha (0.25f + 0.65f * amount));
    g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (palette::textDim);
    g.setFont (juce::Font (juce::FontOptions (10.0f)));
    g.drawText (bypass ? "BYPASSED" : "AMOUNT " + juce::String (juce::roundToInt (amount * 100.0f)) + "%",
                d.reduced (6.0f, 4.0f), juce::Justification::topRight);
}

void EnvelopeModule::resized()
{
    auto b = getLocalBounds().reduced (8, 0);
    b.removeFromTop (std::max (18, getHeight() * 6 / 100));
    displayArea = b.removeFromTop (b.getHeight() * 28 / 100).reduced (0, 4);

    auto row = [&] (std::vector<std::unique_ptr<ParameterKnob>>& knobs, int height, int columns)
    {
        auto r = b.removeFromTop (height);
        const int w = r.getWidth() / columns;
        const int x0 = r.getX() + (r.getWidth() - w * static_cast<int> (knobs.size())) / 2;
        for (size_t i = 0; i < knobs.size(); ++i)
            knobs[i]->setBounds (juce::Rectangle<int> (x0 + static_cast<int> (i) * w, r.getY(), w, height).reduced (2));
    };
    const int unit = b.getHeight() / 6;
    row (mainKnobs, unit * 3 / 2, 4);
    row (curveKnobs, unit * 6 / 5, 3);
    row (extraKnobs, unit * 6 / 5, 2);
    b.removeFromTop (4);
    legatoChoice->setBounds (b.removeFromTop (unit * 2 / 5).reduced (0, 1));
    retriggerChoice->setBounds (b.removeFromTop (unit * 2 / 5).reduced (0, 1));
    auto buttons = b.removeFromTop (unit * 3 / 5).reduced (0, 3);
    bypassButton.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2).reduced (2, 0));
    resetButton.setBounds (buttons.reduced (2, 0));
}

AdsrPage::AdsrPage (juce::AudioProcessorValueTreeState& state)
{
    for (int i = 0; i < kNumSections; ++i)
    {
        modules[static_cast<size_t> (i)] = std::make_unique<EnvelopeModule> (state, i);
        addAndMakeVisible (*modules[static_cast<size_t> (i)]);
    }
}

void AdsrPage::resized()
{
    auto b = getLocalBounds();
    const int gap = std::max (8, b.getWidth() / 90);
    const int w = (b.getWidth() - gap * (kNumSections - 1)) / kNumSections;
    for (auto& m : modules)
    {
        m->setBounds (b.removeFromLeft (w));
        b.removeFromLeft (gap);
    }
}
} // namespace resona::gui
