#pragma once
#include "playerbot/strategy/Value.h"
#include "TargetValue.h"

namespace ai
{
   
    class GrindTargetValue : public TargetValue
	{
	public:
        GrindTargetValue(PlayerbotAI* ai, std::string name = "grind target") : TargetValue(ai, name, 2) {}

    public:
        ObjectGuid Calculate() override;

    private:
        int GetTargetingPlayerCount(Unit* unit);
        Unit* FindTargetForGrinding(int assistCount);
        bool IsLongDetour(Unit* unit);

        std::unordered_map<ObjectGuid, bool> longDetour; // answers for the current calculation
        time_t crowdedSince = 0; // Nothing but mobs with company to fight since then
        time_t crowdedSeen = 0;
    };
}
