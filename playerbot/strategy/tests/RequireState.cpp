#include "playerbot/playerbot.h"
#include "playerbot/TripDanger.h"
#include <sstream>
#include "RequireState.h"
#include "playerbot/strategy/values/ItemUsageValue.h"
#include "playerbot/AiFactory.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/LootObjectStack.h"
#include "playerbot/strategy/actions/ChooseTravelTargetAction.h"
#include "playerbot/strategy/values/QuestValues.h"

using namespace ai;

TestResult RequireBotIs::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{

    std::vector<std::string> args = Qualified::getMultiQualifiers(params, " ");
    for (const auto& arg : args)
    {
        std::string key;
        std::string value;
        if (TrySplitOnce(arg, "=", key, value, message, GetName()) != TestResult::PASS)
            return TestResult::IMPOSSIBLE;

        if (key == "level")
        {
            uint32 expectedLevel = 0;
            if (TryParseUInt32Strict(value, expectedLevel, message, GetName()) != TestResult::PASS)
                return TestResult::IMPOSSIBLE;

            if (bot->GetLevel() != expectedLevel)
            {
                return TestResult::FAIL;
            }
        }
        else if (key == "class")
        {
            uint32 expectedClass = ChatHelper::parseClass(value);
            if (!expectedClass)
            {
                return TestResult::FAIL;
            }

            if (bot->getClass() != expectedClass)
            {
                return TestResult::FAIL;
            }
        }
        else if (key == "race")
        {
            uint32 expectedRace = ChatHelper::parseRace(value);
            if (!expectedRace)
            {
                return TestResult::FAIL;
            }

            if (bot->getRace() != expectedRace)
            {
                return TestResult::FAIL;
            }
        }
        else if (key == "role")
        {
            BotRoles expectedRole = ChatHelper::parseRole(value);
            if (expectedRole == BOT_ROLE_NONE)
            {
                return TestResult::FAIL;
            }

            BotRoles actualRole = AiFactory::GetPlayerRoles(bot);
            if ((actualRole & expectedRole) != expectedRole)
            {
                return TestResult::FAIL;
            }
        }
        else if (key == "faction")
        {
            Team expectedTeam = ChatHelper::parseTeam(value);
            if (expectedTeam == TEAM_BOTH_ALLOWED) // unknown faction string
            {
                return TestResult::FAIL;
            }

            if (bot->GetTeam() != expectedTeam)
            {
                return TestResult::FAIL;
            }
        }
    }

    return TestResult::PASS;
}

TestResult RequireEquip::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    std::string key;
    std::string value;
    if (TrySplitOnce(params, "=", key, value, message, GetName()) != TestResult::PASS)
        return TestResult::IMPOSSIBLE;

    uint32 itemId = 0;
    if (TryParseUInt32Strict(value, itemId, message, GetName()) != TestResult::PASS)
        return TestResult::IMPOSSIBLE;

    uint32 slotId = ChatHelper::parseSlot(key);

    if (!slotId)
    {
        for (uint8 slot = 0; slot < EQUIPMENT_SLOT_END; ++slot)
        {
            Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
            if (item->GetProto()->ItemId == slotId)
                return TestResult::PASS;
        }

        message = "Expected " + value + " in " + key + " but item was not found in equipment.";

        return TestResult::FAIL;
    }
    else
    {
        Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slotId);

        if (!item)
        {
            message = "Expected " + value + " in " + key + " but slot was empty.";
            return TestResult::FAIL;
        }

        if (item->GetProto()->ItemId != itemId)
        {
            message = "Expected " + value + " in " + key + " but slot had item " + std::to_string(item->GetProto()->ItemId);
            return TestResult::FAIL;
        }
    }

    return TestResult::PASS;
}

        
TestResult RequireThreat::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    uint32 low = 0, high = 0, spell = 0;
    if (sscanf(params.c_str(), "%u-%u spell=%u", &low, &high, &spell) != 3 || ctx.spawnedMobs.empty())
    {
        message = "require threat: needs <low>-<high> spell=<id>, and a creature spawned before it";
        return TestResult::IMPOSSIBLE;
    }

    Creature* creature = bot->GetMap()->GetAnyTypeCreature(ctx.spawnedMobs.back());
    if (!creature)
    {
        message = "require threat: the creature is gone";
        return TestResult::IMPOSSIBLE;
    }

    if (!bot->HasAura(spell))
    {
        bot->RemoveSpellsCausingAura(SPELL_AURA_MOD_SHAPESHIFT);
        bot->CastSpell(bot, spell, TRIGGERED_OLD_TRIGGERED);
    }

    const SpellSchoolMask school = params.find("school=holy") != std::string::npos ? SPELL_SCHOOL_MASK_HOLY : SPELL_SCHOOL_MASK_NORMAL;
    const float threat = ThreatCalcHelper::CalcThreat(bot, creature, 100.0f, false, school, nullptr);
    message = "100 threat comes to " + std::to_string(threat) + ", in form " + std::to_string(uint32(bot->GetShapeshiftForm())) +
        ", shield " + (bot->GetShield() ? "yes" : "no") + ", main talent tree " + std::to_string(bot->GetMainTalentTab());
    sLog.outString("[TestAction] %s | %s", ctx.testName.c_str(), message.c_str());
    return threat >= low && threat <= high ? TestResult::PASS : TestResult::FAIL;
}

