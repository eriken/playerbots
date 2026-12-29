#pragma once
#include "playerbot/strategy/Strategy.h"
#include "playerbot/strategy/Multiplier.h"
#include "playerbot/strategy/Trigger.h"
#include "playerbot/strategy/actions/MovementActions.h"

namespace ai
{
    // A rogue on its own that vanished because it was losing: it slips away to a quiet spot and eats there, and fights again
    // when it is well. Vanish itself starts it (CastVanishAction). How far it got is in ai->GetVanishEscape().
    // A hunter does the same by Feign Death (FeignEscapeAction): it first stays down until its enemies have gone (2026-12-29).
    class VanishEscapeStrategy : public Strategy
    {
    public:
        VanishEscapeStrategy(PlayerbotAI* ai) : Strategy(ai) {}
        std::string getName() override { return "vanish escape"; }

        void InitCombatTriggers(std::list<TriggerNode*>& triggers) override;
        void InitNonCombatTriggers(std::list<TriggerNode*>& triggers) override { InitCombatTriggers(triggers); }
        void InitCombatMultipliers(std::list<Multiplier*>& multipliers) override;
        void InitNonCombatMultipliers(std::list<Multiplier*>& multipliers) override { InitCombatMultipliers(multipliers); }
        // Reactions as well: a bandage on the way stopped the rogue and gave it away.
        void InitReactionMultipliers(std::list<Multiplier*>& multipliers) override { InitCombatMultipliers(multipliers); }
    };

    class VanishEscapeMultiplier : public Multiplier
    {
    public:
        VanishEscapeMultiplier(PlayerbotAI* ai) : Multiplier(ai, "vanish escape") {}
        float GetValue(Action* action) override;
    };

    class VanishEscapeTrigger : public Trigger
    {
    public:
        VanishEscapeTrigger(PlayerbotAI* ai) : Trigger(ai, "vanish escape") {}
        bool IsActive() override;
    };

    class VanishEscapeAction : public MovementAction
    {
    public:
        VanishEscapeAction(PlayerbotAI* ai) : MovementAction(ai, "vanish escape") {}
        bool Execute(Event& event) override;
        bool isUseful() override { return true; }
        // One that plays dead can't move, and so it never got up: it lay there for all six minutes of Feign Death (Ohjosh, 2026-12-29).
        bool isPossible() override { return ai->GetVanishEscape().down || MovementAction::isPossible(); }

    private:
        bool StayDown(VanishEscape& escape);
    };
}
