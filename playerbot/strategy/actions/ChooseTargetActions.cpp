#include "playerbot/strategy/Action.h"
#include "ChooseTargetActions.h"
#include "MotionGenerators/MovementGenerator.h"
#include "AI/BaseAI/CreatureAI.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/strategy/values/QuestValues.h"
#include "playerbot/strategy/generic/PullStrategy.h"
#include "playerbot/strategy/values/FreeMoveValues.h"
#include "playerbot/strategy/values/HelpTargetValue.h"
#include "playerbot/strategy/values/PossibleAttackTargetsValue.h"

bool DpsAssistAction::isUseful()
{
    // if carry flag, do not start fight
    if (bot->HasAura(23333) || bot->HasAura(23335) || bot->HasAura(34976))
        return false;

    Unit* target = GetTarget();

    if (!target)
        return true;

    if (AI_VALUE(ObjectGuid, "rti target") == target->GetObjectGuid())
        return true;

    if (ai->IsStuckDroppedTarget(target->GetObjectGuid()) && (sServerFacade.GetDistance2d(bot, target) > ai->GetRange("spell") || target->GetVictim() != bot))
        return false;

    return true;
}

bool AttackQuestSummonsAction::Execute(Event& event)
{
    Creature* foe = NeedQuestObjectiveValue::SummonedFoe(bot);
    if (!foe)
        return false;

    if (!bot->CanAttack(foe)) // Not yet: wait for it
    {
        SetDuration(300);
        return true;
    }

    // As in "attack anything". Without it one that had not fought back yet was dropped at once and chosen again: Qumollo's first
    // Cyclonian left after half a minute without a blow (2026-12-31).
    if (!Attack(nullptr, foe))
        return false;
    SET_AI_VALUE(ObjectGuid, "attack target", foe->GetObjectGuid());
    return true;
}

bool AttackAnythingAction::isUseful() 
{
    if (!ai->AllowActivity(GRIND_ACTIVITY)) //Bot not allowed to be active
        return false;

    if (!AI_VALUE(bool, "can move around"))
        return false;

    // Not over the rail of a ship, or off a lift
    if (IsRiding(ai))
        return false;

    Unit* target = GetTarget();

    if (!target || !ai->IsSafe(target))
        return false;

    // In a dungeon the tank opens the fights. The others join in, and defend themselves as always.
    if (!target->IsInCombat() && bot->GetMap()->IsDungeon() && !ai->IsTank(bot, false) && HasTankToPull())
        return false;

    // On its own, a bot with broken gear goes to have it repaired first. One that can't pay fights on.
    if (AI_VALUE(bool, "unfit to fight"))
        return false;

    // Also on its way somewhere: help is needed now.
    if (AI_VALUE(ObjectGuid, "help target") == target->GetObjectGuid())
        return true;

    // Chosen a moment ago, and something came upon the bot since
    if (target->GetVictim() != bot && PossibleAttackTargetsValue::AttackerAlone(ai))
    {
        RESET_AI_VALUE(ObjectGuid, "grind target");
        return false;
    }

    bool pinnedByOrder = ai->HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT) || ai->HasStrategy("guard", BotState::BOT_STATE_NON_COMBAT);
    if (pinnedByOrder && target->GetDistance(bot) >= ai->GetRange("spell"))
        return false;

    // Only in a group is a healer there for the others. Alone, holy paladins and restoration shamans never started a fight,
    // not even with the creature their quest wanted (2026-12-23).
    if (bot->GetGroup() && ai->ContainsStrategy(STRATEGY_TYPE_HEAL) && !ai->HasStrategy("offdps", BotState::BOT_STATE_COMBAT))
        return false;

    if(!target->IsPlayer() && bot->isInFront(target,target->GetAttackDistance(bot)*1.5f, M_PI_F*0.5f) && target->CanAttackOnSight(bot) && target->GetLevel() < bot->GetLevel() + 3.0) //Attack before being attacked.
        return true;

    if (AI_VALUE(bool, "travel target traveling") && CanFreeMoveValue::CanFreeMoveTo(ai, *AI_VALUE(TravelTarget*,"travel target")->GetPosition()) &&
        sServerFacade.IsDistanceGreaterThan(AI_VALUE2(float, "distance", "travel target"), sPlayerbotAIConfig.sightDistance)) 
        return false;

    return true;
}

bool AttackAnythingAction::HasTankToPull()
{
    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->getSource();
            if (member && member != bot && member->IsAlive() && ai->IsSafe(member) && ai->IsTank(member, false))
                return true;
        }

    return false;
}

bool ai::AttackAnythingAction::isPossible()
{
    return AttackAction::isPossible() && GetTarget();
}

