#include "playerbot/playerbot.h"
#include "playerbot/strategy/values/AttackersValue.h"
#include "playerbot/strategy/values/PossibleAttackTargetsValue.h"
#include "MonitorCombat.h"
#include "CommandSetup.h"
#include "TestRegistry.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/ServerFacade.h"
#include "Grids/GridNotifiers.h"
#include "Grids/GridNotifiersImpl.h"
#include "Grids/CellImpl.h"
#include "playerbot/LootObjectStack.h"
#include "Loot/LootMgr.h"

using namespace ai;

bool MonitorCombatHp::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    uint8 hp = bot->GetHealthPercent();

    std::string valueName;
    std::string op;
    std::string valueStr;
    std::string parseMessage;
    if (TryParseComparisonValue(monitorStr, valueName, op, valueStr, parseMessage, GetName()) != TestResult::PASS)
        return false;

    uint32 threshold = 0;
    if (TryParseUInt32Strict(valueStr, threshold, parseMessage, GetName()) != TestResult::PASS)
        return false;

    if (op == "<")
        return hp < threshold;

    return hp > threshold;
}

bool MonitorNotInCombat::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    if (bot->IsInCombat())
    {
        ctx.combatSeen = true;
        return false;
    }

    return ctx.combatSeen;
}

bool MonitorAttacks::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    Unit* victim = bot->GetVictim();
    if (!victim || !ctx.focusMobGuid)
        return false;

    return (victim->GetObjectGuid() == ctx.focusMobGuid) == (monitorStr.find("focus") != std::string::npos);
}

bool MonitorWantsToHelp::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    return !bot->GetPlayerbotAI()->GetAiObjectContext()->GetValue<ObjectGuid>("help target")->Get().IsEmpty();
}

bool MonitorCombatMob::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    // monitorStr has "mob" prefix already stripped, e.g. " 11520 is dead => pass ..."
    size_t entryEnd = monitorStr.find("is dead");

    if (entryEnd == std::string::npos)
        return false;

    std::string entryStr = monitorStr.substr(0, entryEnd);

    // "any": one of them will do.
    const size_t anyPos = entryStr.find("any ");
    if (anyPos != std::string::npos)
        entryStr = entryStr.substr(anyPos + 4);
    uint32 entryId = atoi(entryStr.c_str());

    // Of a kind the test placed itself only those count, not another test's or their corpses.
    uint32 own = 0, ownDead = 0;
    for (ObjectGuid guid : ctx.spawnedMobs)
        if (Creature* mob = guid.GetEntry() == entryId ? bot->GetMap()->GetCreature(guid) : nullptr)
        {
            ++own;
            if (!mob->IsAlive())
                ++ownDead;
        }
    if (own)
        return anyPos != std::string::npos ? ownDead > 0 : ownDead == own;

    // Fast path: if focus mob tracking confirmed this entry dead
    if (ctx.focusMobKilled && ctx.focusMobEntry == entryId)
        return true;

    std::list<Creature*> creatures;
    MaNGOS::AnyUnitInObjectRangeCheck checker(bot, 500.0f);
    MaNGOS::CreatureListSearcher<MaNGOS::AnyUnitInObjectRangeCheck> searcher(creatures, checker);
    Cell::VisitAllObjects(bot, searcher, 500.0f);

    bool found = false;
    bool allDead = true;

    for (auto& creature : creatures)
    {
        if (creature->GetEntry() == entryId)
        {
            found = true;
            if (creature->IsAlive())
                allDead = false;
        }
    }

    // Also check map store if not found nearby
    if (!found)
    {
        auto& objectStore = bot->GetMap()->GetObjectsStore();
        for (auto itr = objectStore.begin<Creature>(); itr != objectStore.end<Creature>(); ++itr)
        {
            if (Creature* c = itr->second)
            {
                if (c->GetEntry() == entryId)
                {
                    found = true;
                    if (c->IsAlive())
                        allDead = false;
                    break;
                }
            }
        }
    }

    if (found && allDead)   
        return true;

    return false;
}

