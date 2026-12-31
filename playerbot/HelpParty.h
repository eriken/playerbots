#pragma once

#include "Common.h"
#include "WorldPosition.h"
#include <optional>
#include <vector>

class Player;

namespace ai
{
    // A bot whose class quest wants an elite asks a tank and a healer of its side for help (the user's wish, 2026-12-26). They
    // meet at the flight master nearest to the elite, go for it together, and part once the quest is done.
    class HelpParty
    {
    public:
        struct Need
        {
            uint32 quest = 0;
            uint32 elite = 0;    // Creature entry
            WorldPosition place; // Its spawn
            uint32 giver = 0;    // It has none, and comes when the quest is taken from this one, who stands at the place
            explicit operator bool() const { return quest; }
        };

        struct Party
        {
            ObjectGuid leader;
            std::vector<ObjectGuid> members; // The leader first
            Need need;
            WorldPosition meeting;
            bool gathered = false;
            uint32 deaths = 0;
            time_t started = 0;
        };

        static constexpr float MEETING_RANGE = 25.0f;
        static constexpr float OUT_OF_DANGER = 150.0f; // From the elite, where they part
        static constexpr uint32 MOST_AT_ONCE = 4;
        static constexpr uint32 MOST_DEATHS = 4;
        static constexpr time_t TIME_TO_GATHER = 30 * MINUTE;
        static constexpr time_t TIME_IN_ALL = 90 * MINUTE;
        static constexpr time_t LEADER_WAITS = 3 * HOUR;  // After a party, for the next. After looking in vain: 3 minutes.
        static constexpr time_t HELPER_RESTS = 2 * HOUR;

        // What the bot can't do on its own: an elite in the open world of its continent that its class quest wants, not far above it.
        static Need NeedOf(Player* bot);
        static bool MayAsk(Player* bot);
        // The elite comes as soon as such a quest is taken. A bot on its own leaves it, until its party stands ready there.
        static bool BringsElite(uint32 quest);
        static bool MayTake(Player* bot, uint32 quest);

        static std::optional<Party> Of(ObjectGuid guid);
        // On the way to the meeting place: nobody follows anybody yet.
        static bool IsGathering(ObjectGuid guid);
        static bool IsWaiting(Player* bot); // At the meeting place already, for the others
        static bool HasMet(ObjectGuid guid); // They are under way together: nobody takes a hearthstone or a flight
        static void SetGathered(ObjectGuid guid);
        static void Died(ObjectGuid guid);

        // Both in the world thread: they write groups of players on several maps.
        static bool Form(Player* leader, Need const& need);
        static void Dissolve(ObjectGuid leader, std::string const& why);
    };
}
