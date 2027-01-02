#include "playerbot/playerbot.h"
#include "CommandSetup.h"
#include "playerbot/TradeWork.h"
#include "playerbot/strategy/generic/PullStrategy.h"
#include "playerbot/strategy/values/HelpTargetValue.h"
#include "playerbot/strategy/values/ItemUsageValue.h"
#include "playerbot/AiFactory.h"
#include "playerbot/WorldPosition.h"
#include "playerbot/TravelMgr.h"
#include "Grids/GridNotifiers.h"
#include "Grids/GridNotifiersImpl.h"
#include "Grids/CellImpl.h"
#include "Entities/Pet.h"
#include "TestAction.h"
#include "TestRegistry.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/LootObjectStack.h"
#include "playerbot/RandomPlayerbotMgr.h"
#include "playerbot/strategy/values/PossibleTargetsValue.h"
#include "playerbot/strategy/actions/MovementActions.h"
#include "Entities/Transports.h"
#include "Groups/Group.h"
#include "Maps/GridMap.h"
#include "Mails/Mail.h"
#include "playerbot/strategy/actions/ChangeTalentsAction.h"

using namespace ai;

namespace
{
    bool ApplyTestAura(Unit* target, uint32 spellId, uint8& visibilityGroup)
    {
        visibilityGroup = VISIBILITY_ON;
        if (!target)
            return false;

        SpellEntry const* spellInfo = sSpellTemplate.LookupEntry<SpellEntry>(spellId);
        if (!spellInfo)
            return false;

        SpellAuraHolder* holder = CreateSpellAuraHolder(spellInfo, target, target);
        if (!holder)
            return false;

        uint32 applied = 0;
        for (uint32 i = 0; i < MAX_EFFECT_INDEX; ++i)
        {
            uint8 const eff = spellInfo->Effect[i];
            if (eff != SPELL_EFFECT_APPLY_AURA && eff != SPELL_EFFECT_PERSISTENT_AREA_AURA)
                continue;

            int32 basePoints = spellInfo->CalculateSimpleValue(SpellEffectIndex(i));
            int32 damage = 0;
            Aura* aura = CreateAura(spellInfo, SpellEffectIndex(i), &damage, &basePoints, holder, target);
            holder->AddAura(aura, SpellEffectIndex(i));
            ++applied;
        }

        if (!applied)
        {
            delete holder;
            return false;
        }

        if (!target->AddSpellAuraHolder(holder))
        {
            delete holder;
            return false;
        }

        visibilityGroup = uint8(target->GetVisibility());
        return true;
    }
}

TestResult CommandSetupTeleport::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    GuidPosition loc;
    if (!TestRegistry::ParseLocation(params, loc))
    {
        message = "Invalid teleport location: " + params;
        return TestResult::IMPOSSIBLE;
    }

    if (PlayerbotAI::TeleportSafe(bot, loc.mapid, loc.coord_x, loc.coord_y, loc.coord_z, bot->GetOrientation()))
    {
        return TestResult::PASS;
    }
    else
    {
        message = "Teleport failed to " + params;
        return TestResult::IMPOSSIBLE;
    }
}

TestResult CommandSetupWalkTowardLava::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    GuidPosition goal;
    if (!TestRegistry::ParseLocation(params, goal))
    {
        message = "Invalid position: " + params;
        return TestResult::IMPOSSIBLE;
    }

    if (!bot->IsInWorld() || bot->IsBeingTeleported())
        return TestResult::PENDING;

    const uint32 now = WorldTimer::getMSTime();
    if (!startedAt)
    {
        if (bot->GetMapId() != goal.getMapId() || bot->IsInMagma() || !bot->GetTerrain() ||
            bot->GetTerrain()->getLiquidStatus(goal.getX(), goal.getY(), goal.getZ(), MAP_LIQUID_TYPE_MAGMA) == LIQUID_MAP_NO_WATER)
        {
            message = "The host must start dry and the goal must be in lava on the same map";
            return TestResult::IMPOSSIBLE;
        }

        startedAt = now ? now : 1;
        start = WorldPosition(bot);
        ai->StopMoving();
        bot->GetMotionMaster()->Clear();
        bot->GetMotionMaster()->MovePoint(0, goal.getX(), goal.getY(), goal.getZ(), FORCED_MOVEMENT_RUN, false);
        return TestResult::PENDING;
    }

    const bool burned = bot->IsInMagma() || !bot->IsAlive();
    if (!burned && WorldTimer::getMSTimeDiff(startedAt, now) < 4000)
        return TestResult::PENDING;

    startedAt = 0;
    const float moved = start.distance(WorldPosition(bot));
    message = "moved " + std::to_string(int(moved * 10) / 10.0f).substr(0, 4) + " yd" + (burned ? " into lava" : ", dry");
    return !burned && moved > 1.0f ? TestResult::PASS : TestResult::FAIL;
}

TestResult CommandSetupSafeSpot::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    const uint32 entry = (uint32)atoi(params.c_str());
    if (!entry)
    {
        message = "Invalid creature entry: " + params;
        return TestResult::IMPOSSIBLE;
    }

    if (!bot->IsInWorld() || bot->IsBeingTeleported())
    {
        message = "Waiting for the teleport to finish";
        return TestResult::PENDING;
    }

    Map* map = bot->GetMap();
    TerrainInfo const* terrain = map ? map->GetTerrain() : nullptr;
    if (!terrain)
        return TestResult::PASS;

    Creature* toward = nullptr;
    auto& store = map->GetObjectsStore();
    for (auto itr = store.begin<Creature>(); itr != store.end<Creature>(); ++itr)
    {
        if (Creature* c = itr->second)
        {
            if (c->GetEntry() == entry && c->IsAlive())
            {
                toward = c;
                break;
            }
        }
    }

    // A point is solid and dry with a floor at most 3 yards below (2 above) and no lava or slime there.
    auto solid = [terrain](float x, float y, float z, float& floor)
    {
        floor = terrain->GetHeightStatic(x, y, z, true, 6.0f);
        if (floor <= INVALID_HEIGHT || z - floor > 3.0f || floor - z > 2.0f)
            return false;
        return terrain->getLiquidStatus(x, y, floor + 0.5f, MAP_LIQUID_TYPE_MAGMA | MAP_LIQUID_TYPE_SLIME) == LIQUID_MAP_NO_WATER;
    };
    // A spot is safe when it and the ground 2 and 4 yards around it in 8 directions are: the party
    // spreads out from it, and a step off an edge was enough to fall in. z is set onto the floor.
    auto safe = [&solid](float x, float y, float& z)
    {
        float floor;
        if (!solid(x, y, z, floor))
            return false;
        for (float r : { 2.0f, 4.0f })
        {
            for (int i = 0; i < 8; ++i)
            {
                const float a = i * M_PI_F / 4.0f;
                float around;
                if (!solid(x + r * cos(a), y + r * sin(a), floor + 0.5f, around) || std::fabs(around - floor) > 2.0f)
                    return false;
            }
        }
        z = floor + 0.5f;
        return true;
    };

    const float x0 = bot->GetPositionX(), y0 = bot->GetPositionY(), z0 = bot->GetPositionZ();
    float z = z0;
    if (safe(x0, y0, z))
        return TestResult::PASS;

    if (!toward)
    {
        message = "Unsafe spot and no creature " + params + " to move toward";
        return TestResult::PASS;
    }

    const float dist = bot->GetDistance(toward);
    for (float d = 1.0f; d < dist; d += 1.0f)
    {
        const float t = d / dist;
        const float x = x0 + (toward->GetPositionX() - x0) * t;
        const float y = y0 + (toward->GetPositionY() - y0) * t;
        z = z0 + (toward->GetPositionZ() - z0) * t;
        if (safe(x, y, z))
        {
            sLog.outString("[TestAction] safe spot: moved %s %.0f yd toward %s, from (%.1f, %.1f, %.1f) to (%.1f, %.1f, %.1f)",
                bot->GetName(), d, toward->GetName(), x0, y0, z0, x, y, z);
            bot->NearTeleportTo(x, y, z, bot->GetOrientation());
            message = "moved " + std::to_string(int(d)) + " yd toward " + toward->GetName();
            return TestResult::PASS;
        }
    }

    message = "No safe spot found toward " + std::string(toward->GetName());
    return TestResult::PASS;
}

TestResult CommandSetupMoney::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    if (params.empty() || params.find_first_not_of("0123456789") != std::string::npos)
    {
        message = "money: give an amount in copper";
        return TestResult::IMPOSSIBLE;
    }
    bot->SetMoney(std::stoul(params));
    return TestResult::PASS;
}

TestResult CommandSetupReachLevel::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    const uint32 level = std::strtoul(params.c_str(), nullptr, 10);
    if (level <= bot->GetLevel() || level > sWorld.getConfig(CONFIG_UINT32_MAX_PLAYER_LEVEL))
    {
        message = "reach level: give a level above the bot's own";
        return TestResult::IMPOSSIBLE;
    }
    while (bot->GetLevel() < level)
        bot->GiveLevel(bot->GetLevel() + 1);
    return TestResult::PASS;
}

