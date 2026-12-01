#pragma once
#include <juce_core/juce_core.h>
#include <initializer_list>
#include <utility>
#include <vector>

// Factory presets. Any parameter not listed falls back to its default (see createLayout()).
// Voiced darker than a raw sample (Nord-style "soft/mid" timbre), with the pad sitting under the piano.
// Pad and piano levels are comparable: padLevel -12 means the pad plays roughly 12 dB below the keys.
struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<Preset>& getPresets()
{
    static const std::vector<Preset> presets {
        // Original Grand: the dark original piano, slow pad, long reverb (the target sound).
        { "Soft Prayer Keys",
          { { "pianoLevel", 0 }, { "pianoTone", 0.27f }, { "pianoRelease", 0.7f }, { "velCurve", 1.1f },
            { "padLevel", -11 }, { "padAttack", 3.0f }, { "padRelease", 7.0f }, { "padCutoff", 1400 }, { "padReso", 0.08f },
            { "padDetune", 0.5f }, { "padMotion", 0.35f },
            { "hpf", 65 }, { "eqLow", 1.0f }, { "eqLowMid", -1.5f }, { "eqPresence", -0.5f }, { "eqAir", -2.5f },
            { "comp", 0.3f }, { "drive", 0.08f },
            { "chorusMix", 0.15f }, { "chorusRate", 0.2f },
            { "delayMix", 0.1f }, { "delayFeedback", 0.35f }, { "delayTime", 1 },
            { "revMix", 0.4f }, { "revDecay", 6.0f }, { "revSize", 0.95f }, { "revPreDelay", 55 }, { "revTone", 4000 }, { "shimmer", 0.12f },
            { "master", -1 } } },

        // Concert Grand (Steinway D), with a touch of the Clear Grand stacked under it.
        { "Grand Worship Hall",
          { { "pianoModel", 1 }, { "stackModel", 3 }, { "stackLevel", -8 },
            { "pianoLevel", 0 }, { "pianoTone", 0.48f }, { "pianoRelease", 0.7f }, { "velCurve", 0.9f },
            { "depth", 0.55f }, { "body", 3.0f }, { "width", 0.5f }, { "bloom", 0.35f }, { "hallMix", 0.42f }, { "hallDecay", 5.5f },
            { "padLevel", -12 }, { "padAttack", 1.5f }, { "padRelease", 5.0f }, { "padCutoff", 2200 }, { "padReso", 0.08f },
            { "padDetune", 0.55f }, { "padMotion", 0.25f },
            { "hpf", 30 }, { "eqLow", 1.5f }, { "eqLowMid", -0.5f }, { "eqPresence", -1.0f }, { "eqAir", -2.5f },
            { "comp", 0.35f }, { "drive", 0.06f },
            { "chorusMix", 0.06f }, { "chorusRate", 0.25f },
            { "delayMix", 0.08f }, { "delayFeedback", 0.3f }, { "delayTime", 1 },
            { "revMix", 0.2f }, { "revDecay", 2.5f }, { "revSize", 0.7f }, { "revPreDelay", 25 }, { "revTone", 4200 }, { "shimmer", 0.05f },
            { "master", -5 } } },

        // Clear Grand.
        { "Clear Grand + Warm Pad",
          { { "pianoModel", 2 },
            { "pianoLevel", 0 }, { "pianoTone", 0.35f }, { "pianoRelease", 0.5f }, { "velCurve", 0.9f },
            { "padLevel", -10 }, { "padAttack", 1.6f }, { "padRelease", 5.0f }, { "padCutoff", 1600 }, { "padReso", 0.08f },
            { "padDetune", 0.5f }, { "padMotion", 0.3f },
            { "hpf", 40 }, { "eqLow", 1.0f }, { "eqLowMid", -0.5f }, { "eqPresence", 0 }, { "eqAir", -2 },
            { "comp", 0.4f }, { "drive", 0.08f },
            { "chorusMix", 0.12f }, { "chorusRate", 0.3f },
            { "delayMix", 0.08f }, { "delayFeedback", 0.25f }, { "delayTime", 1 },
            { "revMix", 0.32f }, { "revDecay", 3.8f }, { "revSize", 0.85f }, { "revPreDelay", 35 }, { "revTone", 4500 }, { "shimmer", 0.08f },
            { "master", -2 } } },

        // Session Grand (Yamaha C3).
        { "Session Grand Ballad",
          { { "pianoModel", 3 },
            { "pianoLevel", 0 }, { "pianoTone", 0.33f }, { "pianoRelease", 0.6f }, { "velCurve", 1.0f },
            { "padLevel", -13 }, { "padAttack", 2.0f }, { "padRelease", 5.5f }, { "padCutoff", 1400 }, { "padReso", 0.05f },
            { "padDetune", 0.45f }, { "padMotion", 0.25f },
            { "hpf", 35 }, { "eqLow", 1.0f }, { "eqLowMid", 0 }, { "eqPresence", -0.5f }, { "eqAir", -2 },
            { "comp", 0.35f }, { "drive", 0.08f },
            { "chorusMix", 0.08f }, { "chorusRate", 0.25f },
            { "delayMix", 0.08f }, { "delayFeedback", 0.3f }, { "delayTime", 1 },
            { "revMix", 0.34f }, { "revDecay", 4.2f }, { "revSize", 0.88f }, { "revPreDelay", 40 }, { "revTone", 4200 }, { "shimmer", 0.06f },
            { "master", -1 } } },

        // Tine EP: the modeled Rhodes-style electric piano.
        { "Ballad EP + Pad",
          { { "pianoLevel", -60 }, { "epLevel", 0 }, { "epBell", 0.3f }, { "epBark", 0.2f }, { "epDecay", 1.3f },
            { "epTrem", 0.3f }, { "epTremRate", 2.8f }, { "velCurve", 1.05f },
            { "padLevel", -14 }, { "padAttack", 2.0f }, { "padRelease", 5.0f }, { "padCutoff", 1600 }, { "padDetune", 0.5f },
            { "hpf", 60 }, { "eqLowMid", -1.5f }, { "eqPresence", 0 }, { "eqAir", -2 },
            { "comp", 0.35f }, { "drive", 0.05f },
            { "chorusMix", 0.3f }, { "chorusRate", 0.3f },
            { "delayMix", 0.14f }, { "delayFeedback", 0.4f }, { "delayTime", 1 },
            { "revMix", 0.36f }, { "revDecay", 4.5f }, { "revSize", 0.85f }, { "revPreDelay", 35 }, { "revTone", 4500 }, { "shimmer", 0.12f },
            { "master", -1 } } },
    };
    return presets;
}
