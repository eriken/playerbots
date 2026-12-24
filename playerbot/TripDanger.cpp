#include "playerbot/playerbot.h"
#include "TripDanger.h"
#include "TravelMgr.h"
#include "TravelNode.h"
#include "PlayerbotAI.h"

#include <cmath>
#include <shared_mutex>

using namespace ai;

namespace
{
    constexpr float SQUARE = 100.0f;

    class HostileLevels
    {
    public:
        HostileLevels()
        {
            for (CreatureDataPair const* pair : WorldPosition().getCreaturesNear())
            {
                CreatureData const& data = pair->second;
                CreatureInfo const* info = ObjectMgr::GetCreatureTemplate(data.id);
                if (!info || info->Civilian || (info->ExtraFlags & CREATURE_EXTRA_FLAG_NO_AGGRO_ON_SIGHT))
                    continue;

                FactionTemplateEntry const* faction = sFactionTemplateStore.LookupEntry(info->Faction);
                if (!faction)
                    continue;

                const uint32 level = info->MaxLevel + (info->Rank > CREATURE_ELITE_NORMAL ? 3 : 0);
                Square& square = squares[Key(data.mapid, data.posX, data.posY)];
                if (faction->IsHostileToPlayers() || (faction->enemyGroupMask & FACTION_GROUP_MASK_ALLIANCE))
                    square.alliance.Add(level);
                if (faction->IsHostileToPlayers() || (faction->enemyGroupMask & FACTION_GROUP_MASK_HORDE))
                    square.horde.Add(level);
            }
        }

        uint8 Get(uint32 map, float x, float y, bool alliance) const
        {
            auto square = squares.find(Key(map, x, y));
            if (square == squares.end())
                return 0;

            const Average& hostile = alliance ? square->second.alliance : square->second.horde;
            return hostile.count ? uint8(std::min(255u, (hostile.sum + hostile.count / 2) / hostile.count)) : 0;
        }

    private:
        struct Average
        {
            uint32 sum = 0, count = 0;
            void Add(uint32 level) { sum += level; ++count; }
        };

        struct Square { Average alliance, horde; };

        static uint64 Key(uint32 map, float x, float y)
        {
            return uint64(map) << 32 | uint64(uint16(int32(std::floor(x / SQUARE)))) << 16 | uint16(int32(std::floor(y / SQUARE)));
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
            line.emplace_back(from.getMapId(), from.getX() + (to.getX() - from.getX()) * part, from.getY() + (to.getY() - from.getY()) * part, from.getZ());
        }
        return line;
    }
}

uint8 TripDanger::HostileLevel(uint32 map, float x, float y, bool alliance)
{
    // Made on first use, also when several searches start at once.
    static const HostileLevels levels;
    return levels.Get(map, x, y, alliance);
}

float TripDanger::Factor(float hostileLevel, uint32 level)
{
    return hostileLevel > 0.0f ? 1.0f + 0.5f * std::clamp(hostileLevel - (level + 3.0f), 0.0f, 10.0f) : 1.0f;
}

uint32 TripDanger::FitFrom(uint32 map, float x, float y, bool alliance, uint32 killerLevel)
{
    const uint32 highest = std::max(killerLevel, uint32(HostileLevel(map, x, y, alliance)));
    return highest > 3 ? highest - 3 : 1;
}

float TripDanger::ExtraYards(const std::vector<WorldPosition>& path, bool alliance, uint32 level)
{
    float extra = 0.0f;
    for (size_t i = 1; i < path.size(); ++i)
        if (path[i].getMapId() == path[i - 1].getMapId())
            extra += path[i].distance(path[i - 1]) * (Factor(HostileLevel(path[i].getMapId(), path[i].getX(), path[i].getY(), alliance), level) - 1.0f);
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
