#pragma once

#include "WorldPosition.h"

class Player;

namespace ai
{
    // The most a creature may be above a bot on its own that starts the fight. Of the fights alone from level 10 in fights.csv,
    // 13% were lost at two levels above, 25% at three and 47% at four (2026-12-24, 104,000 fights of all levels).
    constexpr int MAX_LEVELS_ABOVE_ALONE = 2;

    // How dangerous the ground is for a traveller of some level: by the creatures that attack its side on sight.
    namespace TripDanger
    {
        // The creatures a spawn point can bring. One in eight on the two continents has several to choose from, and no entry of its
        // own: most camps, whose creatures no reader of the spawns saw before 2026-12-25.
        std::vector<CreatureInfo const*> SpawnsOf(CreatureDataPair const& spawn);
        // The same for the objects, by entry: ore, herbs and what quests want picked up often share their places.
        std::vector<uint32> SpawnsOf(GameObjectDataPair const& spawn);

        // The mean level of those creatures in the square of 100 yards around a place, 0 where there are none. A camp counts as
        // two levels higher, a big one as four. Elites near by and at that height count as ten more, one by itself as five.
        // The highest of the other side's people within 80 yards counts for itself.
        uint8 HostileLevel(uint32 map, float x, float y, float z, bool alliance);

        // How many times as far a yard counts among creatures of that level: 1 up to three levels above the traveller, 6 at most.
        float Factor(float hostileLevel, uint32 level);

        // The yards the danger adds to a walk along these points.
        float ExtraYards(const std::vector<WorldPosition>& path, bool alliance, uint32 level);

        // The same for the way this bot would really take, by the roads, boats and flights it can use. A straight line between
        // two continents says nothing about the jungle behind the harbour.
        float ExtraYardsToGo(Player* bot, const WorldPosition& to);

        // The level from which a place is fit for a bot: three below the creatures around, or below the one that killed it there, if
        // one as strong as that stays around. The Son of Arugal walks all of Silverpine, and a duel or a guard on patrol can kill
        // anywhere: 116 bots kept away from 202 places fit for them, for one that had only come by (2026-12-28).
        uint32 FitFrom(uint32 map, float x, float y, float z, bool alliance, uint32 killerLevel = 0);

        // Above this a trip is not worth it: 1,000 yards among creatures five levels above the bot, or 200 where they are 13 above.
        constexpr float TOO_MUCH = 1000.0f;
    }
}