bool MonitorCombatMobHome::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    size_t entryEnd = monitorStr.find("is home");

    if (entryEnd == std::string::npos)
        return false;

    std::string entryStr = monitorStr.substr(0, entryEnd);
    uint32 entryId = atoi(entryStr.c_str());

    if (!entryId)
        return false;

    float threshold = 5.0f;
    size_t thresholdPos = monitorStr.find_first_not_of(' ', entryEnd + 7);
    if (thresholdPos != std::string::npos)
    {
        float parsed = atof(monitorStr.c_str() + thresholdPos);
        if (parsed > 0.0f)
            threshold = parsed;
    }

    std::list<Creature*> creatures;
    MaNGOS::AnyUnitInObjectRangeCheck checker(bot, 500.0f);
    MaNGOS::CreatureListSearcher<MaNGOS::AnyUnitInObjectRangeCheck> searcher(creatures, checker);
    Cell::VisitAllObjects(bot, searcher, 500.0f);

    auto& objectStore = bot->GetMap()->GetObjectsStore();
    bool found = false;
    bool foundAlive = false;
    bool anyCombat = false;
    bool tooFar = false;

    for (auto& creature : creatures)
    {
        if (creature->GetEntry() != entryId)
            continue;

        found = true;

        if (!creature->IsAlive())
            continue;

        foundAlive = true;

        if (creature->IsInCombat())
        {
            ctx.combatSeen = true;
            anyCombat = true;
        }
        else
        {
            float rx, ry, rz;
            creature->GetRespawnCoord(rx, ry, rz);
            if (creature->GetDistance2d(rx, ry, DIST_CALC_NONE) > threshold * threshold)
                tooFar = true;
        }
    }

    if (!found)
    {
        for (auto itr = objectStore.begin<Creature>(); itr != objectStore.end<Creature>(); ++itr)
        {
            Creature* creature = itr->second;
            if (!creature || creature->GetEntry() != entryId)
                continue;

            found = true;

            if (!creature->IsAlive())
                continue;

            foundAlive = true;

            if (creature->IsInCombat())
            {
                ctx.combatSeen = true;
                anyCombat = true;
            }
            else
            {
                float rx, ry, rz;
                creature->GetRespawnCoord(rx, ry, rz);
                if (creature->GetDistance2d(rx, ry, DIST_CALC_NONE) > threshold * threshold)
                    tooFar = true;
            }
        }
    }

    if (anyCombat || tooFar)
        return false;

    return foundAlive && ctx.combatSeen;
}

bool MonitorCombatPartyWiped::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    uint32 aliveCount = 0;
    for (auto itr = group->GetMemberSlots().begin(); itr != group->GetMemberSlots().end(); ++itr)
    {
        Player* member = sObjectMgr.GetPlayer(itr->guid);
        if (member && member->IsAlive())
            aliveCount++;
    }

    if (aliveCount == 0)
        return true;

    return false;
}

bool MonitorBossesCleared::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    if (!bot->IsInWorld() || bot->IsBeingTeleported())
        return false;

    const uint32 now = WorldTimer::getMSTime();
    const uint32 redirectAfter = 30 * IN_MILLISECONDS;

    std::vector<std::pair<std::string, uint32>> bosses;
    std::istringstream list(monitorStr.substr(0, monitorStr.find("=>")));
    std::string item;
    while (std::getline(list, item, ','))
    {
        const size_t colon = item.rfind(':');
        const size_t begin = item.find_first_not_of(' ');
        if (colon != std::string::npos)
            bosses.emplace_back(item.substr(begin, colon - begin), atoi(item.c_str() + colon + 1));
    }
    ctx.bossCount = bosses.size();

    uint32 nextBoss = 0;
    std::string nextLocation;
    Creature* nextCreature = nullptr;
    for (auto const& [location, entry] : bosses)
    {
        if (ctx.bossesKilled.count(entry))
            continue;

        // A host that died and released is outside, where a boss looks dead and gone.
        GuidPosition spawn;
        if (!TestRegistry::ParseLocation(location, spawn) || spawn.getMapId() != bot->GetMapId())
            return false;

        if (!ctx.bossesSeen.count(entry))
            bot->GetMap()->ForceLoadGrid(spawn.getX(), spawn.getY());

        Creature* boss = nullptr;
        auto& store = bot->GetMap()->GetObjectsStore();
        for (auto itr = store.begin<Creature>(); itr != store.end<Creature>(); ++itr)
        {
            if (itr->second && itr->second->GetEntry() == entry)
            {
                boss = itr->second;
                if (boss->IsAlive())
                    break;
            }
        }

        if (boss)
            ctx.bossesSeen.insert(entry);

        // Dead, or looted and gone.
        if (ctx.bossesSeen.count(entry) && (!boss || !boss->IsAlive()))
        {
            ctx.bossesKilled.insert(entry);
            CreatureInfo const* info = sObjectMgr.GetCreatureTemplate(entry);
            uint32 members = 0, alive = 0;
            if (Group* group = bot->GetGroup())
                for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                    if (Player* member = ref->getSource())
                    {
                        members++;
                        alive += member->IsAlive();
                    }
            sLog.outString("[TestBoss] %s | %s | %s killed (%u of %u) %us into the test; %u of %u alive, %u death(s) so far",
                ctx.testName.c_str(), bot->GetName(), info ? info->Name : "?", uint32(ctx.bossesKilled.size()), ctx.bossCount,
                (now - ctx.testStartTime) / IN_MILLISECONDS, alive, members, ctx.partyDeaths);
            continue;
        }

        if (!nextBoss)
        {
            nextBoss = entry;
            nextLocation = location;
            nextCreature = boss;
        }
    }

    if (!nextBoss)
        return !bosses.empty();

    if (nextBoss != ctx.currentBoss)
    {
        ctx.currentBoss = nextBoss;
        ctx.bossStartedAt = now;
        ctx.bossDirectedAt = 0;
    }

    // Send the host on, and again when it has lost its destination on the way.
    if (bot->IsAlive() && !bot->IsInCombat() && (!ctx.bossDirectedAt || now - ctx.bossDirectedAt >= redirectAfter))
    {
        PlayerbotAI* ai = bot->GetPlayerbotAI();
        AiObjectContext* context = ai->GetAiObjectContext();
        if (!ctx.bossDirectedAt || (!AI_VALUE(bool, "travel target traveling") && nextCreature && bot->GetDistance(nextCreature) > INTERACTION_DISTANCE))
        {
            std::string message;
            if (CommandSetupSetDestination().Execute(nextLocation, bot, ai, ctx, message) != TestResult::PASS)
                sLog.outError("[TestBoss] %s | %s | no way to %s: %s", ctx.testName.c_str(), bot->GetName(), nextLocation.c_str(), message.c_str());
        }
        ctx.bossDirectedAt = now;
    }

    return false;
}

