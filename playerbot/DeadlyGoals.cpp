#include "playerbot/playerbot.h"
#include "playerbot/DeadlyGoals.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/TripDanger.h"
#include <algorithm>
#include <sstream>

using namespace ai;

namespace
{
    constexpr size_t DEATHS = 2;
    constexpr time_t WITHIN = 6 * HOUR;
    constexpr time_t LEAVE_FOR = 6 * HOUR;
    constexpr time_t LEAVE_FIRST_FOR = 2 * HOUR;
    constexpr float PLACE = 300.0f;
    constexpr float ON_THE_WAY = 150.0f;
    constexpr time_t AGAIN_WITHIN = 30 * MINUTE;
    constexpr time_t LEAVE_PLACE_FOR = 2 * HOUR;

    uint64 ObjectivesKey(uint32 questId) { return (uint64(1) << 56) | questId; }

    // 0 for a destination that is never put off. The objectives of a quest are one goal: Riho died
    // for one and then for another, on the same way through Stranglethorn.
    uint64 KeyOf(TravelDestination* destination)
    {
        if (QuestObjectiveTravelDestination* objective = dynamic_cast<QuestObjectiveTravelDestination*>(destination))
            return ObjectivesKey(objective->GetQuestId());
        if (QuestRelationTravelDestination* relation = dynamic_cast<QuestRelationTravelDestination*>(destination))
            return (uint64(2 + relation->GetRelation()) << 56) | uint32(relation->GetEntry());
        if (GrindTravelDestination* grind = dynamic_cast<GrindTravelDestination*>(destination))
            return (uint64(4) << 56) | uint32(grind->GetEntry());
        return 0;
    }
}

std::string DeadlyGoals::DeathLine(TravelDestination* destination, uint32 level, time_t at)
{
    const uint64 key = destination ? KeyOf(destination) : 0;
    return key ? std::to_string(at) + " " + std::to_string(level) + " " + std::to_string(key) : "";
}

void DeadlyGoals::Died(TravelDestination* destination, uint32 level, time_t now)
{
    if (const uint64 key = destination ? KeyOf(destination) : 0)
    {
        Died(key, level, now);
        SaveUntil("death", DeathLine(destination, level, now));
    }
}

void DeadlyGoals::Died(uint64 key, uint32 level, time_t now)
{
    Goal& goal = goals[key];
    goal.deaths.erase(std::remove_if(goal.deaths.begin(), goal.deaths.end(), [&](time_t death) { return now - death > WITHIN; }), goal.deaths.end());
    goal.deaths.push_back(now);

    const bool often = goal.deaths.size() >= DEATHS;
    if (often)
        goal.deaths.clear();
    goal.until = std::max(goal.until, now + (often ? LEAVE_FOR : LEAVE_FIRST_FOR));
    goal.level = std::max(goal.level, level);
}

void DeadlyGoals::Load(uint32 guid, uint32 level, bool alliance)
{
    ofAlliance = alliance;
    auto results = CharacterDatabase.PQuery("SELECT `id`, `key`, `value` FROM `ai_playerbot_db_store` WHERE `guid` = '%u' AND `preset` = 'deadly' ORDER BY `id`", guid);
    if (results)
    {
        do
        {
            Field* fields = results->Fetch();
            if (!Recall(fields[1].GetCppString(), fields[2].GetCppString(), level))
                CharacterDatabase.PExecute("DELETE FROM `ai_playerbot_db_store` WHERE `id` = '%u'", fields[0].GetUInt32());
        } while (results->NextRow());

        if (!places.empty() || !goals.empty())
            sLog.outString("[DeadlyGoals] Bot %u (%u) remembers %u places and %u goals to stay away from", guid, level, uint32(places.size() + putOffPlaces.size()), uint32(goals.size()));
    }

    owner = guid; // Only now: what it recalls is saved already
}