TestResult CommandSetupAuction::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    std::istringstream in(params);
    uint32 itemId = 0, buyout = 0;
    in >> itemId >> buyout;

    AuctionHouseEntry const* house = sAuctionHouseStore.LookupEntry(bot->GetTeam() == ALLIANCE ? 1 : 6);
    AuctionHouseObject* auctionHouse = house ? sAuctionMgr.GetAuctionsMap(house) : nullptr;
    Item* item = auctionHouse && buyout ? Item::CreateItem(itemId, 1) : nullptr;
    if (!item)
    {
        message = "auction: give an item and its buyout in copper, not " + params;
        return TestResult::IMPOSSIBLE;
    }

    auctionHouse->AddAuction(house, item, 10 * MINUTE, buyout, buyout);
    return TestResult::PASS;
}

TestResult CommandSetupGM::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    if (params == "on")
    {
        bot->SetGameMaster(true);
        bot->GetSession()->SendNotification(LANG_GM_ON);
        return TestResult::PASS;
    }
    else if (params == "off")
    {
        bot->SetGameMaster(false);
        bot->GetSession()->SendNotification(LANG_GM_OFF);
        return TestResult::PASS;
    }
    else if (params == "visible on")
    {
        bot->SetGMVisible(true);
        bot->GetSession()->SendNotification(LANG_INVISIBLE_VISIBLE);
        return TestResult::PASS;
    }
    else if (params == "visible off")
    {
        bot->SetGMVisible(false);
        bot->GetSession()->SendNotification(LANG_INVISIBLE_INVISIBLE);
        return TestResult::PASS;
    }
    else if (params == "fly on")
    {
        bot->SetCanFly(true);
        bot->GetSession()->SendNotification(LANG_COMMAND_FLYMODE_STATUS);
        return TestResult::PASS;
    }
    else if (params == "fly off")
    {
        bot->SetCanFly(false);
        bot->GetSession()->SendNotification(LANG_COMMAND_FLYMODE_STATUS);
        return TestResult::PASS;
    }
    else
    {
        message = "Invalid parameter for setgm: " + params + ". Use 'on' or 'off'.";
        return TestResult::IMPOSSIBLE;
    }
}

TestResult CommandSetupGiveItem::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    std::string param = params;

    bool isBank = false;
    if (param.find("bank ") == 0)
    {
        isBank = true;
        param = param.substr(5); // Remove "bank " prefix
    }  
    
    uint32 itemId = atoi(param.c_str());

    // "give <item> fill": a full stack in every free bag slot.
    if (ItemPrototype const* proto = param.find(" fill") != std::string::npos ? sObjectMgr.GetItemPrototype(itemId) : nullptr)
    {
        uint32 stacks = 0;
        for (; stacks < 200; ++stacks)
        {
            ItemPosCountVec dest;
            if (bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, itemId, proto->GetMaxStackSize()) != EQUIP_ERR_OK)
                break;
            bot->StoreNewItem(dest, itemId, true);
        }

        if (stacks)
            return TestResult::PASS;

        message = "No room for item: " + param;
        return TestResult::IMPOSSIBLE;
    }

    if (itemId > 0)
    {
        // "give <item> <count>"
        const size_t space = param.find(' ');
        const int count = space == std::string::npos ? 1 : std::max(1, atoi(param.c_str() + space));

        // "give <item> property=<id>": with this random suffix and not just any, to compare it with another
        Item* pItem = nullptr;
        ItemPosCountVec suffixDest;
        const size_t property = param.find(" property=");
        if (property == std::string::npos)
            pItem = bot->StoreNewItemInInventorySlot(itemId, count);
        else if (bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, suffixDest, itemId, 1) == EQUIP_ERR_OK)
            pItem = bot->StoreNewItem(suffixDest, itemId, true, atoi(param.c_str() + property + 10));

        if (!pItem)
        {
            message = "Failed to create item with ID: " + param;
            return TestResult::IMPOSSIBLE;
        }

        // "give <item> enchant=<id>": with this enchantment on it
        const size_t enchant = param.find(" enchant=");
        if (enchant != std::string::npos)
            pItem->SetEnchantment(PERM_ENCHANTMENT_SLOT, atoi(param.c_str() + enchant + 9), 0, 0);

        bot->SendNewItem(pItem, 1, true, false, false);

        if (isBank)
        {
            ItemPosCountVec dest;
            uint8 bagSlot;
            InventoryResult msg = bot->CanBankItem(NULL_BAG, NULL_SLOT, dest, pItem, false, bagSlot);

            if (msg != EQUIP_ERR_OK)
            {
                message = "Item can not be stored in bank: " + params;
                return TestResult::IMPOSSIBLE;
            }

            bot->RemoveItem(pItem->GetBagSlot(), pItem->GetSlot(), true);
            bot->BankItem(dest, pItem, true);
        }

        return TestResult::PASS;
    }
    else
    {
        message = "Invalid item ID: " + params;
        return TestResult::IMPOSSIBLE;
    }
}

TestResult CommandSetupEquipItem::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    uint32 itemId = atoi(params.c_str());
    if (itemId > 0)
    {
        bot->StoreNewItemInInventorySlot(itemId, 1);
        return TestResult::PASS;
    }
    else
    {
        message = "Invalid item ID: " + params;
        return TestResult::IMPOSSIBLE;
    }
}

TestResult CommandSetupClearMobs::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    float radius = 50.0f;
    size_t pos = params.find("radius");
    if (pos != std::string::npos)
    {
        std::string radStr = params.substr(pos + 6);
        if (!radStr.empty() && radStr[0] == '=')
            radStr = radStr.substr(1);
        radius = atof(radStr.c_str());
    }

    uint32 exceptEntry = 0;
    size_t exceptPos = params.find("except=");
    if (exceptPos != std::string::npos)
    {
        std::string exceptStr = params.substr(exceptPos + 7);
        size_t spacePos = exceptStr.find(' ');
        if (spacePos != std::string::npos)
            exceptStr = exceptStr.substr(0, spacePos);
        exceptEntry = atoi(exceptStr.c_str());
    }

    // Force load the grid at bot's location to ensure creatures are visible
    bot->GetMap()->ForceLoadGrid(bot->GetPositionX(), bot->GetPositionY());

    std::list<Creature*> creatures;
    MaNGOS::AnyUnitInObjectRangeCheck checker(bot, radius);
    MaNGOS::CreatureListSearcher<MaNGOS::AnyUnitInObjectRangeCheck> searcher(creatures, checker);
    Cell::VisitAllObjects(bot, searcher, radius);

    uint32 cleared = 0;
    for (auto& creature : creatures)
    {
        if (!creature->IsAlive())
            continue;

        if (exceptEntry && creature->GetEntry() == exceptEntry)
        {
            sLog.outString("[TestAction] clear: SKIPPING boss %s (entry %u)", creature->GetName(), creature->GetEntry());
            continue;
        }

        // Skip critters and non-combat pets
#ifndef MANGOSBOT_ZERO 
        if (creature->GetCreatureType() == CREATURE_TYPE_CRITTER || creature->GetCreatureType() == CREATURE_TYPE_NON_COMBAT_PET)
#else          
        if (creature->GetCreatureType() == CREATURE_TYPE_CRITTER)
#endif
            continue;

        creature->SetDeathState(JUST_DIED);
        creature->SetHealth(0);
        cleared++;
    }
    sLog.outString("[TestAction] clear: killed %u creatures, except entry %u", cleared, exceptEntry);
    return TestResult::PASS;
}

TestResult CommandSetupSetDestination::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    std::string dest = params;
    bool nonForced = false;
    if (params.find("destination ") == 0)
        dest = params.substr(std::string("destination ").length());

    // Optional trailing qualifier: "... nonforced" lets the bot genuinely travel to the
    // destination instead of pinning it (a forced target fights the arrival check that
    // teleported-delivery bypasses).
    const std::string nonForcedTag = " nonforced";
    if (dest.size() > nonForcedTag.size() &&
        dest.compare(dest.size() - nonForcedTag.size(), nonForcedTag.size(), nonForcedTag) == 0)
    {
        nonForced = true;
        dest.erase(dest.size() - nonForcedTag.size());
    }

    GuidPosition loc;
    if (!TestRegistry::ParseLocation(dest, loc))
    {
        message = "Invalid destination: " + dest;
        return TestResult::IMPOSSIBLE;
    }

    ctx.destinationPosition = loc;

    AiObjectContext* context = ai->GetAiObjectContext();
    TravelTarget* target = AI_VALUE(TravelTarget*,"travel target");
    if (target)
    {
        // Pass the guid-backed entry through: rpg triggers match "rpg target entry == travel
        // target entry" for gray/low-level quests, and a coords-only destination reports 0.
        std::shared_ptr<TemporaryTravelDestination> tempDest = TemporaryTravelDestination::Create(loc, (int32)loc.GetEntry());
        target->SetTarget(tempDest);
        target->SetStatus(TravelStatus::TRAVEL_STATUS_TRAVEL);
        target->SetForced(!nonForced);
        target->SetConditions({"not::manual bool::is travel refresh"});

        // The default TRAVEL budget is distance-based (2x theoretical walk time + 3 s), sized for
        // destinations the bot itself picks from far away. A test's 90 yd drop computes to ~16 s,
        // so any real-world delay on the leg (one combat, a mount-up, the 10 s re-path gate)
        // expires the target before the arrival flip can happen and the default re-roll machinery
        // steals the destination (BL-47(a)). Grant a real leg budget instead; the arrival flip to
        // WORK then uses the destination's fixed 5-minute expire, as designed.
        if (nonForced)
            target->SetExpireIn(20 * MINUTE * IN_MILLISECONDS); // reviewer P3: stay above the test monitor's 900 s fail line so a late arrival still finds a live target

        if (!nonForced && !ai->HasStrategy("travel", BotState::BOT_STATE_NON_COMBAT))
            ai->ChangeStrategy("+travel once", BotState::BOT_STATE_NON_COMBAT);
    }
    else
    {
        message = "Could not get travel target value";
        return TestResult::IMPOSSIBLE;
    }
    return TestResult::PASS;
}