TestResult RequireBotKnows::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    uint32 const spellId = static_cast<uint32>(std::strtoul(params.c_str(), nullptr, 10));
    if (bot->HasSpell(spellId))
        return TestResult::PASS;

    message = "The bot does not know spell " + params;
    return TestResult::FAIL;
}

static bool WantsClassQuest(const std::string& params, PlayerbotAI* ai)
{
    const std::vector<uint32> quests = AvailableClassQuestsValue(ai).Calculate();
    return std::find(quests.begin(), quests.end(), uint32(std::strtoul(params.c_str(), nullptr, 10))) != quests.end();
}

TestResult RequireClassQuestWanted::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    message = "The bot would not go for class quest " + params;
    return WantsClassQuest(params, ai) ? TestResult::PASS : TestResult::FAIL;
}

TestResult RequireClassQuestUnwanted::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    message = "The bot would go for class quest " + params;
    return WantsClassQuest(params, ai) ? TestResult::FAIL : TestResult::PASS;
}

static float TripDangerTo(const std::string& params, Player* bot)
{
    uint32 mapId = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    char separator;
    std::istringstream in(params);
    in >> mapId >> separator >> x >> separator >> y >> separator >> z;
    return TripDanger::ExtraYardsToGo(bot, WorldPosition(mapId, x, y, z));
}

TestResult RequireTripTooDangerous::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    const float danger = TripDangerTo(params, bot);
    message = "The danger on the way adds " + std::to_string(int(danger)) + " yards";
    return danger > TripDanger::TOO_MUCH ? TestResult::PASS : TestResult::FAIL;
}

TestResult RequireTripSafeEnough::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    const float danger = TripDangerTo(params, bot);
    message = "The danger on the way adds " + std::to_string(int(danger)) + " yards";
    return danger > TripDanger::TOO_MUCH ? TestResult::FAIL : TestResult::PASS;
}

static TestResult Visit(const std::string& params, Player* bot, bool wantTooHigh, std::string& message)
{
    message = "The bot can't visit npc " + params + " at all";
    for (TravelDestination* destination : sTravelMgr.GetDestinations(PlayerTravelInfo(bot), (uint32)TravelDestinationPurpose::GenericRpg, { atoi(params.c_str()) }, false, 0))
        if (WorldPosition* place = destination->GetClosestPoint(bot))
        {
            const bool tooHigh = ChooseTravelTargetAction::IsAreaTooHigh(bot, destination, *place);
            message = std::string("The creatures around npc ") + params + (tooHigh ? " are too high" : " are no problem") + ", they count as level " +
                std::to_string(TripDanger::HostileLevel(place->getMapId(), place->getX(), place->getY(), place->getZ(), bot->GetTeam() == ALLIANCE));
            return tooHigh == wantTooHigh ? TestResult::PASS : TestResult::FAIL;
        }
    return TestResult::FAIL;
}

TestResult RequireVisitTooHigh::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    return Visit(params, bot, true, message);
}

TestResult RequireVisitFine::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    return Visit(params, bot, false, message);
}

TestResult RequireAreaLevel::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    uint32 mapId = 0, from = 0, to = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    char separator;
    std::istringstream in(params);
    in >> mapId >> separator >> x >> separator >> y >> separator >> z >> from >> separator >> to;
    const uint32 level = TripDanger::HostileLevel(mapId, x, y, z, bot->GetTeam() == ALLIANCE);
    message = "The creatures at " + params + " count as level " + std::to_string(level);
    return level >= from && level <= to ? TestResult::PASS : TestResult::FAIL;
}

