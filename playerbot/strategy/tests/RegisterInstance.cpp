#include "playerbot/playerbot.h"
#include "TestRegistry.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/TravelNode.h"

#include <algorithm>
#include <functional>
#include <sstream>

#include "Server/DBCStores.h"

using namespace ai;

namespace
{
    using ScenarioParams = std::map<std::string, std::string>;

    bool ResolveInstanceEntry(const MapEntry* mapEntry, std::string& mapName, GuidPosition& entry)
    {


        TravelNode* best = nullptr;
        std::shared_lock<std::shared_timed_mutex> nodeLock(sTravelNodeMap.m_nMapMtx);
        for (auto& node : sTravelNodeMap.getNodes())
        {
            if (node->getMapId() != mapEntry->MapID)
                continue;

            std::string nodeName = node->getName();
            std::transform(nodeName.begin(), nodeName.end(), nodeName.begin(), ::tolower);
            if (nodeName.find("entrance") != std::string::npos)
            {
                best = node;
                break;
            }

            if (!best && node->isPortal())
                best = node;
        }

        if (!best)
        {
            static std::set<uint32> loggedMaps;
            if (loggedMaps.insert(mapEntry->MapID).second)
                sLog.outError("[TESTGEN] no travel node on instance map %u (%s) - scenario tests skipped for it",
                    mapEntry->MapID, mapEntry->name[0]);
            return false;
        }


        mapName = mapEntry->name[0];
        mapName.erase(std::remove_if(mapName.begin(), mapName.end(), ::isspace), mapName.end());
        mapName += "_inside";
        TestRegistry::RegisterNamedLocation(mapName, GuidPosition(ObjectGuid(), *best->getPosition()));
        return TestRegistry::ParseLocation(mapName, entry) && entry.getMapId() == mapEntry->MapID;
    }
}

std::string TestRegistry::ApplyScenarioParams(const std::string& line, const std::map<std::string, std::string>& params)
{
    std::string expanded = line;
    for (const auto& pair : params)
    {
        const std::string token = "$(" + pair.first + ")";
        size_t pos = 0;
        while ((pos = expanded.find(token, pos)) != std::string::npos)
        {
            expanded.replace(pos, token.length(), pair.second);
            pos += pair.second.length();
        }
    }

    return expanded;
}

std::vector<std::string> TestRegistry::ApplyScenarioParams(const std::vector<std::string>& script,
    const std::map<std::string, std::string>& params)
{
    std::vector<std::string> expanded;
    expanded.reserve(script.size());
    for (const std::string& line : script)
        expanded.push_back(ApplyScenarioParams(line, params));

    return expanded;
}

namespace
{
    // File-local duplicate of the (private) TestRegistry::ApplyScenarioParams line expansion;
    // kept here so the header stays untouched.
    std::string ExpandScenarioLine(const std::string& line, const ScenarioParams& params)
    {
        std::string expanded = line;
        for (const auto& pair : params)
        {
            const std::string token = "$(" + pair.first + ")";
            size_t pos = 0;
            while ((pos = expanded.find(token, pos)) != std::string::npos)
            {
                expanded.replace(pos, token.length(), pair.second);
                pos += token.length();
            }
        }

        return expanded;
    }

