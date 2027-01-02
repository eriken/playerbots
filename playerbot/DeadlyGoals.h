#pragma once
#include "Common.h"
#include "WorldPosition.h"
#include <ctime>
#include <map>
#include <vector>

namespace ai
{
    class TravelDestination;

    // What a bot was out to do when it died. A quarter of the deaths were a bot's third or later at the same goal in six hours
    // (2026-12-24: 404 of 1705): it came back to life and went on. After a death it leaves the goal alone for two hours (the
    // user's wish), and after a second within six hours for six, or until its next level. Quests and creatures to fight only: a repairer or a trainer it can't do without.
    // Where the creatures are too high for it, one death is enough, and it stays away from the place, and a goal there, until its
    // level is right for it (the user's wish). From there only: a quest has more places. Auder and Cedarion (15) gave up their quest
    // for bears from all over Silverpine until level 27 and 21 for one death each, and killed creatures worth nothing for a day
    // (2026-12-28). All of it is saved: when the hours were not, every restart sent the bots back to
    // what had killed them, 32 deaths an hour on 2026-12-25 where it was 1 in a night without restarts.
    class DeadlyGoals
    {
    public:
        // What was saved for this bot, but for what its level is right for by now
        void Load(uint32 guid, uint32 level, bool alliance);
        // Takes in one saved line. False if it no longer matters.
        bool Recall(const std::string& kind, const std::string& value, uint32 level, time_t now = time(nullptr));
        // The line saved for a death at this goal, empty for one that is never put off
        static std::string DeathLine(TravelDestination* destination, uint32 level, time_t at);
        void Died(TravelDestination* destination, uint32 level, time_t now = time(nullptr));
        void DiedAmongTooHigh(const WorldPosition& place, uint32 fitFrom);
        // Whether it died near there less than half an hour ago as well. Then it leaves the place, and a goal there, alone for two hours.
        bool DiedAgain(const WorldPosition& place, time_t now = time(nullptr));
        // Killed by one that is not from there: for two hours.
        void PutOffPlace(const WorldPosition& place, time_t now = time(nullptr));
        void PutOff(TravelDestination* destination, uint32 level, time_t now = time(nullptr));
        // It could not get there. The second time within half an hour it leaves the goal alone for two hours: six bots chose the same
        // creature at the top of a tower for days, with no path up (2026-12-31).
        void NoWay(TravelDestination* destination, uint32 level, time_t now = time(nullptr));
        bool Avoids(TravelDestination* destination, uint32 level, time_t now = time(nullptr)) const;
        bool AvoidsPlace(TravelDestination* destination, const WorldPosition& place, uint32 level, time_t now = time(nullptr)) const;
        // For trips to a vein or herb, which are no goals of their own: whether a place it stays away from lies on the straight way there.
        // Trade errands led bots past the guards of Southshore again and again, 76 deaths in the first night (2027-01-02).
        bool AvoidsWay(TravelDestination* destination, const WorldPosition& from, const WorldPosition& to, uint32 level, time_t now = time(nullptr)) const;
        // It died on a trip to gather something there: two hours without that spot. The kind grows elsewhere too.
        void DiedOnWayToGather(TravelDestination* destination, const WorldPosition& spot, time_t now = time(nullptr));
        bool AvoidsObjectives(uint32 questId, uint32 level, time_t now = time(nullptr)) const;
    private:
        struct Goal
        {
            std::vector<time_t> deaths;
            time_t until = 0;
            uint32 level = 0;
        };

        void Died(uint64 key, uint32 level, time_t now);
        void PutOff(uint64 key, uint32 level, time_t until);
        bool Avoids(uint64 key, uint32 level, time_t now) const;
        void Save(const std::string& kind, const std::string& value) const;
        void SaveUntil(const std::string& kind, const std::string& value) const; // For a few hours: clears what is older

        uint32 owner = 0; // Nothing is saved without one
        bool ofAlliance = false;
        std::map<uint64, Goal> goals;
        std::map<uint64, time_t> noWays; // When it last failed to get there
        std::vector<std::pair<WorldPosition, time_t>> lastDeaths;
        std::vector<std::pair<WorldPosition, time_t>> putOffPlaces; // and until when
        std::vector<std::pair<WorldPosition, uint32>> places; // and the level from which it is fit for the bot
    };
}
