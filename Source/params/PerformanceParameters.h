#pragma once

#include "ParameterIds.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "perf/PerformanceTypes.h"

namespace resona::params
{
inline constexpr int kNumArpBlocks = kNumSections + 1; // 0 = global, 1..4 = sections

/** "arpMode" for block 0, "vln_arpMode" etc. for blocks 1..4. */
juce::String arpParamId (int block, const char* suffix);
juce::StringArray divisionNames();
juce::StringArray arpModeNames();

void addPerformanceParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout);

struct PerformanceParameterPointers
{
    std::atomic<float>* clockSource = nullptr;
    std::atomic<float>* internalTempo = nullptr;
    std::atomic<float>* arpRouting = nullptr;
    std::array<std::array<std::atomic<float>*, 16>, kNumArpBlocks> arp {};
    std::array<std::atomic<float>*, 14> seq {};
    std::array<std::array<std::atomic<float>*, 4>, kNumSections> seqSection {};

    void attach (juce::AudioProcessorValueTreeState& state);
    void read (perf::PerformanceSettings& s) const noexcept;
};

/** Pattern bank and arpeggiator custom patterns <-> ValueTree (session and
    preset state). Only patterns that differ from their factory state are
    written. */
juce::ValueTree patternsToTree (perf::PatternBank& bank, const std::array<perf::ArpCustomPattern*, kNumArpBlocks>& custom);
void patternsFromTree (const juce::ValueTree& tree, perf::PatternBank& bank,
                       const std::array<perf::ArpCustomPattern*, kNumArpBlocks>& custom);
} // namespace resona::params
