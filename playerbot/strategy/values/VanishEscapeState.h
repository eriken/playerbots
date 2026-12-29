#pragma once
#include "playerbot/WorldPosition.h"

class PlayerbotAI;

namespace ai
{
    // How far a rogue's escape got, or a hunter's by Feign Death. See VanishEscapeStrategy.
    struct VanishEscape
    {
        bool active = false;
        bool there = false;
        bool down = false; // a hunter that still plays dead
        WorldPosition spot;
        uint32 started = 0, since = 0; // ms, the escape and its rest
        uint32 tries = 0;
        int32 petState = -1; // how the pet reacted before it was called back

        // Only for one alone and badly hurt: in a group or a battleground others count on it.
        static bool Alone(PlayerbotAI* ai);
        static bool Allowed(PlayerbotAI* ai);
        // A fight a lone hunter may have to get out of: then it does not spend Feign Death on a trap.
        static bool MayNeedFeign(PlayerbotAI* ai);
        void Begin(PlayerbotAI* ai, bool feign = false);
        void End(PlayerbotAI* ai, std::string const& why);
    };
}
