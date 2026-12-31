
#include "playerbot/playerbot.h"
#include "ShamanTriggers.h"
#include "playerbot/strategy/values/SnareTargetValue.h"
#include "ShamanActions.h"

using namespace ai;

bool EarthbindBeforeFrostShockTrigger::IsActive()
{
    Unit* target = ai->GetUnit(AI_VALUE(ObjectGuid, "current target"));
    return target && !AI_VALUE2(uint32, "spell id", "frost shock") && AI_VALUE2(uint32, "spell id", "earthbind totem") &&
        bot->GetDistance(target) < 8.0f && SnareTargetValue::IsAboutToRun(target);
}

std::list<std::string> ShamanWeaponTrigger::spells;

bool ShamanWeaponTrigger::IsActive()
{
    if (spells.empty())
    {
        spells.push_back("frostbrand weapon");
        spells.push_back("rockbiter weapon");
        spells.push_back("flametongue weapon");
        spells.push_back("earthliving weapon");
        spells.push_back("windfury weapon");
    }

    for (std::list<std::string>::iterator i = spells.begin(); i != spells.end(); ++i)
    {
        uint32 spellId = AI_VALUE2(uint32, "spell id", spell);
        if (!spellId)
            continue;

        if (AI_VALUE2(Item*, "item for spell", spellId))
            return true;
    }

    return false;
}

bool WindShearInterruptSpellTrigger::IsActive()
{
    if (!InterruptSpellTrigger::IsActive())
        return false;

    ai->castWatch.who = GetTarget()->GetObjectGuid();
    ai->castWatch.seenAt = time(nullptr);
    return true;
}

// All shocks share a cooldown of six seconds, and casters begin a new spell every four or so. Earth Shock hurts as much when it
// stops one of them, so it is worth the wait.
static bool KeepsShockForCast(PlayerbotAI* ai, Unit* target)
{
#ifdef MANGOSBOT_TWO
    return false;
#else
    return target && ai->castWatch.who == target->GetObjectGuid() && time(nullptr) - ai->castWatch.seenAt < 10;
#endif
}

bool ShockTrigger::IsActive()
{
    if (KeepsShockForCast(ai, GetTarget()))
        return false;

    // They share a cooldown: Frost Shock is for the creature that will run.
    if (AI_VALUE2(uint32, "spell id", "frost shock") && SnareTargetValue::IsAboutToRun(GetTarget(), SnareTargetValue::SAVE_AHEAD))
        return false;

    return SpellTrigger::IsActive() && !ai->HasAnyAuraOf(GetTarget(), "frost shock", "earth shock", "flame shock", NULL) && !HasMaxDebuffs();
}

bool FlameShockTrigger::IsActive()
{
    if (KeepsShockForCast(ai, GetTarget()))
        return false;

#ifdef MANGOSBOT_ZERO
    // Most of what it does comes over twelve seconds, which a creature nearly dead does not have.
    if (Unit* target = GetTarget(); target && target->IsCreature() && target->GetHealthPercent() < 25.0f && target->GetHealth() < bot->GetMaxHealth() / 2)
        return false;
#endif

    return SpellTrigger::IsActive() && !ai->HasAnyAuraOf(GetTarget(), "flame shock", NULL) && !HasMaxDebuffs();
}

bool LightningShieldTrigger::IsActive()
{
    // Its charges go fast in a fight, and heals and shocks come first.
    return AI_VALUE2(uint8, "mana", "self target") >= sPlayerbotAIConfig.mediumMana && BuffTrigger::IsActive();
}

bool EarthShockAfterStormstrikeTrigger::IsActive()
{
    Unit* target = GetTarget();
    if (!target || !target->IsAlive() || !ai->HasMyAura("stormstrike", target) || KeepsShockForCast(ai, target))
        return false;

    return !AI_VALUE2(uint32, "spell id", "frost shock") || !SnareTargetValue::IsAboutToRun(target, SnareTargetValue::SAVE_AHEAD);
}

