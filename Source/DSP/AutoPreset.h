#pragma once

#include <array>

namespace apex::dsp
{

struct MasteringPreset
{
    const char* name;
    const char* subtitle;
    const char* description;
    float targetLufs;
    float ceilingDbTp;
    float recommendedReleaseMs;
    bool isCustom;
};

inline constexpr std::array<MasteringPreset, 13> kMasteringPresets {{
    {
        "Spotify",
        "-14.0 LUFS  |  -1.0 dBTP",
        "Spotify normaliza a -14 LUFS: si tu master es más fuerte, lo baja; si es más suave, lo sube solo hasta donde el pico lo permite. Recomienda -1 dBTP (o -2 dBTP si supera -14 LUFS).",
        -14.0f, -1.0f, 120.0f, false
    },
    {
        "Spotify (modo Alto)",
        "-11.0 LUFS  |  -2.0 dBTP",
        "Algunos oyentes eligen el modo 'Alto' (-11 LUFS). Spotify pide entonces -2 dBTP para evitar distorsión al codificar. Ojo: exige más limitación.",
        -11.0f, -2.0f, 90.0f, false
    },
    {
        "YouTube",
        "-14.0 LUFS  |  -1.0 dBTP",
        "YouTube baja los videos que superan unos -14 LUFS, pero no sube los que están por debajo. Un master más fuerte no se oirá más fuerte, solo más comprimido.",
        -14.0f, -1.0f, 110.0f, false
    },
    {
        "Apple Music",
        "-16.0 LUFS  |  -1.0 dBTP",
        "Apple Music usa Sound Check a -16 LUFS. Un master a -14 LUFS se bajará unos 2 dB; respetar -1 dBTP evita picos tras codificar a AAC.",
        -16.0f, -1.0f, 120.0f, false
    },
    {
        "Amazon Music",
        "-14.0 LUFS  |  -2.0 dBTP",
        "Amazon Music normaliza alrededor de -14 LUFS. Algunas guías piden -2 dBTP para mayor margen en codificación.",
        -14.0f, -2.0f, 110.0f, false
    },
    {
        "Tidal",
        "-14.0 LUFS  |  -1.0 dBTP",
        "Tidal normaliza a unos -14 LUFS y respeta mucho la dinámica natural de la mezcla.",
        -14.0f, -1.0f, 130.0f, false
    },
    {
        "Deezer",
        "-15.0 LUFS  |  -1.0 dBTP",
        "Deezer normaliza alrededor de -15 LUFS con techo seguro de -1 dBTP.",
        -15.0f, -1.0f, 120.0f, false
    },
    {
        "SoundCloud",
        "-14.0 LUFS  |  -1.0 dBTP",
        "SoundCloud se suele trabajar a -14 LUFS / -1 dBTP como referencia general para streaming musical.",
        -14.0f, -1.0f, 110.0f, false
    },
    {
        "Podcast (Apple Podcasts)",
        "-16.0 LUFS  |  -1.0 dBTP",
        "Para voz hablada se recomienda -16 LUFS (±1) y -1 dBTP. Suena natural, inteligible y menos fatigante que la música.",
        -16.0f, -1.0f, 150.0f, false
    },
    {
        "Netflix (aproximación)",
        "-27.0 LUFS  |  -2.0 dBTP",
        "Netflix pide -27 LKFS medidos SOLO en el diálogo (dialog-gated) y -2 dBTP. Este plugin mide el programa completo: es una aproximación didáctica.",
        -27.0f, -2.0f, 180.0f, false
    },
    {
        "TV Europa (EBU R128)",
        "-23.0 LUFS  |  -1.0 dBTP",
        "Norma europea de televisión: -23 LUFS (±0,5) sobre todo el programa y -1 dBTP de pico real máximo.",
        -23.0f, -1.0f, 160.0f, false
    },
    {
        "TV EE. UU. (ATSC A/85)",
        "-24.0 LUFS  |  -2.0 dBTP",
        "Norma de televisión de EE. UU.: -24 LKFS y -2 dBTP para broadcast.",
        -24.0f, -2.0f, 160.0f, false
    },
    {
        "Personalizado",
        "Objetivo y techo manuales",
        "Elige tú el objetivo de sonoridad (LUFS) y el techo de pico real (dBTP) con los controles de abajo.",
        -14.0f, -1.0f, 120.0f, true
    }
}};

} // namespace apex::dsp
