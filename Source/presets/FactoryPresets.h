#pragma once

#include <string>
#include <vector>

namespace resona::presets
{
/** One parameter value of a preset (plain, un-normalised value; choices and
    switches are their index / 0-1). */
struct ParamValue
{
    std::string id;
    float value;
};

/** A factory preset: deviations from the parameter defaults. Applying one
    resets every parameter to its default first, then sets these values;
    the sequencer patterns and custom arpeggiator patterns are reset to their
    factory state. */
struct FactoryPreset
{
    std::string name, category, description;
    std::vector<ParamValue> values;
};

/** The factory bank, generated from recipes: each category combines a set
    of ensemble *styles* (sections, sizes, stage, room, tone) with a set of
    performance *programs* (articulations, envelopes, vibrato, legato,
    arpeggiator, sequencer, conductor). Every preset is a distinct
    style x program combination; see docs/PRESETS.md for the plan and the
    quality checks. */
const std::vector<FactoryPreset>& factoryPresets();

/** Category names in bank order with their target counts. */
struct Category { const char* name; int count; };
const std::vector<Category>& factoryCategories();

/** Plausible range of a parameter ID used by the recipes (for QC);
    false if the ID is unknown to the generator. */
bool parameterRange (const std::string& id, float& lo, float& hi);
} // namespace resona::presets
