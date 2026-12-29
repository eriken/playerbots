#include "playerbot/playerbot.h"
#include "TripDanger.h"
#include "TravelMgr.h"
#include "TravelNode.h"
#include "PlayerbotAI.h"
#include "GameEvents/GameEventMgr.h"

#include <cmath>
#include <shared_mutex>

using namespace ai;

namespace
{
    constexpr float SQUARE = 100.0f;

    // Creatures this near one another count as a camp, and make a place as dangerous as higher ones would: of the fights from level
    // 10 among creatures up to three levels below the bot, it died in 1.3% with up to three others around, in 4 to 6% with seven to nine
    // and in 6 to 13% with ten or more (71,000 fights, 2026-12-25). Below level 10 it makes little difference.
    constexpr float CAMP = 50.0f;
    constexpr uint32 CAMP_FROM_LEVEL = 10;

    // A creature that killed a bot belongs to a place when one of that level has its spot this near, and does not walk a round.
    constexpr float STAYS_NEAR = 200.0f;

    // Elites on the continents, where a bot is mostly alone. They killed bots five to eight levels above them more often than any
    // others, and hardly any from nine up (680 deaths, 2026-12-23 to 26). One by itself can be passed or run from. They count for
    // themselves: as three levels more, in one average with the Grimtotem next to them, those before Razorfen Downs were nothing
    // to a bot of 32. And only at about their height: there the canyon lies below, and at the Wailing Caverns the Barrens above.
    constexpr float ELITE_NEAR = 50.0f;
    constexpr float ELITE_HEIGHT = 30.0f;

    uint32 LevelsForElites(uint32 elites) { return elites > 1 ? 10 : 5; }

    uint32 LevelsForCamp(uint32 creatures) { return creatures >= 10 ? 4 : creatures >= 7 ? 2 : 0; }

    class HostileLevels
    {
    public:
        HostileLevels()
        {
            for (CreatureDataPair const* pair : WorldPosition().getCreaturesNear())
            {
                AddStaying(*pair);

                // Those of a festival or invasion are seldom there either: markers of the Lunar Festival made the Undercity a place
                // for level 57.
                if (sGameEventMgr.GetGameEventId<Creature>(pair->first) > 0)
                    continue;

                CreatureData const& data = pair->second;
                Average alliance, horde, allianceElite, hordeElite;
                MapEntry const* map = sMapStore.LookupEntry(data.mapid);
                const bool continent = map && !map->Instanceable();
                for (CreatureInfo const* info : TripDanger::SpawnsOf(*pair))
                {
                    // A rare one is seldom there, and has up to fourteen places where it may be.
                    if (info->Civilian || (info->ExtraFlags & CREATURE_EXTRA_FLAG_NO_AGGRO_ON_SIGHT) || info->Rank == CREATURE_ELITE_RARE || info->Rank == CREATURE_ELITE_RAREELITE)
                        continue;

                    FactionTemplateEntry const* faction = sFactionTemplateStore.LookupEntry(info->Faction);
                    if (!faction)
                        continue;

                    const bool elite = info->Rank > CREATURE_ELITE_NORMAL;
                    const uint32 level = info->MaxLevel + (elite && !continent ? 3 : 0);
                    if (faction->IsHostileToPlayers() || (faction->enemyGroupMask & FACTION_GROUP_MASK_ALLIANCE))
                        (elite && continent ? allianceElite : alliance).Add(level);
                    if (faction->IsHostileToPlayers() || (faction->enemyGroupMask & FACTION_GROUP_MASK_HORDE))
                        (elite && continent ? hordeElite : horde).Add(level);
                }

                Square& square = squares[Key(data.mapid, data.posX, data.posY)];
                if (alliance.count)
                {
                    square.alliance.Add(alliance.Level());
                    square.allianceSpots.push_back({ data.posX, data.posY, data.posZ, alliance.Level() });
                }
                if (horde.count)
                {
                    square.horde.Add(horde.Level());
                    square.hordeSpots.push_back({ data.posX, data.posY, data.posZ, horde.Level() });
                }
                if (allianceElite.count)
                    square.allianceElites.push_back({ data.posX, data.posY, data.posZ, allianceElite.Level() });
                if (hordeElite.count)
                    square.hordeElites.push_back({ data.posX, data.posY, data.posZ, hordeElite.Level() });
            }
        }

