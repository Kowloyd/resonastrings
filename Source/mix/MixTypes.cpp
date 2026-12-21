#include "MixTypes.h"

namespace resona::mix
{
StagePlacement stagePlacement (StageLayout layout, int section) noexcept
{
    // Order: violins, violas, cellos, basses.
    // {pan, width, depth, distance, early, send, spread}
    static const StagePlacement table[kNumStageLayouts][kNumSections] = {
        // Traditional symphony: violins left, violas centre-right, cellos right, basses behind the cellos.
        { { -0.55f, 1.0f, 0.15f, 0.25f, 0.40f, 0.25f, 0.70f }, { 0.05f, 0.9f, 0.35f, 0.30f, 0.40f, 0.28f, 0.55f },
          { 0.45f, 0.9f, 0.30f, 0.30f, 0.40f, 0.28f, 0.55f }, { 0.70f, 0.8f, 0.75f, 0.40f, 0.45f, 0.32f, 0.45f } },
        // Modern (American) seating: violins I/II left, violas right, cellos centre-right, basses back right.
        { { -0.45f, 1.1f, 0.20f, 0.25f, 0.35f, 0.24f, 0.75f }, { 0.55f, 0.9f, 0.30f, 0.30f, 0.35f, 0.26f, 0.55f },
          { 0.20f, 0.9f, 0.25f, 0.28f, 0.35f, 0.26f, 0.55f }, { 0.45f, 0.8f, 0.80f, 0.40f, 0.40f, 0.30f, 0.45f } },
        // Chamber ensemble: a small, close semicircle with little room.
        { { -0.40f, 0.6f, 0.05f, 0.05f, 0.55f, 0.15f, 0.35f }, { -0.10f, 0.6f, 0.10f, 0.05f, 0.55f, 0.15f, 0.30f },
          { 0.25f, 0.6f, 0.10f, 0.05f, 0.55f, 0.15f, 0.30f }, { 0.50f, 0.5f, 0.30f, 0.10f, 0.55f, 0.18f, 0.25f } },
        // Wide cinematic: everything wide, a little distant, generous room.
        { { -0.75f, 1.4f, 0.25f, 0.40f, 0.30f, 0.40f, 1.00f }, { -0.20f, 1.3f, 0.40f, 0.45f, 0.30f, 0.42f, 0.90f },
          { 0.45f, 1.3f, 0.40f, 0.45f, 0.30f, 0.42f, 0.90f }, { 0.10f, 1.2f, 0.85f, 0.55f, 0.35f, 0.45f, 0.80f } },
        // Surround layout folded to stereo: two sections front, two behind
        // the listener (farther, wider, more reflections and room).
        { { -0.60f, 1.0f, 0.10f, 0.15f, 0.35f, 0.25f, 0.70f }, { 0.60f, 1.0f, 0.10f, 0.15f, 0.35f, 0.25f, 0.60f },
          { -0.85f, 1.5f, 0.90f, 0.70f, 0.70f, 0.55f, 0.80f }, { 0.85f, 1.5f, 0.95f, 0.75f, 0.70f, 0.55f, 0.70f } },
        // Experimental: inverted seating, basses up front, violins far away.
        { { 0.70f, 0.4f, 0.95f, 0.80f, 0.20f, 0.60f, 0.30f }, { -0.70f, 1.5f, 0.60f, 0.50f, 0.70f, 0.35f, 1.00f },
          { 0.00f, 0.3f, 0.40f, 0.20f, 0.10f, 0.15f, 0.20f }, { 0.00f, 1.2f, 0.00f, 0.00f, 0.60f, 0.10f, 0.90f } },
    };
    const int l = static_cast<int> (layout) < 0 || static_cast<int> (layout) >= kNumStageLayouts ? 0 : static_cast<int> (layout);
    const int s = section < 0 || section >= kNumSections ? 0 : section;
    return table[l][s];
}

const char* stageLayoutName (StageLayout layout) noexcept
{
    static const char* names[kNumStageLayouts] = { "Traditional Symphony", "Modern Orchestra", "Chamber Ensemble",
                                                   "Wide Cinematic", "Surround Layout", "Experimental Stage" };
    const int l = static_cast<int> (layout);
    return l >= 0 && l < kNumStageLayouts ? names[l] : "Manual";
}
} // namespace resona::mix
