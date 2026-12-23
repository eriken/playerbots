#pragma once
#include "playerbot/strategy/Value.h"
#include "playerbot/WorldPosition.h"

namespace ai
{
    // How many other creatures would come along if the bot attacked one, by the rules of the core: who has it in aggro range
    // on the way to the fight or during it, who answers the target's call for help, and who wanders or patrols close by.
    struct PullRisk
    {
        float expected = 0.0f; // extra creatures, on average
        float one = 0.0f;      // chance of at least one
        float many = 0.0f;     // chance of more than one
        float weight = 0.0f;   // expected, with one of the bot's level as 1, lower ones less and elites more

        // How much farther off a target may as well be, for a bot alone. With one extra 5 to 7% of fights killed the bot, without
        // any 0.4%.
        float Detour() const { return 25.0f * one + 60.0f * many; }
        // Of fights that brought three extras or more, nearly half killed the bot, one of level 17 by gnolls of level 11
        // (2026-12-22).
        bool TooMany() const { return weight >= 2.0f; }
        // Company of about the bot's level is likely. Such fights were one in ten, and 37% of deaths in fights (2026-12-23).
        bool Crowded() const { return weight >= 0.7f; }

        static std::list<Creature*> Around(Player* bot, float radius);
        static PullRisk Assess(PlayerbotAI* ai, Unit* target, std::list<Creature*> const& around);
        static PullRisk Assess(PlayerbotAI* ai, Unit* target);
        // If the bot opens the fight at one spot and has it at another.
        static PullRisk Assess(PlayerbotAI* ai, Unit* target, std::list<Creature*> const& around, WorldPosition const& open, WorldPosition const& fight);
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
        std::string pull; // how a pull went, see SoloPull

        void Begin(PlayerbotAI* ai, Unit* target, PullRisk const* pulled = nullptr, std::string const& note = "");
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
