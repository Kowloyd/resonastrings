#pragma once

#include "ParameterIds.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "engine/Conductor.h"
#include "perf/PerformanceTypes.h"

namespace resona::params
{
void addConductorParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout);

struct ConductorParameterPointers
{
    std::array<std::atomic<float>*, 11> global {};
    std::array<std::atomic<float>*, kNumSections> balance {}, timing {};

    void attach (juce::AudioProcessorValueTreeState& state);
    void read (ConductorSettings& c, perf::PerformanceSettings& p) const noexcept;
};
} // namespace resona::params
