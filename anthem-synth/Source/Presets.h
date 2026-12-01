#pragma once
#include <juce_core/juce_core.h>
#include <utility>
#include <vector>

// Factory presets. Any parameter not listed falls back to its default (see createLayout()).
// "bpm" and "master" are never touched by presets.
// Names are generic on purpose: no band, song or church names.
//
// Choice indices:
//   oscAWave 0 Supersaw 1 Saw 2 Square 3 Triangle     oscBWave 0 Saw 1 Square 2 Triangle 3 Sine
//   voiceMode 0 Poly 1 Mono 2 Legato
//   motion 0 Off 1 Pump 1/4 2 Pump 1/8 3 Gate 1/8 4 Gate 1/16 5 Trance Gate
//   arpMode 0 Off 1 Up 2 Down 3 Up/Down 4 Random 5 Chord     arpRate 0 1/4 1 1/8 2 1/8 dot 3 1/16 4 1/32
//   delayTime 0 1/4 1 1/8 dot 2 1/8 3 1/4 dot 4 1/2 5 1/16
struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<Preset>& getPresets()
{
    static const std::vector<Preset> presets {
        // Epic trance supersaw: sound starts the instant the key goes down (no attack, no pump, no filter sweep-in).
        // Fat 7-saw stack + saw an octave up + sub, bright and wide. Works for chords and lead lines.
        { "Instant Trance Saw",
          { { "level", -3 }, { "oscAWave", 0 }, { "detune", 0.42f }, { "oscALevel", 0.85f },
            { "oscBWave", 0 }, { "oscBOct", 1 }, { "oscBFine", 7 }, { "oscBLevel", 0.35f }, { "subLevel", 0.2f }, { "width", 1.0f },
            { "cutoff", 7500 }, { "reso", 0.12f }, { "fltEnv", 0.12f }, { "keyTrack", 0.4f }, { "fltVel", 0.15f }, { "fltDrive", 0.3f },
            { "fAtk", 0.0005f }, { "fDec", 0.8f }, { "fSus", 0.85f }, { "fRel", 0.4f },
            { "aAtk", 0.0005f }, { "aDec", 0.4f }, { "aSus", 1.0f }, { "aRel", 0.35f }, { "velSens", 0.15f },
            { "motion", 0 }, { "arpMode", 0 }, { "voiceMode", 0 },
            { "lowCut", 120 }, { "bright", 2.5f },
            { "chorusMix", 0.2f },
            { "delayMix", 0.18f }, { "delayFeedback", 0.35f }, { "delayTime", 1 },
            { "revMix", 0.28f }, { "revDecay", 3.0f }, { "revSize", 0.85f }, { "revTone", 9500 }, { "shimmer", 0.0f } } },
    };
    return presets;
}