TestResult CommandSetupTravelCopy::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    if (ctx.spawnedBots.empty())
    {
        message = "copy travel target needs a spawned bot";
        return TestResult::IMPOSSIBLE;
    }

    Player* spawned = sObjectMgr.GetPlayer(ctx.spawnedBots.front());
    if (!spawned || !spawned->IsInWorld() || !spawned->GetPlayerbotAI())
        return TestResult::PENDING;

    AiObjectContext* context = ai->GetAiObjectContext();
    TravelTarget* hostTarget = AI_VALUE(TravelTarget*, "travel target");
    if (!hostTarget || !hostTarget->GetDestination())
    {
        message = "The host has no travel destination to copy";
        return TestResult::IMPOSSIBLE;
    }

    TravelTarget* copyTarget = spawned->GetPlayerbotAI()->GetAiObjectContext()->GetValue<TravelTarget*>("travel target")->Get();
    if (!copyTarget)
    {
        message = "The spawned bot has no travel target";
        return TestResult::IMPOSSIBLE;
    }

    copyTarget->CopyTarget(hostTarget);
    copyTarget->SetForced(true);

    ctx.travelCopyTitle = copyTarget->GetDestination()->GetTitle();
    message = "Copied travel destination " + ctx.travelCopyTitle;

    return TestResult::PASS;
}

// BL-46: aim the bot's rpg machinery at a specific world object. After this step the normal
// chain runs: arrival flips the travel target to WORK, the rpg trigger fires, and the
// accept/hand-in action runs - the bot decides, the step only points it.
TestResult CommandSetupRpgTarget::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    std::string target = params;
    if (target.find("rpg target ") == 0)
        target = target.substr(std::string("rpg target ").length());

    GuidPosition loc;
    // "npc <entry>": the nearest one within 60 yards.
    if (target.find("npc ") == 0)
    {
        const uint32 entry = std::atoi(target.c_str() + 4);
        for (const ObjectGuid& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("nearest npcs")->Get())
        {
            Unit* unit = ai->GetUnit(guid);
            if (unit && unit->GetEntry() == entry && bot->IsWithinDist(unit, 60.0f))
            {
                loc = GuidPosition(unit);
                break;
            }
        }
        if (!loc)
            return TestResult::PENDING;
    }
    else if (!TestRegistry::ParseLocation(target, loc))
    {
        message = "Invalid rpg target: " + target;
        return TestResult::IMPOSSIBLE;
    }

    AiObjectContext* context = ai->GetAiObjectContext();
    SET_AI_VALUE(GuidPosition, "rpg target", loc);
    return TestResult::PASS;
}

TestResult CommandSetupTeleportGroup::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    Group* group = bot->GetGroup();
    if (!group)
    {
        // BL-44: a missing group used to be a silent PASS ("skipping"), which let a lost group join
        // (BL-42) surface later as the hop monitor's timeout. Fail honestly at the moment of the hop.
        message = "teleport group: group never formed (bot has no group)";
        return TestResult::ABORT;
    }

    // BL-44: optional "expect=<n>" - abort when the group never reached the expected size instead of
    // delivering to a fragment and letting the pass monitor time out.
    uint32 expect = 0;
    {
        std::string expectKey = "expect=";
        size_t pos = params.find(expectKey);
        if (pos != std::string::npos)
        {
            std::string valueStr = params.substr(pos + expectKey.length());
            size_t end = valueStr.find(' ');
            if (end != std::string::npos)
                valueStr = valueStr.substr(0, end);
            if (!valueStr.empty() && std::all_of(valueStr.begin(), valueStr.end(), ::isdigit))
                expect = (uint32)atoi(valueStr.c_str());
        }
    }
    if (expect && group->GetMembersCount() < expect)
    {
        message = "teleport group: group never formed (size " + std::to_string(group->GetMembersCount()) +
                  " < expected " + std::to_string(expect) + ")";
        return TestResult::ABORT;
    }

    float x = bot->GetPositionX();
    float y = bot->GetPositionY();
    float z = bot->GetPositionZ();
    uint32 mapId = bot->GetMapId();
    float orient = bot->GetOrientation();

    uint32 count = 0;
    std::string states;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->getSource();
        if (!member || member == bot)
            continue;

        // Test bots normally share the host's map, but route through the owning thread anyway so
        // the helper stays safe (and consistent with the rest of the codebase) if a test spans maps.
        //
        // The delivery is logged from *inside* the callback, because that is the only place that knows it
        // happened: RunOnOwningThread runs the callback inline when the member is on this map and defers
        // it to the world thread otherwise, and it silently skips a member that is out of world or
        // mid-teleport. The previous version counted the call instead, so "Teleported 3 group members"
        // could mean three no-ops. Logging inside the callback is also race-free: it runs on whichever
        // thread actually performs the move.
        states += " " + std::string(member->GetName()) + "(map" + std::to_string(member->GetMapId()) +
                  ",inWorld=" + (member->IsInWorld() ? "1" : "0") +
                  ",tp=" + (member->IsBeingTeleported() ? "1" : "0") + ")";

        ai->RunOnOwningThread(member, [&ctx, mapId, x, y, z, orient](Player* m)
        {
            // The return value matters: Player::TeleportTo refuses a charmed player, an invalid
            // coordinate, or a map the player may not enter - reporting the attempt without it was the
            // original over-claim. outDetail because one line per member per call is too much noise for
            // the generated instance scenarios; run with LogLevel = 2 to see it.
            const uint32 fromMap = m->GetMapId();
            const bool wasInWorld = m->IsInWorld();
            const bool wasTeleporting = m->IsBeingTeleported();
            const bool moved = PlayerbotAI::TeleportSafe(m, mapId, x, y, z, orient);

            // BL-44: record the members that were ACTUALLY delivered (moved=true). The "group on map"
            // monitor switches to causal mode when this sink is non-empty, so a member that roams to
            // the host's map by coincidence can no longer satisfy the pass condition. ctx (TestAction's
            // member) outlives the deferred callback: callbacks run on the next world tick while the
            // test is still in its observe window.
            if (moved)
                ctx.RecordDeliveredGroupMember(m->GetObjectGuid());

            sLog.outDetail("[TestAction] teleport group: delivering %s to map %u (from map %u, inWorld=%d, tp=%d) -> moved=%d",
                m->GetName(), mapId, fromMap, wasInWorld ? 1 : 0, wasTeleporting ? 1 : 0, moved ? 1 : 0);
        });
        ++count;
    }

    sLog.outString("[TestAction] teleport group: issued %u to map %u at (%.1f, %.1f, %.1f);%s",
        count, mapId, x, y, z, states.c_str());
    return TestResult::PASS;
}