bool MonitorNobodyAliveIn::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    const size_t begin = monitorStr.find_first_not_of(' ');
    const size_t end = monitorStr.find_last_not_of(' ', monitorStr.find("=>") - 1);
    GuidPosition location;
    if (!bot->GetGroup() || begin == std::string::npos || !TestRegistry::ParseLocation(monitorStr.substr(begin, end - begin + 1), location))
        return false;

    for (auto const& slot : bot->GetGroup()->GetMemberSlots())
    {
        Player* member = sObjectMgr.GetPlayer(slot.guid);
        if (member && member->IsAlive() && member->GetMapId() == location.getMapId())
            return false;
    }

    return true;
}

bool MonitorCombatDeadMobs::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    // Sweep a wide radius around the bot and latch every dead creature GUID into ctx. A corpse only
    // needs to be observed once: bots loot kills almost immediately, so simultaneous-corpses counts
    // collapse to 0-2 in sparse-start instances even though the party is killing continuously.
    std::list<Creature*> creatures;
    // GetDistance(..., DIST_CALC_NONE) returns the SQUARED distance, so the checker range must be
    // squared too; VisitAllObjects keeps the linear radius for the cell visit.
    MaNGOS::AnyUnitFulfillingConditionInRangeCheck checker(bot, [](Unit* u) { return !u->IsAlive(); }, 300.0f * 300.0f, DIST_CALC_NONE);
    MaNGOS::CreatureListSearcher<MaNGOS::AnyUnitFulfillingConditionInRangeCheck> searcher(creatures, checker);
    Cell::VisitAllObjects(bot, searcher, 300.0f);

    for (auto& creature : creatures)
    {
        if (!creature->IsAlive() && !creature->IsPet() && !creature->IsTotem())
            ctx.observedDeadMobs.insert(creature->GetObjectGuid());
    }

    uint32 deadCount = static_cast<uint32>(ctx.observedDeadMobs.size());

    std::string valueName;
    std::string op;
    std::string valueStr;
    std::string parseMessage;
    if (TryParseComparisonValue(monitorStr, valueName, op, valueStr, parseMessage, GetName()) != TestResult::PASS)
        return false;

    uint32 threshold = 0;
    if (TryParseUInt32Strict(valueStr, threshold, parseMessage, GetName()) != TestResult::PASS)
        return false;

    if (op == ">")
        return deadCount > threshold;

    return deadCount < threshold;

}

bool MonitorCombatFightsClose::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    std::string valueName, op, valueStr, message;
    uint32 seconds = 0;
    if (TryParseComparisonValue(monitorStr, valueName, op, valueStr, message, GetName()) != TestResult::PASS ||
        TryParseUInt32Strict(valueStr, seconds, message, GetName()) != TestResult::PASS)
        return false;

    Unit* victim = bot->GetVictim();
    const uint32 now = WorldTimer::getMSTime();
    if (!victim || !victim->IsAlive() || !bot->hasUnitState(UNIT_STAT_MELEE_ATTACKING) || !bot->CanReachWithMeleeAttack(victim))
    {
        ctx.meleeSince = 0;
        return false;
    }

    if (!ctx.meleeSince)
        ctx.meleeSince = now;
    return WorldTimer::getMSTimeDiff(ctx.meleeSince, now) > seconds * IN_MILLISECONDS;
}

