#pragma once
#include "TargetValue.h"

namespace ai
{
    // The creature a bot on its own takes on to help a bot nearby that is losing its fight. Neither says a word, and they don't
    // group up: the kill stays with the one who began it.
    class HelpTargetValue : public TargetValue
    {
    public:
        HelpTargetValue(PlayerbotAI* ai) : TargetValue(ai, "help target", 2) {}

        ObjectGuid Calculate() override;

        // It helps against this one, or is thinking about it: that somebody else hit it first is no matter then.
        static bool IsHelpingAgainst(Player* bot, Unit* target);

    private:
        ObjectGuid helpingAgainst; // kept through the fight, also once the neighbour does better

        bool CanSpareTheTime();
        static bool IsLosing(Player* neighbour, std::list<Creature*> const& attackers);
        static uint32 HelpersOn(Unit* target, Player* neighbour);
    };
}