TestResult RequireStartsInOwnValley::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    struct Place { const char* name; WorldPosition position; bool town; };
    const Place places[] = {
        { "Ayanna Everstride in Aldrassil", { 1, 10458, 828, 1381 }, false }, { "Conservator Ilthalaine", { 1, 10329, 826, 1326 }, false },
        { "Rwag in the Den", { 1, -589, -4145, 41 }, false }, { "Gornek in the Den", { 1, -600, -4186, 41 }, false },
        { "Thran Khorman in Anvilmar", { 0, -6085, 382, 395 }, false }, { "Khelden Bremen in Northshire", { 0, -8852, -188, 89 }, false },
        { "Dannal Stern in Deathknell", { 0, 1862, 1556, 94 }, false }, { "Lanka Farshot in Camp Narache", { 1, -2865, -226, 54 }, false },
        { "Dazalar in Dolanaar", { 1, 9812, 929, 1308 }, true }, { "Kaplak in Razor Hill", { 1, 268, -4711, 17 }, true },
        { "Magis Sparkmantle in Kharanos", { 0, -5587, -537, 404 }, true }, { "Keryn Sylvius in Goldshire", { 0, -9466, 13, 57 }, true } };

    const uint8 level = bot->GetLevel();
    std::string wrong;
    for (const Place& place : places)
        for (const uint8 as : { 1, 2, 3 })
        {
            bot->SetUInt32Value(UNIT_FIELD_LEVEL, as);
            const PlayerTravelInfo info(bot);
            if (TravelMgr::IsLocationLevelValid(place.position, info, true) != (!place.town || as == 3))
                wrong += std::string(wrong.empty() ? "" : ", ") + place.name + " at level " + std::to_string(as) + " (area " + std::to_string(place.position.GetArea() ? place.position.GetArea()->ID : 0) + " of level " + std::to_string(place.position.getAreaLevel()) + ")";
        }
    bot->SetUInt32Value(UNIT_FIELD_LEVEL, level);

    message = wrong.empty() ? "New characters stay where they begin until level 3" : "Wrong for " + wrong;
    return wrong.empty() ? TestResult::PASS : TestResult::FAIL;
}

TestResult RequireHandInTrip::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    const uint32 questId = std::strtoul(params.c_str(), nullptr, 10);
    if (bot->GetQuestStatus(questId) != QUEST_STATUS_COMPLETE)
    {
        message = "Quest " + params + " isn't finished";
        return TestResult::IMPOSSIBLE;
    }

    const PlayerTravelInfo info(bot);
    const PartitionedTravelList trips = RequestQuestTravelTargetAction::FindTrips(WorldPosition(bot), travelPartitions, info, { { (uint32)TravelDestinationPurpose::QuestTaker, questId, 30000.0f } });
    message = trips.empty() ? "No trip to hand in quest " + params : "There is a trip to hand in quest " + params;
    return trips.empty() ? TestResult::FAIL : TestResult::PASS;
}

TestResult RequireNoBuffForNpc::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    AiObjectContext* context = ai->GetAiObjectContext();
    const uint32 entry = std::strtoul(params.c_str(), nullptr, 10);
    const size_t split = params.find(": ");
    for (const ObjectGuid& guid : AI_VALUE(std::list<ObjectGuid>, "nearest npcs"))
    {
        Unit* unit = ai->GetUnit(guid);
        if (split == std::string::npos || !unit || unit->GetEntry() != entry)
            continue;

        const std::string spell = params.substr(split + 2) + "-0";
        SET_AI_VALUE(GuidPosition, "rpg target", GuidPosition(unit));
        RESET_AI_VALUE2(ObjectGuid, "friendly unit without aura", spell);
        const ObjectGuid chosen = AI_VALUE2(ObjectGuid, "friendly unit without aura", spell);
        message = "The bot would buff " + std::string(chosen == unit->GetObjectGuid() ? "the npc" : chosen ? "somebody else" : "nobody");
        return chosen == unit->GetObjectGuid() ? TestResult::FAIL : TestResult::PASS;
    }
    message = "No such npc near: " + params;
    return TestResult::IMPOSSIBLE;
}

TestResult RequireWantsToWear::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    ItemQualifier item(uint32(std::strtoul(params.c_str(), nullptr, 10)));
    const ItemUsage usage = ItemUsageValue::QueryItemUsageForEquip(item, bot);
    message = "The bot's use for item " + params + " is " + std::to_string(uint32(usage));
    return usage == ItemUsage::ITEM_USAGE_EQUIP ? TestResult::PASS : TestResult::FAIL;
}

