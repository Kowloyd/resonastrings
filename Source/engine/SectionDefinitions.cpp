#include "SectionDefinitions.h"

namespace resona
{
namespace
{
    // Body modes are approximate, publicly documented resonance regions of each
    // instrument family (air "A0" mode, main corpus modes "B1-/B1+", and the
    // bridge hill around 2-3 kHz for violin, scaled down for larger bodies).
    // They are a starting point for voicing, not measurements of any instrument.
    //
    // Bow position and BowResponse values come from an automated search over
    // every section x register x dynamic at 44.1, 48 and 96 kHz, scoring
    // Helmholtz stability, tuning and pp->ff brightening (docs/PROGRESS.md).
    const std::array<SectionDefinition, kNumSections> definitions {{
        { SectionId::Violins, "Violins", "vln", 55, 100, -0.50f, 0.15f, 0.12f, 1.0f, { 0.45f, 0.45f, 0.08f }, 24, 14, 128,
          {{ { 275.0f, 9.0f, -2.0f }, { 460.0f, 12.0f, 0.0f }, { 540.0f, 12.0f, 0.0f },
             { 1100.0f, 6.0f, -4.0f }, { 2500.0f, 3.0f, 1.0f }, { 4200.0f, 4.0f, -6.0f } }} },

        { SectionId::Violas, "Violas", "vla", 48, 88, 0.15f, 0.18f, 0.12f, 1.2f, { 0.45f, 0.35f, 0.08f }, 12, 10, 96,
          {{ { 230.0f, 9.0f, -1.0f }, { 380.0f, 11.0f, 0.0f }, { 450.0f, 11.0f, -1.0f },
             { 900.0f, 6.0f, -4.0f }, { 2000.0f, 3.0f, 0.0f }, { 3600.0f, 4.0f, -7.0f } }} },

        { SectionId::Cellos, "Cellos", "vlc", 36, 81, 0.40f, 0.25f, 0.12f, 1.6f, { 0.45f, 0.25f, 0.16f }, 12, 8, 96,
          {{ { 105.0f, 8.0f, 0.0f }, { 175.0f, 10.0f, 0.0f }, { 220.0f, 10.0f, -1.0f },
             { 500.0f, 5.0f, -3.0f }, { 1200.0f, 3.0f, -1.0f }, { 2600.0f, 4.0f, -8.0f } }} },

        { SectionId::Basses, "Double Basses", "cb", 28, 67, 0.60f, 0.35f, 0.12f, 2.0f, { 0.55f, 0.20f, 0.00f }, 8, 6, 64,
          {{ { 60.0f, 7.0f, 0.0f }, { 98.0f, 9.0f, 0.0f }, { 130.0f, 9.0f, -1.0f },
             { 300.0f, 5.0f, -3.0f }, { 750.0f, 3.0f, -3.0f }, { 1800.0f, 4.0f, -10.0f } }} },
    }};
}

const SectionDefinition& getSectionDefinition (SectionId id) noexcept
{
    return definitions[static_cast<size_t> (id)];
}

const SectionDefinition& getSectionDefinition (int index) noexcept
{
    return definitions[static_cast<size_t> (index < 0 ? 0 : (index >= kNumSections ? kNumSections - 1 : index))];
}
} // namespace resona
