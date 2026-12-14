#pragma once

#include <array>

namespace apex::dsp
{

struct MasteringPreset
{
    const char* name;
    const char* subtitle;
    float targetLufs;
    float ceilingDbTp;
    float recommendedReleaseMs;
};

inline constexpr std::array<MasteringPreset, 4> kMasteringPresets {{
    { "YouTube",     "-14.0 LUFS  |  -1.0 dBTP", -14.0f, -1.0f, 100.0f },
    { "Spotify",     "-14.0 LUFS  |  -1.0 dBTP", -14.0f, -1.0f,  90.0f },
    { "Netflix",     "-27.0 LUFS  |  -2.0 dBTP", -27.0f, -2.0f, 180.0f },
    { "Apple Music", "-16.0 LUFS  |  -1.0 dBTP", -16.0f, -1.0f, 110.0f }
}};

} // namespace apex::dsp
