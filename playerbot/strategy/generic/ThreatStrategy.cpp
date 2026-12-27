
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

// Whirlwind, Cleave, Multi-Shot, Blizzard: it harms more than the target. A Frost Nova or a fear is there to get away.
static bool HitsSeveral(SpellEntry const* spell)
{
    for (AuraType control : { SPELL_AURA_MOD_ROOT, SPELL_AURA_MOD_FEAR, SPELL_AURA_MOD_STUN, SPELL_AURA_MOD_CONFUSE })
        if (IsSpellHaveAura(spell, control))
            return false;

    return IsAreaOfEffectSpell(spell) || std::any_of(std::begin(spell->EffectChainTarget), std::end(spell->EffectChainTarget), [](uint32 targets) { return targets > 1; });
}

// Whether a creature that the tank does not hold firmly stands where such a spell would hit it.
static bool WouldDrawOthers(Player* bot, PlayerbotAI* ai, Unit* target)
{
    AiObjectContext* context = ai->GetAiObjectContext();
    for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "attackers"))
    {
        Unit* other = ai->GetUnit(guid);
        if (!other || other == target || !other->IsCreature() || !sServerFacade.IsAlive(other) || !other->GetVictim() ||
            (!other->IsWithinDist(target, 10.0f) && !other->IsWithinDist(bot, 10.0f)))
            continue;

        if (!ThreatValue::HasTankLead(ai, other) || ThreatValue::GetThreat(bot, other) >= 0.8f * ThreatValue::GetTankThreat(ai, other))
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

    // The caution below looks at the target alone: a fury warrior took two elites off a bear with what it did to the ones
    // beside it (2026-12-27). There is always something else to do, so this one has no time limit.
    if (HitsSeveral(spell) && WouldDrawOthers(bot, ai, target) && HasTankNear(bot, ai, target))
        return 0.0f;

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