bool MonitorCombatBolts::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    const uint32 now = WorldTimer::getMSTime();
    Unit* victim = bot->GetVictim();
    if (!victim || !victim->IsAlive() || !bot->CanReachWithMeleeAttack(victim))
        ctx.reachSince = 0;
    else if (!ctx.reachSince)
        ctx.reachSince = now;

    Spell* spell = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    Unit* target = spell && spell->GetCastTime() ? spell->m_targets.getUnitTarget() : nullptr;
    if (!target || !bot->CanAttack(target))
        return false;

    if (monitorStr.find("far") != std::string::npos)
        return bot->GetDistance(target) > 8.0f;

    // The mob may walk in during the cast: only one that began with it there counts.
    return target == victim && ctx.reachSince && WorldTimer::getMSTimeDiff(ctx.reachSince, now) > uint32(spell->GetCastTime()) + 500;
}

bool MonitorCombatFrostShock::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    PlayerbotAI* ai = bot->GetPlayerbotAI();
    Unit* victim = bot->GetVictim();
    if (!ai || !victim || !ai->HasMyAura("frost shock", victim))
    {
        ctx.frostShockSeen = false;
        return false;
    }

    // Only as it lands: Flame Shock may run out before the slow does.
    const bool with = monitorStr.find("without") == std::string::npos, flame = ai->HasMyAura("flame shock", victim);
    if (with)
        return flame;
    const bool fresh = !ctx.frostShockSeen;
    ctx.frostShockSeen = true;
    return fresh && !flame;
}

bool MonitorCombatWeaponImbued::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    Item* weapon = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    return weapon && weapon->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT);
}

bool MonitorSecondPulled::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    if (ctx.spawnedMobs.empty() || !ctx.ambusher || !*ctx.ambusher)
        return false;

    PlayerbotAI* ai = bot->GetPlayerbotAI();
    Unit* first = ai->GetUnit(ctx.spawnedMobs.front());
    Unit* ambusher = ai->GetUnit(*ctx.ambusher);
    return first && ambusher && ambusher->IsAlive() && (!first->IsAlive() || first->IsInCombat());
}

bool MonitorWastedDot::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    for (ObjectGuid const& guid : ctx.spawnedMobs)
        if (Creature* mob = bot->GetMap()->GetCreature(guid); mob && mob->IsAlive() && mob->GetHealthPercent() < 20.0f)
            for (char const* spell : { "insect swarm", "moonfire" })
                if (Aura* aura = bot->GetPlayerbotAI()->GetAura(spell, mob); aura && aura->GetHolder()->GetAuraDuration() > 10500)
                    return true;
    return false;
}

bool MonitorAmbusherDead::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    Unit* ambusher = ctx.ambusher && *ctx.ambusher ? bot->GetPlayerbotAI()->GetUnit(*ctx.ambusher) : nullptr;
    return ambusher && !ambusher->IsAlive();
}

bool MonitorInterrupts::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    const size_t more = monitorStr.find('>');
    return more != std::string::npos && bot->GetPlayerbotAI()->castWatch.interrupted > uint32(atoi(monitorStr.c_str() + more + 1));
}

bool MonitorCasts::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    PlayerbotAI* ai = bot->GetPlayerbotAI();
    if (!ai || !bot->IsInCombat())
        return false;

    std::string wanted = monitorStr.substr(0, monitorStr.find("=>"));
    wanted.erase(0, wanted.find_first_not_of(' '));
    wanted.erase(wanted.find_last_not_of(' ') + 1);

    return ai->GetAiObjectContext()->GetValue<time_t>("last spell cast time", wanted)->Get() > 0;
}

bool MonitorMobHindered::IsHindered(Unit* mob)
{
    return mob->HasAuraType(SPELL_AURA_MOD_DECREASE_SPEED) || mob->HasAuraType(SPELL_AURA_MOD_STUN) || mob->HasAuraType(SPELL_AURA_MOD_ROOT) ||
        mob->HasAuraType(SPELL_AURA_PREVENTS_FLEEING);
}

bool MonitorMobHindered::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    for (ObjectGuid const& guid : ctx.spawnedMobs)
        if (Creature* mob = bot->GetMap()->GetCreature(guid))
            if (mob->IsAlive() && mob->GetHealthPercent() <= 30.0f && IsHindered(mob))
                return true;
    return false;
}

