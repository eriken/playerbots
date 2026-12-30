#pragma once

#include "Common.h"
#include "WorldPosition.h"
#include <vector>

class Unit;

namespace ai
{
    // Doors that need a key, in the open and inside dungeons. The move maps know no doors: bots walked through the locked gates of the
    // Stonewrought Pass, as the shortest way to Kargath, and a level 38 died in the Searing Gorge three times (2026-12-30).
    // A bot needs what a player does: the key, or the skill to pick the lock, its own or that of one in its group.
    namespace LockedDoors
    {
        // The doors on this path, by spawn. Those that open by an event or a boss, and that no key fits, are not among them.
        std::vector<uint32> On(const std::vector<WorldPosition>& path);
        bool CanPass(Unit* unit, const std::vector<uint32>& doors);
        inline bool CanPass(Unit* unit, const std::vector<WorldPosition>& path) { return CanPass(unit, On(path)); }
    }
}
