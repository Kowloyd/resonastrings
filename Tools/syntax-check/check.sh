#!/usr/bin/env bash
# Type-checks the plugin sources without JUCE, against juce_stub.h (a
# declaration-only subset of the JUCE 8 API used by Resona Strings).
# Catches errors in our own code (names, types, includes, overrides); it
# cannot prove the real JUCE build succeeds. Usage: Tools/syntax-check/check.sh
cd "$(dirname "$0")/../.."
CXX=${CXX:-clang++}
fail=0
for f in Source/plugin/*.cpp Source/gui/*.cpp Source/params/*.cpp Tools/PresetQC.cpp; do
    if ! out=$($CXX -std=c++20 -fsyntax-only -ITools/syntax-check -ISource \
               -DJucePlugin_Name='"Resona Strings"' -DJucePlugin_VersionString='"0.1.0"' "$f" 2>&1); then
        echo "== $f"; echo "$out" | grep -E "error" | head -10; fail=1
    fi
done
[[ $fail -eq 0 ]] && echo "All plugin sources type-check against the JUCE stub."
exit $fail