TestResult RequireGoalPutOff::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    const uint32 questId = static_cast<uint32>(std::strtoul(params.c_str(), nullptr, 10));
    const uint32 level = bot->GetLevel();
    const PlayerTravelInfo info(bot);

    // Where the bot would go for the quest now
    auto pick = [&]() -> TravelDestination*
    {
        PartitionedTravelList list;
        for (TravelDestination* destination : sTravelMgr.GetDestinations(info, (uint32)TravelDestinationPurpose::QuestObjective1))
            if (QuestTravelDestination* objective = dynamic_cast<QuestTravelDestination*>(destination))
                if (objective->GetQuestId() == questId)
                    if (WorldPosition* point = destination->GetClosestPoint(bot))
                        list[1000000].push_back({ destination, point, point->distance(WorldPosition(bot)) });
        return std::get<0>(ChooseTravelTargetAction::PickBestTarget(bot, nullptr, ai, false, info, list));
    };

    auto fail = [&](std::string text) { message = text; return TestResult::FAIL; };

    TravelDestination* goal = pick();
    if (!goal)
    {
        std::string why = "The bot would not go for quest " + params + " to begin with (quest status " + std::to_string(bot->GetQuestStatus(questId)) + ")";
        for (TravelDestination* destination : sTravelMgr.GetDestinations(info, (uint32)TravelDestinationPurpose::QuestObjective1, {}, false))
            if (QuestTravelDestination* objective = dynamic_cast<QuestTravelDestination*>(destination))
                if (objective->GetQuestId() == questId)
                    why += "; " + destination->GetShortName() + " possible " + std::to_string(destination->IsPossible(info)) + " active " + std::to_string(destination->IsActive(bot, info));
        return fail(why);
    }

    const time_t now = time(nullptr);
    ai->deadlyGoals.Died(goal, level, now - 3 * HOUR);
    if (!pick() || !NeedQuestObjectiveValue::HasIncompleteObjective(ai))
        return fail("One death three hours ago still puts the goal off");

    // Its own level or lower: where it stands the creatures are of some level
    const uint8 there = TripDanger::HostileLevel(bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), bot->GetTeam() == ALLIANCE);
    bot->SetUInt32Value(UNIT_FIELD_LEVEL, there);
    const bool fits = !ChooseTravelTargetAction::IsAreaTooHigh(bot, goal, WorldPosition(bot));
    bot->SetUInt32Value(UNIT_FIELD_LEVEL, there - 1);
    const bool tooHigh = ChooseTravelTargetAction::IsAreaTooHigh(bot, goal, WorldPosition(bot));
    bot->SetUInt32Value(UNIT_FIELD_LEVEL, level);
    if (there < 2 || !fits || !tooHigh)
        return fail("The bot does not mind the level of the area, which is " + std::to_string(there));

    DeadlyGoals once;
    once.Died(goal, level, now);
    if (!once.Avoids(goal, level, now + 2 * HOUR - MINUTE) || once.Avoids(goal, level, now + 2 * HOUR + MINUTE))
        return fail("One death does not put the goal off for two hours");

    // No way there: once may be chance
    DeadlyGoals cutOff;
    cutOff.NoWay(goal, level, now - HOUR);
    cutOff.NoWay(goal, level, now - MINUTE);
    if (cutOff.Avoids(goal, level, now))
        return fail("Failing to get there once in half an hour puts the goal off");
    cutOff.NoWay(goal, level, now);
    if (!cutOff.Avoids(goal, level, now + 2 * HOUR - MINUTE) || cutOff.Avoids(goal, level, now + 2 * HOUR + MINUTE))
        return fail("Failing to get there twice does not put the goal off for two hours");

    // What a restart leaves of a death: the line saved for it
    DeadlyGoals afterRestart;
    const bool recalled = afterRestart.Recall("death", DeadlyGoals::DeathLine(goal, level, now - HOUR), level, now);
    if (!recalled || !afterRestart.Avoids(goal, level, now) || afterRestart.Avoids(goal, level, now + HOUR + MINUTE))
        return fail("A death an hour before a restart does not put the goal off for one hour more");
    afterRestart.Recall("death", DeadlyGoals::DeathLine(goal, level, now), level, now);
    if (!afterRestart.Avoids(goal, level, now + 5 * HOUR))
        return fail("After a restart a second death does not count as one");
    if (afterRestart.Recall("death", DeadlyGoals::DeathLine(goal, level, now - 7 * HOUR), level, now))
        return fail("A death seven hours ago still counts after a restart");

    // "death" lines hold the time, the level and the key of the goal
    const std::string line = DeadlyGoals::DeathLine(goal, level, now);
    DeadlyGoals old;
    if (old.Recall("goal", std::to_string(level + 10) + line.substr(line.rfind(' ')), level, now) || old.Avoids(goal, level, now))
        return fail("A quest is given up for ten levels because of a death at one of its places");

    // Killed by one 20 levels above what lives there: it came by. One of a level that does stay there still counts.
    const WorldPosition here(bot);
    const bool alliance = bot->GetTeam() == ALLIANCE;
    const uint32 fit = TripDanger::FitFrom(here.getMapId(), here.getX(), here.getY(), here.getZ(), alliance);
    if (TripDanger::FitFrom(here.getMapId(), here.getX(), here.getY(), here.getZ(), alliance, there + 20) != fit)
        return fail("A killer that only came by counts as living there");
    // Southshore: guards of level 55 that leave the Horde alone until it comes near
    if (TripDanger::FitFrom(0, -851.0f, -539.0f, 11.0f, false, 55) != 52)
        return fail("The guards of Southshore don't count for the Horde: fit from " + std::to_string(TripDanger::FitFrom(0, -851.0f, -539.0f, 11.0f, false, 55)));

    ai->deadlyGoals.DiedAmongTooHigh(WorldPosition(bot), level + 5);
    if (ai->deadlyGoals.AvoidsPlace(goal, WorldPosition(bot), level + 5) || !ai->deadlyGoals.AvoidsPlace(goal, WorldPosition(bot), level + 4))
        return fail("The place is not left alone until the bot's level is right for it");

    // A trip to a vein or herb: not there for two hours, nor past where it died, but to others of the kind
    GatherTravelDestination herbs(TravelDestinationPurpose::GatherHerbalism, 0, 1617);
    const WorldPosition spot(here.getMapId(), here.getX() + 2000.0f, here.getY(), here.getZ());
    const WorldPosition halfway(here.getMapId(), here.getX() + 1000.0f, here.getY() + 50.0f, here.getZ());
    const WorldPosition otherWay(here.getMapId(), here.getX() - 2000.0f, here.getY(), here.getZ());
    DeadlyGoals gatherer;
    gatherer.DiedOnWayToGather(&herbs, spot, now);
    if (!gatherer.AvoidsPlace(&herbs, spot, level, now + 2 * HOUR - MINUTE) || gatherer.AvoidsPlace(&herbs, spot, level, now + 2 * HOUR + MINUTE) || gatherer.AvoidsPlace(&herbs, otherWay, level, now))
        return fail("A death on the way to a herb does not put that spot, and only that, off for two hours");
    DeadlyGoals passer;
    passer.PutOffPlace(halfway, now);
    if (!passer.AvoidsWay(&herbs, here, spot, level, now) || passer.AvoidsWay(&herbs, here, otherWay, level, now) || passer.AvoidsWay(&herbs, here, spot, level, now + 2 * HOUR + MINUTE) || passer.AvoidsWay(&herbs, halfway, spot, level, now))
        return fail("The way to a herb past the place of a death is not avoided for two hours");

    ai->deadlyGoals.Died(goal, level, now);
    if (pick())
        return fail("The bot would go again after two deaths");
    if (NeedQuestObjectiveValue::HasIncompleteObjective(ai))
        return fail("The goal still keeps the bot from other work");
    if (ai->deadlyGoals.Avoids(goal, level + 1, now) || ai->deadlyGoals.Avoids(goal, level, now + 7 * HOUR))
        return fail("The goal stays out of bounds after a level or six hours");

    return TestResult::PASS;
}

