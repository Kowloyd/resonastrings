#include "MixerPage.h"
#include "engine/SectionDefinitions.h"
#include "params/MixParameters.h"
#include "params/ParameterLayout.h"
#include "params/PerformanceParameters.h"

namespace resona::gui
{
namespace
{
    constexpr int kChannelGroup = 5401, kMasterGroup = 5402;
}

MixerPage::MixerPage (juce::AudioProcessorValueTreeState& s, std::function<float (int)> peaks, std::function<float()> red)
    : state (s), peakQuery (std::move (peaks)), reductionQuery (std::move (red))
{
    using namespace params;
    for (int sec = 0; sec < kNumSections; ++sec)
    {
        auto& c = channels[static_cast<size_t> (sec)];
        auto pidFor = [sec] (const char* x) { return sectionParamId (sec, x); };
        auto knob = [&] (std::vector<std::unique_ptr<ParameterKnob>>& group, const char* x, const char* label, KnobStyle style, bool visible)
        {
            group.push_back (std::make_unique<ParameterKnob> (state, pidFor (x), label, style));
            if (visible) addAndMakeVisible (*group.back()); else addChildComponent (*group.back());
        };
        knob (c.knobs, id::volume, "Volume", KnobStyle::BrushedMetal, true);
        knob (c.knobs, id::pan, "Pan", KnobStyle::MatteBlack, true);
        knob (c.knobs, mixid::stageWidth, "Width", KnobStyle::MatteBlack, true);
        knob (c.knobs, mixid::reverbSend, "Rev Send", KnobStyle::Pearl, true);
        const char* toggleIds[3] = { mixid::mute, mixid::solo, mixid::fxBypass };
        const char* toggleNames[3] = { "M", "S", "BYP" };
        for (int t = 0; t < 3; ++t)
        {
            c.toggles[static_cast<size_t> (t)].setButtonText (toggleNames[t]);
            attachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, pidFor (toggleIds[t]), c.toggles[static_cast<size_t> (t)]));
            addAndMakeVisible (c.toggles[static_cast<size_t> (t)]);
        }
        c.toggles[0].setTooltip ("Mute");
        c.toggles[1].setTooltip ("Solo");
        c.toggles[2].setTooltip ("Bypass this channel's effects");
        c.output = std::make_unique<ParameterChoice> (state, pidFor (mixid::output), "OUT", juce::StringArray { "Main", "Out 2", "Out 3", "Out 4", "Out 5" });
        addAndMakeVisible (*c.output);
        c.select.setButtonText (juce::String (getSectionDefinition (sec).name).toUpperCase());
        c.select.setRadioGroupId (kChannelGroup);
        c.select.setClickingTogglesState (true);
        c.select.onClick = [this, sec] { selectChannel (sec); };
        addAndMakeVisible (c.select);

