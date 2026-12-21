#include "PluginEditor.h"

using namespace resona;
using namespace resona::gui;

namespace
{
    constexpr std::array<float, 5> kScales { 0.5f, 0.75f, 1.0f, 1.25f, 1.5f };
    constexpr int kPageGroup = 1001;

    // Layout at 100 % (scaled for other sizes).
    constexpr float kFrame = 22.0f;
    constexpr float kTitleHeight = 56.0f;
    constexpr float kTabHeight = 34.0f;
}

ResonaStringsEditor::ResonaStringsEditor (ResonaStringsProcessor& p)
    : AudioProcessorEditor (&p), resonaProcessor (p)
{
    setLookAndFeel (&lookAndFeel);
    auto& state = resonaProcessor.getValueTreeState();

    // --- Pages -----------------------------------------------------------------
    for (int i = 0; i < kNumSections; ++i)
    {
        sectionModules[static_cast<size_t> (i)] = std::make_unique<SectionModule> (
            state, i, [this, i] { return resonaProcessor.getActiveVoiceCount (i); });
        mainPage.addAndMakeVisible (*sectionModules[static_cast<size_t> (i)]);
    }
    mainStatus = std::make_unique<MainStatus> (state,
        [this] (int section) { return resonaProcessor.getActiveArticulation (section); },
        [this] (int section) { return resonaProcessor.isSectionArpeggiated (section); },
        [this] (int section) { return resonaProcessor.getSequencerStep (section); });
    mainPage.addAndMakeVisible (*mainStatus);
    presetBar = std::make_unique<PresetBar> (resonaProcessor.getPresetManager());
    addAndMakeVisible (*presetBar);
    performancePage = std::make_unique<PerformancePage> (state);
    articulationPage = std::make_unique<ArticulationPage> (state,
        [this] (int section) { return resonaProcessor.getActiveArticulation (section); },
        [this] (int section, int art) { resonaProcessor.requestArticulation (section, art); });
    adsrPage = std::make_unique<AdsrPage> (state);
    arpPage = std::make_unique<ArpPage> (state,
        [this] (int block) -> resona::perf::ArpCustomPattern& { return resonaProcessor.getArpCustomPattern (block); },
        [this] (int section) { return resonaProcessor.isSectionArpeggiated (section); });
    sequencerPage = std::make_unique<SequencerPage> (state, resonaProcessor.getPatternBank(),
        [this] (int section) { return resonaProcessor.getSequencerStep (section); });
    conductorPage = std::make_unique<ConductorPage> (state,
        [this] (int direction) { resonaProcessor.requestHairpin (direction); },
        [this] { return resonaProcessor.getConductorHairpin(); });
    stagePage = std::make_unique<StagePage> (state);
    mixerPage = std::make_unique<MixerPage> (state, [this] (int s) { return resonaProcessor.getSectionPeak (s); },
                                             [this] { return resonaProcessor.getMasterReduction(); });
    reverbPage = std::make_unique<ReverbPage> (state,
        [this] (const juce::File& f) { return resonaProcessor.loadImpulseResponse (f); },
        [this] { resonaProcessor.clearImpulseResponse(); },
        [this] { return resonaProcessor.getImpulseResponseName(); });
    physicalPage = std::make_unique<PhysicalPage> (state);
    ensemblePage = std::make_unique<EnsemblePage> (state, [this]
    {
        int total = 0;
        for (int i = 0; i < kNumSections; ++i)
            total += resonaProcessor.getActiveVoiceCount (i);
        return total;
    });

    pages = { &mainPage, performancePage.get(), articulationPage.get(), adsrPage.get(), arpPage.get(), sequencerPage.get(),
              conductorPage.get(), physicalPage.get(), ensemblePage.get(), stagePage.get(), mixerPage.get(), reverbPage.get() };
    const char* names[] = { "MAIN", "PERFORMANCE", "ARTICULATION", "ADSR", "ARPEGGIATOR", "SEQUENCER", "CONDUCTOR",
                            "PHYSICAL", "ENSEMBLE", "STAGE", "MIXER", "REVERB" };
    for (size_t i = 0; i < pages.size(); ++i)
    {
        addChildComponent (*pages[i]);
        auto button = std::make_unique<juce::ToggleButton> (names[i]);
        button->setRadioGroupId (kPageGroup);
        button->setClickingTogglesState (true);
        button->onClick = [this, i] { showPage (static_cast<int> (i)); };
        addAndMakeVisible (*button);
        pageButtons.push_back (std::move (button));
    }

    // --- Global strip (title band) -------------------------------------------
    masterKnob = std::make_unique<ParameterKnob> (state, params::id::masterVolume, "Master", KnobStyle::BrushedMetal);
    bendKnob = std::make_unique<ParameterKnob> (state, params::id::bendRange, "Bend", KnobStyle::MatteBlack);
    addAndMakeVisible (*masterKnob);
    addAndMakeVisible (*bendKnob);

    juce::StringArray sources;
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (params::id::dynamicsSource)))
        sources = choice->choices;
    dynamicsChoice = std::make_unique<ParameterChoice> (state, params::id::dynamicsSource, "DYNAMICS", sources);
    addAndMakeVisible (*dynamicsChoice);

    // GUI scale is a view setting, not an audio parameter; it is applied by
    // resizing the editor, which keeps every control vector-sharp.
    for (size_t i = 0; i < kScales.size(); ++i)
        scaleBox.addItem (juce::String (juce::roundToInt (kScales[i] * 100.0f)) + "%", static_cast<int> (i) + 1);
    scaleBox.setSelectedId (3, juce::dontSendNotification);
    scaleBox.setTooltip ("Interface size");
    scaleBox.onChange = [this] { applyScale (kScales[static_cast<size_t> (juce::jlimit (0, 4, scaleBox.getSelectedId() - 1))]); };
    addAndMakeVisible (scaleBox);

    setResizable (true, true);
    setResizeLimits (kBaseWidth / 2, kBaseHeight / 2, kBaseWidth * 3 / 2, kBaseHeight * 3 / 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (static_cast<double> (kBaseWidth) / kBaseHeight);
    setSize (kBaseWidth, kBaseHeight);
    showPage (0);
}

