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

    private:
        bool CanSpareTheTime();
        static bool IsLosing(Player* neighbour, std::list<Creature*> const& attackers);
        static uint32 HelpersOn(Unit* target, Player* neighbour);
    };
}