        uint8 Get(uint32 map, float x, float y, float z, bool alliance) const
        {
            uint32 level = 0;
            Average near, elites;
            for (int8 dx : { -1, 0, 1 })
                for (int8 dy : { -1, 0, 1 })
                {
                    auto found = squares.find(Key(map, x + dx * CAMP, y + dy * CAMP));
                    // Half a square away is often the same square again.
                    if (found == squares.end() || (dx && Side(x + dx * CAMP) == Side(x)) || (dy && Side(y + dy * CAMP) == Side(y)))
                        continue;

                    Square const& square = found->second;
                    Average const& hostile = alliance ? square.alliance : square.horde;
                    if (!dx && !dy && hostile.count)
                        level = hostile.Level();
                    for (Spot const& spot : alliance ? square.allianceSpots : square.hordeSpots)
                        if ((spot.x - x) * (spot.x - x) + (spot.y - y) * (spot.y - y) < CAMP * CAMP)
                            near.Add(spot.level);
                    for (Spot const& spot : alliance ? square.allianceElites : square.hordeElites)
                        if ((spot.x - x) * (spot.x - x) + (spot.y - y) * (spot.y - y) < ELITE_NEAR * ELITE_NEAR && std::abs(spot.z - z) < ELITE_HEIGHT)
                            elites.Add(spot.level);
                }

            if (near.count && near.Level() >= CAMP_FROM_LEVEL)
                if (uint32 const more = LevelsForCamp(near.count))
                    level = std::max(level, near.Level() + more);
            if (elites.count)
                level = std::max(level, elites.Level() + LevelsForElites(elites.count));
            return uint8(std::min(255u, level));
        }

        // Also those that attack only when attacked, or to help another: guards, and the striders of Arathi.
        bool Stays(uint32 map, float x, float y, bool alliance, uint32 level) const
        {
            const int32 squaresAway = int32(std::ceil(STAYS_NEAR / SQUARE));
            for (int32 dx = -squaresAway; dx <= squaresAway; ++dx)
                for (int32 dy = -squaresAway; dy <= squaresAway; ++dy)
                {
                    auto found = squares.find(Key(map, x + dx * SQUARE, y + dy * SQUARE));
                    if (found == squares.end())
                        continue;
                    for (Spot const& spot : alliance ? found->second.allianceStaying : found->second.hordeStaying)
                        if (spot.level >= level && (spot.x - x) * (spot.x - x) + (spot.y - y) * (spot.y - y) < STAYS_NEAR * STAYS_NEAR)
                            return true;
                }
            return false;
        }

    private:
        void AddStaying(CreatureDataPair const& pair)
        {
            CreatureData const& data = pair.second;
            if (data.movementType == WAYPOINT_MOTION_TYPE || sGameEventMgr.GetGameEventId<Creature>(pair.first) > 0)
                return;

            uint32 alliance = 0, horde = 0;
            for (CreatureInfo const* info : TripDanger::SpawnsOf(pair))
                if (FactionTemplateEntry const* faction = sFactionTemplateStore.LookupEntry(info->Faction))
                {
                    if (!(faction->friendGroupMask & FACTION_GROUP_MASK_ALLIANCE))
                        alliance = std::max(alliance, info->MaxLevel);
                    if (!(faction->friendGroupMask & FACTION_GROUP_MASK_HORDE))
                        horde = std::max(horde, info->MaxLevel);
                }

            Square& square = squares[Key(data.mapid, data.posX, data.posY)];
            if (alliance)
                square.allianceStaying.push_back({ data.posX, data.posY, data.posZ, alliance });
            if (horde)
                square.hordeStaying.push_back({ data.posX, data.posY, data.posZ, horde });
        }

        struct Average
        {
            uint32 sum = 0, count = 0;
            void Add(uint32 level) { sum += level; ++count; }
            uint32 Level() const { return (sum + count / 2) / count; }
        };

        struct Spot { float x, y, z; uint32 level; };
        struct Square { Average alliance, horde; std::vector<Spot> allianceSpots, hordeSpots, allianceElites, hordeElites, allianceStaying, hordeStaying; };

        static int32 Side(float at) { return int32(std::floor(at / SQUARE)); }

        static uint64 Key(uint32 map, float x, float y)
        {
            return uint64(map) << 32 | uint64(uint16(Side(x))) << 16 | uint16(Side(y));
        }

        std::unordered_map<uint64, Square> squares;
    };

    // Straight across the open, for the stretches between a place and the nearest travel node.
    std::vector<WorldPosition> Line(const WorldPosition& from, const WorldPosition& to)
    {
        const uint32 steps = std::max(1u, uint32(from.distance(to) / 50.0f));
        std::vector<WorldPosition> line;
        for (uint32 step = 0; step <= steps; ++step)
        {
            const float part = float(step) / steps;
            line.emplace_back(from.getMapId(), from.getX() + (to.getX() - from.getX()) * part, from.getY() + (to.getY() - from.getY()) * part,
                from.getZ() + (to.getZ() - from.getZ()) * part);
        }
        return line;
    }
}

