// Phase 11: factory preset bank quality control (JUCE-free part).
// Audio checks of every preset run in the plugin build (Tools/PresetQC.cpp).

#include "TestHarness.h"
#include "presets/FactoryPresets.h"

#include <map>
#include <set>

using namespace resona::presets;
using namespace resona::test;

TEST ("Presets: 200 factory presets in the planned categories, unique names")
{
    const auto& bank = factoryPresets();
    CHECK (bank.size() == 200);
    std::map<std::string, int> counts;
    std::set<std::string> names;
    for (const auto& p : bank)
    {
        ++counts[p.category];
        names.insert (p.name);
        CHECK (! p.description.empty());
        CHECK (! p.values.empty());
    }
    for (const auto& c : factoryCategories())
    {
        if (counts[c.name] != c.count)
            std::printf ("    %s: %d presets (planned %d)\n", c.name, counts[c.name], c.count);
        CHECK (counts[c.name] == c.count);
    }
    CHECK (names.size() == bank.size());
}

TEST ("Presets: every value is a known parameter within its range")
{
    int bad = 0;
    for (const auto& p : factoryPresets())
        for (const auto& v : p.values)
        {
            float lo = 0.0f, hi = 0.0f;
            if (! parameterRange (v.id, lo, hi) || v.value < lo || v.value > hi)
            {
                if (bad++ < 10)
                    std::printf ("    %s: %s = %g\n", p.name.c_str(), v.id.c_str(), static_cast<double> (v.value));
            }
        }
    CHECK (bad == 0);
}

TEST ("Presets: no duplicates - every pair differs in at least 3 parameters")
{
    const auto& bank = factoryPresets();
    std::vector<std::map<std::string, float>> maps;
    for (const auto& p : bank)
    {
        std::map<std::string, float> m;
        for (const auto& v : p.values)
            m[v.id] = v.value;
        maps.push_back (std::move (m));
    }
    int minDiff = 1 << 30;
    std::string closest;
    for (size_t a = 0; a < maps.size(); ++a)
        for (size_t b = a + 1; b < maps.size(); ++b)
        {
            std::set<std::string> keys;
            for (const auto& [k, v] : maps[a]) keys.insert (k);
            for (const auto& [k, v] : maps[b]) keys.insert (k);
            int diff = 0;
            for (const auto& k : keys)
            {
                const auto ia = maps[a].find (k), ib = maps[b].find (k);
                if (ia == maps[a].end() || ib == maps[b].end() || std::abs (ia->second - ib->second) > 1.0e-4f)
                    ++diff;
            }
            if (diff < minDiff)
            {
                minDiff = diff;
                closest = bank[a].name + " / " + bank[b].name;
            }
        }
    std::printf ("    closest pair differs in %d parameters (%s)\n", minDiff, closest.c_str());
    CHECK (minDiff >= 3);
}