TestResult CommandSetupPull::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    bool const useFocus = params.find("focus") == 0;
    uint32 entryId = useFocus ? ctx.focusMobEntry : (uint32)atoi(params.c_str());
    if (!entryId)
    {
        message = "Invalid creature entry: " + params;
        return TestResult::IMPOSSIBLE;
    }

    // Force load the grid at bot's location to ensure creatures are visible
    bot->GetMap()->ForceLoadGrid(bot->GetPositionX(), bot->GetPositionY());

    Creature* target = nullptr;
    if (useFocus)
    {
        Creature* focus = bot->IsInWorld() && bot->GetMap() ? bot->GetMap()->GetCreature(ctx.focusMobGuid) : nullptr;
        if (focus && focus->IsInWorld() && focus->IsAlive())
            target = focus;
        else
            sLog.outString("[TestAction] Bot %s pull focus: focus creature %u is gone, falling back to an entry search for %u",
                bot->GetName(), ctx.focusMobGuid.GetCounter(), entryId);
    }

    // First: search via Cell::VisitWorldObjects
    if (!target)
    {
        std::list<Creature*> creatures;
        MaNGOS::AnyUnitInObjectRangeCheck checker(bot, 500.0f);
        MaNGOS::CreatureListSearcher<MaNGOS::AnyUnitInObjectRangeCheck> searcher(creatures, checker);
        Cell::VisitWorldObjects(bot, searcher, 500.0f);

        for (auto& creature : creatures)
        {
            if (creature->GetEntry() == entryId && creature->IsAlive())
            {
                target = creature;
                break;
            }
        }
    }

    // Second: search via Map object store (finds creatures not in loaded grid cells)
    if (!target)
    {
        auto& store = bot->GetMap()->GetObjectsStore();
        for (auto itr = store.begin<Creature>(); itr != store.end<Creature>(); ++itr)
        {
            if (Creature* c = itr->second)
            {
                if (c->GetEntry() == entryId && c->IsAlive())
                {
                    target = c;
                    sLog.outString("[TestAction] pull: found %s (entry %u) via map store at dist %.1f",
                        c->GetName(), entryId, bot->GetDistance(c));
                    break;
                }
            }
        }
    }

    // Third: spawn the creature if it doesn't exist in the instance
    if (!target)
    {
        static bool pullDebugLogged = false;
        if (!pullDebugLogged)
        {
            sLog.outString("[TestAction] pull %u: creature not found on map %u at (%.1f, %.1f, %.1f), spawning it",
                entryId, bot->GetMapId(),
                bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
            pullDebugLogged = true;
        }

        target = bot->SummonCreature(entryId,
            bot->GetPositionX() + 5.0f, bot->GetPositionY(), bot->GetPositionZ(),
            bot->GetOrientation() + M_PI_F,
            TEMPSPAWN_MANUAL_DESPAWN, 0);

        if (!target)
        {
            message = "Failed to spawn creature entry " + std::to_string(entryId);
            return TestResult::IMPOSSIBLE;
        }

        sLog.outString("[TestAction] pull: spawned %s (entry %u) near bot", target->GetName(), entryId);
    }

    if (bot->IsMounted())
        bot->Unmount();

    bot->SetSelectionGuid(target->GetObjectGuid());
    bot->Attack(target, true);

    // Make the boss attack someone too (prevents evade). Outside GM mode that is the fight pull, and
    // the opener goes to the party's tank, as when a tank pulls, instead of a host that may be a
    // mage with 370 health (level 23) and whose death ends the test.
    // A tank is matched by spec too (IsTank(.., false)): the tank strategy is only on in combat. With
    // no tank in the party, the member with the most health takes the opener, if it has more than the host.
    Unit* opener = bot;
    if (!bot->IsGameMaster())
    {
        if (Group* group = bot->GetGroup())
        {
            Player* tank = nullptr;
            Player* sturdiest = nullptr;
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            {
                Player* member = ref->getSource();
                if (!member || member == bot || !member->IsInWorld() || !member->IsAlive() ||
                    member->GetMapId() != bot->GetMapId())
                    continue;
                if (!tank && PlayerbotAI::IsTank(member, false))
                    tank = member;
                if (!sturdiest || member->GetMaxHealth() > sturdiest->GetMaxHealth())
                    sturdiest = member;
            }
            if (tank)
                opener = tank;
            else if (sturdiest && sturdiest->GetMaxHealth() > bot->GetMaxHealth())
                opener = sturdiest;
        }
    }
    if (opener != bot)
        sLog.outString("[TestAction] pull: %s opens on %s (%u health)", target->GetName(), opener->GetName(), opener->GetMaxHealth());
    if (target->AI())
        target->AI()->AttackStart(opener);
    // Disable leashing so the boss doesn't evade
    target->GetCombatManager().SetLeashingDisable(true);
    ctx.focusMobEntry = entryId;
    ctx.focusMobGuid = target->GetObjectGuid();

    uint32 stealthSpell = 0;
    size_t stealthPos = params.find("stealth=");
    if (stealthPos != std::string::npos)
        stealthSpell = (uint32)atoi(params.c_str() + stealthPos + 8);

    if (stealthSpell)
    {
        uint8 visibilityGroup = VISIBILITY_ON;
        if (!ApplyTestAura(target, stealthSpell, visibilityGroup))
        {
            message = "pull: failed to apply stealth spell " + std::to_string(stealthSpell);
            return TestResult::IMPOSSIBLE;
        }

        WorldObject* viewPoint = bot->GetCamera().GetBody();
        bool const visible = viewPoint && target->IsVisibleForOrDetect(bot, viewPoint, true);

        sLog.outString("[TestAction] Bot %s pulled creature %s (entry %u) with stealth spell %u, visibility group %u, attackers %u, bot sees it: %s",
            bot->GetName(), target->GetName(), entryId, stealthSpell, uint32(visibilityGroup),
            uint32(target->getAttackers().size()), visible ? "yes" : "no");

        if (params.find("require visible") != std::string::npos && !visible)
        {
            message = "pull: the engine hides a unit that is attacking the bot (visibility group " +
                std::to_string(uint32(visibilityGroup)) + ", attackers " + std::to_string(uint32(target->getAttackers().size())) + ")";
            return TestResult::IMPOSSIBLE;
        }

        return TestResult::PASS;
    }

    sLog.outString("[TestAction] Bot %s pulling creature %s (entry %u) at distance %.1f",
        bot->GetName(), target->GetName(), entryId, bot->GetDistance(target));
    return TestResult::PASS;
}

TestResult CommandSpawnMob::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    uint32 entryId = atoi(params.c_str());
    if (!entryId)
    {
        message = "Invalid creature entry: " + params;
        return TestResult::IMPOSSIBLE;
    }

    float distance = 5.0f;
    size_t distancePos = params.find("dist=");
    if (distancePos != std::string::npos)
        distance = atof(params.c_str() + distancePos + 5);

    if (distance <= 0.0f)
    {
        message = "Invalid spawn distance: " + params;
        return TestResult::IMPOSSIBLE;
    }

    uint32 spawnLevel = 0;
    size_t levelPos = params.find("level=");
    if (levelPos != std::string::npos)
        spawnLevel = (uint32)atoi(params.c_str() + levelPos + 6);

    float leashRange = 0.0f;
    size_t leashPos = params.find("leash=");
    if (leashPos != std::string::npos)
        leashRange = atof(params.c_str() + leashPos + 6);

    if (leashPos != std::string::npos && leashRange <= 0.0f)
    {
        message = "Invalid leash range: " + params;
        return TestResult::IMPOSSIBLE;
    }

    uint32 stealthSpell = 0;
    size_t stealthPos = params.find("stealth=");
    if (stealthPos != std::string::npos)
        stealthSpell = (uint32)atoi(params.c_str() + stealthPos + 8);

    if (stealthPos != std::string::npos && !stealthSpell)
    {
        message = "Invalid stealth spell: " + params;
        return TestResult::IMPOSSIBLE;
    }

    float x = bot->GetPositionX() + distance;
    float y = bot->GetPositionY();

    size_t towardPos = params.find("toward ");
    if (towardPos != std::string::npos)
    {
        std::string towardName = params.substr(towardPos + 7);
        size_t nameEnd = towardName.find(' ');
        if (nameEnd != std::string::npos)
            towardName = towardName.substr(0, nameEnd);

        GuidPosition toward;
        if (!TestRegistry::ParseLocation(towardName, toward))
        {
            message = "Invalid spawn direction: " + towardName;
            return TestResult::IMPOSSIBLE;
        }

        float dx = toward.coord_x - bot->GetPositionX();
        float dy = toward.coord_y - bot->GetPositionY();
        float length = sqrt(dx * dx + dy * dy);
        if (length > 1.0f)
        {
            x = bot->GetPositionX() + dx / length * distance;
            y = bot->GetPositionY() + dy / length * distance;
        }
    }

    Player* healer = nullptr;
    if (params.find("aggro healer") != std::string::npos)
        if (Group* group = bot->GetGroup())
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                if (Player* member = ref->getSource(); member && member != bot && member->IsAlive() && member->GetMapId() == bot->GetMapId() && ai->IsHeal(member))
                    healer = member;

    // "aggro healer frozen": it stands next to the healer, frozen to the spot, and hits.
    const bool frozen = healer && params.find("frozen") != std::string::npos;
    float z = bot->GetPositionZ();
    if (frozen)
    {
        x = healer->GetPositionX() + 1.0f;
        y = healer->GetPositionY();
        z = healer->GetPositionZ();
    }

    // "bottom": below the bot, on the ground under the water.
    if (params.find("bottom") != std::string::npos)
        z = bot->GetTerrain()->GetHeightStatic(x, y, z);

    bot->GetMap()->ForceLoadGrid(bot->GetPositionX(), bot->GetPositionY());

    TempSpawnSettings settings(bot, entryId, x, y, z,
        bot->GetOrientation() + M_PI_F, TEMPSPAWN_MANUAL_DESPAWN, 0);
    settings.level = spawnLevel;

    // "still": it doesn't wander off.
    if (params.find("still") != std::string::npos)
        settings.movegen = IDLE_MOTION_TYPE;

#ifdef MANGOSBOT_TWO
    Creature* spawned = WorldObject::SummonCreature(settings, bot->GetMap(), bot->GetPhaseMask());
#else
    Creature* spawned = WorldObject::SummonCreature(settings, bot->GetMap());