bool MonitorMobRunsFree::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    const uint32 now = WorldTimer::getMSTime();
    for (ObjectGuid const& guid : ctx.spawnedMobs)
        if (Creature* mob = bot->GetMap()->GetCreature(guid))
            if (mob->IsAlive() && mob->IsInPanic() && !MonitorMobHindered::IsHindered(mob))
            {
                if (!ctx.runsFreeSince)
                    ctx.runsFreeSince = now;
                return WorldTimer::getMSTimeDiff(ctx.runsFreeSince, now) > 3000;
            }
    ctx.runsFreeSince = 0;
    return false;
}

bool MonitorLootsWeak::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    PlayerbotAI* ai = bot->GetPlayerbotAI();
    const int strength = ai ? ai->GetAiObjectContext()->GetValue<int>("manual int", "strength at last loot")->Get() : 0;
    return strength && strength < atoi(monitorStr.c_str());
}

bool MonitorLootGivenUp::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    AiObjectContext* context = bot->GetPlayerbotAI()->GetAiObjectContext();
    return AI_VALUE(LootObjectStack*, "available loot")->CountGivenUp() > 0;
}

bool MonitorSpawnedMobLooted::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    return std::any_of(ctx.spawnedMobs.begin(), ctx.spawnedMobs.end(), [bot](ObjectGuid guid)
    {
        Creature* creature = bot->GetMap()->GetAnyTypeCreature(guid);
        return creature && !creature->IsAlive() && creature->IsTappedBy(bot) && (!creature->HasFlag(UNIT_DYNAMIC_FLAGS, UNIT_DYNFLAG_LOOTABLE) ||
            (creature->m_loot && !creature->m_loot->GetGoldAmount() && creature->GetCreatureInfo()->MinLootGold > 0));
    });
}

bool MonitorSkill::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    uint32 skill = 0, value = 0;
    return sscanf(monitorStr.c_str(), " %u > %u", &skill, &value) == 2 && bot->GetSkillValue(skill) > value;
}

bool MonitorHelpPartyDone::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    const uint32 quest = std::strtoul(monitorStr.c_str(), nullptr, 10);
    return bot->GetQuestStatus(quest) == QUEST_STATUS_COMPLETE && !bot->GetGroup();
}

bool MonitorSpawnedMobDead::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    return std::any_of(ctx.spawnedMobs.begin(), ctx.spawnedMobs.end(), [bot](ObjectGuid guid)
    {
        Creature* creature = bot->GetMap()->GetAnyTypeCreature(guid);
        return creature && !creature->IsAlive() && creature->IsTappedBy(bot);
    });
}

bool MonitorAllSpawnedDead::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    return !ctx.spawnedMobs.empty() && std::all_of(ctx.spawnedMobs.begin(), ctx.spawnedMobs.end(), [bot](ObjectGuid guid)
    {
        Creature* creature = bot->GetMap()->GetAnyTypeCreature(guid);
        return creature && !creature->IsAlive();
    });
}

