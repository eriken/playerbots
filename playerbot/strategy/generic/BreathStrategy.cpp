#include "playerbot/playerbot.h"
#include "BreathStrategy.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/actions/AttackAction.h"
#include "playerbot/strategy/values/ItemUsageValue.h"
#include "playerbot/strategy/values/LastMovementValue.h"
#include "playerbot/strategy/values/MaintenanceValues.h"
#include "playerbot/TravelMgr.h"

using namespace ai;

constexpr uint32 SPELL_AIR_BUBBLES = 17775;

void BreathStrategy::InitCombatTriggers(std::list<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode(
        "surface",
        NextAction::array(0, new NextAction("surface", ACTION_EMERGENCY + 6.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "leave deep sea",
        NextAction::array(0, new NextAction("leave deep sea", ACTION_EMERGENCY + 5.0f), NULL)));
}

void BreathStrategy::InitNonCombatTriggers(std::list<TriggerNode*>& triggers)
{
    InitCombatTriggers(triggers);
}

void BreathStrategy::InitCombatMultipliers(std::list<Multiplier*>& multipliers)
{
    multipliers.push_back(new BreathMultiplier(ai));
}

void BreathStrategy::InitNonCombatMultipliers(std::list<Multiplier*>& multipliers)
{
    InitCombatMultipliers(multipliers);
}

float BreathMultiplier::GetValue(Action* action)
{
    const std::string name = action->getName();
    if (ai->GetBreath().shore && !(ai->GetBreath().ashore && ai->GetBot()->IsInCombat()))
        return name == "leave deep sea" || name == "surface" || name == "set combat state" || name == "set non combat state" || name == "set dead state" ? 1.0f : 0.0f;

    if (ai->GetBreath().phase == Breath::Phase::none)
        return 1.0f;

    if (name == "surface" || name == "check stealth" || name == "set combat state" || name == "set non combat state" || name == "set dead state")
        return 1.0f;

    // On the way up nothing else. While it catches its breath it may fight, but not dive.
    if (ai->GetBot()->IsUnderwater())
        return 0.0f;

    return dynamic_cast<MovementAction*>(action) && !dynamic_cast<AttackAction*>(action) ? 0.0f : 1.0f;
}

// It has to eat, to drink or to wait for its health. Not for mana alone without a drink, which can take minutes.
static bool NeedsRest(PlayerbotAI* ai)
{
    Player* bot = ai->GetBot();
    AiObjectContext* context = ai->GetAiObjectContext();
    if (bot->IsInCombat())
        return false;
    if (bot->GetHealthPercent() < EAT_BELOW_HEALTH && AI_VALUE(bool, "should eat"))
        return true;
    return bot->GetPower(POWER_MANA) * 100 < bot->GetMaxPower(POWER_MANA) * DRINK_BELOW_MANA && AI_VALUE(bool, "should drink") && ItemUsageValue::FindMeal(bot, true);
}

bool SurfaceTrigger::IsActive()
{
    Breath& breath = ai->GetBreath();
    breath.Track(bot);

    // At the bubbles of a fissure: until its breath is back, for the way up is long.
    if (breath.phase == Breath::Phase::air && bot->IsAlive() && bot->IsUnderwater() && bot->HasAura(SPELL_AIR_BUBBLES))
    {
        if (!breath.bubblesAt)
            breath.bubblesAt = WorldTimer::getMSTime();
        if (WorldTimer::getMSTimeDiff(breath.bubblesAt, WorldTimer::getMSTime()) < 7 * IN_MILLISECONDS)
            return true;
    }

    if (!bot->IsAlive() || bot->IsTaxiFlying() || bot->GetTransport() || !bot->GetBreath())
    {
        breath.End();
        return false;
    }

    // Should something keep the action from running, the bot must not hang there for good.
    if (breath.phase != Breath::Phase::none && WorldTimer::getMSTimeDiff(breath.since, WorldTimer::getMSTime()) > 90 * IN_MILLISECONDS)
        breath.End();
    if (breath.phase == Breath::Phase::air)
        return true;
    if (breath.phase == Breath::Phase::rest && !NeedsRest(ai))
        breath.End();
    if (!bot->IsUnderwater())
        return breath.phase != Breath::Phase::none;

    // In time to get there, with some to spare: a spell or a look around can take ten seconds.
    const float left = bot->GetBreathLeft() / 1000.0f;
    if (left < 60.0f)
    {
        WorldPosition next;
        float distance = 0.0f;
        breath.FindAir(bot, next, distance);
        if (left < distance / bot->GetSpeed(MOVE_SWIM) + 14.0f)
        {
            breath.Begin(Breath::Phase::air);
            return true;
        }
    }

    if (breath.phase == Breath::Phase::fight)
        return true;

    // Up first, then eat: they sat down to it on the bottom, and were short of air soon after (Vilysia, 2026-12-31).
    if (breath.phase == Breath::Phase::rest)
        return true;
    if (NeedsRest(ai) && !bot->HasAura(SPELL_AIR_BUBBLES))
    {
        WorldPosition next;
        float distance = 0.0f;
        if (breath.FindAir(bot, next, distance))
        {
            breath.Begin(Breath::Phase::rest);
            return true;
        }
    }

    // Something is at the bot: fight it up there, where air is no concern. Not with breath for minutes, as the undead have,
    // and not for the last blow.
    Unit* target = ai->GetUnit(AI_VALUE(ObjectGuid, "current target"));
    if (!target || !target->IsCreature() || !target->IsAlive() || target->GetVictim() != bot || bot->GetBreath() > 120 * IN_MILLISECONDS ||
        ai->HasActivePlayerMaster() || ai->GetSoloPull().IsActive() || target->GetObjectGuid() == breath.staysDown ||
        !static_cast<Creature*>(target)->CanSwim() || target->IsImmobilizedState() || (target->GetHealthPercent() < 20.0f && left > 30.0f))
        return false;

    WorldPosition top(bot);
    if (!top.setAtWaterSurface(bot) || top.getZ() - bot->GetPositionZ() < 4.0f || !WorldPosition(bot).IsInLineOfSight(top, 0.5f, UnitPhaseMask(bot)))
        return false;

    if (breath.target != target->GetObjectGuid())
    {
        breath.target = target->GetObjectGuid();
        breath.rises = 0;
    }
    if (++breath.rises > 3)
    {
        breath.staysDown = breath.target;
        return false;
    }

    breath.Begin(Breath::Phase::fight);
    return true;
}

bool LeaveDeepSeaTrigger::IsActive()
{
    Breath& breath = ai->GetBreath();
    if (!bot->IsAlive() || bot->IsTaxiFlying() || bot->GetTransport() || bot->IsBeingTeleported())
    {
        breath.ashore = false;
        breath.shore = WorldPosition();
        return false;
    }

    const WorldPosition here(bot);
    if (breath.shore)
    {
        // Out of danger it may fight, and goes on when that is over.
        if (breath.ashore && bot->IsInCombat() && !here.isDeepSea())
        {
            breath.shoreSince = WorldTimer::getMSTime();
            breath.movedAt = 0;
            return false;
        }

        // On land already: it died out there, and came back to life at a graveyard.
        if (!breath.ashore && !bot->IsInWater() && !here.isDeepSea())
        {
            breath.shore = WorldPosition();
            return false;
        }

        const bool there = !here.isDeepSea() && here.sqDistance2d(breath.shore) < 8.0f * 8.0f;
        // Out of danger, now ashore: far out in the water it finds no way to anywhere.
        if (there && bot->IsInWater() && !breath.ashore && Breath::FindShore(bot, breath.shore))
        {
            breath.ashore = true;
            breath.shoreWay = WorldPosition();
            breath.shoreSince = WorldTimer::getMSTime();
            breath.movedAt = 0;
            return true;
        }

        // Safe, and no nearer to land for ten seconds: there is no way to that spot. It stood in the shallows for three minutes.
        if (!breath.shoreWay || breath.shoreWay.getMapId() != here.getMapId() || breath.shoreWay.distance(here) > 4.0f)
        {
            breath.shoreWay = here;
            breath.shoreWayAt = WorldTimer::getMSTime();
        }
        const bool stuck = breath.ashore && WorldTimer::getMSTimeDiff(breath.shoreWayAt, WorldTimer::getMSTime()) > 10 * IN_MILLISECONDS;

        if (!there && !stuck && here.getMapId() == breath.shore.getMapId() && WorldTimer::getMSTimeDiff(breath.shoreSince, WorldTimer::getMSTime()) < 180 * IN_MILLISECONDS)
            return true;

        breath.shore = WorldPosition();
        return false;
    }

    // It is resting again as soon as it is out, and none the worse for a few seconds.
    const float left = bot->GetFatigueLeft() / 1000.0f;
    if (left > 56.0f || !here.isDeepSea())
        return false;

    // What it came for lies here, just inside: it is out again in time.
    TravelTarget* goal = AI_VALUE(TravelTarget*, "travel target");
    const bool hasGoal = goal && (goal->GetStatus() == TravelStatus::TRAVEL_STATUS_READY || goal->GetStatus() == TravelStatus::TRAVEL_STATUS_TRAVEL ||
        goal->GetStatus() == TravelStatus::TRAVEL_STATUS_WORK);
    if (left > 25.0f && bot->IsUnderwater() && hasGoal && goal->GetPosition() && goal->GetPosition()->getMapId() == here.getMapId() &&
        goal->GetPosition()->isDeepSea() && goal->GetPosition()->distance(here) < 60.0f)
        return false;
    if (left > 25.0f && bot->IsUnderwater())
        for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "nearest game objects no los"))
            if (GameObject* object = ai->GetGameObject(guid))
                if (object->GetGoType() == GAMEOBJECT_TYPE_CHEST && object->GetDistance(bot) < 30.0f && object->ActivateToQuest(bot))
                    return false;

    // Nearly through on its way: go on. Not one that lies still: a druid did on the bottom, with its way there in mind, until it died.
    std::vector<WorldPosition> way = { here };
    for (PathNodePoint const& node : AI_VALUE(LastMovement&, "last movement").lastPath.getPath())
    {
        if (!sServerFacade.isMoving(bot))
            break;
        if (node.point.getMapId() != here.getMapId() || !node.isWalkable())
            break;
        if (!node.point.isDeepSea() && WorldPosition::getDeepSeaDistance(way) / bot->GetSpeed(MOVE_SWIM) < left - 15.0f)
            return false;
        way.push_back(node.point);
    }

    if (!Breath::FindShore(bot, breath.shore))
    {
        breath.shore = WorldPosition();
        return false;
    }

    breath.ashore = false;
    breath.shoreSince = WorldTimer::getMSTime();
    breath.movedAt = 0;
    return true;
}

