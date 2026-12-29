
#include "playerbot/playerbot.h"
#include "InvalidTargetValue.h"
#include "AttackersValue.h"
#include "PossibleAttackTargetsValue.h"
#include "PossibleTargetsValue.h"
#include "EnemyPlayerValue.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"

using namespace ai;

bool InvalidTargetValue::Calculate()
{
    Unit* target = ai->GetUnit(AI_VALUE(ObjectGuid, qualifier));
    if (!target || !target->IsInWorld() || target->GetMapId() != bot->GetMapId())
    {
        return true;
    }

    Unit* duelTarget = ai->GetUnit(AI_VALUE(ObjectGuid, "duel target"));
    if (duelTarget && duelTarget == target)
    {
        return false;
    }

    if (qualifier == "current target")
    {
        if (target->GetObjectGuid() != bot->GetSelectionGuid())
        {
            return true;
        }

        // Lose the selection when the target vanishes in stealth/invisibility
        if (PossibleTargetsValue::IsHiddenFrom(target, bot))
        {
            return true;
        }
    }

    // One it has chosen or that fights it, or its group, such as a healing ward: the lists that targets are chosen from. They are
    // kept for a second, and of a creature the bot has just chosen they know nothing yet.
    auto const isFighting = [&]()
    {
        if (AttackersValue::IsValid(target, bot, bot))
            return true;
        const std::list<ObjectGuid> fighting = AI_VALUE(std::list<ObjectGuid>, "attackers");
        return std::find(fighting.begin(), fighting.end(), target->GetObjectGuid()) != fighting.end();
    };

    // Alone, a stun or root is the best time to hit. Improved Revenge stuns the very creature a protection warrior is
    // killing, and each time Drergihr (2026-12-27) dropped it for a fresh one. One stunned by Charge has not fought back yet.
    if (qualifier == "current target" && !bot->GetGroup() && target->IsCreature() && (target->IsStunned() || sServerFacade.IsInRoots(target)) &&
        !PossibleAttackTargetsValue::HasBreakableCC(target, bot))
        return !PossibleAttackTargetsValue::IsPossibleTarget(target, bot, sPlayerbotAIConfig.sightDistance, true) || !isFighting();

    const bool validTarget = PossibleAttackTargetsValue::IsValid(target, bot);
    if (!validTarget)
    {
        std::list<ObjectGuid> attackers = AI_VALUE(std::list<ObjectGuid>, "possible attack targets");
        if (std::find(attackers.begin(), attackers.end(), target->GetObjectGuid()) != attackers.end())
        {
            return false;
        }

        // Four in ten creatures were dropped right after they were chosen, and taken again a second later. One that fights the
        // bot but has no victim at the moment was dropped and taken again ten times a second (2026-12-29). One that runs for
        // help is let go while others are at hand.
        const bool othersAtHand = std::any_of(bot->getAttackers().begin(), bot->getAttackers().end(), [&](Unit* other) { return other != target; });
        if (qualifier == "current target" && !(target->IsInPanic() && othersAtHand) &&
            PossibleAttackTargetsValue::IsPossibleTarget(target, bot, sPlayerbotAIConfig.sightDistance, false))
            return !isFighting();
    }

    return !validTarget;
}