bool MonitorTankHolds::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    char op = 0;
    uint32 percent = 0, seconds = 0;
    if (sscanf(monitorStr.c_str(), " %c %u for %u", &op, &percent, &seconds) != 3 || ctx.spawnedMobs.empty())
        return false;

    // Two of these monitors look in the same tick: only the first one adds the time.
    const uint32 now = WorldTimer::getMSTime();
    Creature* creature = bot->GetMap()->GetAnyTypeCreature(ctx.spawnedMobs.front());
    Unit* victim = creature && creature->IsAlive() ? creature->GetVictim() : nullptr;
    if (victim && ctx.heldLookedAt && now > ctx.heldLookedAt)
    {
        ctx.fightMs += now - ctx.heldLookedAt;
        // Below "medium mana" a paladin does without Consecration.
        if (bot->GetPowerType() == POWER_MANA && bot->GetPowerPercent(POWER_MANA) < sPlayerbotAIConfig.mediumMana)
            ctx.lowManaMs += now - ctx.heldLookedAt;
        if (victim == bot)
            ctx.heldMs += now - ctx.heldLookedAt;
        else if (ctx.heldVictim != victim->GetObjectGuid())
            sLog.outString("[TestAction] %s | the creature went to %s %u s into the fight", ctx.testName.c_str(), victim->GetName(), ctx.fightMs / 1000);
        ctx.heldVictim = victim->GetObjectGuid();
    }
    ctx.heldLookedAt = now;

    // The opening is where a tank loses a creature: who has how much threat. Also when it loses health far too fast.
    const bool collapses = victim && ctx.lastHealth - creature->GetHealthPercent() > 4.0f;
    if (creature)
        ctx.lastHealth = creature->GetHealthPercent();
    if (victim && (collapses || (ctx.fightMs < 30000 && ctx.fightMs / 2000 != ctx.threatLoggedAt)))
    {
        ctx.threatLoggedAt = ctx.fightMs / 2000;
        std::ostringstream out;
        for (HostileReference* ref : creature->getThreatManager().getThreatList())
            if (Unit* unit = ref->getTarget())
                out << " " << unit->GetName() << (unit == bot ? "(tank)" : "") << "/" << uint32(unit->getClass()) << "=" << int32(ref->getThreat());
        sLog.outString("[TestAction] %s | %u s, tank in form %u with %u rage:%s", ctx.testName.c_str(), ctx.fightMs / 1000, uint32(bot->GetShapeshiftForm()),
            bot->GetPower(POWER_RAGE) / 10, out.str().c_str());
    }

    if (victim && bot->GetPowerType() == POWER_MANA && ctx.fightMs / 5000 != ctx.manaLoggedAt)
    {
        ctx.manaLoggedAt = ctx.fightMs / 5000;
        ctx.lowestMana = std::min(ctx.lowestMana, uint32(bot->GetPowerPercent(POWER_MANA)));
        std::string effects;
        for (auto const& [id, holder] : bot->GetSpellAuraHolderMap())
            if (holder->GetCasterGuid() == bot->GetObjectGuid() && !holder->IsPassive())
                effects += std::string(" ") + holder->GetSpellProto()->SpellName[0] + ",";
        sLog.outString("[TestAction] %s | %u s: %u%% health, %u of %u mana, %s;%s", ctx.testName.c_str(), ctx.fightMs / 1000, uint32(bot->GetHealthPercent()),
            bot->GetPower(POWER_MANA), bot->GetMaxPower(POWER_MANA), bot->IsTanking() ? "tanking" : "NOT set up to tank", effects.c_str());
    }

    if (ctx.fightMs < seconds * 1000)
        return false;

    if (op == '>' && bot->GetPowerType() == POWER_MANA)
        sLog.outString("[TestAction] %s | mana: lowest %u%%, below %u%% for %u of %u s", ctx.testName.c_str(), ctx.lowestMana, sPlayerbotAIConfig.mediumMana,
            ctx.lowManaMs / 1000, ctx.fightMs / 1000);

    const uint32 held = uint32(uint64(ctx.heldMs) * 100 / ctx.fightMs);
    if (op == '>')
        sLog.outString("[TestAction] %s | on the tank for %u%% of %u s, the creature at %u%% health", ctx.testName.c_str(), held, ctx.fightMs / 1000,
            creature ? uint32(creature->GetHealthPercent()) : 0);
    return op == '>' ? held > percent : held <= percent;
}