TestResult RequireGraveyardNearBody::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    Corpse* corpse = bot->GetCorpse();
    if (!corpse)
    {
        message = "The bot has no body";
        return TestResult::IMPOSSIBLE;
    }

    AiObjectContext* context = ai->GetAiObjectContext();
    SET_AI_VALUE(uint32, "death count", 12);
    context->ClearValues("best graveyard");
    WorldSafeLocsEntry const* nearest = bot->GetMap()->GetGraveyardManager().GetClosestGraveYard(corpse->GetPositionX(), corpse->GetPositionY(),
        corpse->GetPositionZ(), corpse->GetMapId(), bot->GetTeam());
    GuidPosition grave = AI_VALUE(GuidPosition, "best graveyard");
    SET_AI_VALUE(uint32, "death count", 1);
    message = "The graveyard is " + std::to_string(int(grave.distance(WorldPosition(corpse)))) + " yards from the body";
    return nearest && grave && grave.distance(WorldPosition(nearest->map_id, nearest->x, nearest->y, nearest->z)) < 5.0f ? TestResult::PASS : TestResult::FAIL;
}

TestResult RequireLeavesStealthForLoot::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    AiObjectContext* context = ai->GetAiObjectContext();
    const uint32 stealth = std::atoi(params.c_str());
    Creature* body = bot->GetMap()->GetCreature(ctx.focusMobGuid);

    // All in one go, so that the bot itself changes nothing in between
    const auto leaves = [&](bool loot)
    {
        ai->StopMoving();
        SET_AI_VALUE(ObjectGuid, "current target", ObjectGuid());
        SET_AI_VALUE(LootObject, "loot target", LootObject());
        if (loot)
            AI_VALUE(LootObjectStack*, "available loot")->Add(body->GetObjectGuid());
        else
            AI_VALUE(LootObjectStack*, "available loot")->Clear();
        for (char const* value : { "has available loot", "has attackers", "moving::self target" })
            context->ClearValues(value);
        if (!bot->HasAura(stealth))
            bot->CastSpell(bot, stealth, TRIGGERED_OLD_TRIGGERED);
        return context->GetTrigger("unstealth")->IsActive();
    };

    if (!body || body->IsAlive())
    {
        message = "There is no body to loot";
        return TestResult::IMPOSSIBLE;
    }
    body->SetFlag(UNIT_DYNAMIC_FLAGS, UNIT_DYNFLAG_LOOTABLE); // Whatever it happened to drop

    if (leaves(false))
    {
        message = "The bot leaves stealth without anything to loot";
        return bot->HasAura(stealth) ? TestResult::FAIL : TestResult::IMPOSSIBLE;
    }

    if (!bot->HasAura(stealth))
    {
        message = "The bot could not enter stealth";
        return TestResult::IMPOSSIBLE;
    }

    if (!leaves(true))
    {
        message = "The bot stays in stealth by its loot, which it can't take there";
        return TestResult::FAIL;
    }

    return TestResult::PASS;
}

