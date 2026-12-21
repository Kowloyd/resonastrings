#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class ResonaStringsProcessor;

/** Factory bank (generated recipes, see presets/FactoryPresets) and the user
    bank (up to 500 files in the user's application-data folder). Message
    thread only. Presets are version-safe: every parameter is reset to its
    default first, then the stored values are applied; unknown IDs are
    ignored, so presets from older and newer versions load. */
class PresetManager
{
public:
    static constexpr int kMaxUserPresets = 500;
    static constexpr int kPresetVersion = 1;

    explicit PresetManager (ResonaStringsProcessor& processor);

    int getNumFactoryPresets() const;
    void loadFactory (int index);
    juce::StringArray getFactoryCategories() const;
    juce::Array<int> getFactoryIndicesInCategory (const juce::String& category) const;
    juce::String getFactoryName (int index) const;

    juce::File getUserFolder() const;
    juce::Array<juce::File> getUserPresets() const;
    /** Saves the current state as a user preset. Returns an error or "". */
    juce::String saveUser (const juce::String& name);
    juce::String loadUser (const juce::File& file);
    bool deleteUser (const juce::File& file);
    juce::String renameUser (const juce::File& file, const juce::String& newName);
    void loadInit();

    /** Steps through factory then user presets (wrapping). */
    void next (int direction);

    juce::String getCurrentName() const { return currentName; }
    void setCurrentName (const juce::String& n) { currentName = n; }

private:
    void resetToDefaults();
    void setPlain (const juce::String& id, float value);
    static juce::String sanitise (const juce::String& name);

    ResonaStringsProcessor& processor;
    juce::String currentName { "Init" };
    int currentFactory = -1;
    juce::File currentUser;
};
