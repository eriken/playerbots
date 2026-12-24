#pragma once
#include "Common.h"
#include <ctime>
#include <map>
#include <vector>

namespace ai
{
    class TravelDestination;

    // What a bot was out to do when it died. A quarter of the deaths were a bot's third or later at the same goal in six hours
    // (2026-12-24: 404 of 1705): it came back to life and went on. After two deaths within two hours it leaves the goal alone
    // for six hours or until its next level. Quests and creatures to fight only: a repairer or a trainer it can't do without.
    // Not kept when the bot logs out.
    class DeadlyGoals
    {
    public:
        void Died(TravelDestination* destination, uint32 level, time_t now = time(nullptr));
        bool Avoids(TravelDestination* destination, uint32 level, time_t now = time(nullptr)) const;
        bool AvoidsObjectives(uint32 questId, uint32 level, time_t now = time(nullptr)) const;
    private:
        struct Goal
        {
            std::vector<time_t> deaths;
            time_t until = 0;
            uint32 level = 0;
        };

        bool Avoids(uint64 key, uint32 level, time_t now) const;

        std::map<uint64, Goal> goals;
    };
}
