#pragma once

#include "PluginProcessor.h"
#include "gui/ResonaLookAndFeel.h"
#include "gui/SectionPanel.h"
#include "gui/PerformancePage.h"
#include "gui/ArticulationPage.h"
#include "gui/AdsrPage.h"
#include "gui/ArpPage.h"
#include "gui/SequencerPage.h"
#include "gui/ConductorPage.h"
#include "gui/StagePage.h"
#include "gui/MixerPage.h"
#include "gui/ReverbPage.h"
#include "gui/PresetBar.h"
#include "gui/PhysicalPage.h"
#include "gui/EnsemblePage.h"

/** Editor: wooden frame, anthracite body, a title band with the global
    controls, a tab row with backlit page buttons, and the pages implemented
    so far. Every control is bound to a real engine parameter; pages for
    later phases (Stage, Mixer, Reverb) are added as their engines arrive. */
class ResonaStringsEditor final : public juce::AudioProcessorEditor
{
public:
    static constexpr int kBaseWidth = 1280;
    static constexpr int kBaseHeight = 780;

    explicit ResonaStringsEditor (ResonaStringsProcessor&);
    ~ResonaStringsEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void applyScale (float scale);
    void showPage (int index);

    ResonaStringsProcessor& resonaProcessor;
    resona::gui::ResonaLookAndFeel lookAndFeel;
    resona::gui::WoodFrame woodFrame;
    juce::TooltipWindow tooltips { this, 700 };

    // Pages (index order = tab order).
    juce::Component mainPage;
    std::array<std::unique_ptr<resona::gui::SectionModule>, resona::kNumSections> sectionModules;
    std::unique_ptr<resona::gui::PerformancePage> performancePage;
    std::unique_ptr<resona::gui::ArticulationPage> articulationPage;
    std::unique_ptr<resona::gui::AdsrPage> adsrPage;
    std::unique_ptr<resona::gui::ArpPage> arpPage;
    std::unique_ptr<resona::gui::SequencerPage> sequencerPage;
    std::unique_ptr<resona::gui::ConductorPage> conductorPage;
    std::unique_ptr<resona::gui::StagePage> stagePage;
    std::unique_ptr<resona::gui::MixerPage> mixerPage;
    std::unique_ptr<resona::gui::ReverbPage> reverbPage;
    std::unique_ptr<resona::gui::PhysicalPage> physicalPage;
    std::unique_ptr<resona::gui::EnsemblePage> ensemblePage;
    std::vector<juce::Component*> pages;
    std::vector<std::unique_ptr<juce::ToggleButton>> pageButtons;
    int currentPage = 0;

    // Global strip
    std::unique_ptr<resona::gui::ParameterKnob> masterKnob, bendKnob;
    std::unique_ptr<resona::gui::ParameterChoice> dynamicsChoice;
    juce::ComboBox scaleBox;
    std::unique_ptr<resona::gui::PresetBar> presetBar;
    std::unique_ptr<resona::gui::MainStatus> mainStatus;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ResonaStringsEditor)
};
