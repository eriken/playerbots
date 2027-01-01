#include "playerbot/playerbot.h"
#include "LockedDoors.h"
#include "playerbot/strategy/values/ItemUsageValue.h"

#include <cmath>
#include <map>

using namespace ai;

namespace
{
    struct Door
    {
        uint32 spawn;
        uint32 entry;
        float x, y, z;
        std::vector<uint32> keys;
        uint32 pickSkill; // 0: it cannot be picked
    };

    struct DoorWorker
    {
        std::map<uint32, std::vector<Door>> doors; // by map

        bool operator()(GameObjectDataPair const& pair)
        {
            GameObjectInfo const* info = ObjectMgr::GetGameObjectInfo(pair.second.id);
            if (!info || info->type != GAMEOBJECT_TYPE_DOOR || info->door.startOpen)
                return false;

            LockEntry const* lock = sLockStore.LookupEntry(info->GetLockId());
            if (!lock)
                return false;

            Door door = { pair.first, pair.second.id, pair.second.posX, pair.second.posY, pair.second.posZ, {}, 0 };
            for (int i = 0; i < 8; ++i)
            {
                if (lock->Type[i] == LOCK_KEY_ITEM && lock->Index[i])
                    door.keys.push_back(lock->Index[i]);
                else if (lock->Type[i] == LOCK_KEY_SKILL && lock->Index[i] == LOCKTYPE_PICKLOCK)
                    door.pickSkill = std::max(1u, uint32(lock->Skill[i]));
            }

            if (!door.keys.empty())
                doors[pair.second.mapid].push_back(door);
            return false;
        }
    };

    const std::map<uint32, std::vector<Door>>& Doors()
    {
        static const std::map<uint32, std::vector<Door>> doors = [] { DoorWorker worker; sObjectMgr.DoGOData(worker); return worker.doors; }();
        return doors;
    }

    bool Opens(Player* player, Door const& door)
    {
        for (uint32 key : door.keys)
            if (player->HasItemCount(key, 1))
                return true;
        return door.pickSkill && player->HasItemCount(ai::ItemUsageValue::THIEVES_TOOLS, 1) && player->GetSkillValue(SKILL_LOCKPICKING) >= door.pickSkill;
    }

    // Behind both gates of the Stonewrought Pass, however it came there: it may walk out.
    bool InStonewroughtPass(Player* player)
    {
        constexpr float X = -6034.97f, Y = -2488.73f, TOP = 331.0f, DX = -320.22f, DY = 408.9f, WIDTH = 100.0f; // From Loch Modan to the Searing Gorge
        if (player->GetMapId() != 0 || player->GetPositionZ() > TOP)
            return false;
        const float x = player->GetPositionX() - X, y = player->GetPositionY() - Y, length = std::hypot(DX, DY);
        const float along = (x * DX + y * DY) / length, aside = std::abs(x * DY - y * DX) / length;
        return along > 0.0f && along < length && aside < WIDTH;
    }
}

std::vector<uint32> LockedDoors::On(const std::vector<WorldPosition>& path)
{
    constexpr float WIDTH = 5.0f, HEIGHT = 8.0f;
    std::vector<uint32> found;
    for (size_t i = 1; i < path.size(); ++i)
    {
        WorldPosition const& from = path[i - 1];
        WorldPosition const& to = path[i];
        auto here = Doors().find(to.getMapId());
        if (from.getMapId() != to.getMapId() || here == Doors().end())
            continue;

        const float dx = to.getX() - from.getX(), dy = to.getY() - from.getY(), dz = to.getZ() - from.getZ();
        const float length = dx * dx + dy * dy;
        for (Door const& door : here->second)
        {
            const float x = door.x - from.getX(), y = door.y - from.getY();
            const float along = length > 0.0f ? std::min(1.0f, std::max(0.0f, (x * dx + y * dy) / length)) : 0.0f;
            // Through it, not up to it or past it: what a bot seeks may stand right before a door.
            if (along > 0.0f && (along < 1.0f || i + 1 < path.size()) && std::hypot(x - along * dx, y - along * dy) < WIDTH &&
                std::abs(from.getZ() + along * dz - door.z) < HEIGHT && std::find(found.begin(), found.end(), door.spawn) == found.end())
                found.push_back(door.spawn);
        }
    }
    return found;
}

bool LockedDoors::CanPass(Unit* unit, const std::vector<uint32>& spawns)
{
    if (spawns.empty())
        return true;

    Player* player = dynamic_cast<Player*>(unit);
    if (!player || InStonewroughtPass(player))
        return true;

    for (auto const& [map, doors] : Doors())
        for (Door const& door : doors)
        {
            if (std::find(spawns.begin(), spawns.end(), door.spawn) == spawns.end() || Opens(player, door))
                continue;

            // Somebody has opened it already.
            if (player->IsInWorld() && player->GetMapId() == map)
                if (GameObject* go = player->GetMap()->GetGameObject(ObjectGuid(HIGHGUID_GAMEOBJECT, door.entry, door.spawn)))
                    if (go->GetGoState() != GO_STATE_READY)
                        continue;

            bool opened = false;
            if (Group* group = player->GetGroup())
                for (GroupReference* ref = group->GetFirstMember(); ref && !opened; ref = ref->next())
                    if (Player* member = ref->getSource())
                        opened = member->IsInWorld() && member->GetMapId() == player->GetMapId() && Opens(member, door);
            if (!opened)
                return false;
        }
    return true;
}
