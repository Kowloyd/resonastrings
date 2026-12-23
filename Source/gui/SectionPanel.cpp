#include "SectionPanel.h"
#include "engine/SectionDefinitions.h"
#include "params/ParameterLayout.h"
#include "params/MidiLearn.h"

namespace resona::gui
{
// ---------------------------------------------------------------------------
ParameterKnob::ParameterKnob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId,
                              const juce::String& labelText, KnobStyle style)
    : parameterId (paramId), attachment (state, paramId, slider)
{
    slider.addMouseListener (this, false); // right-click menu for MIDI Learn
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    if (auto* p = state.getParameter (paramId))
    {
        slider.setDoubleClickReturnValue (true, static_cast<double> (p->convertFrom0to1 (p->getDefaultValue())));
        slider.setTooltip (p->getName (64));
    }
    ResonaLookAndFeel::setKnobStyle (slider, style);
    addAndMakeVisible (slider);

    label.setText (labelText, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setColour (juce::Label::textColourId, palette::textDim);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);
}

void ParameterKnob::parentHierarchyChanged()
{
    // Keep the value bubble inside the plugin window (safer in hosts than a
    // desktop-level popup). Shown on drag and on hover.
    slider.setPopupDisplayEnabled (true, true, getTopLevelComponent(), 1200);
}

void ParameterKnob::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        return;

    auto* editor = findParentComponentOfClass<juce::AudioProcessorEditor>();
    auto* host = editor != nullptr ? dynamic_cast<MidiLearnHost*> (editor->getAudioProcessor()) : nullptr;
    if (host == nullptr)
        return;

    const int cc = host->getMappedController (parameterId);
    juce::PopupMenu menu;
    menu.addSectionHeader (cc >= 0 ? "Mapped to CC " + juce::String (cc) : juce::String ("No MIDI mapping"));
    menu.addItem (1, host->isLearning (parameterId) ? "Cancel MIDI Learn" : "MIDI Learn (move a controller)");
    menu.addItem (2, "Clear MIDI mapping", cc >= 0);

    juce::Component::SafePointer<ParameterKnob> safeThis (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safeThis, host] (int result)
    {
        if (safeThis == nullptr)
            return;
        if (result == 1)
        {
            if (host->isLearning (safeThis->parameterId))
                host->cancelMidiLearn();
            else
                host->armMidiLearn (safeThis->parameterId);
        }
        else if (result == 2)
        {
            host->clearMidiMapping (safeThis->parameterId);
        }
    });
}

void ParameterKnob::resized()
{
    auto b = getLocalBounds();
    const int labelHeight = std::max (10, b.getHeight() / 5);
    label.setFont (juce::Font (juce::FontOptions (labelHeight * 0.85f)));
    label.setBounds (b.removeFromBottom (labelHeight));
    slider.setBounds (b);
}

// ---------------------------------------------------------------------------
ParameterChoice::ParameterChoice (juce::AudioProcessorValueTreeState& state, const juce::String& paramId,
                                  const juce::String& labelText, const juce::StringArray& items)
{
    // ComboBoxAttachment maps item index i to item ID i + 1.
    for (int i = 0; i < items.size(); ++i)
        box.addItem (items[i], i + 1);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, paramId, box);
    if (auto* p = state.getParameter (paramId))
        box.setTooltip (p->getName (64));
    addAndMakeVisible (box);

    label.setText (labelText, juce::dontSendNotification);
    label.setColour (juce::Label::textColourId, palette::textDim);
    label.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (label);
}

void ParameterChoice::resized()
{
    auto b = getLocalBounds();
    const int labelWidth = b.getWidth() * 2 / 5;
    label.setFont (juce::Font (juce::FontOptions (std::max (9.0f, b.getHeight() * 0.42f))));
    label.setBounds (b.removeFromLeft (labelWidth));
    box.setBounds (b.reduced (0, b.getHeight() / 10));
}