#endif

    if (!spawned)
    {
        message = "Failed to spawn creature entry " + std::to_string(entryId);
        return TestResult::IMPOSSIBLE;
    }

    // "waypoint=8": it goes on with its round from there, not from the beginning
    if (size_t waypointPos = params.find("waypoint="); waypointPos != std::string::npos)
        spawned->GetMotionMaster()->SetNextWaypoint(uint32(atoi(params.c_str() + waypointPos + 9)));

    ctx.focusMobEntry = entryId;
    ctx.focusMobGuid = spawned->GetObjectGuid();
    ctx.spawnedMobs.push_back(spawned->GetObjectGuid());
    ctx.focusMobPassive = true;

    // "xp": worth a bot's while, like one that lives there. Spawned ones otherwise give nothing, and bots pass them by.
    if (params.find("xp") != std::string::npos)
        spawned->SetNoXP(false);

    // "hp=<n>": n times the health, for a fight that lasts.
    if (size_t hpPos = params.find("hp="); hpPos != std::string::npos)
        if (const uint32 times = (uint32)atoi(params.c_str() + hpPos + 3))
        {
            spawned->SetMaxHealth(spawned->GetMaxHealth() * times);
            spawned->SetHealth(spawned->GetMaxHealth());
        }

    // "corpse=x;y;z": there, and killed by the bot at once, to be looted.
    if (size_t corpsePos = params.find("corpse="); corpsePos != std::string::npos)
    {
        float cx = 0, cy = 0, cz = 0;
        if (sscanf(params.c_str() + corpsePos + 7, "%f;%f;%f", &cx, &cy, &cz) != 3)
        {
            message = "Invalid place for the corpse: " + params;
            return TestResult::IMPOSSIBLE;
        }
        spawned->NearTeleportTo(cx, cy, cz, 0.0f);
        spawned->SetLootRecipient(bot);
        Unit::DealDamage(bot, spawned, spawned->GetHealth(), nullptr, DIRECT_DAMAGE, SPELL_SCHOOL_MASK_NORMAL, nullptr, false);
    }

    if (leashRange > 0.0f)
    {
        float const sx = spawned->GetPositionX();
        float const sy = spawned->GetPositionY();
        spawned->GetCombatManager().SetLeashingCheck([sx, sy, leashRange](Unit*, float x, float y, float z)
        {
            return sqrt((x - sx) * (x - sx) + (y - sy) * (y - sy)) > leashRange;
        });
    }

    if (stealthSpell)
    {
        uint8 visibilityGroup = VISIBILITY_ON;
        if (!ApplyTestAura(spawned, stealthSpell, visibilityGroup))
        {
            message = "Failed to apply stealth spell " + std::to_string(stealthSpell) + " to spawned creature";
            return TestResult::IMPOSSIBLE;
        }

        sLog.outString("[TestAction] Bot %s spawned creature %s (entry %u) with stealth spell %u, visibility group %u",
            bot->GetName(), spawned->GetName(), entryId, stealthSpell, uint32(visibilityGroup));
    }

    // "pulled": the bot, a tank, pulls it the way it pulls in a dungeon.
    if (params.find("pulled") != std::string::npos)
    {
        PullStrategy* pull = PullStrategy::Get(ai);
        if (!pull || !pull->CanDoPullAction(spawned) ||
            !ai->DoSpecificAction("pull my target", Event("attack anything", spawned->GetObjectGuid()), true))
        {
            Item* ranged = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
            std::ostringstream out;
            out << "The bot has no way to pull " << spawned->GetName() << ": " << (pull ? pull->GetSpellName() : "no pull strategy") << " with "
                << (ranged ? ranged->GetProto()->Name1 : "no ranged weapon") << ", ammo " << bot->GetUInt32Value(PLAYER_AMMO_ID) << " x"
                << bot->GetItemCount(bot->GetUInt32Value(PLAYER_AMMO_ID)) << ", " << bot->GetDistance(spawned) << " yd, "
                << (bot->IsWithinLOSInMap(spawned) ? "in" : "not in") << " sight" << (pull && pull->CanDoPullAction(spawned) ? ", able to" : ", not able to");
            message = out.str();
            return TestResult::IMPOSSIBLE;
        }
    }

    // "aggro healer": it comes for the healer of the bot's group.
    if (params.find("aggro healer") != std::string::npos)
    {
        if (!healer || !spawned->AI())
        {
            message = "No healer in the group for the creature to go for";
            return TestResult::IMPOSSIBLE;
        }
        spawned->AI()->AttackStart(healer);

        if (frozen)
        {
            const uint32 frostbite = 12494;
            uint8 visibilityGroup = VISIBILITY_ON;
            if (!ApplyTestAura(spawned, frostbite, visibilityGroup))
            {
                message = "Failed to freeze the creature";
                return TestResult::IMPOSSIBLE;
            }
            if (SpellAuraHolder* holder = spawned->GetSpellAuraHolder(frostbite))
            {
                holder->SetAuraMaxDuration(30 * IN_MILLISECONDS);
                holder->SetAuraDuration(30 * IN_MILLISECONDS);
            }
        }
    }
    else if (params.find("aggro group") != std::string::npos)
    {
        Player* victim = nullptr;
        if (Group* group = bot->GetGroup())
        {
            for (Group::member_citerator itr = group->GetMemberSlots().begin(); itr != group->GetMemberSlots().end(); ++itr)
            {
                Player* member = sObjectMgr.GetPlayer(itr->guid);
                if (!member || member == bot || !member->IsInWorld() || !sServerFacade.IsAlive(member))
                    continue;

                victim = member;
                break;
            }
        }

        if (!victim)
        {
            std::list<Player*> players;
            MaNGOS::AnyPlayerInObjectRangeCheck check(bot, 60.0f);
            MaNGOS::PlayerListSearcher<MaNGOS::AnyPlayerInObjectRangeCheck> searcher(players, check);
            Cell::VisitAllObjects(bot, searcher, 60.0f);

            for (Player* candidate : players)
            {
                if (candidate == bot || !sServerFacade.IsAlive(candidate))
                    continue;

                victim = candidate;
                break;
            }
        }

        if (!victim)
        {
            sLog.outString("[TestAction] Bot %s found no other player nearby - 'aggro group' attacks the bot instead",
                bot->GetName());
            victim = bot;
        }

        if (spawned->AI())
            spawned->AI()->AttackStart(victim);

        sLog.outString("[TestAction] Bot %s spawned creature %s (entry %u) on %s",
            bot->GetName(), spawned->GetName(), entryId, victim->GetName());
    }
    else if (params.find("aggro") != std::string::npos && spawned->AI())
        spawned->AI()->AttackStart(bot);

    if (params.find("select") != std::string::npos)
    {
        bot->SetSelectionGuid(spawned->GetObjectGuid());
        AiObjectContext* context = ai->GetAiObjectContext();
        SET_AI_VALUE(ObjectGuid, "current target", spawned->GetObjectGuid());
    }

    sLog.outString("[TestAction] Bot %s spawned creature %s (entry %u) at distance %.1f",
        bot->GetName(), spawned->GetName(), entryId, bot->GetDistance(spawned));
    return TestResult::PASS;
}

TestResult CommandPremadeTalents::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    for (TalentPath* path : ChangeTalentsAction::getPremadePaths(bot->getClass(), params))
    {
        if (path->name != params)
            continue;

        sRandomPlayerbotMgr.SetValue(bot->GetGUIDLow(), "specNo", path->id + 1);
        std::ostringstream out;
        ChangeTalentsAction::AutoSelectTalents(bot, &out);
        return TestResult::PASS;
    }

    message = "No premade spec " + params;
    return TestResult::IMPOSSIBLE;
}

TestResult CommandSpawnObject::Execute(const std::string& params, Player* bot, PlayerbotAI* /*ai*/, TestContext& /*ctx*/, std::string& message)
{
    const uint32 entry = atoi(params.c_str());
    const size_t at = params.find("dist=");
    float x = bot->GetPositionX() + (at == std::string::npos ? 10.0f : atof(params.c_str() + at + 5)), y = bot->GetPositionY(), z = bot->GetPositionZ() + 2.0f;
    bot->UpdateAllowedPositionZ(x, y, z);

    Map* map = bot->GetMap();
    GameObject* object = ObjectMgr::GetGameObjectInfo(entry) ? GameObject::CreateGameObject(entry) : nullptr;
    if (!object || !object->Create(0, map->GenerateLocalLowGuid(HIGHGUID_GAMEOBJECT), entry, map, x, y, z, 0.0f))
    {
        delete object;
        message = "No such object: " + params;
        return TestResult::IMPOSSIBLE;
    }
    map->Add(object);
    object->ForcedDespawn(115 * IN_MILLISECONDS); // Gone for the next test
    return TestResult::PASS;
}

TestResult CommandTradeHour::Execute(const std::string& /*params*/, Player* /*bot*/, PlayerbotAI* ai, TestContext& /*ctx*/, std::string& /*message*/)
{
    AiObjectContext* context = ai->GetAiObjectContext();
    SET_AI_VALUE2(bool, "manual bool", "trade hour", true);
    RESET_AI_VALUE(TradeWork::Plan, "trade plan");
    return TestResult::PASS;
}

TestResult CommandSetSkill::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    uint32 skill = 0, value = 0;
    if (sscanf(params.c_str(), "%u %u", &skill, &value) != 2 || !bot->HasSkill(skill))
    {
        message = "The bot has no skill " + params;
        return TestResult::IMPOSSIBLE;
    }

    bot->SetSkill(skill, value, std::max<uint32>(value, bot->GetSkillMaxPure(skill)));
    return TestResult::PASS;
}

TestResult CommandBreakWeapon::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    // "break weapon all": all the worn gear, as after many deaths.
    if (params == "all")
        bot->DurabilityLossAll(1.0, false);

    Item* weapon = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    if (!weapon)
    {
        message = "break weapon: the bot has no main hand weapon";
        return TestResult::IMPOSSIBLE;
    }

    bot->DurabilityPointsLoss(weapon, weapon->GetUInt32Value(ITEM_FIELD_MAXDURABILITY));
    if (!weapon->IsBroken())
    {
        message = "break weapon: this weapon doesn't wear out";
        return TestResult::IMPOSSIBLE;
    }

    return TestResult::PASS;
}

TestResult CommandReleasePet::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    if (bot->GetPet())
        bot->RemovePet(PET_SAVE_AS_DELETED);

    std::vector<uint32> saved;
    if (auto result = CharacterDatabase.PQuery("SELECT id FROM character_pet WHERE owner = '%u'", bot->GetGUIDLow()))
    {
        do
            saved.push_back(result->Fetch()[0].GetUInt32());
        while (result->NextRow());
    }
    for (uint32 id : saved)
        Pet::DeleteFromDB(id);

    // "release pet keep spells": the hunter keeps Tame Beast and the other pet spells, as after its class quests
    if (params.find("keep spells") != std::string::npos)
        return TestResult::PASS;

    for (uint32 spell : { 1515u, 883u, 2641u, 982u, 6991u, 5149u })
        if (bot->HasSpell(spell))
            bot->removeSpell(spell);

    return TestResult::PASS;
}