    // Encounter-teleport approach point (operator request, 2026-09-30): instead of dropping the raid
    // on top of the boss, place it 1.5x the boss's aggro radius away, on the travel-node path from
    // the boss toward an instance exit (i.e. where a group arriving through the instance would stand).
    // Aggro radius mirrors the core's documented model (Unit::GetAttackDistance): 18 yd at equal
    // level, -1 yd per player level above the mob, floored at 5 yd, scaled by the aggro rate config.
    // Returns the point as a "mapId;x;y;z;0" string; falls back to the boss position itself when no
    // route/exit can be resolved (with a [TESTGEN] note).
    std::string ComputeBossApproachCoords(const MapEntry* mapEntry, const WorldPosition& bossPos,
                                          uint32 bossLevel, uint32 botLevel)
    {
        float aggroRate = sWorld.getConfig(CONFIG_FLOAT_RATE_CREATURE_AGGRO);
        if (aggroRate <= 0.0f)
            aggroRate = 1.0f;

        const float aggroRadius = std::max(5.0f, 18.0f - float(int32(botLevel) - int32(bossLevel))) * aggroRate;
        const float approachDist = 1.5f * aggroRadius;

        auto formatCoords = [](const WorldPosition& pos)
        {
            std::ostringstream out;
            out << pos.getMapId() << ";" << pos.getX() << ";" << pos.getY() << ";" << pos.getZ() << ";0";
            return out.str();
        };

        // Boss node: nearest travel node on the instance map. Exit node: name contains "exit".
        TravelNode* bossNode = nullptr;
        TravelNode* exitNode = nullptr;
        float bossNodeDist = FLT_MAX;
        std::shared_lock<std::shared_timed_mutex> nodeLock(sTravelNodeMap.m_nMapMtx);

        for (TravelNode* node : sTravelNodeMap.getNodes())
        {
            if (!node || node->getMapId() != mapEntry->MapID)
                continue;

            const float dist = node->getDistance(bossPos);
            if (dist < bossNodeDist)
            {
                bossNodeDist = dist;
                bossNode = node;
            }

            std::string nodeName = node->getName();
            std::transform(nodeName.begin(), nodeName.end(), nodeName.begin(), ::tolower);
            if (nodeName.find("exit") != std::string::npos && (!exitNode || dist < exitNode->getDistance(bossPos)))
                exitNode = node;
        }

        if (!exitNode)
        {
            static std::set<uint32> loggedMaps;
            if (loggedMaps.insert(mapEntry->MapID).second)
                sLog.outError("[TESTGEN] no instance-exit travel node on map %u (%s) - encounter approaches via entrance node",
                    mapEntry->MapID, mapEntry->name[0]);

            std::string entranceName = mapEntry->name[0];
            entranceName.erase(std::remove_if(entranceName.begin(), entranceName.end(), ::isspace), entranceName.end());
            entranceName += "_inside";
            GuidPosition entry;
            if (TestRegistry::ParseLocation(entranceName, entry))
            {
                for (TravelNode* node : sTravelNodeMap.getNodes())
                {
                    if (node && node->getMapId() == mapEntry->MapID && node->getDistance(entry) < 5.0f)
                        exitNode = node;
                }
            }
        }

        if (!exitNode || !bossNode)
            return formatCoords(bossPos);

        // Polyline: boss position -> (route node positions) -> exit node position.
        std::vector<WorldPosition> line;
        line.push_back(bossPos);

        TravelNodeRoute route = sTravelNodeMap.getRoute(bossNode, exitNode);
        if (!route.isEmpty())
        {
            bool first = true;
            for (TravelNode* node : route.getNodes())
            {
                if (first && node == bossNode)
                    continue;
                line.push_back(*node->getPosition());
                first = false;
            }
        }

        line.push_back(*exitNode->getPosition());

        // Walk the polyline from the boss and interpolate where the approach distance is crossed.
        float travelled = 0.0f;
        for (size_t i = 0; i + 1 < line.size(); ++i)
        {
            const WorldPosition& from = line[i];
            const WorldPosition& to = line[i + 1];
            const float segLen = from.distance(to);
            if (segLen <= 0.0f)
                continue;

            if (travelled + segLen >= approachDist)
            {
                const float t = (approachDist - travelled) / segLen;
                const WorldPosition approachPos(bossPos.getMapId(),
                    from.getX() + (to.getX() - from.getX()) * t,
                    from.getY() + (to.getY() - from.getY()) * t,
                    from.getZ() + (to.getZ() - from.getZ()) * t,
                    from.getO());
                return formatCoords(approachPos);
            }
            travelled += segLen;
        }

        // Route shorter than the approach distance: use its midpoint (still on the real path).
        static std::set<uint32> loggedShort;
        if (loggedShort.insert(mapEntry->MapID).second)
            sLog.outError("[TESTGEN] approach distance %.1f exceeds route on map %u (%s) - using route midpoint",
                approachDist, mapEntry->MapID, mapEntry->name[0]);

        return formatCoords(line[line.size() / 2]);
    }

    // Every instance test runs once, with a party that suits it: two levels above the boss (above the
    // hardest boss for a full clear), but at least the dungeon's lowest level and at most the level cap,
    // in rare gear, or for a raid the best of the raid's own tier.
    uint32 SuitableLevel(uint32 bossLevel, const InstanceTemplate* instanceTemplate, bool isRaid)
    {
        if (isRaid)
            return uint32(DEFAULT_MAX_LEVEL);

        return std::min(uint32(DEFAULT_MAX_LEVEL), std::max(bossLevel + 2, instanceTemplate->levelMin));
    }