// ---------------------------------------------------------------------------
SectionModule::SectionModule (juce::AudioProcessorValueTreeState& state, int sectionIndex,
                              std::function<int()> activeVoiceQuery)
    : title (juce::String (getSectionDefinition (sectionIndex).name).toUpperCase()),
      voiceQuery (std::move (activeVoiceQuery)),
      enableAttachment (state, params::sectionParamId (sectionIndex, params::id::enabled), enableButton)
{
    auto pidFor = [sectionIndex] (const char* s) { return params::sectionParamId (sectionIndex, s); };

    enableButton.setTooltip ("Activate or deactivate this section");
    addAndMakeVisible (enableButton);

    juce::StringArray channels { "Omni" };
    for (int ch = 1; ch <= 16; ++ch)
        channels.add ("Ch " + juce::String (ch));
    channel = std::make_unique<ParameterChoice> (state, pidFor (params::id::midiChannel), "MIDI", channels);
    mode = std::make_unique<ParameterChoice> (state, pidFor (params::id::soundMode), "ENGINE",
                                              juce::StringArray { "Physical", "Hybrid", "Spectral" });
    addAndMakeVisible (*channel);
    addAndMakeVisible (*mode);

    // Accent materials used sparingly: metal for level, pearl for the
    // residual (the most characterful sound control on this page).
    volume = std::make_unique<ParameterKnob> (state, pidFor (params::id::volume), "Volume", KnobStyle::BrushedMetal);
    pan = std::make_unique<ParameterKnob> (state, pidFor (params::id::pan), "Pan", KnobStyle::MatteBlack);
    residualMix = std::make_unique<ParameterKnob> (state, pidFor (params::id::residualMix), "Residual", KnobStyle::Pearl);
    addAndMakeVisible (*volume);
    addAndMakeVisible (*pan);
    addAndMakeVisible (*residualMix);

    startTimerHz (15);
}

SectionModule::~SectionModule()
{
    stopTimer();
}

void SectionModule::timerCallback()
{
    const int voices = voiceQuery ? voiceQuery() : 0;
    if (voices != lastVoices)
    {
        lastVoices = voices;
        repaint (getLocalBounds().removeFromTop (getHeight() / 7));
    }
}

void SectionModule::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (palette::panel);
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (palette::hairline);
    g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);

    const float unit = b.getHeight() / 7.0f;
    auto header = b.removeFromTop (unit).reduced (unit * 0.3f, 0.0f);

    // Activity lamp: warm glow while the section is sounding.
    const float lamp = unit * 0.18f;
    const auto lampBounds = juce::Rectangle<float> (lamp, lamp).withCentre ({ header.getRight() - lamp, header.getCentreY() });
    const bool sounding = lastVoices > 0;
    if (sounding)
    {
        g.setColour (palette::warmGlow.withAlpha (0.25f));
        g.fillEllipse (lampBounds.expanded (lamp * 0.6f));
    }
    g.setColour (sounding ? palette::warmGlow : palette::hairline);
    g.fillEllipse (lampBounds);

    g.setColour (palette::text);
    g.setFont (juce::Font (juce::FontOptions (unit * 0.3f, juce::Font::bold)).withExtraKerningFactor (0.12f));
    g.drawText (title, header.withTrimmedRight (lamp * 3.0f), juce::Justification::centredLeft);
}

void SectionModule::resized()
{
    auto b = getLocalBounds();
    const int unit = b.getHeight() / 7;
    const int pad = std::max (4, unit / 6);
    b.removeFromTop (unit); // header
    b.reduce (pad * 2, 0);

    auto row = b.removeFromTop (unit * 2 / 3);
    enableButton.setBounds (row.removeFromLeft (row.getWidth() / 3).reduced (0, pad / 2));
    row.removeFromLeft (pad * 2);
    channel->setBounds (row);

    b.removeFromTop (pad);
    mode->setBounds (b.removeFromTop (unit * 2 / 3));
    b.removeFromTop (pad * 2);

    // Volume large on its own row, then pan + residual; the knobs share all
    // of the remaining height (no empty band at the bottom of the module).
    b.removeFromBottom (pad);
    auto volumeRow = b.removeFromTop (b.getHeight() * 56 / 100);
    const int volumeSize = std::min (volumeRow.getWidth(), volumeRow.getHeight());
    volume->setBounds (volumeRow.withSizeKeepingCentre (volumeSize, volumeSize));
    auto knobs = b;
    const int w = knobs.getWidth() / 2;
    pan->setBounds (knobs.removeFromLeft (w).reduced (pad));
    residualMix->setBounds (knobs.reduced (pad));
}
} // namespace resona::gui
