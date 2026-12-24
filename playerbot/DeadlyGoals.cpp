#include "playerbot/playerbot.h"
#include "playerbot/DeadlyGoals.h"
#include "playerbot/TravelMgr.h"

using namespace ai;

namespace
{
    constexpr size_t DEATHS = 2;
    constexpr time_t WITHIN = 2 * HOUR;
    constexpr time_t LEAVE_FOR = 6 * HOUR;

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

void DeadlyGoals::Died(TravelDestination* destination, uint32 level, time_t now)
{
    const uint64 key = destination ? KeyOf(destination) : 0;
    if (!key)
        return;

    Goal& goal = goals[key];
    goal.deaths.erase(std::remove_if(goal.deaths.begin(), goal.deaths.end(), [&](time_t death) { return now - death > WITHIN; }), goal.deaths.end());
    goal.deaths.push_back(now);

    if (goal.deaths.size() >= DEATHS)
    {
        goal.deaths.clear();
        goal.until = now + LEAVE_FOR;
        goal.level = level;
    }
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
