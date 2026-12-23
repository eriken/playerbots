#pragma once
#include "playerbot/WorldPosition.h"

class PlayerbotAI;

namespace ai
{
    // Where a bot under water gets its next breath, and whether it is on the way there. See BreathStrategy.
    struct Breath
    {
        enum class Phase { none, air, fight };

        Phase phase = Phase::none;
        uint32 since = 0;                 // ms, the phase
        uint32 movedAt = 0;
        uint32 surfacedAt = 0;            // 0: still below

        uint32 airAt = 0;                 // when it last had air
        std::vector<WorldPosition> trail; // the way it came from there

        ObjectGuid target;                // what it brings up, and how often it tried
        uint32 rises = 0;
        ObjectGuid staysDown;             // it would not come

        void Track(Player* bot);
        // The next point to swim to, straight on from here, and how far it is to the air in all.
        bool FindAir(Player* bot, WorldPosition& next, float& distance) const;
        void Begin(Phase what);
        void End() { phase = Phase::none; }
    };
}
