
#include "playerbot/playerbot.h"
#include "InvalidTargetValue.h"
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

    // Alone, a stun or root is the best time to hit. Improved Revenge stuns the very creature a protection warrior is
    // killing, and each time Drergihr (2026-12-27) dropped it for a fresh one.
    if (qualifier == "current target" && !bot->GetGroup() && target->IsCreature() && (target->IsStunned() || sServerFacade.IsInRoots(target)) &&
        !PossibleAttackTargetsValue::HasBreakableCC(target, bot))
        return !PossibleAttackTargetsValue::IsValid(target, bot, sPlayerbotAIConfig.sightDistance, true);

    const bool validTarget = PossibleAttackTargetsValue::IsValid(target, bot);
    if (!validTarget)
    {
        std::list<ObjectGuid> attackers = AI_VALUE(std::list<ObjectGuid>, "possible attack targets");
        if (std::find(attackers.begin(), attackers.end(), target->GetObjectGuid()) != attackers.end())
        {
            return false;
        }
    }

    return !validTarget;
}