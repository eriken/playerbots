#include "playerbot/playerbot.h"
#include "FlightPoints.h"
#include "TravelMgr.h"

using namespace ai;

namespace
{
    struct FlightMasterWorker
    {
        std::vector<CreatureDataPair const*> found;
        bool operator()(CreatureDataPair const& pair)
        {
            CreatureInfo const* info = ObjectMgr::GetCreatureTemplate(pair.second.id);
            if (info && (info->NpcFlags & UNIT_NPC_FLAG_FLIGHTMASTER))
                found.push_back(&pair);
            return false;
        }
    };

    std::vector<FlightPoints::Point> Collect(Team team)
    {
        std::vector<FlightPoints::Point> points;
        FactionTemplateEntry const* playerFaction = sFactionTemplateStore.LookupEntry(team == ALLIANCE ? 1 : 2); // Human, Orc

        FlightMasterWorker worker;
        sObjectMgr.DoCreatureData(worker);
        for (CreatureDataPair const* pair : worker.found)
        {
            CreatureData const& data = pair->second;
            FactionTemplateEntry const* faction = sFactionTemplateStore.LookupEntry(ObjectMgr::GetCreatureTemplate(data.id)->Faction);
            if (!faction || !playerFaction || faction->IsHostileTo(*playerFaction))
                continue;

            const uint32 node = sObjectMgr.GetNearestTaxiNode(data.posX, data.posY, data.posZ, data.mapid, team);
            TaxiNodesEntry const* entry = node ? sTaxiNodesStore.LookupEntry(node) : nullptr;
            WorldPosition position(data.mapid, data.posX, data.posY, data.posZ);
            // The nearest one of this team may be far off, when this flight master serves only the other.
            if (!entry || position.distance(WorldPosition(entry->map_id, entry->x, entry->y, entry->z)) > 100.0f)
                continue;

            const uint16 areaFlag = sTerrainMgr.GetAreaFlag(data.mapid, data.posX, data.posY, data.posZ);
            const uint32 area = TerrainManager::GetAreaIdByAreaFlag(areaFlag, data.mapid);
            points.push_back({ node, data.id, position, sTravelMgr.GetAreaLevel(area), areaFlag });
        }

        return points;
    }

    bool HasExplored(Player* bot, uint16 areaFlag)
    {
        const uint32 offset = areaFlag / 32;
        return areaFlag != 0xffff && offset < PLAYER_EXPLORED_ZONES_SIZE && (bot->GetUInt32Value(PLAYER_EXPLORED_ZONES_1 + offset) & (uint32(1) << (areaFlag % 32)));
    }
}

bool FlightPoints::IsForDruids(uint32 node)
{
    return node == 62 || node == 63;
}

uint32 FlightPoints::DruidsFlightMaster(uint32 node)
{
    return node == 62 ? 11800 : node == 63 ? 11798 : 0; // Silva Fil'naveth, Bunthen Plainswind
}

const std::vector<FlightPoints::Point>& FlightPoints::ForTeam(Team team)
{
    static const std::vector<Point> alliance = Collect(ALLIANCE), horde = Collect(HORDE);
    return team == ALLIANCE ? alliance : horde;
}

bool FlightPoints::IsKnown(Player* bot, uint32 node)
{
    return bot->m_taxi.IsTaximaskNodeKnown(node);
}

uint32 FlightPoints::NewFrom(Player* bot, uint32 flightMaster)
{
    if (bot->isTaxiCheater())
        return 0;

    for (Point const& point : ForTeam(bot->GetTeam()))
        if (point.flightMaster == flightMaster && !IsKnown(bot, point.node) && (!IsForDruids(point.node) || bot->getClass() == CLASS_DRUID))
            return point.node;

    return 0;
}

std::vector<int32> FlightPoints::ToDiscover(Player* bot, float range)
{
    std::vector<int32> flightMasters;
    if (bot->isTaxiCheater())
        return flightMasters;

    const WorldPosition here(bot);
    for (Point const& point : ForTeam(bot->GetTeam()))
        if (point.position.getMapId() == here.getMapId() && point.level <= int32(bot->GetLevel()) + 5 && NewFrom(bot, point.flightMaster) &&
            point.position.distance(here) <= range)
            flightMasters.push_back(point.flightMaster);

    return flightMasters;
}

std::vector<FlightPoints::Point const*> FlightPoints::Earned(Player* bot)
{
    PlayerTaxi own;
    own.InitTaxiNodes(bot->getRace(), bot->GetLevel());

    std::vector<Point const*> earned;
    for (Point const& point : ForTeam(bot->GetTeam()))
        if (own.IsTaximaskNodeKnown(point.node) || (HasExplored(bot, point.areaFlag) && point.level <= int32(bot->GetLevel()) + 3 &&
            (!IsForDruids(point.node) || bot->getClass() == CLASS_DRUID)))
            earned.push_back(&point);

    return earned;
}
