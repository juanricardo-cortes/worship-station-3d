#pragma once
#include "../Packs.h"

namespace orch
{
// Factory presets. Anything not listed falls back to its default (see createLayout()).
// Generic names only.
struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<Preset>& getPresets()
{
    static const std::vector<Preset> presets {
        // Strings and trumpets together, horns warm underneath: one big worship orchestra. Held chords swell in
        // quickly enough to play (mod wheel = more swell), violins doubled an octave up, celli + trombones an octave
        // down. Left hand: celli, basses, trombones, tuba and a soft timpani. No cymbal crashes. Big warm hall.
        { "Worship Orchestra",
          { { "artic", 1 }, { "susAttack", 0.14f }, { "release", 1.1f }, { "velSens", 0.5f },
            { "strings", 0 }, { "brass", -1.0f }, { "lowEnd", -3 }, { "timpani", -12 }, { "hits", -60 },
            { "octUp", 0.4f }, { "octDown", 0.75f }, { "split", 53 }, { "accent", 128 }, { "ensemble", 0.85f },
            { "hpf", 35 }, { "eqLow", 1.0f }, { "eqLowMid", -1.5f }, { "eqPresence", 0.5f }, { "eqAir", 1.0f },
            { "comp", 0.4f }, { "drive", 0.08f },
            { "revMix", 0.34f }, { "revDecay", 3.8f }, { "revSize", 0.9f }, { "revPreDelay", 25 }, { "revTone", 5500 },
            { "master", -1 } } },
    };
    return presets;
}
} // namespace orch
