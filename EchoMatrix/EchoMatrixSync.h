#pragma once

/*
    Shared tempo-sync helpers for the EchoMatrix wrapper and editor.

    The DSP keeps its delay-time parameters in milliseconds. Sync is a wrapper
    feature: the processor caches the host BPM and writes the computed delay
    time into the existing DT parameters. This header stays JUCE-free so it can
    be included by the generated processor before the custom editor header.
*/

#include <algorithm>
#include <cmath>

namespace EchoMatrixSync
{
    // Keep these lists append-only: presets and templates store the index.
    constexpr int numDivisions = 14;
    constexpr int defaultDivision = 8;   // 1/4 note

    struct State
    {
        bool enabled = false;
        int division = defaultDivision;
    };

    inline const char* divisionName (int index)
    {
        static const char* names[] = {
            "1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/4T",
            "1/8D", "1/4", "1/2T", "1/4D", "1/2", "1/2D", "1 bar (4/4)"
        };

        return names[std::max (0, std::min (numDivisions - 1, index))];
    }

    inline double divisionBeats (int index)
    {
        static const double beats[] = {
            0.125,          // 1/32
            1.0 / 6.0,      // 1/16 triplet
            0.25,           // 1/16
            1.0 / 3.0,      // 1/8 triplet
            0.375,          // 1/16 dotted
            0.5,            // 1/8
            2.0 / 3.0,      // 1/4 triplet
            0.75,           // 1/8 dotted
            1.0,            // 1/4
            4.0 / 3.0,      // 1/2 triplet
            1.5,            // 1/4 dotted
            2.0,            // 1/2
            3.0,            // 1/2 dotted
            4.0             // 1 bar in 4/4
        };

        return beats[std::max (0, std::min (numDivisions - 1, index))];
    }

    inline double rawDivisionMs (int index, double bpm)
    {
        const double beatMs = 60000.0 / std::max (20.0, bpm);
        return beatMs * divisionBeats (index);
    }

    inline double divisionMs (int index, double bpm)
    {
        return std::min (2000.0, std::max (0.1, rawDivisionMs (index, bpm)));
    }

    inline bool isClamped (int index, double bpm)
    {
        const double raw = rawDivisionMs (index, bpm);
        return raw < 0.1 || raw > 2000.0;
    }

    /** Encodes the state as the float written into the host state stream. */
    inline float encodeState (const State& state)
    {
        return state.enabled ? (float) (state.division + 1) : 0.0f;
    }

    inline State decodeState (float value)
    {
        const int encoded = (int) std::lround (value);

        if (encoded <= 0)
            return {};

        State state;
        state.enabled = true;
        state.division = std::max (0, std::min (numDivisions - 1, encoded - 1));
        return state;
    }
}