    // The highest item level of a raid's tier (the item level bands of GearProgressionSystem in the config)
    uint32 RaidTierItemLevel(uint32 mapId)
    {
        switch (mapId)
        {
            case 249: return 72;    // Onyxia's Lair
            case 309: return 72;    // Zul'Gurub
            case 409: return 72;    // Molten Core
            case 509: return 72;    // Ruins of Ahn'Qiraj
            case 469: return 77;    // Blackwing Lair
            case 531: return 83;    // Temple of Ahn'Qiraj
            default:  return 0;     // Naxxramas, the last tier: no limit
        }
    }

    void RegisterInstanceScenario(const char* prefix, const std::string& bossName, const std::vector<std::string>& tmpl,
                                  ScenarioParams params, uint32 level, const MapEntry* mapEntry)
    {
        params["level"] = std::to_string(level);
        params["gear"] = "blue";
        if (mapEntry->IsRaid())
        {
            const uint32 itemLevel = RaidTierItemLevel(mapEntry->MapID);
            params["gear"] = itemLevel ? "best:" + std::to_string(itemLevel) : "best";
        }

        std::vector<std::string> expanded;
        expanded.reserve(tmpl.size());
        for (const std::string& line : tmpl)
            expanded.push_back(ExpandScenarioLine(line, params));

        TestRegistry::RegisterTest(std::string(prefix) + bossName, expanded);
    }
}

void TestRegistry::GenerateBossWalkTest()
{
    // maxDistance 0: the generator uses an EMPTY PlayerTravelInfo whose center is the map-0 origin
    // (0,0,0). The default maxDistance of 10000 yd then silently dropped every destination whose
    // portal was farther than that from the origin - Zul'Gurub (map 309) bosses were all >10000 and
    // generated no tests at all (BL-45). The generator teleports bots to the instance, so travel
    // distance is irrelevant here; only the FLT_MAX unpathable-map check should apply.
    DestinationList bossDestinations = sTravelMgr.GetDestinations(PlayerTravelInfo(), (uint32)TravelDestinationPurpose::Boss, {}, false, 0);

    std::vector<std::string> instanceGroupTemplate = {
        "# instance progression with large group and dead-mob observation",
        "require bot is level=$(level)",
        "monitor dead mobs > $(dead_mobs_min) => pass \"Observed dead mobs in instance\"",
        "monitor party xp > $(party_xp_min) => pass \"Party gained xp clearing trash\"",
        "monitor time > $(timeout_s) => fail \"Timeout while traversing instance after <time elapsed> (mobs <mobs killed>, traveled <distance traveled> / wanted <distance wanted>)\"",
        "mgroup size=$(group_size) gear=$(gear) resurrector=1",
        "gm visible on",
        "gm off",
        "wait group $(group_size) 180",
        "teleport $(instance_entry)",
        // BL-42 follow-up: a lost mgroup join used to surface as the group-size monitor's
        // misleading "Group dissolved" (party formed one short but otherwise healthy).
        // Abort honestly at delivery time instead: "group never formed (size 4 < expected 5)".
        "teleport group expect=$(group_size)",
        "wait 10",
        "$(start_command)",
        "set destination $(boss_destination)",
        "wait 60",
        "monitor not on map $(instance_entry) => abort \"Bot left instance map\"",
        "monitor group size < $(group_size) => abort \"Group dissolved\"",
        "observe"};

    for (auto& destination : bossDestinations)
    {
        for (auto& point : destination->GetPoints())
        {
            if (!point->getMapEntry())
                continue;

            const MapEntry* mapEntry = point->getMapEntry();

            if (!mapEntry->IsDungeon())
                continue;

            const InstanceTemplate* instanceTemplate = point->getInstanceTemplate();
            if (!instanceTemplate)
                continue;

            CreatureInfo const* bossInfo = static_cast<BossTravelDestination*>(destination)->GetCreatureInfo();
            if (!bossInfo)
                continue;

            GuidPosition entry;
            std::string mapName = mapEntry->name[0];

            if (!ParseLocation(mapName, entry))
            {
                mapName.erase(remove_if(mapName.begin(), mapName.end(), isspace), mapName.end());
            }

            if (!ParseLocation(mapName, entry))
            {
                if (mapName.find(" ") != std::string::npos)
                    mapName = mapName.substr(0, mapName.find(" "));
            }

            if (!ResolveInstanceEntry(mapEntry, mapName, entry))
                continue;

            std::string startCommand = ".bot p @tank co + mark rti";
            std::string maxPlayers = "5";

            if (mapEntry->IsRaid())
            {
#if defined(MANGOSBOT_ZERO) || defined(MANGOSBOT_ONE)
                maxPlayers = std::to_string(instanceTemplate->maxPlayers);
#else
                if (MapDifficultyEntry const* mapDiff = GetMapDifficultyData(mapEntry->MapID, REGULAR_DIFFICULTY))
                    maxPlayers = std::to_string(mapDiff->maxPlayers);
                else
                    maxPlayers = "25";
#endif
                startCommand = ".bot r @tank co + mark rti";
            }

            std::string bossName = mapEntry->name[0] + std::string("_") + bossInfo->Name;
            std::replace(bossName.begin(), bossName.end(), ' ', '_');
            std::replace(bossName.begin(), bossName.end(), '\'', '_');
            std::transform(bossName.begin(), bossName.end(), bossName.begin(), ::tolower);

            RegisterNamedLocation(bossName, GuidPosition(ObjectGuid(), *point));

            RegisterInstanceScenario("scenario_trash_", bossName, instanceGroupTemplate, ScenarioParams{
                {"timeout_s",        "1200"                                         },
                {"start_command",    startCommand                                   },
                {"group_size",       maxPlayers                                     },
                {"dead_mobs_min",    "5"                                            },
                {"party_xp_min",     "5000"                                         },
                {"instance_entry",   mapName                                        },
                {"boss_destination", bossName                                       }
            }, SuitableLevel(bossInfo->MaxLevel, instanceTemplate, mapEntry->IsRaid()), mapEntry);
        }
    }
}