bool DeadlyGoals::Recall(const std::string& kind, const std::string& value, uint32 level, time_t now)
{
    std::istringstream in(value);
    uint64 first = 0; // The level from which it is fit, or when it was
    in >> first;

    uint32 map = 0, then = 0;
    uint64 key = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    if (kind == "death" || kind == "later")
    {
        const time_t at = time_t(first);
        in >> then >> key;
        if (!key || now - at > WITHIN)
            return false;
        if (kind == "death")
            Died(key, then, at);
        else
            PutOff(key, then, at + LEAVE_PLACE_FOR);
        return true;
    }

    if (kind == "death place")
    {
        const time_t at = time_t(first);
        in >> map >> x >> y >> z;
        if (now - at > WITHIN)
            return false;
        DiedAgain(WorldPosition(map, x, y, z), at);
        return true;
    }

    if (kind == "place later")
    {
        const time_t until = time_t(first) + LEAVE_PLACE_FOR;
        in >> map >> x >> y >> z;
        if (now >= until)
            return false;
        putOffPlaces.push_back({ WorldPosition(map, x, y, z), until });
        return true;
    }

    // Until 2026-12-28 a "goal" was left alone until some level as well: no longer.
    if (kind != "place")
        return false;

    // And a place for the level of any killer: looked at again, by the creatures that stay there.
    in >> map >> x >> y >> z;
    const uint32 fitFrom = std::min(uint32(first), TripDanger::FitFrom(map, x, y, z, ofAlliance, uint32(first) + 3));
    if (fitFrom <= level)
        return false;

    places.push_back({ WorldPosition(map, x, y, z), fitFrom });
    return true;
}

void DeadlyGoals::Save(const std::string& kind, const std::string& value) const
{
    if (owner)
        CharacterDatabase.PExecute("INSERT INTO `ai_playerbot_db_store` (`guid`, `preset`, `key`, `value`) VALUES ('%u', 'deadly', '%s', '%s')", owner, kind.c_str(), value.c_str());
}

void DeadlyGoals::SaveUntil(const std::string& kind, const std::string& value) const
{
    if (!owner)
        return;

    CharacterDatabase.PExecute("DELETE FROM `ai_playerbot_db_store` WHERE `guid` = '%u' AND `preset` = 'deadly' AND `key` = '%s' AND CAST(SUBSTRING_INDEX(`value`, ' ', 1) AS UNSIGNED) < %llu",
        owner, kind.c_str(), (unsigned long long)(time(nullptr) - WITHIN));
    Save(kind, value);
}

void DeadlyGoals::DiedAmongTooHigh(const WorldPosition& place, uint32 fitFrom)
{
    std::ostringstream saved;
    saved << fitFrom << " " << place.getMapId() << " " << place.getX() << " " << place.getY() << " " << place.getZ();

    for (auto& [known, level] : places)
        if (known.distance(place) < PLACE / 2)
        {
            if (level < fitFrom)
            {
                level = fitFrom;
                Save("place", saved.str());
            }
            return;
        }

    places.push_back({ place, fitFrom });
    Save("place", saved.str());
}

bool DeadlyGoals::DiedAgain(const WorldPosition& place, time_t now)
{
    lastDeaths.erase(std::remove_if(lastDeaths.begin(), lastDeaths.end(), [&](auto const& death) { return now - death.second > AGAIN_WITHIN; }), lastDeaths.end());
    putOffPlaces.erase(std::remove_if(putOffPlaces.begin(), putOffPlaces.end(), [&](auto const& known) { return now >= known.second; }), putOffPlaces.end());

    const bool again = std::any_of(lastDeaths.begin(), lastDeaths.end(), [&](auto const& death) { return death.first.distance(place) < PLACE; });
    lastDeaths.push_back({ place, now });
    std::ostringstream saved;
    saved << now << " " << place.getMapId() << " " << place.getX() << " " << place.getY() << " " << place.getZ();
    SaveUntil("death place", saved.str());
    if (again)
        putOffPlaces.push_back({ place, now + LEAVE_PLACE_FOR });
    return again;
}

