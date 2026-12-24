#pragma once

#include "Common.h"
#include "WorldPosition.h"
#include <vector>

class Player;

namespace ai
{
    // Flight points as a player has them (2026-12-23): a new character knows those of its race's capital, and learns any other
    // by talking to the flight master there. Until then bots flew anywhere for free, and level 19 druids came to Winterspring.
    class FlightPoints
    {
    public:
        struct Point
        {
            uint32 node;
            uint32 flightMaster; // Creature entry
            WorldPosition position;
            int32 level;         // Of the area
            uint16 areaFlag;
        };

        // The flight points with a flight master for this team.
        static const std::vector<Point>& ForTeam(Team team);
        static bool IsKnown(Player* bot, uint32 node);
        // The two in Nighthaven, from where druids fly for free to Rut'theran Village (Alliance) and Thunder Bluff (Horde),
        // by a line of gossip: these npcs are no flight masters by their flags.
        static bool IsForDruids(uint32 node);
        static uint32 DruidsFlightMaster(uint32 node);
        // The flight point this flight master teaches the bot, or 0 if it knows that or it is none of its side's.
        static uint32 NewFrom(Player* bot, uint32 flightMaster);
        // Flight masters within reach whose flight point the bot lacks, in no area far above its level.
        static std::vector<int32> ToDiscover(Player* bot, float range);
        // What a bot that flew without knowing the flight points may keep: its race's own, and those in places it has explored
        // on foot (areas are not explored in flight) that are at most three levels above it.
        static std::vector<Point const*> Earned(Player* bot);
    };
}