bool LeaveDeepSeaAction::Execute(Event& event)
{
    Breath& breath = ai->GetBreath();
    if (!breath.shore)
        return false;

    const uint32 now = WorldTimer::getMSTime();
    if (!breath.movedAt || !sServerFacade.isMoving(bot) || WorldTimer::getMSTimeDiff(breath.movedAt, now) > 5000)
    {
        if (bot->IsNonMeleeSpellCasted(true, false, true))
            ai->InterruptSpell();

        // From there it plans anew, and not across the sea.
        AI_VALUE(LastMovement&, "last movement").clear();
        breath.movedAt = now;

        // Far out MoveTo finds no way and stops the bot: the druids off Teldrassil lay still until they died (2026-12-25).
        if (!breath.ashore && bot->IsInWater())
            SwimTo(breath.shore);
        else
            MoveTo(breath.shore, false, false, true, true);
    }

    SetDuration(500);
    return true;
}

// MoveTo plans along the ground, also when told not to. In a wreck that leads nowhere, or on to where the bot was going.
void SwimAction::SwimTo(WorldPosition const& there)
{
    if (!ai->CanMove())
        return;

    AI_VALUE(LastMovement&, "last movement").clear();
    UpdateMovementState();
    if (!bot->IsStandState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);
    bot->GetMotionMaster()->Clear();
#ifdef MANGOSBOT_ZERO
    bot->GetMotionMaster()->MovePoint(there.getMapId(), there.getX(), there.getY(), there.getZ(), FORCED_MOVEMENT_RUN, false);
#else
    bot->GetMotionMaster()->MovePoint(there.getMapId(), Position(there.getX(), there.getY(), there.getZ(), 0.f), FORCED_MOVEMENT_RUN, 0.f, false);
#endif
}