        knob (c.fx, mixid::eqLowCut, "Low Cut", KnobStyle::MatteBlack, false);
        knob (c.fx, mixid::eqLow, "Low", KnobStyle::MatteBlack, false);
        knob (c.fx, mixid::eqMidFreq, "Mid Freq", KnobStyle::MatteBlack, false);
        knob (c.fx, mixid::eqMid, "Mid", KnobStyle::MatteBlack, false);
        knob (c.fx, mixid::eqHigh, "High", KnobStyle::MatteBlack, false);
        knob (c.fx, mixid::resonance, "Resonance", KnobStyle::Pearl, false);
        knob (c.fx, mixid::resonanceFocus, "Res. Focus", KnobStyle::MatteBlack, false);
        knob (c.fx, mixid::saturation, "Saturation", KnobStyle::BrushedMetal, false);
        knob (c.fx, mixid::saturationTone, "Sat. Tone", KnobStyle::MatteBlack, false);
        knob (c.fx, mixid::ensembleFx, "Ensemble", KnobStyle::MatteBlack, false);
        knob (c.fx, mixid::widener, "Widener", KnobStyle::MatteBlack, false);
    }

    // Master effects in three tabs.
    const char* tabNames[3] = { "DELAY", "SHAPER", "DYNAMICS" };
    for (int t = 0; t < 3; ++t)
    {
        auto& b = masterTabs[static_cast<size_t> (t)];
        b.setButtonText (tabNames[t]);
        b.setRadioGroupId (kMasterGroup);
        b.setClickingTogglesState (true);
        b.onClick = [this, t] { selectMaster (t); };
        addAndMakeVisible (b);
    }
    auto mk = [&] (int tab, const char* x, const char* label, KnobStyle style = KnobStyle::MatteBlack)
    {
        masterKnobs[static_cast<size_t> (tab)].push_back (std::make_unique<ParameterKnob> (state, x, label, style));
        addChildComponent (*masterKnobs[static_cast<size_t> (tab)].back());
    };
    mk (0, mixid::delayTime, "Time (ms)");
    mk (0, mixid::delayFeedback, "Feedback");
    mk (0, mixid::delayTone, "Damping");
    mk (0, mixid::delayMix, "Mix", KnobStyle::Pearl);
    mk (1, mixid::shaperLow, "Low");
    mk (1, mixid::shaperBody, "Body");
    mk (1, mixid::shaperPresence, "Presence");
    mk (1, mixid::shaperAir, "Air");
    mk (1, mixid::shaperTame, "Tame", KnobStyle::Pearl);
    mk (2, mixid::compThreshold, "Threshold");
    mk (2, mixid::compRatio, "Ratio");
    mk (2, mixid::compAttack, "Attack");
    mk (2, mixid::compRelease, "Release");
    mk (2, mixid::compMakeup, "Makeup");
    mk (2, mixid::limiterCeiling, "Ceiling", KnobStyle::BrushedMetal);
    mk (2, mixid::limiterRelease, "Lim. Release");
    const char* toggleIds[5] = { mixid::delayOn, mixid::delaySync, mixid::delayPingPong, mixid::compOn, mixid::limiterOn };
    const char* toggleNames[5] = { "DELAY ON", "SYNC", "PING-PONG", "COMPRESSOR", "LIMITER" };
    const int toggleTab[5] = { 0, 0, 0, 2, 2 };
    for (int t = 0; t < 5; ++t)
    {
        auto& b = masterToggleButtons[static_cast<size_t> (t)];
        b.setButtonText (toggleNames[t]);
        attachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, toggleIds[t], b));
        addChildComponent (b);
        masterToggles[static_cast<size_t> (toggleTab[t])].push_back (&b);
    }
    delayDivision = std::make_unique<ParameterChoice> (state, mixid::delayDivision, "SYNC TIME", divisionNames());
    addChildComponent (*delayDivision);

    selectChannel (0);
    selectMaster (0);
    startTimerHz (24);
}

MixerPage::~MixerPage()
{
    stopTimer();
}

void MixerPage::selectChannel (int s)
{
    selected = juce::jlimit (0, kNumSections - 1, s);
    for (int i = 0; i < kNumSections; ++i)
    {
        channels[static_cast<size_t> (i)].select.setToggleState (i == selected, juce::dontSendNotification);
        for (auto& k : channels[static_cast<size_t> (i)].fx)
            k->setVisible (i == selected);
    }
    repaint (fxArea);
}

void MixerPage::selectMaster (int m)
{
    masterTab = juce::jlimit (0, 2, m);
    for (int t = 0; t < 3; ++t)
    {
        masterTabs[static_cast<size_t> (t)].setToggleState (t == masterTab, juce::dontSendNotification);
        for (auto& k : masterKnobs[static_cast<size_t> (t)])
            k->setVisible (t == masterTab);
        for (auto* b : masterToggles[static_cast<size_t> (t)])
            b->setVisible (t == masterTab);
    }
    delayDivision->setVisible (masterTab == 0);
}

void MixerPage::timerCallback()
{
    for (int i = 0; i < kNumSections; ++i)
    {
        auto& c = channels[static_cast<size_t> (i)];
        const float p = peakQuery (i);
        c.level = std::max (p, c.level * 0.85f); // fall-back
        repaint (c.meter);
    }
    const float r = reductionQuery();
    if (std::abs (r - reduction) > 0.05f)
    {
        reduction = r;
        repaint (reductionMeter);
    }
}

