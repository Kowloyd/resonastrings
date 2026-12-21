#pragma once

#include <juce_core/juce_core.h>

namespace resona
{
/** MIDI Learn and user CC mapping, implemented by the processor and used by
    the GUI (right-click on a control). Any parameter can be assigned to any
    CC number (channel-independent); the mapping is saved with the session. */
class MidiLearnHost
{
public:
    virtual ~MidiLearnHost() = default;

    /** The next CC that arrives is assigned to this parameter. */
    virtual void armMidiLearn (const juce::String& parameterId) = 0;
    virtual void cancelMidiLearn() = 0;
    virtual void clearMidiMapping (const juce::String& parameterId) = 0;
    /** CC number mapped to the parameter, or -1. */
    virtual int getMappedController (const juce::String& parameterId) const = 0;
    virtual bool isLearning (const juce::String& parameterId) const = 0;
};
} // namespace resona
