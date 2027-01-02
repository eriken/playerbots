#pragma once
#include "TargetValue.h"

namespace ai
{
    // The creature a bot on its own takes on to help a bot nearby. One that is losing its fight is always helped, any other once
    // in a while: help with the one creature, then move on (the user, 2027-01-02). Neither says a word, and they don't
    // group up: the kill stays with the one who began it. Elites only where the helper can make the difference: well below
    // its level, or nearly beaten by one that is losing.
    class HelpTargetValue : public TargetValue
    {
    public:
        HelpTargetValue(PlayerbotAI* ai) : TargetValue(ai, "help target", 2) {}

        ObjectGuid Calculate() override;

        // It helps against this one, or is thinking about it: that somebody else hit it first is no matter then.
        static bool IsHelpingAgainst(Player* bot, Unit* target);

        static void Began(Player* bot, Unit* target);

    private:
        struct Help
        {
            ObjectGuid creature;
            time_t when = 0;
        };
        bool HelpedLately(Player* neighbour, Creature* creature) const;

        std::map<ObjectGuid, Help> helped; // by neighbour
        ObjectGuid helpingAgainst; // kept through the fight, also once the neighbour does better

        bool CanSpareTheTime();
        static bool IsLosing(Player* neighbour, std::list<Creature*> const& attackers);
        uint32 HelpersOn(Unit* target, Player* neighbour);
    };
}