bool MonitorTankGathers::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    char op = 0;
    uint32 limit = 0, seconds = 0;
    const int read = sscanf(monitorStr.c_str(), " %c %u for %u", &op, &limit, &seconds);
    if (read < 2 || (op == '<' && read != 3) || ctx.spawnedMobs.size() < 2)
        return false;

    // Two of these monitors look in the same tick: only the first one adds the time.
    const uint32 now = WorldTimer::getMSTime();
    if (!ctx.joinedAt)
        ctx.joinedAt = ctx.joinedLookedAt = now;

    uint32 longest = 0;
    for (size_t i = 1; i < ctx.spawnedMobs.size(); ++i)
    {
        TestContext::Joined& joined = ctx.joined[ctx.spawnedMobs[i]];
        Creature* creature = bot->GetMap()->GetAnyTypeCreature(ctx.spawnedMobs[i]);
        if (Unit* victim = creature && creature->IsAlive() ? creature->GetVictim() : nullptr)
        {
            // A stunned or gouged one hits nobody and can't change its victim either: that time is counted apart.
            const bool held = creature->IsCrowdControlled();
            if (victim != bot && held)
            {
                if (!joined.heldMs || joined.heldVictim != victim->GetObjectGuid())
                {
                    std::string effects;
                    for (auto const& [id, holder] : creature->GetSpellAuraHolderMap())
                        effects += std::string(effects.empty() ? "" : ", ") + holder->GetSpellProto()->SpellName[0];
                    sLog.outString("[TestAction] %s | creature %u is held on %s, with %s", ctx.testName.c_str(), uint32(i), victim->GetName(), effects.c_str());
                }
                joined.heldVictim = victim->GetObjectGuid();
                joined.heldMs += now - ctx.joinedLookedAt;
            }
            else if (victim != bot)
            {
                joined.looseMs += now - ctx.joinedLookedAt;

                // Why it is still loose, once a second.
                if (PlayerbotAI* ai = bot->GetPlayerbotAI(); ai && joined.looseMs / 1000 != joined.looseLogged)
                {
                    joined.looseLogged = joined.looseMs / 1000;
                    auto number = [&](char const* value) { return int32(std::find(ctx.spawnedMobs.begin(), ctx.spawnedMobs.end(),
                        ai->GetAiObjectContext()->GetValue<ObjectGuid>(value)->Get()) - ctx.spawnedMobs.begin()); };
                    sLog.outString("[TestAction] %s | creature %u loose %u s, %.0f yd off, threat %.0f to the tank's %.0f; the tank is on %d, wants %d, taunt %s",
                        ctx.testName.c_str(), uint32(i), joined.looseLogged, bot->GetDistance(creature), creature->getThreatManager().getThreat(victim),
                        creature->getThreatManager().getThreat(bot), number("current target"), number("tank target"),
                        bot->IsSpellReady(355) ? "ready" : "not ready");

                    AiObjectContext* context = ai->GetAiObjectContext();
                    auto listed = [&](char const* value) { const auto list = AI_VALUE(std::list<ObjectGuid>, value);
                        return std::find(list.begin(), list.end(), creature->GetObjectGuid()) != list.end() ? "yes" : "no"; };
                    std::string effects;
                    for (auto const& [id, holder] : creature->GetSpellAuraHolderMap())
                        effects += std::string(" ") + holder->GetSpellProto()->SpellName[0] + ",";
                    sLog.outString("[TestAction] %s | creature %u: attacker %s, attack target %s, valid %d/%d, cc %d/%d, shared %d;%s", ctx.testName.c_str(), uint32(i),
                        listed("attackers"), listed("possible attack targets"), AttackersValue::IsValid(creature, bot), PossibleAttackTargetsValue::IsValid(creature, bot),
                        PossibleAttackTargetsValue::HasBreakableCC(creature, bot), PossibleAttackTargetsValue::HasUnBreakableCC(creature, bot),
                        context->HasValue("::"), effects.c_str());
                }
            }
            if (joined.victim != victim->GetObjectGuid())
                sLog.outString("[TestAction] %s | %.1f s: joining creature %u is on %s (class %u, %u%% health), loose for %.1f s and held for %.1f s so far; tank at %u%% health with %u rage",
                    ctx.testName.c_str(), (now - ctx.joinedAt) / 1000.0f, uint32(i), victim == bot ? "the tank" : victim->GetName(), uint32(victim->getClass()),
                    uint32(victim->GetHealthPercent()), joined.looseMs / 1000.0f, joined.heldMs / 1000.0f, uint32(bot->GetHealthPercent()), bot->GetPower(POWER_RAGE) / 10);
            joined.victim = victim->GetObjectGuid();
        }
        longest = std::max(longest, joined.looseMs);
    }
    ctx.joinedLookedAt = now;

    if (op == '>')
        return longest > limit * 1000;

    if (now - ctx.joinedAt < seconds * 1000)
        return false;

    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (Player* member = ref->getSource(); member && !member->IsAlive())
            {
                sLog.outString("[TestAction] %s | %s (class %u) died", ctx.testName.c_str(), member->GetName(), uint32(member->getClass()));
                return false;
            }

    sLog.outString("[TestAction] %s | no joining creature was loose for longer than %.1f s", ctx.testName.c_str(), longest / 1000.0f);
    return longest < limit * 1000;
}

bool MonitorCombatTargetSwitches::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    uint32 count = 0;
    return bot->GetPlayerbotAI() && sscanf(monitorStr.c_str(), " > %u", &count) == 1 && bot->GetPlayerbotAI()->GetTargetSwitches() > count;
}

bool MonitorCombatLetGo::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    const ObjectGuid victim = bot->GetVictim() ? bot->GetVictim()->GetObjectGuid() : ObjectGuid();
    // When the combat of the fight before runs out, the server ends any attack, a player's too.
    const bool leftCombat = ctx.wasInCombat && !bot->IsInCombat();
    ctx.wasInCombat = bot->IsInCombat();
    if (ctx.lastVictim && ctx.lastVictim != victim && !leftCombat)
        if (Creature* before = bot->GetMap()->GetCreature(ctx.lastVictim))
            if (before->IsAlive() && std::find(ctx.spawnedMobs.begin(), ctx.spawnedMobs.end(), ctx.lastVictim) != ctx.spawnedMobs.end())
            {
                ++ctx.letGo;
                sLog.outString("[TestAction] Bot %s let go of %s (%u%% health, stunned %d) for %s", bot->GetName(), before->GetName(),
                    uint32(before->GetHealthPercent()), before->IsStunned(), bot->GetVictim() ? bot->GetVictim()->GetGuidStr().c_str() : "nothing");
            }
    ctx.lastVictim = victim;

    uint32 count = 0;
    return sscanf(monitorStr.c_str(), " > %u", &count) == 1 && ctx.letGo > count;
}