TestResult CommandSummonPet::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    uint32 const entry = static_cast<uint32>(std::strtoul(params.c_str(), nullptr, 10));
    uint32 const spellId = entry == 416 ? 688 : entry == 1860 ? 697 : 0;
    if (!spellId)
    {
        message = "summon pet: only 416 (imp) and 1860 (voidwalker)";
        return TestResult::IMPOSSIBLE;
    }

    if (!bot->GetPet() || bot->GetPet()->GetEntry() != entry)
    {
        if (bot->GetPet())
            bot->RemovePet(PET_SAVE_NOT_IN_SLOT);
        bot->CastSpell(bot, spellId, TRIGGERED_OLD_TRIGGERED);
    }

    Pet* pet = bot->GetPet();
    if (!pet || pet->GetEntry() != entry || !pet->AI())
        return TestResult::PENDING;

    if (params.find("passive") != std::string::npos)
        pet->AI()->SetReactState(REACT_PASSIVE);
    return TestResult::PASS;
}

TestResult CommandTakeItem::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    uint32 const itemId = static_cast<uint32>(std::strtoul(params.c_str(), nullptr, 10));
    if (uint32 const count = bot->GetItemCount(itemId))
        bot->DestroyItemCount(itemId, count, true);
    return bot->HasItemCount(itemId, 1) ? TestResult::IMPOSSIBLE : TestResult::PASS;
}

TestResult CommandSetMana::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    bot->SetPower(POWER_MANA, bot->GetMaxPower(POWER_MANA) * std::atoi(params.c_str()) / 100);
    return TestResult::PASS;
}

TestResult CommandWakeAfter::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    bot->m_events.AddEvent(new UnitLambdaEvent(*bot, [](Unit& unit)
    {
        if (PlayerbotAI* ai = static_cast<Player&>(unit).GetPlayerbotAI())
            ai->SetActionDuration(uint32(0));
    }), bot->m_events.CalculateTime(std::atoi(params.c_str()) * IN_MILLISECONDS));
    return TestResult::PASS;
}

TestResult CommandLearn::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    uint32 const spellId = static_cast<uint32>(std::strtoul(params.c_str(), nullptr, 10));
    if (!sServerFacade.LookupSpellInfo(spellId))
    {
        message = "learn: no spell " + params;
        return TestResult::IMPOSSIBLE;
    }

    if (!bot->HasSpell(spellId))
        bot->learnSpell(spellId, false);
    return TestResult::PASS;
}

TestResult CommandSickness::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    bot->CastSpell(bot, SPELL_ID_PASSIVE_RESURRECTION_SICKNESS, TRIGGERED_OLD_TRIGGERED);
    SpellAuraHolder* sickness = bot->GetSpellAuraHolder(SPELL_ID_PASSIVE_RESURRECTION_SICKNESS);
    if (!sickness)
    {
        message = "sickness: the bot didn't get it";
        return TestResult::IMPOSSIBLE;
    }

    if (int const seconds = std::atoi(params.c_str()))
    {
        sickness->SetAuraDuration(seconds * IN_MILLISECONDS);
        sickness->UpdateAuraDuration();
    }
    return TestResult::PASS;
}

TestResult CommandAura::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    uint32 const spellId = static_cast<uint32>(std::strtoul(params.c_str(), nullptr, 10));
    if (sServerFacade.LookupSpellInfo(spellId))
        bot->CastSpell(bot, spellId, TRIGGERED_OLD_TRIGGERED);
    if (bot->HasAura(spellId))
        return TestResult::PASS;

    message = "aura: the bot didn't get " + params;
    return TestResult::IMPOSSIBLE;
}

TestResult CommandGhost::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    // "ghost <place> again": it died here ten minutes ago as well.
    const size_t again = params.find(" again");
    if (again != std::string::npos)
        ai->deadlyGoals.DiedAgain(WorldPosition(bot), time(nullptr) - 10 * MINUTE);

    if (!bot->IsAlive() || bot->GetCorpse())
    {
        message = "ghost: the bot is dead already";
        return TestResult::IMPOSSIBLE;
    }

    GuidPosition loc;
    if (!TestRegistry::ParseLocation(params.substr(0, again), loc) || loc.mapid != bot->GetMapId())
    {
        message = "ghost: no such place on this map: " + params;
        return TestResult::IMPOSSIBLE;
    }

    bot->SetHealth(0);
    bot->KillPlayer();
    bot->BuildPlayerRepop();
    // As RepopAtGraveyard does: otherwise the bot is released again when it logs out, which stops the server.
    bot->SetBotDeathTimer();
    return PlayerbotAI::TeleportSafe(bot, loc.mapid, loc.coord_x, loc.coord_y, loc.coord_z, bot->GetOrientation()) ? TestResult::PASS : TestResult::IMPOSSIBLE;
}

TestResult CommandWound::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    int const percent = std::atoi(params.c_str());
    if (percent < 1 || percent > 100)
    {
        message = "wound: percent of health from 1 to 100";
        return TestResult::IMPOSSIBLE;
    }

    bot->SetHealth(std::max<uint32>(1, bot->GetMaxHealth() * percent / 100));
    return TestResult::PASS;
}

TestResult CommandNeighbourInTrouble::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    auto number = [&](char const* name, float otherwise)
    {
        size_t const pos = params.find(name);
        return pos == std::string::npos ? otherwise : float(atof(params.c_str() + pos + strlen(name)));
    };

    Player* neighbour = ctx.spawnedBots.empty() ? nullptr : sObjectMgr.GetPlayer(ctx.spawnedBots.front());
    if (!neighbour || !neighbour->IsInWorld() || !neighbour->GetPlayerbotAI() || neighbour->IsBeingTeleported())
    {
        message = "Waiting for the spawned bot";
        return TestResult::PENDING;
    }

    float const x = bot->GetPositionX() + number("dist=", 25.0f), y = bot->GetPositionY();
    float z = bot->GetPositionZ();
    bot->UpdateAllowedPositionZ(x, y, z);
    if (neighbour->GetMapId() != bot->GetMapId() || neighbour->GetDistance(x, y, z) > 5.0f)
    {
        neighbour->GetPlayerbotAI()->ChangeStrategy("-travel,-rpg,-wander,-grind,-loot,-gather,-bg", BotState::BOT_STATE_NON_COMBAT);
        neighbour->TeleportTo(bot->GetMapId(), x, y, z, 0.0f);
        message = "Waiting for the spawned bot to arrive";
        return TestResult::PENDING;
    }

    TempSpawnSettings settings(bot, atoi(params.c_str()), x + 2.0f, y, z, M_PI_F, TEMPSPAWN_MANUAL_DESPAWN, 0);
    settings.level = uint32(number("level=", 0.0f));
#ifdef MANGOSBOT_TWO
    Creature* attacker = WorldObject::SummonCreature(settings, bot->GetMap(), bot->GetPhaseMask());
#else
    Creature* attacker = WorldObject::SummonCreature(settings, bot->GetMap());
#endif
    if (!attacker)
    {
        message = "Failed to spawn the creature: " + params;
        return TestResult::IMPOSSIBLE;
    }

    // Not its entry: that makes it the boss of the test, which the bot is ordered to attack. Until 2027-01-02 the tests of helping
    // passed for no other reason.
    ctx.focusMobGuid = attacker->GetObjectGuid();
    ctx.spawnedMobs.push_back(attacker->GetObjectGuid());
    attacker->SetNoXP(false);
    neighbour->SetHealth(std::max<uint32>(1, neighbour->GetMaxHealth() * number("wound=", 100.0f) / 100));
    attacker->SetMaxHealth(uint32(attacker->GetMaxHealth() * number("hp=", 1.0f)));
    attacker->SetHealth(std::max<uint32>(1, attacker->GetMaxHealth() * number("hurt=", 100.0f) / 100));
    attacker->AI()->AttackStart(neighbour);
    attacker->SetLootRecipient(neighbour); // As in every fight that has gone on for a moment
    if (params.find("helped") != std::string::npos) // The bot does nothing of its own before it is observed
        HelpTargetValue::Began(bot, attacker);
    return TestResult::PASS;
}

TestResult CommandFall::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    // As after a jump that ends in the air: the bot works out where it lands from there.
    const float top = bot->GetPositionZ() + std::atof(params.c_str());
    ai->StopMoving();
    bot->Relocate(bot->GetPositionX(), bot->GetPositionY(), top);
    bot->SetFallInformation(0, top);
    ai->ResetJumpDestination();
    ai->SetFallAfterJump();
    ai->SetJumpTime(sWorld.GetCurrentMSTime() + 1);
    return TestResult::PASS;
}

// forget flights [<node> ...]: only the flight points of a new character are left, and those named.
TestResult CommandForgetFlights::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    bot->InitTaxiNodes();
    std::istringstream nodes(params);
    for (uint32 node; nodes >> node;)
        bot->m_taxi.SetTaximaskNode(node);
    // Otherwise the answer from before a teleport stands for half a minute, and the bot sets out on something else.
    ai->GetAiObjectContext()->GetValue<std::vector<int32>>("new flight masters")->Reset();
    return TestResult::PASS;
}

