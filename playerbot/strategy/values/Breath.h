#pragma once
#include "playerbot/WorldPosition.h"

class PlayerbotAI;

namespace ai
{
    // Where a bot under water gets its next breath, and whether it is on the way there. See BreathStrategy.
    struct Breath
    {
        enum class Phase { none, air, fight, rest }; // rest: until it is well again, at the surface

        Phase phase = Phase::none;
        uint32 since = 0;                 // ms, the phase
        uint32 movedAt = 0;
        uint32 surfacedAt = 0;            // 0: still below

        uint32 bubblesAt = 0;             // since when it breathes at a fissure

        uint32 airAt = 0;                 // when it last had air
        std::vector<WorldPosition> trail; // the way it came from there
        bool knowsAir = false;            // the trail does begin where there is air

        ObjectGuid target;                // what it brings up, and how often it tried
        uint32 rises = 0;
        ObjectGuid staysDown;             // it would not come

        void Track(Player* bot);
        // The next point to swim to, straight on from here, and how far it is to the air in all.
        bool FindAir(Player* bot, WorldPosition& next, float& distance) const;
        // A fissure with bubbles to breathe from.
        static bool NearestBubbles(Player* bot, WorldPosition& spot);
        // Finds a way up from a spot it has not swum to, and makes it the trail.
        bool Explore(Player* bot);
        // On the way there: what lies behind that point is of no more use, and would only draw the bot back in.
        void GoTo(WorldPosition const& next);
        void Begin(Phase what);
        void End() { phase = Phase::none; }

        // In deep sea a swimmer tires, and dies after a minute.
        WorldPosition shore;              // where it turned back to, if it did
        uint32 shoreSince = 0;
        WorldPosition shoreWay;           // where it was on that way, and since when
        uint32 shoreWayAt = 0;
        bool ashore = false;              // it is out of the deep sea, and on the way to land
        // Out of deep sea the nearest spot that is not, and from there the nearest land.
        static bool FindShore(Player* bot, WorldPosition& shore);
    };
}