void TestRegistry::GenerateBossEncounterTest()
{
    // maxDistance 0: the generator uses an EMPTY PlayerTravelInfo whose center is the map-0 origin
    // (0,0,0). The default maxDistance of 10000 yd then silently dropped every destination whose
    // portal was farther than that from the origin - Zul'Gurub (map 309) bosses were all >10000 and
    // generated no tests at all (BL-45). The generator teleports bots to the instance, so travel
    // distance is irrelevant here; only the FLT_MAX unpathable-map check should apply.
    DestinationList bossDestinations = sTravelMgr.GetDestinations(PlayerTravelInfo(), (uint32)TravelDestinationPurpose::Boss, {}, false, 0);

    std::vector<std::string> bossEncounterTemplate = {
        "# Boss encounter test - teleport near boss, clear trash, fight boss",
        "require bot is level=$(level)",
        "monitor mob $(boss_entry) is dead => pass \"Boss $(boss_name) killed\"",
        "monitor time > $(timeout_s) => fail \"Timeout: boss not killed after <time elapsed>\"",
        "monitor party wiped => fail \"Party wiped on $(boss_name)\"",
        "monitor not on map $(instance_entry) => abort \"Bot left instance map\"",
        "monitor group size < $(group_size) => abort \"Group dissolved\"",
        "mgroup size=$(group_size) gear=$(gear) resurrector=1",
        "gm on",
        "wait group $(group_size) 180",
        "teleport $(instance_entry)",
        "wait 5",
        "teleport $(boss_destination)",
        // The approach point is interpolated between route points, so it can float over a drop: at
        // Taragaman (Ragefire Chasm) it was the edge of the lava pit, and bots stepping from it fell
        // in (605-610 damage a tick), which killed hosts with less health outright.
        "safe spot $(boss_entry)",
        "teleport group expect=$(group_size)",
        // Without this the random-bot travel and roaming AI stays on during the fight: in about 40%
        // of runs a member (often the leader) set off toward a city errand during the wait below and
        // stood where the boss could not path to it, so the fight never happened.
        "party strategy nc -travel,-rpg,-rpg quest,-rpg vendor,-rpg explore,-rpg maintenance,-rpg guild,-rpg bg,-rpg player,-rpg bank,-rpg jump,-grind,-gather,-wander,-explore,-tfish,-lfg,-bg,-duel,-guild",
        // The fight goes on when the host dies: only a full wipe loses it.
        "party wait for resurrect",
        "wait 5",
        "clear except=$(boss_entry) radius500",
        "pull $(boss_entry)",
        "clear except=$(boss_entry) radius500",
        "$(start_command)",
        "wait 3",
        "gm off",
        "pull $(boss_entry)",
        "observe"};

    for (auto& destination : bossDestinations)
    {
        for (auto& point : destination->GetPoints())
        {
            if (!point->getMapEntry())
                continue;

            const MapEntry* mapEntry = point->getMapEntry();

            if (!mapEntry->IsDungeon())
                continue;

            const InstanceTemplate* instanceTemplate = point->getInstanceTemplate();
            if (!instanceTemplate)
                continue;

            CreatureInfo const* bossInfo = static_cast<BossTravelDestination*>(destination)->GetCreatureInfo();
            if (!bossInfo)
                continue;

            GuidPosition entry;
            std::string mapName = mapEntry->name[0];

            if (!ParseLocation(mapName, entry))
            {
                mapName.erase(remove_if(mapName.begin(), mapName.end(), isspace), mapName.end());
            }

            if (!ParseLocation(mapName, entry))
            {
                if (mapName.find(" ") != std::string::npos)
                    mapName = mapName.substr(0, mapName.find(" "));
            }

            if (!ResolveInstanceEntry(mapEntry, mapName, entry))
                continue;

            std::string startCommand = ".bot p @tank co + mark rti";
            std::string maxPlayers = "5";

            if (mapEntry->IsRaid())
            {
#if defined(MANGOSBOT_ZERO) || defined(MANGOSBOT_ONE)
                maxPlayers = std::to_string(instanceTemplate->maxPlayers);
#else
                if (MapDifficultyEntry const* mapDiff = GetMapDifficultyData(mapEntry->MapID, REGULAR_DIFFICULTY))
                    maxPlayers = std::to_string(mapDiff->maxPlayers);
                else
                    maxPlayers = "25";
#endif
                startCommand = ".bot r @tank co + mark rti";
            }

            std::string bossName = mapEntry->name[0] + std::string("_") + bossInfo->Name;
            std::replace(bossName.begin(), bossName.end(), ' ', '_');
            std::replace(bossName.begin(), bossName.end(), '\'', '_');
            std::transform(bossName.begin(), bossName.end(), bossName.begin(), ::tolower);

            const uint32 level = SuitableLevel(bossInfo->MaxLevel, instanceTemplate, mapEntry->IsRaid());

            // Encounter tests drop the raid on the boss -> replaced by the approach point
            // (1.5x aggro radius from the boss, on the path toward an instance exit).
            RegisterInstanceScenario("scenario_boss_", bossName, bossEncounterTemplate, ScenarioParams{
                {"timeout_s",        "600"                                          },
                {"start_command",    startCommand                                   },
                {"group_size",       maxPlayers                                     },
                {"instance_entry",   mapName                                        },
                {"boss_entry",       std::to_string(bossInfo->Entry)                },
                {"boss_name",        bossInfo->Name                                 },
                {"boss_destination", ComputeBossApproachCoords(mapEntry, *point, bossInfo->MinLevel, level)}
            }, level, mapEntry);
        }
    }
}