bool MonitorCombatTankTargetLoose::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    if (ctx.tankTargetLoose)
        return true;

    PlayerbotAI* ai = bot->GetPlayerbotAI();
    if (!ai)
        return false;

    ObjectGuid guid = ai->GetAiObjectContext()->GetValue<ObjectGuid>("tank target")->Get();
    Unit* target = ai->GetUnit(guid);
    if (!target || !target->IsInWorld() || target->IsPlayer())
    {
        if (!ctx.tankTargetLogged)
        {
            ctx.tankTargetLogged = true;
            sLog.outString("[TestAction] Bot %s tank target value is empty", bot->GetName());
        }
        return false;
    }

    Unit* victim = target->GetVictim();
    if (!victim || victim == bot || !victim->IsPlayer())
    {
        if (!ctx.tankTargetLogged)
        {
            ctx.tankTargetLogged = true;
            sLog.outString("[TestAction] Bot %s tank target %s has victim %s", bot->GetName(), target->GetName(),
                victim ? victim->GetName() : "none");
        }
        return false;
    }

    ctx.tankTargetLoose = true;
    sLog.outString("[TestAction] Bot %s tank target %s is on %s, not on the bot (loose mob picked)",
        bot->GetName(), target->GetName(), victim->GetName());
    return true;
}

bool MonitorCombatPartyXp::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    if (!ctx.partyXpCaptured)
        return false;

    uint64 current = GetPartyXpTotal(bot);
    uint64 start = ctx.partyXpStart;
    // Members can leave (or be logged out) mid-run and drop the summed total below the baseline.
    uint64 gained = current > start ? current - start : 0;

    std::string valueName;
    std::string op;
    std::string valueStr;
    std::string parseMessage;
    if (TryParseComparisonValue(monitorStr, valueName, op, valueStr, parseMessage, GetName()) != TestResult::PASS)
        return false;

    uint32 threshold = 0;
    if (TryParseUInt32Strict(valueStr, threshold, parseMessage, GetName()) != TestResult::PASS)
        return false;

    if (op == ">")
        return gained > threshold;

    return gained < threshold;
}

bool MonitorCombatMobDistance::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    if (!ctx.focusMobGuid || !bot->IsInWorld() || !bot->GetMap())
        return false;

    Creature* focus = bot->GetMap()->GetCreature(ctx.focusMobGuid);
    if (!focus || !focus->IsInWorld())
        return false;

    std::string valueName;
    std::string op;
    std::string valueStr;
    std::string parseMessage;
    if (TryParseComparisonValue(monitorStr, valueName, op, valueStr, parseMessage, GetName()) != TestResult::PASS)
        return false;

    float threshold = 0.0f;
    if (TryParseFloatStrict(valueStr, threshold, parseMessage, GetName()) != TestResult::PASS)
        return false;

    float dist = bot->GetDistance(focus);

    if (op == ">")
        return dist > threshold;

    if (op == "<")
        return dist < threshold;

    return false;
}

bool MonitorCombatGroupDistance::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    Group* group = bot->GetGroup();
    if (!group || !bot->IsInWorld())
        return false;

    std::string valueName;
    std::string op;
    std::string valueStr;
    std::string parseMessage;
    if (TryParseComparisonValue(monitorStr, valueName, op, valueStr, parseMessage, GetName()) != TestResult::PASS)
        return false;

    float threshold = 0.0f;
    if (TryParseFloatStrict(valueStr, threshold, parseMessage, GetName()) != TestResult::PASS)
        return false;

    float nearest = -1.0f;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->getSource();
        if (!member || member == bot || !member->IsInWorld() || !sServerFacade.IsAlive(member))
            continue;

        if (member->GetMapId() != bot->GetMapId())
            continue;

        float dist = bot->GetDistance(member);
        if (nearest < 0.0f || dist < nearest)
            nearest = dist;
    }

    if (nearest < 0.0f)
        return false;

    if (op == ">")
        return nearest > threshold;

    if (op == "<")
        return nearest < threshold;

    return false;
}