ResonaStringsEditor::~ResonaStringsEditor()
{
    setLookAndFeel (nullptr);
}

void ResonaStringsEditor::showPage (int index)
{
    currentPage = juce::jlimit (0, static_cast<int> (pages.size()) - 1, index);
    for (size_t i = 0; i < pages.size(); ++i)
    {
        pages[i]->setVisible (static_cast<int> (i) == currentPage);
        pageButtons[i]->setToggleState (static_cast<int> (i) == currentPage, juce::dontSendNotification);
    }
}

void ResonaStringsEditor::applyScale (float scale)
{
    setSize (juce::roundToInt (kBaseWidth * scale), juce::roundToInt (kBaseHeight * scale));
}

void ResonaStringsEditor::paint (juce::Graphics& g)
{
    const float s = getWidth() / static_cast<float> (kBaseWidth);
    const float frame = kFrame * s;

    woodFrame.draw (g, getLocalBounds(), frame);

    const auto body = getLocalBounds().toFloat().reduced (frame);
    g.setColour (palette::anthracite);
    g.fillRoundedRectangle (body, 6.0f * s);

    // Title band.
    const auto titleArea = body.withHeight (kTitleHeight * s).reduced (24.0f * s, 0.0f);
    g.setColour (palette::text);
    g.setFont (juce::Font (juce::FontOptions (24.0f * s, juce::Font::plain)).withExtraKerningFactor (0.32f));
    g.drawText ("RESONA", titleArea, juce::Justification::centredLeft);
    g.setColour (palette::warmGlow.withAlpha (0.9f));
    g.setFont (juce::Font (juce::FontOptions (13.0f * s, juce::Font::plain)).withExtraKerningFactor (0.4f));
    g.drawText ("STRINGS", titleArea.withTrimmedLeft (150.0f * s), juce::Justification::centredLeft);

    // Hairlines framing the tab row.
    g.setColour (palette::hairline);
    const float tabTop = body.getY() + kTitleHeight * s;
    g.fillRect (body.getX() + 24.0f * s, tabTop, body.getWidth() - 48.0f * s, 1.0f);
    g.fillRect (body.getX() + 24.0f * s, tabTop + kTabHeight * s, body.getWidth() - 48.0f * s, 1.0f);
}

void ResonaStringsEditor::resized()
{
    const float s = getWidth() / static_cast<float> (kBaseWidth);
    auto scaled = [s] (float v) { return juce::roundToInt (v * s); };

    auto body = getLocalBounds().reduced (scaled (kFrame));
    auto header = body.removeFromTop (scaled (kTitleHeight)).reduced (scaled (24.0f), scaled (11.0f));
    auto tabs = body.removeFromTop (scaled (kTabHeight)).reduced (scaled (24.0f), scaled (5.0f));

    // Global strip on the right of the title band.
    scaleBox.setBounds (header.removeFromRight (scaled (76.0f)).reduced (0, scaled (2.0f)));
    header.removeFromRight (scaled (14.0f));
    bendKnob->setBounds (header.removeFromRight (scaled (54.0f)).expanded (0, scaled (8.0f)));
    masterKnob->setBounds (header.removeFromRight (scaled (54.0f)).expanded (0, scaled (8.0f)));
    header.removeFromRight (scaled (14.0f));
    dynamicsChoice->setBounds (header.removeFromRight (std::min (header.getWidth() / 3, scaled (240.0f))));
    header.removeFromLeft (scaled (230.0f)); // title
    presetBar->setBounds (header.withSizeKeepingCentre (std::min (header.getWidth() - scaled (20.0f), scaled (420.0f)), scaled (30.0f)));

    // Tab row: page buttons, evenly sized.
    const int tabWidth = std::min (scaled (150.0f), tabs.getWidth() / static_cast<int> (pageButtons.size()));
    for (auto& b : pageButtons)
        b->setBounds (tabs.removeFromLeft (tabWidth).reduced (scaled (3.0f), 0));

    // Pages.
    const auto pageArea = body.reduced (scaled (20.0f), scaled (12.0f));
    for (auto* p : pages)
        p->setBounds (pageArea);

    auto modules = mainPage.getLocalBounds();
    mainStatus->setBounds (modules.removeFromBottom (scaled (44.0f)));
    modules.removeFromBottom (scaled (10.0f));
    const int gap = scaled (14.0f);
    const int w = (modules.getWidth() - gap * (kNumSections - 1)) / kNumSections;
    for (auto& m : sectionModules)
    {
        m->setBounds (modules.removeFromLeft (w));
        modules.removeFromLeft (gap);
    }

    // Keep the size selector in step with free-form corner resizing.
    int closest = 0;
    for (size_t i = 1; i < kScales.size(); ++i)
        if (std::abs (kScales[i] - s) < std::abs (kScales[static_cast<size_t> (closest)] - s))
            closest = static_cast<int> (i);
    scaleBox.setSelectedId (closest + 1, juce::dontSendNotification);
}
