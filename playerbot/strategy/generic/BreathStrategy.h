#pragma once
#include "playerbot/strategy/Strategy.h"
#include "playerbot/strategy/Multiplier.h"
#include "playerbot/strategy/Trigger.h"
#include "playerbot/strategy/actions/MovementActions.h"
#include "playerbot/strategy/values/Breath.h"

namespace ai
{
    // Bots need air (2026-12-23): they come up for it in time, and bring what they fight under water to the surface.
    // Water Breathing and the like switch that off for as long as they last.
    class BreathStrategy : public Strategy
    {
    public:
        BreathStrategy(PlayerbotAI* ai) : Strategy(ai) {}
        std::string getName() override { return "breath"; }

        void InitCombatTriggers(std::list<TriggerNode*>& triggers) override;
        void InitNonCombatTriggers(std::list<TriggerNode*>& triggers) override;
        void InitCombatMultipliers(std::list<Multiplier*>& multipliers) override;
        void InitNonCombatMultipliers(std::list<Multiplier*>& multipliers) override;
    };

    class BreathMultiplier : public Multiplier
    {
    public:
        BreathMultiplier(PlayerbotAI* ai) : Multiplier(ai, "breath") {}
        float GetValue(Action* action) override;
    };

    class SurfaceTrigger : public Trigger
    {
    public:
        SurfaceTrigger(PlayerbotAI* ai) : Trigger(ai, "surface") {}
        bool IsActive() override;
    };

    // It tires in deep sea: back to where it can swim, unless it is nearly through.
    class LeaveDeepSeaTrigger : public Trigger
    {
    public:
        LeaveDeepSeaTrigger(PlayerbotAI* ai) : Trigger(ai, "leave deep sea") {}
        bool IsActive() override;
    };

    class SwimAction : public MovementAction
    {
    public:
        SwimAction(PlayerbotAI* ai, std::string name) : MovementAction(ai, name) {}

    protected:
        void SwimTo(WorldPosition const& there);
    };

    class LeaveDeepSeaAction : public SwimAction
    {
    public:
        LeaveDeepSeaAction(PlayerbotAI* ai) : SwimAction(ai, "leave deep sea") {}
        bool Execute(Event& event) override;
        bool isUseful() override { return true; }
    };

    class SurfaceAction : public SwimAction
    {
    public:
        SurfaceAction(PlayerbotAI* ai) : SwimAction(ai, "surface") {}
        bool Execute(Event& event) override;
        bool isUseful() override { return true; }
    };
}