void MixerPage::paint (juce::Graphics& g)
{
    drawPanel (g, channelArea, "CHANNELS");
    drawPanel (g, fxArea, juce::String (getSectionDefinition (selected).name).toUpperCase() + "  |  CHANNEL EFFECTS");
    drawPanel (g, masterArea, "MASTER EFFECTS");
    for (const auto& c : channels)
    {
        const auto m = c.meter.toFloat();
        g.setColour (palette::anthraciteDeep);
        g.fillRoundedRectangle (m, 2.0f);
        const float db = 20.0f * std::log10 (c.level + 1.0e-6f);
        const float fill = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (db > -1.0f ? juce::Colour (0xffd9774a) : palette::warmGlow.withAlpha (0.8f));
        g.fillRect (m.withTop (m.getBottom() - fill * m.getHeight()).reduced (1.0f, 0.0f));
    }
    if (masterTab == 2)
    {
        const auto m = reductionMeter.toFloat();
        g.setColour (palette::anthraciteDeep);
        g.fillRoundedRectangle (m, 2.0f);
        g.setColour (palette::warmGlow.withAlpha (0.8f));
        const float w = juce::jlimit (0.0f, 1.0f, -reduction / 20.0f) * m.getWidth();
        g.fillRect (m.withLeft (m.getRight() - w));
        g.setColour (palette::textDim);
        g.setFont (juce::Font (juce::FontOptions (10.0f)));
        g.drawText ("GR " + juce::String (reduction, 1) + " dB", m.translated (0.0f, -14.0f), juce::Justification::centredLeft);
    }
}

void MixerPage::resized()
{
    auto b = getLocalBounds();
    const int gap = std::max (8, b.getWidth() / 110);
    channelArea = b.removeFromLeft (b.getWidth() * 50 / 100);
    b.removeFromLeft (gap);
    fxArea = b.removeFromTop (b.getHeight() * 50 / 100);
    b.removeFromTop (gap);
    masterArea = b;

    auto ca = channelArea.withTrimmedTop (20).reduced (6, 4);
    const int w = ca.getWidth() / kNumSections;
    for (auto& c : channels)
    {
        auto col = ca.removeFromLeft (w).reduced (4, 0);
        c.select.setBounds (col.removeFromTop (24).reduced (0, 1));
        col.removeFromTop (4);
        c.output->setBounds (col.removeFromBottom (26));
        auto toggles = col.removeFromBottom (24);
        const int tw = toggles.getWidth() / 3;
        for (auto& t : c.toggles)
            t.setBounds (toggles.removeFromLeft (tw).reduced (1, 1));
        c.meter = col.removeFromLeft (8).reduced (0, 4);
        col.removeFromLeft (4);
        const int kh = col.getHeight() / static_cast<int> (c.knobs.size());
        for (auto& k : c.knobs)
            k->setBounds (col.removeFromTop (kh).reduced (0, 2));
    }

    auto fa = fxArea.withTrimmedTop (20).reduced (6, 4);
    for (auto& c : channels)
        layoutGrid (fa, c.fx, 6);

    auto ma = masterArea.withTrimmedTop (20).reduced (8, 4);
    auto tabs = ma.removeFromTop (24);
    const int tw = tabs.getWidth() / 3;
    for (auto& t : masterTabs)
        t.setBounds (tabs.removeFromLeft (tw).reduced (2, 0));
    ma.removeFromTop (6);
    for (int t = 0; t < 3; ++t)
    {
        auto area = ma;
        auto toggleRow = area.removeFromTop (masterToggles[static_cast<size_t> (t)].empty() ? 0 : 26);
        if (t == 0)
            delayDivision->setBounds (toggleRow.removeFromRight (toggleRow.getWidth() / 3).reduced (2, 1));
        if (! masterToggles[static_cast<size_t> (t)].empty())
        {
            const int bw = toggleRow.getWidth() / static_cast<int> (masterToggles[static_cast<size_t> (t)].size());
            for (auto* tb : masterToggles[static_cast<size_t> (t)])
                tb->setBounds (toggleRow.removeFromLeft (bw).reduced (2, 1));
        }
        if (t == 2)
        {
            reductionMeter = area.removeFromBottom (24).withTrimmedTop (14).reduced (4, 0);
        }
        layoutGrid (area, masterKnobs[static_cast<size_t> (t)], t == 2 ? 4 : 5);
    }
}
} // namespace resona::gui