TestResult CommandUnlearn::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    // "professions": a bot is made with two, and with their recipes
    if (params == "professions")
    {
        for (uint32 skill : { SKILL_ALCHEMY, SKILL_BLACKSMITHING, SKILL_ENCHANTING, SKILL_ENGINEERING, SKILL_HERBALISM, SKILL_LEATHERWORKING, SKILL_MINING, SKILL_SKINNING, SKILL_TAILORING })
            if (bot->HasSkill(skill))
                TradeWork::Forget(bot, skill);
        for (uint32 tool : { 2901, 5956, 6219, 7005 })
            if (const uint32 count = bot->GetItemCount(tool, true))
                bot->DestroyItemCount(tool, count, true);
        return TestResult::PASS;
    }

    // "mounts": a bot is made with one from level 40 on, and with the riding to go with it
    if (params == "mounts")
    {
        std::vector<uint32> spells = { 33388, 33391 };
        for (auto const& [id, spell] : bot->GetSpellMap())
            if (SpellEntry const* info = sServerFacade.LookupSpellInfo(id); info && spell.state != PLAYERSPELL_REMOVED && info->EffectApplyAuraName[0] == SPELL_AURA_MOUNTED)
                spells.push_back(id);
        for (uint32 id : spells)
            bot->removeSpell(id);
        bot->SetSkill(SKILL_RIDING, 0, 0);
        ai->GetAiObjectContext()->GetValue<uint32>("max mount speed")->Reset();
        return TestResult::PASS;
    }

    bot->removeSpell(static_cast<uint32>(std::strtoul(params.c_str(), nullptr, 10)));
    return TestResult::PASS;
}

TestResult CommandTakeRanged::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    if (bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED))
        bot->DestroyItem(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED, true);
    return TestResult::PASS;
}

TestResult CommandTakeAmmo::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    // Not just what fits the weapon it holds.
    std::set<uint32> ammo;
    for (Item* item : ai->GetInventoryItems())
        if (item->GetProto()->Class == ITEM_CLASS_PROJECTILE)
            ammo.insert(item->GetEntry());
    for (uint32 entry : ammo)
        bot->DestroyItemCount(entry, bot->GetItemCount(entry), true);
    return TestResult::PASS;
}

TestResult CommandTakePotions::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    std::set<uint32> potions;
    AiObjectContext* context = ai->GetAiObjectContext();
    for (char const* kind : { "healing potion", "mana potion", "healthstone" })
        for (Item* item : AI_VALUE2(std::list<Item*>, "inventory items", kind))
            potions.insert(item->GetEntry());
    for (uint32 potion : potions)
        bot->DestroyItemCount(potion, bot->GetItemCount(potion), true);
    return TestResult::PASS;
}

TestResult CommandTakeFood::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    std::set<uint32> food;
    for (Item* item : ai->GetInventoryItems())
        if (ItemUsageValue::IsHpFoodOrDrink(item->GetProto()) || ItemUsageValue::IsManaFoodOrDrink(item->GetProto()))
            food.insert(item->GetEntry());
    for (uint32 entry : food)
        bot->DestroyItemCount(entry, bot->GetItemCount(entry), true);
    return TestResult::PASS;
}

TestResult CommandTakeHearthstone::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    bot->DestroyItemCount(6948, 1, true);
    return TestResult::PASS;
}

TestResult CommandTakeOffhand::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    if (bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND))
        bot->DestroyItem(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND, true);
    return TestResult::PASS;
}

TestResult CommandTalents::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    int const wanted = std::atoi(params.c_str());

    bot->resetTalents(true);
    for (uint32 i = 0; i < sTalentStore.GetNumRows(); ++i)
    {
        TalentEntry const* talent = sTalentStore.LookupEntry(i);
        TalentTabEntry const* tab = talent ? sTalentTabStore.LookupEntry(talent->TalentTab) : nullptr;
        if (!tab || !(tab->ClassMask & bot->getClassMask()) || int(tab->tabpage) != wanted || talent->Row)
            continue;

        for (uint32 rank = 0; rank < MAX_TALENT_RANK && talent->RankID[rank] && bot->GetFreeTalentPoints(); ++rank)
            bot->LearnTalent(talent->TalentID, rank);
    }

    ai->ResetStrategies();

    if (AiFactory::GetPlayerSpecTab(bot) == wanted)
        return TestResult::PASS;

    message = "talents: the bot did not get talents in tab " + params;
    return TestResult::FAIL;
}

TestResult CommandSetupMail::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    Item* item = Item::CreateItem(atoi(params.c_str()), 1, bot);
    if (!item)
    {
        message = "mail: there is no item " + params;
        return TestResult::IMPOSSIBLE;
    }

    item->SaveToDB();
    MailDraft("Auction expired", "").AddItem(item).SendMailTo(MailReceiver(bot), MailSender(bot));

    // An online receiver gets the letter at the front of the box. "mail <item> <hours>" makes it an old one.
    const size_t hours = params.find(' ');
    if (hours != std::string::npos && bot->GetMailBegin() != bot->GetMailEnd())
        (*bot->GetMailBegin())->deliver_time -= atoi(params.c_str() + hours) * HOUR;

    return TestResult::PASS;
}

TestResult CommandSetupStealth::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    bool const self = params.find("self") != std::string::npos;

    uint32 spellId = self ? 1784 : 22766;
    size_t spellPos = params.find("spell=");
    if (spellPos != std::string::npos)
        spellId = (uint32)atoi(params.c_str() + spellPos + 6);

    if (!spellId)
    {
        message = "stealth: invalid spell id in " + params;
        return TestResult::IMPOSSIBLE;
    }

    Unit* target = nullptr;
    if (self)
        target = bot;
    else if (bot->IsInWorld() && bot->GetMap())
        target = bot->GetMap()->GetCreature(ctx.focusMobGuid);

    if (!target || !target->IsInWorld())
    {
        message = "stealth: no focus creature in world (spawn mob first)";
        return TestResult::IMPOSSIBLE;
    }

    bool const requireHeld = params.find("require held") != std::string::npos;
    if (requireHeld && !IsFocusTargetHeld(bot, ai, ctx))
    {
        AiObjectContext* context = ai->GetAiObjectContext();
        std::list<ObjectGuid> possible = context->GetValue<std::list<ObjectGuid> >("possible targets")->Get();
        std::string listed;
        for (ObjectGuid const& guid : possible)
            listed += std::to_string(guid.GetCounter()) + " ";

        message = "stealth: the bot did not hold the focus target (focus=" + std::to_string(ctx.focusMobGuid.GetCounter()) +
            " inList=" + (std::find(possible.begin(), possible.end(), ctx.focusMobGuid) != possible.end() ? "yes" : "no") +
            " friendly=" + (sServerFacade.IsFriendlyTo(target, bot) ? "yes" : "no") +
            " attackable=" + (bot->CanAttack(target) ? "yes" : "no") +
            " flags=" + std::to_string(target->GetUInt32Value(UNIT_FIELD_FLAGS)) +
            " hidden=" + (PossibleTargetsValue::IsHiddenFrom(target, bot) ? "yes" : "no") +
            " alive=" + (target->IsAlive() ? "yes" : "no") +
            " attackers=" + std::to_string(uint32(target->getAttackers().size())) +
            " inCombat=" + (bot->IsInCombat() ? "yes" : "no") +
            " distance=" + std::to_string(uint32(bot->GetDistance(target))) + "y list=" + listed + ")";
        return TestResult::IMPOSSIBLE;
    }

    uint8 visibilityGroup = VISIBILITY_ON;
    if (!ApplyTestAura(target, spellId, visibilityGroup))
    {
        message = "stealth: spell " + std::to_string(spellId) + " could not be applied to " + target->GetName();
        return TestResult::IMPOSSIBLE;
    }

    if (requireHeld)
        ctx.targetHeldSeen = true;

    WorldObject* viewPoint = bot->GetCamera().GetBody();
    bool const visible = viewPoint && target->IsVisibleForOrDetect(bot, viewPoint, true);

    message = std::string(target->GetName()) + " got spell " + std::to_string(spellId) +
        ", visibility group " + std::to_string(uint32(visibilityGroup)) +
        ", bot sees it: " + (visible ? "yes" : "no") +
        " at " + std::to_string(uint32(bot->GetDistance(target))) + "y";

    sLog.outString("[TestAction] Bot %s stealth: %s", bot->GetName(), message.c_str());
    return TestResult::PASS;
}

TestResult CommandFollowFocus::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    Creature* focus = bot->IsInWorld() && bot->GetMap() ? bot->GetMap()->GetCreature(ctx.focusMobGuid) : nullptr;
    if (!focus || !focus->IsInWorld())
    {
        message = "follow focus: no focus mob spawned yet";
        return TestResult::PENDING;
    }

    ai->ChangeStrategy("+follow,-rpg,-travel,-stay,-guard,-wander,-passive", BotState::BOT_STATE_NON_COMBAT);
    ai->ChangeStrategy("-stay,-guard,-wander", BotState::BOT_STATE_COMBAT);
    AiObjectContext* context = ai->GetAiObjectContext();
    SET_AI_VALUE(GuidPosition, "manual follow target", focus);

    return TestResult::PASS;
}

TestResult CommandKillFocus::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    Creature* focus = bot->IsInWorld() && bot->GetMap() ? bot->GetMap()->GetCreature(ctx.focusMobGuid) : nullptr;
    if (!focus)
    {
        message = "kill focus: no focus mob spawned yet";
        return TestResult::PENDING;
    }

    if (!focus->IsAlive())
    {
        message = "kill focus: focus mob already dead";
        return TestResult::PASS;
    }

    if (!focus->HasLootRecipient()) // Otherwise its corpse holds nothing
        focus->SetLootRecipient(bot);
    Unit::Kill(bot, focus, DIRECT_DAMAGE, nullptr, false, false);

    return TestResult::PASS;
}

