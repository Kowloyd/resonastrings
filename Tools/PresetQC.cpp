// Offline audio check of every factory preset through the real processor.
// Built only with -DRESONA_BUILD_PRESET_QC=ON (part of the plugin build).
// For each preset: load it, play a C-major chord across the sections for
// 2 s, release, render 4 s more. Fails a preset that produces non-finite
// samples, peaks above 0 dBFS, stays silent, or still sounds 4 s after the
// release (beyond the reverb / delay tail, measured at -70 dBFS).

#include <juce_audio_processors/juce_audio_processors.h>
#include "plugin/PluginProcessor.h"
#include "presets/FactoryPresets.h"

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    ResonaStringsProcessor processor;
    constexpr double sr = 48000.0;
    constexpr int block = 256;
    processor.setPlayConfigDetails (0, 2, sr, block);
    processor.prepareToPlay (sr, block);

    const auto& bank = resona::presets::factoryPresets();
    int failures = 0;
    juce::AudioBuffer<float> buffer (2, block);
    for (int i = 0; i < static_cast<int> (bank.size()); ++i)
    {
        processor.getPresetManager().loadFactory (i);
        processor.prepareToPlay (sr, block); // apply and clear state
        float peak = 0.0f, tail = 0.0f;
        bool finite = true;
        double energy = 0.0;
        for (int b = 0; b < static_cast<int> (6.0 * sr / block); ++b)
        {
            juce::MidiBuffer midi;
            if (b == 2)
                for (int n : { 36, 48, 55, 60, 64, 67, 72, 76 })
                    midi.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0);
            if (b == static_cast<int> (2.0 * sr / block))
                for (int n : { 36, 48, 55, 60, 64, 67, 72, 76 })
                    midi.addEvent (juce::MidiMessage::noteOff (1, n), 0);
            buffer.clear();
            processor.processBlock (buffer, midi);
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < block; ++k)
                {
                    const float x = buffer.getSample (c, k);
                    finite = finite && std::isfinite (x);
                    peak = std::max (peak, std::abs (x));
                    energy += x * x;
                    if (b > static_cast<int> (5.8 * sr / block))
                        tail = std::max (tail, std::abs (x));
                }
        }
        const bool silent = energy < 1.0e-3;
        const bool hanging = tail > std::pow (10.0f, -70.0f / 20.0f) * 50.0f && tail > 0.01f;
        const bool ok = finite && peak <= 1.0f && ! silent && ! hanging;
        std::printf ("%-55s %s  peak %6.1f dBFS  tail %6.1f dBFS\n", bank[static_cast<size_t> (i)].name.c_str(), ok ? "ok  " : "FAIL",
                     20.0 * std::log10 (peak + 1e-9), 20.0 * std::log10 (tail + 1e-9));
        failures += ok ? 0 : 1;
    }
    std::printf ("\n%d presets, %d failed\n", static_cast<int> (bank.size()), failures);
    return failures == 0 ? 0 : 1;
}
