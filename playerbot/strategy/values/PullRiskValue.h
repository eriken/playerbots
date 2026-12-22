#pragma once
#include "playerbot/strategy/Value.h"

namespace ai
{
    // How many other creatures would come along if the bot attacked one, by the rules of the core: who has it in aggro range
    // on the way to the fight or during it, who answers the target's call for help, and who wanders or patrols close by.
    struct PullRisk
    {
        float expected = 0.0f; // extra creatures, on average
        float one = 0.0f;      // chance of at least one
        float many = 0.0f;     // chance of more than one

        static std::list<Creature*> Around(Player* bot, float radius);
        static PullRisk Assess(PlayerbotAI* ai, Unit* target, std::list<Creature*> const& around);
        static PullRisk Assess(PlayerbotAI* ai, Unit* target);
    };

    // What a fight was expected to bring and what came, for fights.csv.
    struct FightWatch
    {
        time_t start = 0;
        ObjectGuid target;
        std::string name;
        uint32 level = 0;
        PullRisk risk;
        std::set<ObjectGuid> seen;

        void Begin(PlayerbotAI* ai, Unit* target);
        void Update(PlayerbotAI* ai);
    };

    // For debugging: the risk of attacking the current grind target.
    class PullRiskValue : public CalculatedValue<std::string>
    {
    public:
        PullRiskValue(PlayerbotAI* ai) : CalculatedValue<std::string>(ai, "pull risk", 2) {}
        std::string Calculate() override;
        std::string Format() override { return Calculate(); }
    };
}