// BL-45 part 2: the layer-2 reach test. The trash template observes clearing, the encounter
// template teleports next to the boss and fights - but "enter the dungeon and TRAVEL to the boss
// (alive)" had no coverage. The reach template enters at the instance entry, sets the boss as the
// travel destination and passes when the party is near the boss while it is still alive.
void TestRegistry::GenerateBossReachTest()
{
    DestinationList bossDestinations = sTravelMgr.GetDestinations(PlayerTravelInfo(), (uint32)TravelDestinationPurpose::Boss, {}, false, 0);

    std::vector<std::string> bossReachTemplate = {
        "# reach boss test - enter instance, travel to the boss, party near boss with boss alive",
        "require bot is level=$(level)",
        "monitor distance to $(boss_location) < $(reach_dist) => pass \"Party reached $(boss_name) after <time elapsed>\"",
        "monitor mob $(boss_entry) is dead => fail \"Boss $(boss_name) died before the party reached it\"",
        "monitor time > $(timeout_s) => fail \"Timeout: boss not reached after <time elapsed> (traveled <distance traveled>)\"",
        "monitor party wiped => fail \"Party wiped on the way to $(boss_name)\"",
        "monitor not on map $(instance_entry) => abort \"Bot left instance map\"",
        "monitor group size < 2 => abort \"Group dissolved\"",
        "mgroup size=$(group_size) gear=$(gear) resurrector=1",
        "gm visible on",
        "gm off",
        "wait group $(group_size) 180",
        "teleport $(instance_entry)",
        // BL-42 follow-up: see instanceGroupTemplate - abort honestly on a short group.
        "teleport group expect=$(group_size)",
        // Without a destination yet, a leader's travel or rpg AI can pick an errand outside during the wait:
        // half of the Horde leaders left Ragefire Chasm for Orgrimmar. "set destination" turns travel to
        // the boss back on.
        "party strategy nc -travel,-rpg,-rpg quest,-rpg vendor,-rpg explore,-rpg maintenance,-rpg guild,-rpg bg,-rpg player,-rpg bank,-rpg jump",
        "wait 10",
        "$(start_command)",
        "set destination $(boss_destination)",
        "observe"};

    for (auto& destination : bossDestinations)
    {
        for (auto& point : destination->GetPoints())
        {
            if (!point->getMapEntry())
                continue;

            const MapEntry* mapEntry = point->getMapEntry();

            if (!mapEntry->IsDungeon())
                continue;

            const InstanceTemplate* instanceTemplate = point->getInstanceTemplate();
            if (!instanceTemplate)
                continue;

            CreatureInfo const* bossInfo = static_cast<BossTravelDestination*>(destination)->GetCreatureInfo();
            if (!bossInfo)
                continue;

            GuidPosition entry;
            std::string mapName = mapEntry->name[0];

            if (!ResolveInstanceEntry(mapEntry, mapName, entry))
                continue;

            std::string startCommand = ".bot p @tank co + mark rti";
            std::string maxPlayers = "5";

            if (mapEntry->IsRaid())
            {
#if defined(MANGOSBOT_ZERO) || defined(MANGOSBOT_ONE)
                maxPlayers = std::to_string(instanceTemplate->maxPlayers);
#else
                if (MapDifficultyEntry const* mapDiff = GetMapDifficultyData(mapEntry->MapID, REGULAR_DIFFICULTY))
                    maxPlayers = std::to_string(mapDiff->maxPlayers);
                else
                    maxPlayers = "25";
#endif
                startCommand = ".bot r @tank co + mark rti";
            }

            std::string bossName = mapEntry->name[0] + std::string("_") + bossInfo->Name;
            std::replace(bossName.begin(), bossName.end(), ' ', '_');
            std::replace(bossName.begin(), bossName.end(), 39, 95); // 39 = apostrophe, 95 = underscore
            std::transform(bossName.begin(), bossName.end(), bossName.begin(), ::tolower);

            RegisterNamedLocation(bossName, GuidPosition(ObjectGuid(), *point));

            RegisterInstanceScenario("scenario_reach_", bossName, bossReachTemplate, ScenarioParams{
                {"timeout_s",        "1800"                                         },
                {"start_command",    startCommand                                   },
                {"group_size",       maxPlayers                                     },
                {"reach_dist",       "60"                                           },
                {"instance_entry",   mapName                                        },
                {"boss_location",    bossName                                       },
                {"boss_destination", bossName                                       },
                {"boss_entry",       std::to_string(bossInfo->Entry)                },
                {"boss_name",        bossInfo->Name                                 }
            }, SuitableLevel(bossInfo->MaxLevel, instanceTemplate, mapEntry->IsRaid()), mapEntry);
        }
    }
}

