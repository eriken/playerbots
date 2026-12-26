
#include "playerbot/playerbot.h"
#include "SnareTargetValue.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "MotionGenerators/TargetedMovementGenerator.h"
#include "AI/EventAI/CreatureEventAI.h"
#include "AI/EventAI/CreatureEventAIMgr.h"

using namespace ai;

uint32 SnareTargetValue::RunsAt(Unit* unit)
{
    // Made on first use, also when several bots start at once.
    static const std::unordered_map<uint32, uint32> runners = []
    {
        std::unordered_map<uint32, uint32> found;
        if (auto const events = sEventAIMgr.GetCreatureEventEntryAIMap())
            for (auto const& [entry, list] : *events)
                for (CreatureEventAI_Event const& event : list)
                    if (event.event_type == EVENT_T_HP)
                        for (CreatureEventAI_Action const& action : event.action)
                            if (action.type == ACTION_T_FLEE_FOR_ASSIST)
                                found[entry] = std::max(found[entry], event.percent_range.percentMax);
        return found;
    }();

    if (!unit || !unit->IsCreature() || unit->HasCharmer())
        return 0;
    auto const found = runners.find(unit->GetEntry());
    return found == runners.end() ? 0 : found->second;
}

bool SnareTargetValue::IsAboutToRun(Unit* unit, float ahead)
{
    if (!unit || !unit->IsAlive() || !unit->IsInCombat() || unit->HasAuraType(SPELL_AURA_MOD_DECREASE_SPEED) || unit->HasAuraType(SPELL_AURA_MOD_ROOT) ||
        unit->HasAuraType(SPELL_AURA_MOD_STUN) || unit->HasAuraType(SPELL_AURA_PREVENTS_FLEEING))
        return false;

    // A hit or two before it runs. Once it has run it does not do so again.
    const uint32 runsAt = RunsAt(unit);
    return unit->IsInPanic() || (runsAt && unit->GetHealthPercent() <= runsAt + ahead && unit->GetHealthPercent() > runsAt - 3.0f);
}

ObjectGuid SnareTargetValue::Calculate()
{
    std::string spell = qualifier;

    Unit* enemy = ai->GetUnit(AI_VALUE(ObjectGuid, "enemy player target"));
    if (enemy)
    {
        Player* plr = dynamic_cast<Player*>(enemy);
        if (plr && !(plr->HasAuraType(SPELL_AURA_MOD_ROOT) || plr->HasAuraType(SPELL_AURA_MOD_STUN)) && (!plr->IsStopped() || plr->IsNonMeleeSpellCasted(false) || (plr->GetVictim() && plr->GetVictim()->GetObjectGuid() == bot->GetObjectGuid())))
            return enemy ? enemy->GetObjectGuid() : ObjectGuid();
    }

    std::list<ObjectGuid> attackers = ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible attack targets")->Get();
    PlayerbotAI* ai = bot->GetPlayerbotAI();
    Unit* target = ai->GetUnit(ai->GetAiObjectContext()->GetValue<ObjectGuid>("current target")->Get());

    // One that will run at low health and bring others is slowed before it does. A stun is short, and comes at the last moment.
    const float ahead = spell == "hamstring" || spell == "frost shock" ? 20.0f : spell == "wing clip" || spell == "concussive shot" ? 12.0f :
        spell == "hammer of justice" ? 5.0f : 0.0f;
    if (ahead > 0.0f && target && target->IsCreature() && target->GetDistance(bot) < ai->GetRange("spell") && IsAboutToRun(target, ahead))
        return target->GetObjectGuid();

    for (std::list<ObjectGuid>::iterator i = attackers.begin(); i != attackers.end(); ++i)
    {
        Unit* unit = ai->GetUnit(*i);
        if (!unit)
            continue;

        if (sServerFacade.GetDistance2d(bot, unit) > ai->GetRange("spell"))
            continue;

        // case real player or bot not moving
        if (unit->IsPlayer() && unit->GetMotionMaster()->GetCurrentMovementGeneratorType() == IDLE_MOTION_TYPE)
        {
            if (Unit* victim = unit->GetVictim())
            {
                // check if need to snare
                bool shouldSnare = true;

                // do not slow down if bot is melee and mob/bot attack each other
                if (victim == bot || victim->IsPlayer())
                    shouldSnare = true;

                if (unit->HasAuraType(SPELL_AURA_MOD_ROOT) || unit->HasAuraType(SPELL_AURA_MOD_STUN))
                    shouldSnare = false;

                if (victim && shouldSnare)
                    return unit ? unit->GetObjectGuid() : ObjectGuid();
            }
        }

        Unit* chaseTarget;
        switch (unit->GetMotionMaster()->GetCurrentMovementGeneratorType())
        {
        case FLEEING_MOTION_TYPE:
        case TIMED_FLEEING_MOTION_TYPE: // For help, at low health
            return unit ? unit->GetObjectGuid() : ObjectGuid();
        case CHASE_MOTION_TYPE:
            chaseTarget = sServerFacade.GetChaseTarget(unit);
            if (!chaseTarget) continue;
            Player* chaseTargetPlayer = sObjectMgr.GetPlayer(chaseTarget->GetObjectGuid());
            
            // check if need to snare
            bool shouldSnare = true;

            // do not slow down if bot is melee and mob/bot attack each other
            if (chaseTargetPlayer && !ai->IsRanged(bot) && chaseTargetPlayer == bot)
                shouldSnare = false;

            // Once a minute only: not on a creature that walks up to the bot and will run for help later.
            if (spell == "hammer of justice" && chaseTargetPlayer == bot && RunsAt(unit))
                shouldSnare = false;

            if (!sServerFacade.isMoving(unit))
                shouldSnare = false;

            if (unit->HasAuraType(SPELL_AURA_MOD_ROOT) || unit->HasAuraType(SPELL_AURA_MOD_STUN))
                shouldSnare = false;

            if (chaseTargetPlayer && shouldSnare && !ai->IsTank(chaseTargetPlayer))
                return unit ? unit->GetObjectGuid() : ObjectGuid();
        }
    }

    return ObjectGuid();
}
