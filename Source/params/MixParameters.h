#pragma once

#include "ParameterIds.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "mix/MixTypes.h"
#include "mix/Reverb.h"

namespace resona::params
{
void addMixParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout);

struct MixParameterPointers
{
    std::array<std::array<std::atomic<float>*, 21>, kNumSections> strip {};
    std::array<std::atomic<float>*, kNumSections> pan {};
    std::array<std::atomic<float>*, 22> master {};
    std::array<std::atomic<float>*, 14> reverb {};
    std::atomic<float>* convLevel = nullptr;

    void attach (juce::AudioProcessorValueTreeState& state);
    void readStrip (int section, mix::StripSettings& s) const noexcept;
    void readMaster (mix::MasterSettings& m) const noexcept;
    void readReverb (mix::ReverbSettings& r) const noexcept;
};
} // namespace resona::params
