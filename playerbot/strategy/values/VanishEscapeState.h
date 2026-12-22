#pragma once
#include "playerbot/WorldPosition.h"

class PlayerbotAI;

namespace ai
{
    // How far a rogue's escape got. See VanishEscapeStrategy.
    struct VanishEscape
    {
        bool active = false;
        bool there = false;
        WorldPosition spot;
        uint32 started = 0, since = 0; // ms, the escape and its rest
        uint32 tries = 0;

        // Only for one alone and badly hurt: in a group or a battleground others count on it.
        static bool Allowed(PlayerbotAI* ai);
        void Begin(PlayerbotAI* ai);
        void End(PlayerbotAI* ai, std::string const& why);
    };
}