TestResult CommandAwaitFocusCorpse::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    uint32 graceSeconds = 20;
    if (!params.empty())
    {
        std::string graceStr = params;
        if (TryParseUInt32Strict(graceStr, graceSeconds, message, GetName()) != TestResult::PASS)
            return TestResult::IMPOSSIBLE;
    }

    Creature* focus = bot->IsInWorld() && bot->GetMap() ? bot->GetMap()->GetCreature(ctx.focusMobGuid) : nullptr;
    if (!focus)
    {
        message = "await focus corpse: focus mob despawned";
        return TestResult::FAIL;
    }

    if (focus->IsAlive())
        return TestResult::PENDING;

    if (sServerFacade.GetDeathState(focus) == CORPSE && focus->HasFlag(UNIT_DYNAMIC_FLAGS, UNIT_DYNFLAG_LOOTABLE))
    {
        AiObjectContext* context = bot->GetPlayerbotAI()->GetAiObjectContext();
        AI_VALUE(LootObjectStack*, "available loot")->Add(focus->GetObjectGuid());
        ctx.waitTime = 0;
        message = "focus corpse lootable and registered";
        return TestResult::PASS;
    }

    if (!ctx.waitTime)
        ctx.waitTime = WorldTimer::getMSTime();

    if (WorldTimer::getMSTimeDiff(ctx.waitTime, WorldTimer::getMSTime()) < graceSeconds * 1000)
        return TestResult::PENDING;

    message = "await focus corpse: corpse never became lootable (no loot recipient?)";
    return TestResult::FAIL;
}

TestResult CommandSetValue::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    // Expected format: "set value <datatype> <valueName> <valueToSetTo>"
    AiObjectContext* context = bot->GetPlayerbotAI()->GetAiObjectContext();

    std::string datatype;
    std::string valueStr;

    // "set value seconds ago <valueName> => <seconds>": the datatype is two words
    const std::string ago = "seconds ago ";
    if (params.find(ago) == 0)
    {
        datatype = "seconds ago";
        valueStr = params.substr(ago.size());
    }
    else if (TrySplitOnce(params, " ", datatype, valueStr, message, GetName()) != TestResult::PASS)
    {
        message = "Invalid format for set value: " + params;
        return TestResult::IMPOSSIBLE;
    }

    std::string valueName;
    std::string valueToSetTo;
    if (TrySplitOnce(valueStr, "=>", valueName, valueToSetTo, message, GetName()) != TestResult::PASS)
    {
        message = "Invalid format for set value: " + params;
        return TestResult::IMPOSSIBLE;
    }

    bool isAiValue = context->HasSupportedValue(valueToSetTo);

    if (datatype == "bool")
    {
        bool value = isAiValue ? AI_VALUE(bool, valueToSetTo) : (valueToSetTo == "true");
        SET_AI_VALUE(bool, valueName, value);
        return TestResult::PASS;
    }
    else if (datatype == "uint32")
    {
        uint32 value = isAiValue ? AI_VALUE(uint32, valueToSetTo) : atoi(valueToSetTo.c_str());
        SET_AI_VALUE(uint32, valueName, value);
        return TestResult::PASS;
    }
    else if (datatype == "GuidPosition")
    {
        GuidPosition value = isAiValue ? AI_VALUE(GuidPosition, valueToSetTo) : GuidPosition(valueToSetTo);
        SET_AI_VALUE(GuidPosition, valueName, value);
        return TestResult::PASS;
    }
    else if (datatype == "string")
    {
        std::string value = isAiValue ? AI_VALUE(std::string, valueToSetTo) : valueToSetTo;
        SET_AI_VALUE(std::string, valueName, value);
        return TestResult::PASS;
    }

    else if (datatype == "seconds ago")
    {
        SET_AI_VALUE(time_t, valueName, time(0) - atoi(valueToSetTo.c_str()));
        return TestResult::PASS;
    }

    message = "Unsupported datatype for set value: " + datatype;
    return TestResult::IMPOSSIBLE;
}
// BL-47(a) follow-up: honest setup check for "is the giver/taker actually alive in the world".
// five_signets evidence: the bot teleported to the giver's exact coords and the travel flip fired,
// but the creature was not found by an 80-yd unit search - the run then burned 900 s on an accept
// that could never happen. This command fails fast instead. Usage:
//   "require creature alive <location> [yd]"   (yd defaults to 300; searches around the bot)
TestResult CommandRequireCreatureAlive::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    std::string locName = params;
    float radius = 300.0f;

    // Optional trailing numeric radius: "<location> <yd>"
    size_t lastSpace = locName.find_last_of(" \t");
    if (lastSpace != std::string::npos)
    {
        std::string maybeRadius = locName.substr(lastSpace + 1);
        if (!maybeRadius.empty() && std::all_of(maybeRadius.begin(), maybeRadius.end(), ::isdigit))
        {
            radius = (float)atoi(maybeRadius.c_str());
            if (radius <= 0.0f)
                radius = 300.0f;
            locName = locName.substr(0, lastSpace);
        }
    }

    // Trim leading whitespace left over from the command-name split.
    size_t nameStart = locName.find_first_not_of(" \t");
    if (nameStart == std::string::npos)
    {
        message = "require creature alive: missing location";
        return TestResult::IMPOSSIBLE;
    }
    locName = locName.substr(nameStart);

    GuidPosition loc;
    if (!TestRegistry::ParseLocation(locName, loc))
    {
        message = "Invalid location: " + locName;
        return TestResult::IMPOSSIBLE;
    }

    if (!loc || !loc.IsCreature() || !loc.GetEntry())
    {
        // GameObject locations (rare givers/takers) are not covered by this check - skip honestly.
        message = "Location " + locName + " is not a creature - alive check skipped";
        return TestResult::PASS;
    }

    uint32 entry = loc.GetEntry();

    std::list<Creature*> found;
    MaNGOS::NearestCreatureEntryWithLiveStateInObjectRangeCheck checker(*bot, entry, true, false, radius);
    MaNGOS::CreatureListSearcher<MaNGOS::NearestCreatureEntryWithLiveStateInObjectRangeCheck> searcher(found, checker);
    Cell::VisitAllObjects(bot, searcher, radius);

    if (found.empty())
    {
        message = "Creature " + std::to_string(entry) + " (" + locName + ") not found ALIVE within "
            + std::to_string((uint32)radius) + " yd of the bot - giver/taker missing from the world";
        return TestResult::ABORT;
    }

    Creature* creature = found.front();
    std::ostringstream out;
    out << "Creature " << entry << " (" << (creature->GetName() ? creature->GetName() : "?")
        << ") alive at " << (uint32)bot->GetDistance(creature) << " yd";
    message = out.str();
    return TestResult::PASS;
}

namespace
{
    std::string TrimSpaces(const std::string& value)
    {
        const size_t begin = value.find_first_not_of(" \t");

        if (begin == std::string::npos)
            return "";

        const size_t end = value.find_last_not_of(" \t");
        return value.substr(begin, end - begin + 1);
    }
}

TestResult CommandSetupTransportMode::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    const std::string value = TrimSpaces(params);

    if (value == "default" || value == "none" || value == "off")
    {
        sRandomPlayerbotMgr.SetValue(bot, "transport_mode", 0, "", 0);
        return TestResult::PASS;
    }

    if (value.size() != 1 || value[0] < '0' || value[0] > '2')
    {
        message = "Invalid transport mode: '" + value + "' (expected 0, 1, 2 or default)";
        return TestResult::IMPOSSIBLE;
    }

    sRandomPlayerbotMgr.SetValue(bot, "transport_mode", (uint32)(value[0] - '0') + 1, "", 0x7FFFFFFF);
    return TestResult::PASS;
}

TestResult CommandSetupBoardTransport::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    const std::string value = TrimSpaces(params);
    uint32 entry = 0;

    if (value != "nearest" && !value.empty())
    {
        if (value.find_first_not_of("0123456789") != std::string::npos)
        {
            message = "Invalid transport entry: '" + value + "' (expected an entry or nearest)";
            return TestResult::IMPOSSIBLE;
        }

        entry = (uint32)atol(value.c_str());
    }

    WorldPosition botPos(bot);
    std::set<GenericTransport*> found = entry ? botPos.getTransports(entry) : botPos.getTransports();

    GenericTransport* nearest = nullptr;
    float nearestDistance = 0.0f;

    for (GenericTransport* transport : found)
    {
        const float distance = botPos.distance(transport);

        if (!nearest || distance < nearestDistance)
        {
            nearest = transport;
            nearestDistance = distance;
        }
    }

    if (!nearest || nearestDistance > 150.0f)
        return TestResult::PENDING;

    if (bot->GetTransport() == nearest)
        return TestResult::PASS;

    WorldPosition stop;

    Transport* scheduled = dynamic_cast<Transport*>(nearest);

    if (scheduled && !scheduled->GetKeyFrames().empty() && !MovementAction::TransportAtStop(nearest, stop))
        return TestResult::PENDING;

    if (!MovementAction::MoveOnTransport(ai, nearest, true, stop, WorldPosition()))
        return TestResult::PENDING;

    return TestResult::PASS;
}
