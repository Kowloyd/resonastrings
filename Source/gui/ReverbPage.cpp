#include "ReverbPage.h"
#include "engine/SectionDefinitions.h"
#include "params/MixParameters.h"
#include "params/ParameterLayout.h"

namespace resona::gui
{
namespace
{
    constexpr int kModeGroup = 5501;
}

ReverbPage::ReverbPage (juce::AudioProcessorValueTreeState& s, std::function<juce::String (const juce::File&)> load,
                        std::function<void()> clear, std::function<juce::String()> name)
    : state (s), loadIr (std::move (load)), clearIr (std::move (clear)), irName (std::move (name))
{
    using namespace params;
    const char* names[3] = { "ROOM", "CHAMBER", "LUSH HALL" };
    for (int m = 0; m < 3; ++m)
    {
        auto& b = modeButtons[static_cast<size_t> (m)];
        b.setButtonText (names[m]);
        b.setRadioGroupId (kModeGroup);
        b.setClickingTogglesState (true);
        b.onClick = [this, m] { setParameterValue (state, mixid::reverbMode, static_cast<float> (m)); };
        addAndMakeVisible (b);
    }
    auto knob = [&] (std::vector<std::unique_ptr<ParameterKnob>>& group, const juce::String& id, const juce::String& label, KnobStyle style)
    {
        group.push_back (std::make_unique<ParameterKnob> (state, id, label, style));
        addAndMakeVisible (*group.back());
    };
    knob (space, mixid::reverbSize, "Size", KnobStyle::MatteBlack);
    knob (space, mixid::reverbDecay, "Decay", KnobStyle::BrushedMetal);
    knob (space, mixid::reverbPredelay, "Pre-Delay", KnobStyle::MatteBlack);
    knob (space, mixid::reverbDiffusion, "Diffusion", KnobStyle::MatteBlack);
    knob (space, mixid::reverbDamping, "Damping", KnobStyle::MatteBlack);
    knob (space, mixid::reverbWidth, "Width", KnobStyle::MatteBlack);
    knob (space, mixid::reverbEarlyLate, "Early/Late", KnobStyle::MatteBlack);
    knob (space, mixid::reverbModulation, "Modulation", KnobStyle::MatteBlack);
    knob (space, mixid::reverbLowCut, "Low Cut", KnobStyle::MatteBlack);
    knob (space, mixid::reverbHighCut, "High Cut", KnobStyle::MatteBlack);
    for (int sec = 0; sec < kNumSections; ++sec)
        knob (sends, sectionParamId (sec, mixid::reverbSend), getSectionDefinition (sec).name, KnobStyle::MatteBlack);
    grit = std::make_unique<ParameterKnob> (state, mixid::grit, "GRIT", KnobStyle::Pearl);
    gritTone = std::make_unique<ParameterKnob> (state, mixid::gritTone, "GRIT Tone", KnobStyle::MatteBlack);
    mix = std::make_unique<ParameterKnob> (state, mixid::reverbMix, "Wet/Dry", KnobStyle::BrushedMetal);
    convLevel = std::make_unique<ParameterKnob> (state, mixid::convLevel, "Convolution", KnobStyle::MatteBlack);
    for (auto* k : { grit.get(), gritTone.get(), mix.get(), convLevel.get() })
        addAndMakeVisible (*k);
    loadButton.setTooltip ("Load an impulse response (WAV / AIFF, up to 4 s) for the convolution reverb");
    loadButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Impulse response", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe = juce::Component::SafePointer<ReverbPage> (this)] (const juce::FileChooser& fc)
                              {
                                  if (safe == nullptr || fc.getResult() == juce::File())
                                      return;
                                  safe->irError = safe->loadIr (fc.getResult());
                                  safe->repaint();
                              });
    };
    clearButton.onClick = [this] { clearIr(); irError.clear(); repaint(); };
    addAndMakeVisible (loadButton);
    addAndMakeVisible (clearButton);
    startTimerHz (10);
}

ReverbPage::~ReverbPage()
{
    stopTimer();
}

void ReverbPage::timerCallback()
{
    const int m = juce::roundToInt (parameterValue (state, params::mixid::reverbMode));
    if (m != mode)
    {
        mode = m;
        for (int i = 0; i < 3; ++i)
            modeButtons[static_cast<size_t> (i)].setToggleState (i == mode, juce::dontSendNotification);
        repaint (modeText);
    }
    const auto n = irName();
    if (n != irLabel)
    {
        irLabel = n;
        repaint (irText);
    }
}

void ReverbPage::paint (juce::Graphics& g)
{
    drawPanel (g, modeArea, "REVERB MODE");
    drawPanel (g, spaceArea, "SPACE");
    drawPanel (g, gritArea, "GRIT");
    drawPanel (g, sendArea, "SECTION SENDS");
    const char* text[3] = { "Intimate room: close reflections, controlled decay, clear articulation.",
                            "Warm chamber: dense early reflections, smooth diffusion, orchestral depth.",
                            "Lush hall: long, wide, modulated tail for cinematic and ambient textures." };
    g.setColour (palette::textDim);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.drawFittedText (text[juce::jlimit (0, 2, mode)], modeText, juce::Justification::centred, 2);
    drawPanel (g, convArea, "CONVOLUTION");
    g.setColour (irError.isNotEmpty() ? juce::Colour (0xffd9774a) : palette::textDim);
    g.drawFittedText (irError.isNotEmpty() ? irError : (irLabel.isEmpty() ? juce::String ("No impulse response loaded") : irLabel),
                      irText, juce::Justification::centredLeft, 1);
}

void ReverbPage::resized()
{
    auto b = getLocalBounds();
    const int gap = std::max (8, b.getWidth() / 110);
    auto top = b.removeFromTop (b.getHeight() * 24 / 100);
    b.removeFromTop (gap);
    modeArea = top.removeFromLeft (top.getWidth() * 62 / 100);
    top.removeFromLeft (gap);
    sendArea = top;
    gritArea = b.removeFromRight (b.getWidth() * 30 / 100);
    b.removeFromRight (gap);
    spaceArea = b;

    auto ma = modeArea.withTrimmedTop (20).reduced (10, 4);
    auto buttons = ma.removeFromTop (ma.getHeight() * 60 / 100);
    const int bw = buttons.getWidth() / 3;
    for (auto& mb : modeButtons)
        mb.setBounds (buttons.removeFromLeft (bw).reduced (6, 2));
    modeText = ma;

    layoutRow (sendArea.withTrimmedTop (20).reduced (6, 2), sends);

    convArea = spaceArea.removeFromBottom (70);
    spaceArea.removeFromBottom (gap);
    {
        auto ca = convArea.withTrimmedTop (18).reduced (8, 2);
        convLevel->setBounds (ca.removeFromRight (90));
        loadButton.setBounds (ca.removeFromLeft (90).reduced (2, 10));
        clearButton.setBounds (ca.removeFromLeft (90).reduced (2, 10));
        irText = ca.reduced (8, 0);
    }
    layoutGrid (spaceArea.withTrimmedTop (20).reduced (8, 6), space, 5, 6);

    auto ga = gritArea.withTrimmedTop (20).reduced (10, 6);
    grit->setBounds (ga.removeFromTop (ga.getHeight() * 50 / 100).reduced (10));
    auto lower = ga;
    gritTone->setBounds (lower.removeFromLeft (lower.getWidth() / 2).reduced (6));
    mix->setBounds (lower.reduced (6));
}
} // namespace resona::gui
