
#include "playerbot/playerbot.h"
#include "ThreatStrategy.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/actions/GenericSpellActions.h"
#include "playerbot/strategy/values/ThreatValues.h"

using namespace ai;

// Whether the group has a tank that can take the creature: alive and close by.
static bool HasTankNear(Player* bot, PlayerbotAI* ai, Unit* target)
{
    Group* group = bot->GetGroup();
    for (GroupReference* ref = group ? group->GetFirstMember() : nullptr; ref; ref = ref->next())
    {
        Player* member = ref->getSource();
        if (member && member != bot && ai->IsSafe(member) && member->GetMapId() == target->GetMapId() && sServerFacade.IsAlive(member) &&
            ai->IsTank(member) && member->IsWithinDist(target, 40.0f))
            return true;
    }

    return false;
}

float ThreatMultiplier::GetValue(Action* action)
{
    if (!action || !bot->GetGroup())
        return 1.0f;

    const ActionThreatType type = action->getThreatType();
    if (type == ActionThreatType::ACTION_THREAT_NONE || type == ActionThreatType::ACTION_THREAT_LOW)
        return 1.0f;

    // Only what harms a creature is held back. Heals, buffs, Feint and Kick count as threat here too.
    CastSpellAction* cast = dynamic_cast<CastSpellAction*>(action);
    if (!cast || dynamic_cast<CastPetSpellAction*>(action))
        return 1.0f;

    const SpellEntry* spell = sServerFacade.LookupSpellInfo(cast->GetSpellID());
    if (!spell || IsPositiveSpell(spell) || IsSpellHaveEffect(spell, SPELL_EFFECT_INTERRUPT_CAST))
        return 1.0f;

    Unit* target = ai->GetUnit(AI_VALUE(ObjectGuid, "current target"));
    if (!target || target->IsPlayer() || ai->IsTank(bot))
        return 1.0f;

    const bool tooMuch = AI_VALUE2(bool, "trigger active", "high threat") ||
        (type == ActionThreatType::ACTION_THREAT_AOE && AI_VALUE2(uint8, "threat", "aoe") >= 50);
    const bool noLead = !ThreatValue::HasTankLead(ai, target);
    if ((!tooMuch && !noLead) || !HasTankNear(bot, ai, target))
    {
        waitingSince = 0;
        return 1.0f;
    }

    // The tank gets a few seconds to take a creature it has no lead on yet, or one that is on the bot. If it doesn't, the bot
    // fights rather than stand there and be hit. They count from when the creature is in the fight: a pull takes its time too,
    // and a rogue that waited through it opened from stealth before the tank had struck once.
    if (noLead || target->GetVictim() == bot)
    {
        const time_t now = time(nullptr);
        if (!waitingSince || waitingFor != target->GetObjectGuid())
        {
            waitingSince = now;
            engagedSince = 0;
            waitingFor = target->GetObjectGuid();
        }
        if (!engagedSince && target->GetVictim())
            engagedSince = now;
        if ((engagedSince && now - engagedSince >= 8) || now - waitingSince >= 20)
            return 1.0f;
    }
    else
        waitingSince = 0;

    return 0.0f;
}

void ThreatStrategy::InitCombatMultipliers(std::list<Multiplier*> &multipliers)
{
    multipliers.push_back(new ThreatMultiplier(ai));
}