// Full clear: from the entrance through every boss of a dungeon in order, with everything in between left to
// the bots. The other templates each cover one boss; nothing told whether a party gets through a dungeon.
void TestRegistry::GenerateDungeonClearTest()
{
    struct DungeonClear
    {
        uint32 mapId;
        const char* name;
        std::vector<uint32> bosses; // in the order they are met
    };
    const std::vector<DungeonClear> dungeons = {
#ifdef MANGOSBOT_ZERO
        // Oggleflint, Taragaman the Hungerer, Jergosh the Invoker, Bazzalan
        {389, "ragefire_chasm", {11517, 11520, 11518, 11519}},
        // Rhahk'Zor, Sneed's Shredder (Sneed jumps out when it breaks), Gilnid, Mr. Smite, Cookie, Captain
        // Greenskin, Edwin VanCleef. Not Miner Johnson, a rare spawn off the route.
        {36, "deadmines", {644, 642, 1763, 646, 645, 647, 639}},
#endif
    };

    const std::vector<std::string> clearTemplate = {
        "# full clear test - enter the instance and kill every boss in order",
        "require bot is level=$(level)",
        "monitor bosses cleared $(bosses) => pass \"All bosses killed after <time elapsed>\"",
        "monitor time > $(timeout_s) => fail \"Timeout after <time elapsed> with <bosses killed> killed\"",
        // A leader with nobody left to resurrect it releases and runs back, and the rest wait for it.
        "monitor nobody alive in $(instance_entry) => fail \"Party wiped after <time elapsed> with <bosses killed> killed\"",
        "monitor group size < 2 => abort \"Group dissolved\"",
        "mgroup size=5 gear=$(gear) resurrector=1",
        "gm visible on",
        "gm off",
        "wait group 5 180",
        "teleport $(instance_entry)",
        "teleport group expect=5",
        "party strategy nc -travel,-rpg,-rpg quest,-rpg vendor,-rpg explore,-rpg maintenance,-rpg guild,-rpg bg,-rpg player,-rpg bank,-rpg jump",
        "wait 10",
        ".bot p @tank co + mark rti",
        "observe"};

    const DestinationList bossDestinations = sTravelMgr.GetDestinations(PlayerTravelInfo(), (uint32)TravelDestinationPurpose::Boss, {}, false, 0);

    for (const DungeonClear& dungeon : dungeons)
    {
        const MapEntry* mapEntry = sMapStore.LookupEntry(dungeon.mapId);
        const InstanceTemplate* instanceTemplate = ObjectMgr::GetInstanceTemplate(dungeon.mapId);
        std::string mapName = mapEntry ? mapEntry->name[0] : "";
        GuidPosition entry;
        if (!mapEntry || !instanceTemplate || !ResolveInstanceEntry(mapEntry, mapName, entry))
            continue;

        std::string bosses;
        size_t found = 0;
        uint32 hardest = 0;
        for (uint32 bossEntry : dungeon.bosses)
        {
            for (auto& destination : bossDestinations)
            {
                CreatureInfo const* info = static_cast<BossTravelDestination*>(destination)->GetCreatureInfo();
                if (!info || info->Entry != bossEntry || destination->GetPoints().empty())
                    continue;

                const std::string location = "clear_" + std::to_string(bossEntry);
                RegisterNamedLocation(location, GuidPosition(ObjectGuid(), *destination->GetPoints().front()));
                bosses += (bosses.empty() ? "" : ",") + location + ":" + std::to_string(bossEntry);
                hardest = std::max(hardest, uint32(info->MaxLevel));
                found++;
                break;
            }
        }

        if (found != dungeon.bosses.size())
        {
            sLog.outError("[TESTGEN] full clear of %s: only %u of %u bosses found, no test", dungeon.name, uint32(found), uint32(dungeon.bosses.size()));
            continue;
        }

        RegisterInstanceScenario("scenario_clear_", dungeon.name, clearTemplate, ScenarioParams{
            {"timeout_s",      "3600"  },
            {"instance_entry", mapName },
            {"bosses",         bosses  }
        }, SuitableLevel(hardest, instanceTemplate, mapEntry->IsRaid()), mapEntry);

        // The same with and without a warlock, led by a warrior, to compare how they get on.
        for (const char* choice : { "with", "without" })
        {
            std::vector<std::string> warlockTemplate = clearTemplate;
            for (std::string& line : warlockTemplate)
            {
                if (line.find("require bot is") == 0)
                    line += " class=warrior";
                else if (line.find("mgroup") == 0)
                    line += std::string(" ") + choice + "=warlock";
            }

            RegisterInstanceScenario("scenario_clear_", std::string(dungeon.name) + "_" + choice + "_warlock", warlockTemplate, ScenarioParams{
                {"timeout_s",      "3600"  },
                {"instance_entry", mapName },
                {"bosses",         bosses  }
            }, SuitableLevel(hardest, instanceTemplate, mapEntry->IsRaid()), mapEntry);
        }
    }
}

void TestRegistry::RegisterInstanceTests()
{
    GenerateDungeonClearTest();
    GenerateBossWalkTest();
    GenerateBossEncounterTest();
    GenerateBossReachTest();
}
