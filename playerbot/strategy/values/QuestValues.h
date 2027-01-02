#pragma once
#include "playerbot/strategy/Value.h"
#include "playerbot/TravelMgr.h"

namespace ai
{          
    class GuidPosition;

    class QuestObjectMgr : ObjectMgr
    {
    public:
        QuestRelationsMap& GetCreatureQuestRelationsMap() { return m_CreatureQuestRelations; }
        QuestRelationsMap& GetCreatureQuestInvolvedRelationsMap() { return m_CreatureQuestInvolvedRelations; }
        QuestRelationsMap& GetGOQuestRelationsMap() { return m_GOQuestRelations; }
        QuestRelationsMap& GetGOQuestInvolvedRelationsMap() { return m_GOQuestInvolvedRelations; }
    };

    enum class QuestRewardOptionType : uint8
    {
        QUEST_REWARD_CONFIG_DRIVEN = 0x00,
        QUEST_REWARD_OPTION_AUTO = 0x01,
        QUEST_REWARD_OPTION_LIST = 0x02,
        QUEST_REWARD_OPTION_ASK = 0x03,
    };

    //EntryQuestRelationMap[entry][questId] = QuestRelationFlag
    typedef std::unordered_map<uint32, uint32> questRelationMap;
    typedef std::unordered_map<int32, questRelationMap> EntryQuestRelationMap;

    //questGuidpMap[questId][QuestRelationFlag][entry] = {GuidPosition}
    typedef std::unordered_map<int32, std::list<GuidPosition>> questEntryGuidps;
    typedef std::unordered_map<uint32, questEntryGuidps> questRelationGuidps;
    typedef std::unordered_map<uint32, questRelationGuidps> questGuidpMap;    

    //questGiverMap[questId] = {GuidPosition}
    typedef std::unordered_map<uint32, std::list<GuidPosition>> questGiverMap;
    
    
    //Returns the quest relation Flags for all entries and quests
    class EntryQuestRelationMapValue : public SingleCalculatedValue<EntryQuestRelationMap>
    {
    public:
        EntryQuestRelationMapValue(PlayerbotAI* ai) : SingleCalculatedValue(ai, "entry quest relation map") {}

        virtual EntryQuestRelationMap Calculate() override;
    };
        
    //Generic quest object finder
    class FindQuestObjectData
    {
    public:
        FindQuestObjectData() { GetObjectiveEntries(); }

        void GetObjectiveEntries();
        bool operator()(CreatureDataPair const& dataPair);
        bool operator()(GameObjectDataPair const& dataPair);
        questGuidpMap GetResult() const { return data; };
    private:
        std::unordered_map<int32, std::vector<std::pair<uint32, TravelDestinationPurpose>>> entryMap;
        std::unordered_map<uint32, std::vector<std::pair<uint32, TravelDestinationPurpose>>> itemMap;

        EntryQuestRelationMap relationMap;

        questGuidpMap data;
    };
   
    //All objects to start, do or finish a quest.
    class QuestGuidpMapValue : public SingleCalculatedValue<questGuidpMap>
    {
    public:
        QuestGuidpMapValue(PlayerbotAI* ai) : SingleCalculatedValue(ai, "quest guidp map") {}

        virtual questGuidpMap Calculate() override;
    };       
    
    //All questgivers and their quests that are useful for a specific level
    class QuestGiversValue : public SingleCalculatedValue<questGiverMap>, public Qualified
	{
	public:
        QuestGiversValue(PlayerbotAI* ai) : SingleCalculatedValue(ai, "quest givers"), Qualified() {}
        virtual questGiverMap Calculate() override;
    };
    
    //All questgivers that have a quest for the bot.
    class ActiveQuestGiversValue : public CalculatedValue<std::list<GuidPosition>>
    {
    public:
        ActiveQuestGiversValue(PlayerbotAI* ai) : CalculatedValue(ai, "active quest givers", 5) {}
        virtual std::list<GuidPosition> Calculate() override;
    };    
    
    //All quest takers that the bot has a quest for.
    class ActiveQuestTakersValue : public CalculatedValue<std::list<GuidPosition>>
    {
    public:
        ActiveQuestTakersValue(PlayerbotAI* ai) : CalculatedValue(ai, "active quest takers", 5) {}
        virtual std::list<GuidPosition> Calculate() override;
    };

