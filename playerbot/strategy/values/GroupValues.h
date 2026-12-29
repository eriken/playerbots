#pragma once
#include "playerbot/strategy/Value.h"

namespace ai
{
    // Whether a dead, unreleased player in a dungeon has a living group member there who can resurrect
    // it, or already has an offer. A druid counts only with Rebirth ready and in combat, where bots cast
    // it, or still casting when the combat has just ended.
    bool CanGroupResurrect(Player* dead);

    class GroupMembersValue : public ObjectGuidListCalculatedValue
    {
    public:
        GroupMembersValue(PlayerbotAI* ai) : ObjectGuidListCalculatedValue(ai, "group members",2) {}
        virtual std::list<ObjectGuid> Calculate() override;
    };

    class IsFollowingPartyValue : public BoolCalculatedValue
    {
    public:
        IsFollowingPartyValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "following party") {}
        virtual bool Calculate() override;
    };

    // On the way to where the bot that asked for help and its helpers meet.
    class HelpPartyGathersValue : public BoolCalculatedValue
    {
    public:
        HelpPartyGathersValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "help party gathers") {}
        virtual bool Calculate() override;
    };

    class IsNearLeaderValue : public BoolCalculatedValue
    {
    public:
        IsNearLeaderValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "near leader") {}
        virtual bool Calculate() override;
    };

    class GroupBoolCountValue : public Uint32CalculatedValue, public Qualified
    {
    public:
        GroupBoolCountValue(PlayerbotAI* ai) : Uint32CalculatedValue(ai, "group count"), Qualified() {}
        virtual uint32 Calculate() override;
    };
    
    class GroupBoolANDValue : public BoolCalculatedValue, public Qualified
    {
    public:
        GroupBoolANDValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "group bool and"), Qualified() {}
        virtual bool Calculate() override;
    };

    class GroupBoolORValue : public BoolCalculatedValue, public Qualified
    {
    public:
        GroupBoolORValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "group bool or"), Qualified() {}
        virtual bool Calculate() override;
    };

    // Whether someone in the bot's group who is near enough to join in is fighting.
    bool IsGroupFighting(PlayerbotAI* ai);

    // Sitting down with a drink, the bots' free one or a real one.
    bool IsDrinking(Player* player);
    // Sits with food or drink that still works and has not had enough of it, or rests without any
    bool IsAtMeal(PlayerbotAI* ai, bool drink);

    // Whether the group is resting until its mana is back. It starts when a healer is below 85%, when the
    // other mana users together are below 75%, or when one of them is below 40%. It ends when everybody is
    // full, when the group gets into a fight, or after two minutes (a player may not want to drink).
    class PartyRecoveringManaValue : public BoolCalculatedValue
    {
    public:
        PartyRecoveringManaValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "party recovering mana", 2) {}
        virtual bool Calculate() override;

        static constexpr float FULL_MANA = 98.0f;
    private:
        bool recovering = false;
        time_t startedAt = 0;
        time_t gaveUpAt = 0;
    };

    class GroupReadyValue : public BoolCalculatedValue, public Qualified
    {
    public:
        GroupReadyValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "group ready", 2), Qualified() {}
        virtual bool Calculate() override;
    };
}