bool ai::AttackAnythingAction::Execute(Event& event)
{
    std::string note;
    if (Unit* target = GetTarget(); target && AI_VALUE(ObjectGuid, "help target") == target->GetObjectGuid())
    {
        note = target->IsCreature() && static_cast<Creature*>(target)->IsElite() ? "help elite" : "help";
        HelpTargetValue::Began(bot, target);
    }
    else if (target && target->IsCreature() && SoloPull::Allowed(ai))
    {
        const std::list<Creature*> around = PullRisk::Around(bot, bot->GetDistance(target) + 45.0f);
        const SoloPull::Plan plan = SoloPull::Make(ai, target, around, PullRisk::Assess(ai, target, around));
        if (plan)
        {
            ai->GetFightWatch().Begin(ai, target, &plan.risk);
            ai->GetSoloPull().Begin(ai, target, plan);
            return true;
        }
        if (!plan.why.empty())
            note = "no: " + plan.why;
    }

    // Judged beforehand: once it has begun, the others are in combat as well.
    ai->GetFightWatch().Begin(ai, GetTarget(), nullptr, note);

    bool result = AttackAction::Execute(event);
    if (result)
    {
        Unit* grindTarget = GetTarget();
        if (grindTarget)
        {
            std::string grindName = grindTarget->GetName();
            if (!grindName.empty())
            {
                sPlayerbotAIConfig.logEvent(ai, "AttackAnythingAction", grindName, std::to_string(grindTarget->GetEntry()));

                // Not in the water, where there is no spot to walk back to and little time.
                if (ai->HasStrategy("pull", BotState::BOT_STATE_COMBAT) && !bot->IsInWater() && !grindTarget->IsInWater())
                {
                    if (PullStrategy* strategy = PullStrategy::Get(ai))
                    {
                        if (strategy->CanDoPullAction(grindTarget) && (ai->GetBot()->getClass() == CLASS_DRUID || ai->GetBot()->getClass() == CLASS_PALADIN || AI_VALUE2(uint32, "item count", "ammo")))
                        {
                            Event pullEvent("attack anything", grindTarget->GetObjectGuid());
                            bool doAction = ai->DoSpecificAction("pull my target", pullEvent, true);

                            if (doAction)
                            {
                                return true;
                            }
                        }
                    }
                }

                context->GetValue<ObjectGuid>("attack target")->Set(grindTarget->GetObjectGuid());
                ai->StopMoving();
            }
        }
    }

    return result;
}

bool AttackEnemyPlayerAction::isUseful()
{
    return !sPlayerbotAIConfig.IsInPvpProhibitedZone(sServerFacade.GetAreaId(bot));
}

bool AttackEnemyFlagCarrierAction::isUseful()
{
    PlayerbotAI* ai = bot->GetPlayerbotAI();
    Unit* target = ai->GetUnit(context->GetValue<ObjectGuid>("enemy flag carrier")->Get());
    return target && sServerFacade.IsDistanceLessOrEqualThan(sServerFacade.GetDistance2d(bot, target), 75.0f) && (bot->HasAura(23333) || bot->HasAura(23335) || bot->HasAura(34976));
}

bool SelectNewTargetAction::Execute(Event& event)
{
    Unit* target = ai->GetUnit(AI_VALUE(ObjectGuid, "current target"));
    if (target && sServerFacade.UnitIsDead(target))
    {
        // Save the dead target for later looting
        ObjectGuid guid = target->GetObjectGuid();
        if (guid)
        {
            AI_VALUE(LootObjectStack*, "available loot")->Add(guid);
        }
    }

    // Clear the target variables
    ObjectGuid attackTarget = AI_VALUE(ObjectGuid, "attack target");
    std::list<ObjectGuid> possible = AI_VALUE(std::list<ObjectGuid>, "possible targets no los");
    if (attackTarget && find(possible.begin(), possible.end(), attackTarget) == possible.end())
    {
        SET_AI_VALUE(ObjectGuid, "attack target", ObjectGuid());
    }

    // Save the old target and clear the current target
    if(target)
    {
        SET_AI_VALUE(ObjectGuid, "old target", target->GetObjectGuid());
        SET_AI_VALUE(ObjectGuid, "current target", ObjectGuid());
    }
    
    // Stop attacking
    bot->SetSelectionGuid(ObjectGuid());
    ai->InterruptSpell();
    bot->AttackStop();
    // Stop pet attacking
    Pet* pet = bot->GetPet();
    if (pet)
    {
        UnitAI* creatureAI = ((Creature*)pet)->AI();
        if (creatureAI)
        {
            // Send pet action packet
            const ObjectGuid& petGuid = pet->GetObjectGuid();
            const ObjectGuid& targetGuid = ObjectGuid();
            const uint8 flag = ACT_COMMAND;
            const uint32 spellId = COMMAND_FOLLOW;
            const uint32 command = (flag << 24) | spellId;

            WorldPacket data(CMSG_PET_ACTION);
            data << petGuid;
            data << command;
            data << targetGuid;
            bot->GetSession()->HandlePetAction(data);
        }
    }

    bool moreAttackers = false;
    // Check if there is any enemy targets available to attack
    if (AI_VALUE(bool, "has attackers"))
    {
        if (ai->HasStrategy("pvp", BotState::BOT_STATE_COMBAT) ||
            ai->HasStrategy("duel", BotState::BOT_STATE_COMBAT))
        {
            // Check if there is an enemy player nearby
            if (AI_VALUE(bool, "has enemy player targets"))
            {
                moreAttackers = true;
                return ai->DoSpecificAction("attack enemy player", event, true);
            }
        }

        // Let the dps/tank assist pick a target to attack
        if (ai->HasStrategy("dps assist", BotState::BOT_STATE_NON_COMBAT))
        {
            moreAttackers = true;
            return ai->DoSpecificAction("dps assist", event, true);
        }
        else if (ai->HasStrategy("tank assist", BotState::BOT_STATE_NON_COMBAT))
        {
            moreAttackers = true;
            return ai->DoSpecificAction("tank assist", event, true);
        }
    }

    return false;
}