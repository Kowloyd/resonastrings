#include "PresetBar.h"
#include "engine/Articulation.h"
#include "engine/SectionDefinitions.h"
#include "params/MixParameters.h"
#include "params/ParameterLayout.h"
#include "params/PerformanceParameters.h"
#include "plugin/PresetManager.h"

namespace resona::gui
{
PresetBar::PresetBar (PresetManager& m) : presets (m)
{
    prev.onClick = [this] { presets.next (-1); timerCallback(); };
    next.onClick = [this] { presets.next (1); timerCallback(); };
    save.onClick = [this]
    {
        askName ("Save preset", presets.getCurrentName(), [this] (const juce::String& name)
        {
            message = presets.saveUser (name);
            timerCallback();
            repaint();
        });
    };
    prev.setTooltip ("Previous preset");
    next.setTooltip ("Next preset");
    save.setTooltip ("Save the current sound as a user preset");
    for (auto* b : { &prev, &next, &save })
        addAndMakeVisible (*b);
    setTooltip ("Click to browse presets");
    startTimerHz (4);
}

PresetBar::~PresetBar()
{
    stopTimer();
}

void PresetBar::timerCallback()
{
    const auto n = presets.getCurrentName();
    if (n != shown)
    {
        shown = n;
        message.clear();
        repaint();
    }
}

void PresetBar::paint (juce::Graphics& g)
{
    const auto a = nameArea.toFloat();
    g.setColour (palette::anthraciteDeep);
    g.fillRoundedRectangle (a, 4.0f);
    g.setColour (palette::hairline);
    g.drawRoundedRectangle (a.reduced (0.5f), 4.0f, 1.0f);
    g.setColour (message.isNotEmpty() ? juce::Colour (0xffd9774a) : palette::text);
    g.setFont (juce::Font (juce::FontOptions (std::max (11.0f, a.getHeight() * 0.45f))));
    g.drawFittedText (message.isNotEmpty() ? message : shown, nameArea.reduced (10, 0), juce::Justification::centred, 1);
}

void PresetBar::resized()
{
    auto b = getLocalBounds();
    const int bw = std::max (24, b.getHeight());
    prev.setBounds (b.removeFromLeft (bw).reduced (2));
    save.setBounds (b.removeFromRight (bw * 2).reduced (2));
    next.setBounds (b.removeFromRight (bw).reduced (2));
    nameArea = b.reduced (2);
}

void PresetBar::mouseDown (const juce::MouseEvent& e)
{
    if (nameArea.contains (e.getPosition()))
        showMenu();
}

void PresetBar::askName (const juce::String& title, const juce::String& initial, std::function<void (const juce::String&)> done)
{
    dialog = std::make_unique<juce::AlertWindow> (title, "Preset name", juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor ("name", initial);
    dialog->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    dialog->enterModalState (true, juce::ModalCallbackFunction::create (
        [safe = juce::Component::SafePointer<PresetBar> (this), done] (int result)
        {
            if (safe == nullptr || safe->dialog == nullptr)
                return;
            const auto text = safe->dialog->getTextEditorContents ("name");
            if (result == 1)
                done (text);
            safe->dialog.reset();
        }), false);
}

void PresetBar::showMenu()
{
    juce::PopupMenu menu;
    int id = 1;
    std::vector<std::function<void()>> actions;
    auto add = [&] (juce::PopupMenu& m, const juce::String& text, std::function<void()> f, bool ticked = false)
    {
        m.addItem (id++, text, true, ticked);
        actions.push_back (std::move (f));
    };
    for (const auto& category : presets.getFactoryCategories())
    {
        juce::PopupMenu sub;
        for (int index : presets.getFactoryIndicesInCategory (category))
        {
            const auto name = presets.getFactoryName (index);
            add (sub, name, [this, index] { presets.loadFactory (index); }, name == shown);
        }
        menu.addSubMenu (category, sub);
    }
    juce::PopupMenu user;
    const auto files = presets.getUserPresets();
    for (const auto& f : files)
        add (user, f.getFileNameWithoutExtension(), [this, f] { message = presets.loadUser (f); }, f.getFileNameWithoutExtension() == shown);
    if (files.isEmpty())
        user.addItem (-1, "(no user presets yet)", false);
    menu.addSubMenu ("User (" + juce::String (files.size()) + " / " + juce::String (PresetManager::kMaxUserPresets) + ")", user);
    menu.addSeparator();
    add (menu, "Save As...", [this] { save.triggerClick(); });
    juce::File currentFile;
    for (const auto& f : files)
        if (f.getFileNameWithoutExtension() == shown)
            currentFile = f;
    if (currentFile.existsAsFile())
    {
        add (menu, "Rename...", [this, currentFile]
        {
            askName ("Rename preset", shown, [this, currentFile] (const juce::String& n) { message = presets.renameUser (currentFile, n); timerCallback(); });
        });
        add (menu, "Delete", [this, currentFile] { presets.deleteUser (currentFile); presets.setCurrentName (shown + " (deleted)"); });
    }
    add (menu, "Init (all defaults)", [this] { presets.loadInit(); });
    add (menu, "Open User Folder", [this] { presets.getUserFolder().createDirectory(); presets.getUserFolder().startAsProcess(); });

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [safe = juce::Component::SafePointer<PresetBar> (this), actions] (int result)
                        {
                            if (safe != nullptr && result > 0 && result <= static_cast<int> (actions.size()))
                            {
                                actions[static_cast<size_t> (result - 1)]();
                                safe->timerCallback();
                                safe->repaint();
                            }
                        });
}

// --- Main page status row -----------------------------------------------------------------

MainStatus::MainStatus (juce::AudioProcessorValueTreeState& s, std::function<int (int)> art, std::function<bool (int)> arp,
                        std::function<int (int)> step)
    : state (s), articulationQuery (std::move (art)), arpQuery (std::move (arp)), stepQuery (std::move (step))
{
    startTimerHz (10);
}

MainStatus::~MainStatus()
{
    stopTimer();
}

void MainStatus::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds();
    drawPanel (g, b, "");
    auto lamp = [&g] (juce::Rectangle<float> r, const juce::String& text, bool on)
    {
        if (on)
        {
            g.setColour (palette::warmGlow.withAlpha (0.22f));
            g.fillRoundedRectangle (r.expanded (2.0f), 5.0f);
        }
        g.setColour (on ? palette::cream.interpolatedWith (palette::warmGlow, 0.35f) : palette::cream.withMultipliedBrightness (0.45f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (palette::anthraciteDeep);
        g.setFont (juce::Font (juce::FontOptions (std::max (9.0f, r.getHeight() * 0.48f), juce::Font::bold)));
        g.drawFittedText (text, r.toNearestInt(), juce::Justification::centred, 1);
    };
    const int globalsW = b.getWidth() / 5;
    auto row = b.reduced (8, 6).toFloat();
    const float h = row.getHeight();
    const float colW = (row.getWidth() - static_cast<float> (globalsW)) / kNumSections;
    for (int s = 0; s < kNumSections; ++s)
    {
        auto col = row.removeFromLeft (colW).reduced (4.0f, 0.0f);
        const int a = articulationQuery (s);
        const bool on = parameterValue (state, params::sectionParamId (s, params::id::enabled)) >= 0.5f;
        lamp (col.removeFromLeft (col.getWidth() * 0.62f).reduced (2.0f, 0.0f),
              a >= 0 && a < kNumArticulations ? juce::String (articulation::name (static_cast<Articulation> (a))).toUpperCase() : juce::String(), on);
        lamp (col.removeFromLeft (col.getWidth() * 0.5f).reduced (2.0f, 0.0f), "ARP", on && arpQuery (s));
        lamp (col.reduced (2.0f, 0.0f), "SEQ", on && stepQuery (s) >= 0);
    }
    const int mode = juce::roundToInt (parameterValue (state, params::mixid::reverbMode));
    const char* modes[3] = { "ROOM", "CHAMBER", "LUSH HALL" };
    const float grit = parameterValue (state, params::mixid::grit);
    auto glob = row.reduced (4.0f, 0.0f);
    lamp (glob.removeFromLeft (glob.getWidth() * 0.6f).reduced (2.0f, 0.0f), modes[juce::jlimit (0, 2, mode)],
          parameterValue (state, params::mixid::reverbMix) > 0.0f);
    lamp (glob.reduced (2.0f, 0.0f), "GRIT " + juce::String (juce::roundToInt (grit * 100.0f)), grit > 0.0f);
    juce::ignoreUnused (h);
}
} // namespace resona::gui