void DeadlyGoals::PutOff(TravelDestination* destination, uint32 level, time_t now)
{
    if (const uint64 key = destination ? KeyOf(destination) : 0)
    {
        PutOff(key, level, now + LEAVE_PLACE_FOR);
        SaveUntil("later", DeathLine(destination, level, now));
    }
}

void DeadlyGoals::NoWay(TravelDestination* destination, uint32 level, time_t now)
{
    const uint64 key = destination ? KeyOf(destination) : 0;
    if (!key)
        return;

    auto const before = noWays.find(key);
    if (before == noWays.end() || now - before->second > AGAIN_WITHIN)
    {
        noWays[key] = now;
        return;
    }

    noWays.erase(before);
    PutOff(destination, level, now);
}

void DeadlyGoals::PutOff(uint64 key, uint32 level, time_t until)
{
    Goal& goal = goals[key];
    goal.until = std::max(goal.until, until);
    goal.level = std::max(goal.level, level);
}

void DeadlyGoals::PutOffPlace(const WorldPosition& place, time_t now)
{
    putOffPlaces.push_back({ place, now + LEAVE_PLACE_FOR });
    std::ostringstream saved;
    saved << now << " " << place.getMapId() << " " << place.getX() << " " << place.getY() << " " << place.getZ();
    SaveUntil("place later", saved.str());
}

void DeadlyGoals::DiedOnWayToGather(TravelDestination* destination, const WorldPosition& spot, time_t now)
{
    if (dynamic_cast<GatherTravelDestination*>(destination))
        PutOffPlace(spot, now);
}

bool DeadlyGoals::AvoidsWay(TravelDestination* destination, const WorldPosition& from, const WorldPosition& to, uint32 level, time_t now) const
{
    if (!dynamic_cast<GatherTravelDestination*>(destination) || from.getMapId() != to.getMapId())
        return false;

    const float dx = to.getX() - from.getX(), dy = to.getY() - from.getY();
    const float length = dx * dx + dy * dy;
    auto const passes = [&](const WorldPosition& place)
    {
        if (place.getMapId() != from.getMapId() || length <= 0.0f)
            return false;

        // Not one it is in now: it has to leave there anyway.
        const float fx = place.getX() - from.getX(), fy = place.getY() - from.getY();
        if (fx * fx + fy * fy < ON_THE_WAY * ON_THE_WAY)
            return false;

        const float part = std::clamp((fx * dx + fy * dy) / length, 0.0f, 1.0f);
        const float ox = fx - part * dx, oy = fy - part * dy;
        return ox * ox + oy * oy < ON_THE_WAY * ON_THE_WAY;
    };

    return std::any_of(putOffPlaces.begin(), putOffPlaces.end(), [&](auto const& known) { return now < known.second && passes(known.first); }) ||
        std::any_of(places.begin(), places.end(), [&](auto const& known) { return level < known.second && passes(known.first); });
}

bool DeadlyGoals::AvoidsPlace(TravelDestination* destination, const WorldPosition& place, uint32 level, time_t now) const
{
    if ((places.empty() && putOffPlaces.empty()) || !destination || (!KeyOf(destination) && !dynamic_cast<GatherTravelDestination*>(destination)))
        return false;

    if (std::any_of(putOffPlaces.begin(), putOffPlaces.end(), [&](auto const& known) { return now < known.second && known.first.distance(place) < PLACE; }))
        return true;

    return std::any_of(places.begin(), places.end(), [&](auto const& known) { return level < known.second && known.first.distance(place) < PLACE; });
}

bool DeadlyGoals::Avoids(uint64 key, uint32 level, time_t now) const
{
    auto goal = goals.find(key);
    return goal != goals.end() && now < goal->second.until && level <= goal->second.level;
}

bool DeadlyGoals::Avoids(TravelDestination* destination, uint32 level, time_t now) const
{
    const uint64 key = goals.empty() || !destination ? 0 : KeyOf(destination);
    return key && Avoids(key, level, now);
}

bool DeadlyGoals::AvoidsObjectives(uint32 questId, uint32 level, time_t now) const
{
    return !goals.empty() && Avoids(ObjectivesKey(questId), level, now);
}