    //All objectives that the bot still has to complete.
    class ActiveQuestObjectivesValue : public CalculatedValue<std::list<GuidPosition>>
    {
    public:
        ActiveQuestObjectivesValue(PlayerbotAI* ai) : CalculatedValue(ai, "active quest objectives", 5) {}
        virtual std::list<GuidPosition> Calculate() override;
    };

    //Check if a specific entry is a quest objective that the bot has to complete.
    class NeedForQuestValue : public BoolCalculatedValue, public Qualified
    {
    public:
        NeedForQuestValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "need for quest", 5), Qualified() {}
        virtual bool Calculate() override;
    };

    // A rogue whose class quest wants a chest it can't open yet: of nine of the Horde none had more than 3 of the 70 it takes
    // (2026-12-26). Once it has begun, it goes on until it has enough for every such chest.
    class NeedsLockPracticeValue : public BoolCalculatedValue
    {
    public:
        NeedsLockPracticeValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "needs lock practice", 10) {}
        virtual bool Calculate() override;
        static WorldPosition Boxes(Player* bot); // The nearest practice boxes on its continent

    private:
        static constexpr uint32 ENOUGH = 75;
        bool practising = false;
    };

    //Whether a class quest in the log has something left to do or can be handed in: such quests come before errands.
    class HasClassQuestWorkValue : public BoolCalculatedValue
    {
    public:
        HasClassQuestWorkValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "has class quest work", 10) {}
        virtual bool Calculate() override;
    };

    //Class quests the bot could pick up now (Training the Beast at the hunter trainer): their givers come first too.
    class AvailableClassQuestsValue : public CalculatedValue<std::vector<uint32>>
    {
    public:
        AvailableClassQuestsValue(PlayerbotAI* ai) : CalculatedValue<std::vector<uint32>>(ai, "available class quests", 30) {}
        virtual std::vector<uint32> Calculate() override;

        //Whether the bot has, or is after, the same reward from another version of this quest, such as that of another city.
        static bool HasOtherVersion(Player* bot, Quest const* quest);
    };

    //Free quest log slots
    class FreeQuestLogSlotValue : public Uint8CalculatedValue
    {
    public:
        FreeQuestLogSlotValue(PlayerbotAI* ai) : Uint8CalculatedValue(ai, "free quest log slots", 2) {}
        virtual uint8 Calculate() override;
    };
    
    //Dialog status npc 
    class DialogStatusValue : public Uint32CalculatedValue, public Qualified
    {
    public:
        DialogStatusValue(PlayerbotAI* ai, std::string name = "dialog status") : Uint32CalculatedValue(ai, name , 2), Qualified() {}
        static uint32 getDialogStatus(Player* bot, int32 questgiver, uint32 questId = 0);
        virtual uint32 Calculate() override  { return getDialogStatus(bot, stoi(getQualifier())); }
    };

    //Dialog status npc quest
    class DialogStatusQuestValue : public DialogStatusValue
    {
    public:
        DialogStatusQuestValue(PlayerbotAI* ai) : DialogStatusValue(ai, "dialog status quest") {}
        virtual uint32 Calculate() override { return getDialogStatus(bot, getMultiQualifierInt(getQualifier(), 0, " "), getMultiQualifierInt(getQualifier(), 1, " ")); }
    };

    //Can accept quest from npc
    class CanAcceptQuestValue : public BoolCalculatedValue, public Qualified
    {
    public:
        CanAcceptQuestValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "can accept quest npc"), Qualified() {}
        static bool CanAcceptAutoCompleteQuest(Player* bot, int32 questgiver);
        // Whether a bot on its own would keep the quest: "clean quest log" soon drops some, and then it would take them again.
        static bool IsWorthTaking(Player* bot, Quest const* quest);
        // Quests with a goal no bot can reach: nowhere to go for it, and nothing to buy. Mostly escorts.
        static const std::set<uint32>& QuestsWithoutWay();
        virtual bool Calculate() override  { return AI_VALUE2(uint32, "dialog status", getQualifier()) == DIALOG_STATUS_AVAILABLE || CanAcceptAutoCompleteQuest(bot, stoi(getQualifier()));};
    };

    //Can accept low level quest from npc
    class CanAcceptQuestLowLevelValue : public BoolCalculatedValue, public Qualified
    {
    public:
        CanAcceptQuestLowLevelValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "can accept quest low level npc"), Qualified() {}

        virtual bool Calculate() override
        {
            uint32 dialogStatus = AI_VALUE2(uint32, "dialog status", getQualifier());
            bool autoComplete = CanAcceptQuestValue::CanAcceptAutoCompleteQuest(bot, stoi(getQualifier()));
#ifndef MANGOSBOT_TWO
            return dialogStatus == DIALOG_STATUS_CHAT || autoComplete;
#else
            return dialogStatus == DIALOG_STATUS_LOW_LEVEL_AVAILABLE || autoComplete;
#endif   
        };
    };

    //Has good reward
    class NeedQuestRewardValue : public BoolCalculatedValue, public Qualified
    {
    public:
        NeedQuestRewardValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "need quest reward"), Qualified() {}
        virtual bool Calculate() override;
    };

    //Can hand in quest to npc
    class CanTurnInQuestValue : public BoolCalculatedValue, public Qualified
    {
    public:
        CanTurnInQuestValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "can turn in quest npc"), Qualified() {}

        virtual bool Calculate() override
        {
            uint32 dialogStatus = AI_VALUE2(uint32, "dialog status", getQualifier());
#ifdef MANGOSBOT_ZERO  
            if (dialogStatus == DIALOG_STATUS_REWARD2)
#else
            if (dialogStatus == DIALOG_STATUS_REWARD2 || dialogStatus == DIALOG_STATUS_REWARD)
#endif  
                return true;

            return HasFinishedRepeatable(bot, atoi(getQualifier().c_str()));
        };

        // A repeatable quest in the log with all it asks for in the bags, and room for its reward.
        static bool HasFinishedRepeatable(Player* bot, int32 questTaker);
    };

    //Repeatable in quest to npc
    class CanRepeatQuestValue : public BoolCalculatedValue, public Qualified
    {
    public:
        CanRepeatQuestValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "can repeat quest npc"), Qualified() {}

        virtual bool Calculate() override;
    };

    //Need objective
    class NeedQuestObjectiveValue : public BoolCalculatedValue, public Qualified
    {
    public:
        NeedQuestObjectiveValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "need quest objective"), Qualified() {}
        static bool CanGetItemSomewhere(const uint32 itemId, const uint32 reqCount, Player* bot);
        static bool IsNeeded(PlayerbotAI* ai, uint32 questId, uint32 objective, int32 entry);
        static bool HasIncompleteObjective(PlayerbotAI* ai);
        static bool HasQuestWork(PlayerbotAI* ai); //An objective to work on or a finished quest to hand in.
        // Event quests completed through a creature's gossip, such as Great Bear Spirit: quest -> those creatures.
        static const std::map<uint32, std::set<uint32>>& GossipEventQuests();
        // One of those creatures nearby that was summoned and soon leaves, such as Lunaclaw's spirit; or null.
        static Creature* SummonedGossipCreature(PlayerbotAI* ai);
        // The option in the open gossip menu that leads to the event of this quest, or -1.
        static int32 GossipOptionToEvent(Player* bot, uint32 questId);
        // Event quests done by using their start item at an object, such as Body and Heart at a Moonkin Stone:
        // quest -> the objects (spell focus) where the item works.
        static const std::map<uint32, std::set<uint32>>& FocusEventQuests();
        // The item an event quest is done with: its start item, or one to find first, such as the Shrine Bauble from the lake. 0 if none.
        static uint32 EventItem(Quest const* quest);
        // Creatures to kill that only come when the quest's start item is used at an object, such as the warlock's voidwalker at
        // a summoning circle: quest -> objective -> the objects (spell focus) where the item works.
        static const std::map<uint32, std::map<uint32, std::set<uint32>>>& SummonAtFocusQuests();
        // An objective to use an item at that has to be fetched first: Samuel's Remains, from Samuel Fipps, for Marla's Grave.
        struct FetchedItem
        {
            uint32 itemId = 0;
            std::set<int32> sources; // What drops it. Travelled to as the fourth objective, which these quests leave free.
            bool given = false;      // Or who gives it, again and again, for a repeatable quest that asks for nothing.
            bool usedUp = false;     // Used up one by one, wherever the bot is: more of them are wanted until the objective is done.
        };
        // Quest -> objective -> the items to fetch for it.
        static const std::map<uint32, std::map<uint32, std::vector<FetchedItem>>>& FetchQuests();
        // An item to make out of others at an object, such as the druids' Pendant of the Sea Lion out of its halves at the shrine.
        struct CombinedItem
        {
            uint32 usedItemId = 0;     // The one that is used, with the others in the bags.
            std::set<uint32> objects;  // Where that works (spell focus).
        };
        // Quest -> objective -> how its item is made.
        static const std::map<uint32, std::map<uint32, CombinedItem>>& CombineQuests();
        // Whether this drops an item the quest still waits for.
        static bool IsSourceToFetch(Player* bot, uint32 questId, int32 entry);
        // An item this objective still waits for, or nullptr.
        static FetchedItem const* ItemToFetch(Player* bot, uint32 questId, uint32 objective);
        // Whether this is somebody who gives such an item: nobody to kill.
        static bool IsGiverToFetch(uint32 questId, int32 entry);
        // Whether a quest in the log waits for what this one gives.
        static bool GivesAwaitedItem(Player* bot, int32 entry);
        // Whether the item is one of those, for this quest.
        static bool IsFetchedItem(uint32 questId, uint32 itemId);
        // A creature the bot still has to use an event quest's start item on (a Taming Rod on its beast): not to be killed.
        static bool IsStartItemTarget(Player* bot, uint32 entry);
        // An event quest of the bot's that this creature's gossip completes, or 0.
        static uint32 NeededGossipEventQuest(Player* bot, uint32 creatureEntry);

        // quest -> creature -> the text emote that completes it there (The Shattered Salute). They are among GossipEventQuests too.
        static const std::map<uint32, std::map<uint32, uint32>>& EmoteEventQuests();
        static uint32 EmoteToEvent(uint32 questId, uint32 creatureEntry);

        // Everyone the quest can be handed in to is an enemy (Taskmaster Fizzule in Deep Cover, until the flares are fired).
        static bool OnlyEnemiesTake(Player* bot, uint32 questId);

        // Deep Cover: its taker becomes a friend for two minutes, after two shots of the flare gun and a salute.
        static constexpr uint32 DEEP_COVER = 2458, AFTER_DEEP_COVER = 2478, FIZZULE = 7233, FLARE_GUN = 8051, FLARE = 10113;
        static bool CanWinOver(Player* bot, uint32 creatureEntry);
        static Creature* ToWinOver(Player* bot); // Near by, and there is something left to do with it

        // What only a pocket holds: creature -> quest -> objective. No rogue ever got the Foreman's tower key, nor what Destiny
        // Calls wants (2026-12-26).
        static const std::map<uint32, std::map<uint32, uint32>>& PocketQuests();
        static bool IsPocketToPick(Player* bot, uint32 creatureEntry);
        static Creature* PocketToPick(Player* bot); // Near by
        static bool IsSneakingUp(Player* bot); // On the last yards to one, or waiting for him to come back

        // Quests done by walking into a place, such as Frostmane Hold: quest -> the area triggers there. A client tells the server
        // when its player is in one. Nobody did for bots, and none had ever finished such a quest (2026-12-27).
        static const std::map<uint32, std::vector<AreaTriggerEntry const*>>& QuestSpots();
        // Whether to go there for it, as the fourth objective, which these quests leave free.
        static bool IsSpotToVisit(uint32 questId);

        // The lockpicking skill this object takes, if the bot has less, else 0.
        static uint32 LockAbove(Player* bot, uint32 objectEntry);
        // A vein or herb this bot can't gather from.
        static bool IsBeyondGathering(Player* bot, uint32 objectEntry);
        // The creature this bot has just summoned for a quest and still has to kill, null if there is none near
        static Creature* SummonedFoe(Player* bot);
        // Whether the place to use the quest's start item is only there for a few minutes after someone takes the quest
        static bool IsAtCalledObject(uint32 questId);
        // A quest handed in to somebody who stands nowhere and only comes once one takes it.
        static bool TakerComesWhenCalled(uint32 questId);
        // The mages' Investigate the Blue Recluse and its Undercity twin: invisible creatures, seen after the cantation, beaten until
        // they are stunned, and caught in a coffer. No mage had done either (2027-01-01).
        // Bitter Rivals is handed in at a barrel that only stands there for a minute, after its guard got a Thunder Ale for another quest
        // that can be done again and again. Mastal waited there from level 12 to 21 (2027-01-02).
        static constexpr uint32 BITTER_RIVALS = 310, DISTRACTING_JARVEN = 308, JARVEN = 1373, FREE_BARREL = 270, THUNDER_ALE = 2686, ALE_SELLER = 1247;
        static bool IsAtGuardedBarrel(Player* bot); // In Kharanos with the quest done
        // The rogues' Plundering the Plunderers: the box brings out Polly (50), whom a cracker from Wrenix's machine in Ratchet turns into
        // one of level 18. Without it she killed the ten rogues of the Horde 390 times in a week (2027-01-02).
        static constexpr uint32 PLUNDERING = 2381, POLLY = 7167, SMALL_POLLY = 7168, POLLY_BOX = 123462, CRACKER = 7970, CRACKER_MACHINE = 7166;
        static constexpr uint32 RIFT_SPAWN = 6492, MANA_RIFT = 103708, COFFERS = 7247, CANTATION = 7308, EMPTY_COFFER = 122088, FILLED_COFFER = 103574;
        static bool IsUsedUp(uint32 questId, uint32 itemId);
        static constexpr uint32 BENDING_SHINBONE = 8856;
        // An item channelled on a dying creature, as Drain Soul is, puts what this objective asks for in the bags. The quest's own item or 0.
        static uint32 SpiritCatcher(Quest const* quest, uint32 objective);
        static constexpr uint32 RIFT_SEEN = 9095, RIFT_STUNNED = 9032; // The cantation leaves its aura on them.
        static bool IsRiftQuest(uint32 questId) { return questId == 1920 || questId == 1960; }
        static bool CatchesRiftSpawn(Player* bot); // It has such a quest, both its tools and not yet enough of them
        // The key without which there is no getting at the item, 0 if it can be had in another way
        static uint32 KeyToAllSources(uint32 itemId);
        // The priests' Garments quests: the quest for which this wounded guard still wants its Lesser Heal and Fortitude.
        static uint32 NeededGarmentsQuest(Player* bot, uint32 creatureEntry);
        virtual bool Calculate() override;
    };

    //Can use item on
    class CanUseItemOn : public BoolCalculatedValue, public Qualified
    {
    public:
        struct ItemUse
        {
            Item* item = nullptr;
            Unit* unit = nullptr;
            GameObject* gameObject = nullptr;
            Unit* about = nullptr;  // The creature it is for, when it is not used on that.
            bool tooFar = false; // The object is near, but the bot has to walk up to it before the item reaches it.
        };

        CanUseItemOn(PlayerbotAI* ai) : BoolCalculatedValue(ai, "can use item on"), Qualified() {}
        static bool IsQuestItemForEntry(PlayerbotAI* ai, uint32 itemId, int32 entry);
        static std::list<Item*> GetQuestSourceItems(PlayerbotAI* ai);
        static bool HasQuestItemForEntry(PlayerbotAI* ai, int32 entry);
        static float GetScriptTargetRadius(SpellEntry const* spellInfo, Map* map);
        static ItemUse GetQuestItemUse(PlayerbotAI* ai);
        virtual bool Calculate() override;
    };

    class QuestItemUsedTargetsValue : public ManualSetValue<std::map<ObjectGuid, time_t>>
    {
    public:
        QuestItemUsedTargetsValue(PlayerbotAI* ai) : ManualSetValue<std::map<ObjectGuid, time_t>>(ai, {}, "quest item used targets") {}
    };

    // quest reward
    class QuestRewardValue : public ManualSetValue<uint8>, public Qualified
    {
    public:
        QuestRewardValue(PlayerbotAI* ai) :
            ManualSetValue<uint8>(ai, static_cast<uint8>(QuestRewardOptionType::QUEST_REWARD_CONFIG_DRIVEN), "quest reward"),
            Qualified() {}
    };

    class HasNearbyQuestTakerValue : public BoolCalculatedValue
    {
    public:
        HasNearbyQuestTakerValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "has nearby quest taker", 30) {}

        virtual bool Calculate() override;
    };
}
