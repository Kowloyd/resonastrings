#include "PresetManager.h"
#include "PluginProcessor.h"
#include "presets/FactoryPresets.h"

PresetManager::PresetManager (ResonaStringsProcessor& p) : processor (p) {}

int PresetManager::getNumFactoryPresets() const
{
    return static_cast<int> (resona::presets::factoryPresets().size());
}

juce::String PresetManager::getFactoryName (int index) const
{
    const auto& bank = resona::presets::factoryPresets();
    return index >= 0 && index < static_cast<int> (bank.size()) ? juce::String (bank[static_cast<size_t> (index)].name) : juce::String();
}

juce::StringArray PresetManager::getFactoryCategories() const
{
    juce::StringArray s;
    for (const auto& c : resona::presets::factoryCategories())
        s.add (c.name);
    return s;
}

juce::Array<int> PresetManager::getFactoryIndicesInCategory (const juce::String& category) const
{
    juce::Array<int> r;
    const auto& bank = resona::presets::factoryPresets();
    for (int i = 0; i < static_cast<int> (bank.size()); ++i)
        if (category == juce::String (bank[static_cast<size_t> (i)].category))
            r.add (i);
    return r;
}

void PresetManager::resetToDefaults()
{
    for (auto* p : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            ranged->setValueNotifyingHost (ranged->getDefaultValue());
    processor.resetPatternsToFactory();
}

void PresetManager::setPlain (const juce::String& id, float value)
{
    if (auto* p = processor.getValueTreeState().getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
    else
        jassertfalse; // a recipe names an ID the layout does not have
}

void PresetManager::loadInit()
{
    resetToDefaults();
    currentName = "Init";
    currentFactory = -1;
    currentUser = juce::File();
}

void PresetManager::loadFactory (int index)
{
    const auto& bank = resona::presets::factoryPresets();
    if (index < 0 || index >= static_cast<int> (bank.size()))
        return;
    resetToDefaults();
    for (const auto& v : bank[static_cast<size_t> (index)].values)
        setPlain (v.id, v.value);
    currentName = bank[static_cast<size_t> (index)].name;
    currentFactory = index;
    currentUser = juce::File();
}

juce::File PresetManager::getUserFolder() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Resona Strings").getChildFile ("User Presets");
}

juce::Array<juce::File> PresetManager::getUserPresets() const
{
    auto files = getUserFolder().findChildFiles (juce::File::findFiles, false, "*.resonapreset");
    files.sort();
    return files;
}

juce::String PresetManager::sanitise (const juce::String& name)
{
    return juce::File::createLegalFileName (name.trim()).substring (0, 64);
}

juce::String PresetManager::saveUser (const juce::String& rawName)
{
    const auto name = sanitise (rawName);
    if (name.isEmpty())
        return "Please enter a name";
    auto folder = getUserFolder();
    if (! folder.createDirectory())
        return "Cannot create " + folder.getFullPathName();
    auto file = folder.getChildFile (name + ".resonapreset");
    if (! file.existsAsFile() && getUserPresets().size() >= kMaxUserPresets)
        return "The user bank is full (" + juce::String (kMaxUserPresets) + " presets)";

    juce::ValueTree preset ("ResonaPreset");
    preset.setProperty ("name", name, nullptr);
    preset.setProperty ("presetVersion", kPresetVersion, nullptr);
    preset.setProperty ("pluginVersion", JucePlugin_VersionString, nullptr);
    juce::ValueTree parameters ("Parameters");
    for (auto* p : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            juce::ValueTree v ("P");
            v.setProperty ("id", ranged->getParameterID(), nullptr);
            v.setProperty ("value", ranged->convertFrom0to1 (ranged->getValue()), nullptr);
            parameters.appendChild (v, nullptr);
        }
    preset.appendChild (parameters, nullptr);
    preset.appendChild (processor.patternsToTree(), nullptr);
    if (auto xml = preset.createXml(); xml == nullptr || ! xml->writeTo (file))
        return "Cannot write " + file.getFullPathName();
    currentName = name;
    currentUser = file;
    currentFactory = -1;
    return {};
}

juce::String PresetManager::loadUser (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("ResonaPreset"))
        return "Not a Resona Strings preset: " + file.getFileName();
    const auto preset = juce::ValueTree::fromXml (*xml);
    resetToDefaults();
    for (const auto& v : preset.getChildWithName ("Parameters"))
        if (auto* p = processor.getValueTreeState().getParameter (v.getProperty ("id").toString()))
            p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (v.getProperty ("value"))));
    processor.patternsFromTree (preset.getChildWithName ("Patterns"));
    currentName = preset.getProperty ("name", file.getFileNameWithoutExtension()).toString();
    currentUser = file;
    currentFactory = -1;
    return {};
}

bool PresetManager::deleteUser (const juce::File& file)
{
    const bool ok = file.moveToTrash() || file.deleteFile();
    if (ok && file == currentUser)
        currentUser = juce::File();
    return ok;
}

juce::String PresetManager::renameUser (const juce::File& file, const juce::String& newName)
{
    const auto name = sanitise (newName);
    if (name.isEmpty())
        return "Please enter a name";
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr)
        return "Cannot read " + file.getFileName();
    xml->setAttribute ("name", name);
    const auto target = file.getSiblingFile (name + ".resonapreset");
    if (target.existsAsFile() && target != file)
        return "A preset with this name exists";
    if (! xml->writeTo (target))
        return "Cannot write " + target.getFullPathName();
    if (target != file)
        file.deleteFile();
    if (file == currentUser)
    {
        currentUser = target;
        currentName = name;
    }
    return {};
}

void PresetManager::next (int direction)
{
    const int factory = getNumFactoryPresets();
    const auto user = getUserPresets();
    const int total = factory + user.size();
    if (total == 0)
        return;
    int index = currentFactory >= 0 ? currentFactory : (currentUser.existsAsFile() ? factory + user.indexOf (currentUser) : -1);
    index = (index + direction + total) % total;
    if (index < factory)
        loadFactory (index);
    else
        loadUser (user[index - factory]);
}