std::vector<CreatureInfo const*> TripDanger::SpawnsOf(CreatureDataPair const& spawn)
{
    std::vector<CreatureInfo const*> creatures;
    if (spawn.second.id)
        creatures.push_back(ObjectMgr::GetCreatureTemplate(spawn.second.id));
    else if (std::vector<uint32> const* entries = sObjectMgr.GetAllRandomCreatureEntries(spawn.first))
        for (uint32 entry : *entries)
            creatures.push_back(ObjectMgr::GetCreatureTemplate(entry));
    else // One of a group that shares its creatures
    {
        auto const groups = sObjectMgr.GetSpawnGroupContainer();
        auto const group = groups->spawnGroupByGuidMap.find({ spawn.first, uint32(TYPEID_UNIT) });
        if (group != groups->spawnGroupByGuidMap.end())
            for (SpawnGroupRandomEntry const& random : group->second->RandomEntries)
                creatures.push_back(ObjectMgr::GetCreatureTemplate(random.Entry));
    }

    creatures.erase(std::remove(creatures.begin(), creatures.end(), nullptr), creatures.end());
    return creatures;
}

std::vector<uint32> TripDanger::SpawnsOf(GameObjectDataPair const& spawn)
{
    if (spawn.second.id)
        return { spawn.second.id };

    std::vector<uint32> objects;
    if (std::vector<uint32> const* entries = sObjectMgr.GetAllRandomGameObjectEntries(spawn.first))
        objects = *entries;
    else
    {
        auto const groups = sObjectMgr.GetSpawnGroupContainer();
        auto const group = groups->spawnGroupByGuidMap.find({ spawn.first, uint32(TYPEID_GAMEOBJECT) });
        if (group != groups->spawnGroupByGuidMap.end())
            for (SpawnGroupRandomEntry const& random : group->second->RandomEntries)
                objects.push_back(random.Entry);
    }

    std::sort(objects.begin(), objects.end());
    objects.erase(std::unique(objects.begin(), objects.end()), objects.end());
    objects.erase(std::remove_if(objects.begin(), objects.end(), [](uint32 entry) { return !sObjectMgr.GetGameObjectInfo(entry); }), objects.end());
    return objects;
}

// Made on first use, also when several searches start at once.
static HostileLevels const& Levels()
{
    static const HostileLevels levels;
    return levels;
}

uint8 TripDanger::HostileLevel(uint32 map, float x, float y, float z, bool alliance)
{
    return Levels().Get(map, x, y, z, alliance);
}

float TripDanger::Factor(float hostileLevel, uint32 level)
{
    return hostileLevel > 0.0f ? 1.0f + 0.5f * std::clamp(hostileLevel - (level + 3.0f), 0.0f, 10.0f) : 1.0f;
}

uint32 TripDanger::FitFrom(uint32 map, float x, float y, float z, bool alliance, uint32 killerLevel)
{
    uint32 highest = HostileLevel(map, x, y, z, alliance);
    if (killerLevel > highest && Levels().Stays(map, x, y, alliance, killerLevel))
        highest = killerLevel;
    return highest > 3 ? highest - 3 : 1;
}

float TripDanger::ExtraYards(const std::vector<WorldPosition>& path, bool alliance, uint32 level)
{
    float extra = 0.0f;
    for (size_t i = 1; i < path.size(); ++i)
        if (path[i].getMapId() == path[i - 1].getMapId())
            extra += path[i].distance(path[i - 1]) * (Factor(HostileLevel(path[i].getMapId(), path[i].getX(), path[i].getY(), path[i].getZ(), alliance), level) - 1.0f);
    return extra;
}

float TripDanger::ExtraYardsToGo(Player* bot, const WorldPosition& to)
{
    const WorldPosition from(bot);
    const bool alliance = bot->GetTeam() == ALLIANCE;
    const uint32 level = bot->GetLevel();
    const float straight = from.getMapId() == to.getMapId() ? ExtraYards(Line(from, to), alliance, level) : FLT_MAX;
    if (straight <= 0.0f)
        return 0.0f;

    std::shared_lock<std::shared_timed_mutex> lock(sTravelNodeMap.m_nMapMtx);
    const std::vector<TravelNode*> startNodes = sTravelNodeMap.getNodes(from), endNodes = sTravelNodeMap.getNodes(to);
    if (startNodes.empty() || endNodes.empty() || startNodes.front() == endNodes.front())
        return straight == FLT_MAX ? 0.0f : straight;

    TravelNodeRoute route = sTravelNodeMap.getRoute(startNodes.front(), endNodes.front(), bot);
    if (route.isEmpty())
    {
        route.cleanTempNodes();
        return straight == FLT_MAX ? 0.0f : straight;
    }

    // A hearthstone or teleport starts where the bot stands.
    const std::vector<TravelNode*> nodes = route.getNodes();
    const bool teleports = nodes.front() != startNodes.front();
    float extra = teleports ? 0.0f : ExtraYards(Line(from, *startNodes.front()->getPosition()), alliance, level);
    for (size_t i = 0; i + 1 < nodes.size(); ++i)
        if (nodes[i]->hasPathTo(nodes[i + 1]))
            extra += nodes[i]->getPathTo(nodes[i + 1])->getDangerYards(alliance, level);
    extra += ExtraYards(Line(*endNodes.front()->getPosition(), to), alliance, level);

    route.cleanTempNodes();
    return std::min(extra, straight);
}
