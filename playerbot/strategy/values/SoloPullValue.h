#pragma once
#include "playerbot/WorldPosition.h"
#include "PullRiskValue.h"

class PlayerbotAI;

namespace ai
{
    // How a bot on its own draws a mob away from its company, and how far it got. See SoloPullStrategy.
    struct SoloPull
    {
        enum class Phase { approach, shot, back, hold };

        struct Plan
        {
            std::string spell;     // the opener; empty: step into the mob's sight
            float range = 0.0f;    // from where to open
            WorldPosition fight;   // where to fall back to
            PullRisk risk;         // what is likely to come along even so
            std::string why;       // or why there is none, for fights.csv
            explicit operator bool() const { return range > 0.0f; }
        };

        ObjectGuid target;
        Plan plan;
        Phase phase = Phase::approach;
        uint32 started = 0, since = 0;   // ms, the pull and its phase
        float closest = 0.0f;            // how near the mob came while the bot waits for it
        uint32 closestAt = 0;
        uint32 tries = 0;
        int32 petState = -1;             // what the pet was told before

        ObjectGuid failed;               // not again right away
        time_t failedAt = 0;

        bool IsActive() const { return !target.IsEmpty(); }

        static bool Allowed(PlayerbotAI* ai);
        // A plan only if it makes a clear difference to walking up to the mob, which would bring what `direct` says.
        static Plan Make(PlayerbotAI* ai, Unit* target, std::list<Creature*> const& around, PullRisk const& direct);

        void Begin(PlayerbotAI* ai, Unit* target, Plan const& plan);
        void Enter(Phase next);
        void End(PlayerbotAI* ai, std::string const& why, bool success);
    };
}