bool SurfaceAction::Execute(Event& event)
{
    Breath& breath = ai->GetBreath();
    if (breath.phase == Breath::Phase::none)
        return false;

    const uint32 now = WorldTimer::getMSTime();
    const bool forRest = breath.phase == Breath::Phase::rest;
    const bool forAir = breath.phase == Breath::Phase::air || forRest;
    Unit* target = forAir ? nullptr : ai->GetUnit(breath.target);
    if (!forAir && (!target || !target->IsAlive() || target->GetVictim() != bot))
    {
        breath.End();
        return false;
    }

    if (bot->IsUnderwater())
    {
        breath.surfacedAt = 0;
        if (!forAir && WorldTimer::getMSTimeDiff(breath.since, now) > 20 * IN_MILLISECONDS)
        {
            breath.staysDown = breath.target;
            breath.End();
            return false;
        }

        if (!breath.movedAt || !sServerFacade.isMoving(bot) || WorldTimer::getMSTimeDiff(breath.movedAt, now) > 1500)
        {
            WorldPosition next;
            float distance = 0.0f;
            const bool straight = breath.FindAir(bot, next, distance);
            if (!next)
                return false;

            if (bot->IsNonMeleeSpellCasted(true, false, true))
                ai->InterruptSpell();

            breath.movedAt = now;
            breath.GoTo(next);
            if (straight)
                SwimTo(next);
            else
                MoveTo(next, false, false, true, true);
        }

        SetDuration(300);
        return true;
    }

    if (!breath.surfacedAt)
    {
        breath.surfacedAt = now;
        ai->StopMoving();
    }

    if (forRest)
        return false; // Now it may eat, or wait, but it doesn't dive: see the multiplier.

    if (forAir)
    {
        if (bot->GetBreathLeft() >= bot->GetBreath() / 10 * 9)
            breath.End();
        return false; // It may fight or heal itself meanwhile.
    }

    if (ai->IsRanged(bot) || bot->GetDistance(target, true, DIST_CALC_COMBAT_REACH) < 3.0f)
    {
        breath.End();
        return false;
    }

    // One that shoots from below does not come. Then the bot goes down after all, and comes up when it needs air.
    if (WorldTimer::getMSTimeDiff(breath.surfacedAt, now) > 6 * IN_MILLISECONDS || static_cast<Creature*>(target)->GetCombatManager().IsInEvadeMode())
    {
        breath.staysDown = breath.target;
        breath.End();
        return false;
    }

    if (!sServerFacade.IsInFront(bot, target, sPlayerbotAIConfig.sightDistance, CAST_ANGLE_IN_FRONT))
        sServerFacade.SetFacingTo(bot, target);
    SetDuration(200);
    return true;
}
