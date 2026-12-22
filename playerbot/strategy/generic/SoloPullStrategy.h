#pragma once
#include "playerbot/strategy/Strategy.h"
#include "playerbot/strategy/Multiplier.h"
#include "playerbot/strategy/Trigger.h"
#include "playerbot/strategy/actions/MovementActions.h"
#include "playerbot/strategy/values/SoloPullValue.h"

namespace ai
{
    // A bot on its own draws a mob away from its company: it shoots, or steps just into its sight, falls back to a quiet spot
    // and fights there. AttackAnythingAction starts it, instead of walking up to the mob. The tank's way is PullStrategy.
    class SoloPullStrategy : public Strategy
    {
    public:
        SoloPullStrategy(PlayerbotAI* ai) : Strategy(ai) {}
        std::string getName() override { return "solo pull"; }

        void InitCombatTriggers(std::list<TriggerNode*>& triggers) override;
        void InitNonCombatTriggers(std::list<TriggerNode*>& triggers) override;
        void InitCombatMultipliers(std::list<Multiplier*>& multipliers) override;
        void InitNonCombatMultipliers(std::list<Multiplier*>& multipliers) override;
    };

    class SoloPullMultiplier : public Multiplier
    {
    public:
        SoloPullMultiplier(PlayerbotAI* ai) : Multiplier(ai, "solo pull") {}
        float GetValue(Action* action) override;
    };

    class SoloPullTrigger : public Trigger
    {
    public:
        SoloPullTrigger(PlayerbotAI* ai) : Trigger(ai, "solo pull") {}
        bool IsActive() override;
    };

    class SoloPullAction : public MovementAction
    {
    public:
        SoloPullAction(PlayerbotAI* ai) : MovementAction(ai, "solo pull") {}
        bool Execute(Event& event) override;
        bool isUseful() override { return true; }
    };
}
