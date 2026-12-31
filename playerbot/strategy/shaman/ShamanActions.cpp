
#include "playerbot/playerbot.h"
#include "ShamanActions.h"

using namespace ai;

bool CastWindShearAction::Execute(Event& event)
{
    Unit* target = GetTarget();
    const bool wasCasting = target && target->IsNonMeleeSpellCasted(true);
    if (!CastSpellAction::Execute(event))
        return false;

    if (wasCasting && !target->IsNonMeleeSpellCasted(true))
        ai->castWatch.interrupted++;
    return true;
}

bool CastLightningBoltFromAfarAction::HasToStop()
{
    Unit* target = GetTarget();
    return target && sServerFacade.isMoving(bot) && !bot->IsFalling() && GetSpellID() && bot->IsSpellReady(GetSpellID()) &&
        bot->GetDistance(target, true, DIST_CALC_COMBAT_REACH) < range - sPlayerbotAIConfig.contactDistance && bot->IsWithinLOSInMap(target, true);
}

bool CastLightningBoltFromAfarAction::isPossible()
{
    return HasToStop() || CastLightningBoltAction::isPossible();
}

bool CastLightningBoltFromAfarAction::Execute(Event& event)
{
    if (!HasToStop())
        return CastLightningBoltAction::Execute(event);

    ai->StopMoving();
    SetDuration(100);
    return true;
}