bool ShockWhileFlameShockBurnsTrigger::IsActive()
{
    Unit* target = GetTarget();
    if (!target || !target->IsAlive() || KeepsShockForCast(ai, target))
        return false;

    // A second shock while the first burns cost more mana than that one, for less damage. For a creature that will run or that casts there
    // are rules of their own (2026-12-31, the user's choice).
    return (target->IsPlayer() && ai->HasMyAura("flame shock", target)) || !AI_VALUE2(uint32, "spell id", "flame shock") || target->IsImmuneToDamage(SPELL_SCHOOL_MASK_FIRE);
}

bool EnemyFarOffForBoltTrigger::IsActive()
{
    Unit* target = ai->GetUnit(AI_VALUE(ObjectGuid, "current target"));
    if (!target || !target->IsAlive() || (target->GetVictim() && target->GetVictim() != bot))
        return false;

    // Also from beyond its range: the bot then goes only as near as that. Once it runs for melee it can't cast. Without the mana
    // it would stay there.
    const SpellEntry* bolt = sServerFacade.LookupSpellInfo(AI_VALUE2(uint32, "spell id", "lightning bolt"));
    return bolt && bot->GetPower(POWER_MANA) >= bolt->manaCost && bot->GetDistance(target, true, DIST_CALC_COMBAT_REACH) > 8.0f;
}

bool WaterWalkingTrigger::IsActive()
{
    return bot->HasItemCount(ItemUsageValue::FISH_OIL, 1) && !bot->IsMounted() && !bot->IsTaxiFlying() && !bot->GetTransport() &&
        BuffTrigger::IsActive() && GetSwimAhead() >= LONG_SWIM;
}

float WaterWalkingTrigger::GetSwimAhead()
{
    // The path keeps the points that the bot has passed: the way back to the first one is no swim ahead.
    TravelPath& lastPath = AI_VALUE(LastMovement&, "last movement").lastPath;
    if (lastPath.empty())
        return 0.0f;

    const std::vector<PathNodePoint> path = lastPath.GetPathAhead(bot);
    if (path.empty())
        return 0.0f;

    // Down there Water Walking is of no use.
    WorldPosition end = path.back().point;
    if (end.getMapId() == bot->GetMapId() && end.isUnderWater())
        return 0.0f;

    TerrainInfo const* terrain = bot->GetTerrain();
    auto isDeep = [&](float x, float y, float z)
    {
        GridMapLiquidData liquid;
        return terrain->getLiquidStatus(x, y, z, MAP_LIQUID_TYPE_WATER | MAP_LIQUID_TYPE_OCEAN, &liquid) != LIQUID_MAP_NO_WATER &&
            liquid.level - liquid.depth_level > 1.6f && z - liquid.level < 5.0f;
    };

    constexpr float step = 4.0f;
    float swim = 0.0f, dry = 0.0f;
    WorldPosition last(bot);
    for (PathNodePoint const& node : path)
    {
        WorldPosition const& next = node.point;
        if (next.getMapId() != last.getMapId() || (node.type != PathNodeType::NODE_PATH && node.type != PathNodeType::NODE_NODE && node.type != PathNodeType::NODE_PREPATH))
            break;

        const uint32 steps = std::max(1u, uint32(std::ceil(last.distance(next) / step)));
        const float length = last.distance(next) / steps;
        for (uint32 i = 1; i <= steps; ++i)
        {
            const float part = float(i) / steps;
            if (isDeep(last.getX() + (next.getX() - last.getX()) * part, last.getY() + (next.getY() - last.getY()) * part,
                last.getZ() + (next.getZ() - last.getZ()) * part))
            {
                swim += length;
                dry = 0.0f;
                if (swim >= LONG_SWIM)
                    return swim;
            }
            else if ((dry += length) > 12.0f) // Not there yet, or ashore again.
                return swim;
        }
        last = next;
    }

    return swim;
}
