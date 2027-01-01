
#include "playerbot/playerbot.h"
#include "DruidTriggers.h"
#include "DruidActions.h"
#include "playerbot/LootObjectStack.h"

using namespace ai;

// Most of what these do comes over twelve seconds, which a creature nearly dead does not have.
static bool DiesBeforeItBurns(Player* bot, Unit* target)
{
#ifdef MANGOSBOT_ZERO
    return target && target->IsCreature() && target->GetHealthPercent() < 25.0f && target->GetHealth() < bot->GetMaxHealth() / 2;
#else
    return false;
#endif
}

bool InsectSwarmTrigger::IsActive()
{
    return !DiesBeforeItBurns(bot, GetTarget()) && DebuffTrigger::IsActive();
}

bool MoonfireTrigger::IsActive()
{
    return !DiesBeforeItBurns(bot, GetTarget()) && DebuffTrigger::IsActive() && !GetTarget()->IsRooted();
}

bool EntanglingRootsKiteTrigger::IsActive() 
{ 
	if (!DebuffTrigger::IsActive())
		return false;

    if (AI_VALUE(uint8, "attackers count") > 3)
        return false;

	if (!GetTarget()->HasMana())
		return false;

    std::list<ObjectGuid> attackers = context->GetValue<std::list<ObjectGuid>>("attackers")->Get();
    for (std::list<ObjectGuid>::iterator i = attackers.begin(); i != attackers.end(); i++)
    {
        Unit* unit = ai->GetUnit(*i);
        if (!unit || !sServerFacade.IsAlive(unit))
            continue;

        if (ai->HasMyAura("entangling roots", unit))
            return false;
    }

    return !HasMaxDebuffs();
}

Value<ObjectGuid>* LifebloomTankTrigger::GetTargetValue()
{
    return context->GetValue<ObjectGuid>("party tank without lifebloom", "lifebloom");
}

bool FormInTheWayTrigger::IsActive()
{
    if (!bot->IsInDisallowedMountForm() || bot->IsInCombat() || ai->HasAura("prowl", bot))
        return false;

    GameObject* loot = ai->GetGameObject(AI_VALUE(LootObject, "loot target").guid);
    if (loot && sServerFacade.GetDistance2d(bot, loot) <= INTERACTION_DISTANCE)
        return true;

    if (AI_VALUE(bool, "travel target traveling"))
        return false;

    ObjectGuid const guid = AI_VALUE(GuidPosition, "rpg target");
    WorldObject* target = ai->GetWorldObject(guid);
    if (!target || guid.IsPlayer())
        return false;

    Creature* creature = ai->GetCreature(guid);
    return (!creature || sServerFacade.IsFriendlyTo(creature, bot)) && sServerFacade.GetDistance2d(bot, target) <= INTERACTION_DISTANCE;
}

bool RootedInFormTrigger::IsActive()
{
    if (!bot->HasAuraType(SPELL_AURA_MOD_ROOT) && !bot->HasAuraType(SPELL_AURA_MOD_DECREASE_SPEED))
        return false;

    Unit* target = ai->GetUnit(AI_VALUE(ObjectGuid, "current target"));
    return !target || !bot->CanReachWithMeleeAttack(target);
}