TestResult RequireTravelCopy::Execute(const std::string& params, Player* bot,
            PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    if (ctx.travelCopyTitle.empty())
    {
        message = "No travel destination was copied before this check";
        return TestResult::IMPOSSIBLE;
    }

    if (ctx.spawnedBots.empty())
    {
        message = "require travel copy needs a spawned bot";
        return TestResult::IMPOSSIBLE;
    }

    Player* spawned = sObjectMgr.GetPlayer(ctx.spawnedBots.front());
    if (!spawned || !spawned->IsInWorld() || !spawned->GetPlayerbotAI())
        return TestResult::PENDING;

    TravelTarget* copyTarget = spawned->GetPlayerbotAI()->GetAiObjectContext()->GetValue<TravelTarget*>("travel target")->Get();
    TravelDestination* destination = copyTarget ? copyTarget->GetDestination() : nullptr;
    if (!destination)
    {
        message = "The copy lost its destination when the owner moved on";
        return TestResult::FAIL;
    }

    std::string title = destination->GetTitle();
    if (title != ctx.travelCopyTitle)
    {
        message = "The copy reads " + title + " where " + ctx.travelCopyTitle + " was copied";
        return TestResult::FAIL;
    }

    TemporaryTravelDestination* temporary = dynamic_cast<TemporaryTravelDestination*>(destination);
    if (!temporary)
    {
        message = "The copy holds a destination that is not temporary";
        return TestResult::FAIL;
    }

    AiObjectContext* context = ai->GetAiObjectContext();
    TravelTarget* hostTarget = AI_VALUE(TravelTarget*, "travel target");
    if (hostTarget && hostTarget->GetDestination() == destination)
    {
        message = "The host still holds the copied destination, so the copy is not tested";
        return TestResult::FAIL;
    }

    if (!temporary->weak_from_this().lock())
    {
        message = "The copy does not keep its destination alive";
        return TestResult::FAIL;
    }

    return TestResult::PASS;
}
