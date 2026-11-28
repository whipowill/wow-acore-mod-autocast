// Generated 2026-11-27 from a NoShift-style druid addon (its SPELLS table, the LoseControl list):
//   SNARE_AURAS = every "Snare" and "Root" entry (shifting form removes these), CC_AURAS = every "CC" entry (stuns, fears, polymorphs ...: do NOT shift while one is on you).
// Entries left out of that addon's list (Judgement of Justice, Mind Flay: shifting does not remove them) are not here.
#pragma once
#include "Define.h"

namespace AutoCast
{
    inline constexpr uint32 SNARE_AURAS[] = {
        45524, 55666, 58617, 50436, 339, 19675, 58179, 61391, 19306, 19185,
        35101, 5116, 13810, 61394, 2974, 54644, 50245, 50271, 54706, 4167,
        33395, 122, 11071, 55080, 11113, 6136, 120, 116, 47610, 31589,
        31125, 3409, 26679, 64695, 63685, 3600, 8056, 8034, 18118, 18223,
        58373, 23694, 1715, 12323, 63757, 39965, 55536, 13099, 15609, 29703
    };

    inline constexpr uint32 CC_AURAS[] = {
        47481, 51209, 5211, 33786, 2637, 22570, 9005, 60210, 3355, 24394,
        1513, 19503, 19386, 50519, 50518, 44572, 31661, 12355, 118, 853,
        2812, 20066, 20170, 10326, 605, 64044, 8122, 9484, 2094, 1833,
        1776, 408, 6770, 39796, 51514, 710, 6789, 5782, 5484, 6358,
        30283, 7922, 12809, 20253, 5246, 12798, 46968, 30217, 67769, 30216,
        20549
    };

    template <size_t N>
    inline bool HasAnyAura(Unit const* u, uint32 const (&ids)[N])
    {
        for (uint32 id : ids)
            if (u->HasAura(id))
                return true;
        return false;
    }
}
