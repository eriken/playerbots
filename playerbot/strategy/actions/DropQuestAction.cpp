
#include "playerbot/playerbot.h"
#include "DropQuestAction.h"
#include "playerbot/strategy/values/ItemUsageValue.h"
#include "playerbot/strategy/values/QuestValues.h"

using namespace ai;

bool DropQuestAction::Execute(Event& event)
{
    Player* requester = event.getOwner() ? event.getOwner() : GetMaster();
    std::string link = event.getParam();
    if (!GetMaster())
        return false;

    PlayerbotChatHandler handler(GetMaster());
    uint32 entry = handler.extractQuestId(link);
    bool dropped = false;

    // remove all quest entries for 'entry' from quest log
    for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 logQuest = bot->GetQuestSlotQuestId(slot);
        Quest const* quest = sObjectMgr.GetQuestTemplate(logQuest);
        if (!quest)
            continue;

        if (logQuest == entry || link.find(quest->GetTitle()) != std::string::npos || link == "all")
        {
            bot->SetQuestSlot(slot, 0);

            // we ignore unequippable quest items in this case, its' still be equipped
            bot->TakeQuestSourceItem(logQuest, false);
            entry = logQuest;

            bot->SetQuestStatus(entry, QUEST_STATUS_NONE);
            bot->getQuestStatusMap()[entry].m_rewarded = false;

            dropped = true;

            if (link != "all")
                break;
        }
    }

    if(dropped)
        ai->TellPlayer(requester, BOT_TEXT("quest_remove"));

    return dropped;
}

bool CleanQuestLogAction::Execute(Event& event)
{
    Player* requester = event.getOwner() ? event.getOwner() : GetMaster();
    std::string link = event.getParam();
    if (ai->HasActivePlayerMaster())
        return false;

    uint8 totalQuests = 0;

    DropQuestType(requester, totalQuests); //Count the total quests

    //Drop failed quests. Unconditional: the counting pass used to do this on
    //every call as a side effect of the bug fixed here, and it ran before this
    //threshold was evaluated, so gating it on the threshold would leave failed
    //quests holding slots whenever the log is between 4 and 6 slots from full.
    DropQuestType(requester, totalQuests, MAX_QUEST_LOG_SIZE, true, true);

    // A quest whose start item is used up, such as a Taming Rod with no charges left: it cannot be finished, and taking it
    // again gives a new one. Ohjosh, Kwinkta and Minme each held an empty rod for good (2026-12-21).
    for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 questId = bot->GetQuestSlotQuestId(slot);
        Quest const* quest = questId ? sObjectMgr.GetQuestTemplate(questId) : nullptr;

        if (!quest || !quest->GetSrcItemId() || bot->GetQuestStatus(questId) != QUEST_STATUS_INCOMPLETE)
            continue;

        ItemPrototype const* proto = sObjectMgr.GetItemPrototype(quest->GetSrcItemId());
        Item* item = bot->GetItemByEntry(quest->GetSrcItemId());
        if (!proto)
            continue;

        // One that vanishes when used, such as the druid's Cenarion Lunardust: gone for 15 minutes, the quest is lost.
        // Puha used it, did not finish Lunaclaw, and held Body and Heart without it, and without Bear Form (2026-12-21).
        // The wait leaves time for the steps after using it (killing what it brings, talking to the spirit).
        if (proto->Spells[0].SpellCharges < 0)
        {
            std::string const missingSince = "quest item missing since::" + std::to_string(questId);
            if (bot->HasItemCount(quest->GetSrcItemId(), 1, true))
            {
                SET_AI_VALUE2(time_t, "manual time", missingSince, 0);
                continue;
            }

            time_t const since = AI_VALUE2(time_t, "manual time", missingSince);
            if (!since)
            {
                SET_AI_VALUE2(time_t, "manual time", missingSince, time(nullptr));
                continue;
            }

            if (time(nullptr) - since < 15 * MINUTE)
                continue;

            SET_AI_VALUE2(time_t, "manual time", missingSince, 0);
        }
        else if (!item || proto->Spells[0].SpellCharges == 0 || item->GetSpellCharges(0) != 0)
            continue;

        bot->SetQuestSlot(slot, 0);
        bot->TakeQuestSourceItem(questId, false);
        bot->SetQuestStatus(questId, QUEST_STATUS_NONE);
        bot->getQuestStatusMap()[questId].m_rewarded = false;
        sLog.outString("%s dropped quest %u: its %s is used up", bot->GetName(), questId, proto->Name1);
    }

    // The warlocks' The Binding in Ratchet: the circle is drawn when one takes the quest and lasts three minutes. Kiskull and Imamzi
    // missed it and went round the empty place for two days (2026-12-31). Taking the quest again brings it back.
    for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        const uint32 questId = bot->GetQuestSlotQuestId(slot);
        // Nor was the spirit that takes a step of the Call of Water to be found by who had walked off (2027-01-01).
        const bool calledObject = questId && bot->GetQuestStatus(questId) == QUEST_STATUS_INCOMPLETE && NeedQuestObjectiveValue::IsAtCalledObject(questId);
        const bool calledTaker = questId && bot->GetQuestStatus(questId) == QUEST_STATUS_COMPLETE && NeedQuestObjectiveValue::TakerComesWhenCalled(questId);
        if (!calledObject && !calledTaker)
            continue;

        std::string const since = "quest at called object since::" + std::to_string(questId);
        const time_t seen = AI_VALUE2(time_t, "manual time", since);
        if (!seen)
        {
            SET_AI_VALUE2(time_t, "manual time", since, time(nullptr));
            continue;
        }

        if (time(nullptr) - seen < 5 * MINUTE || bot->IsInCombat())
            continue;

        SET_AI_VALUE2(time_t, "manual time", since, 0);
        bot->SetQuestSlot(slot, 0);
        bot->TakeQuestSourceItem(questId, false);
        bot->SetQuestStatus(questId, QUEST_STATUS_NONE);
        bot->getQuestStatusMap()[questId].m_rewarded = false;
        sLog.outString("%s dropped quest %u: what came when it took it is gone", bot->GetName(), questId);
    }

    // Those it took before it knew that there is no way to do them. They only fill the log.
    if (sRandomPlayerbotMgr.IsRandomBot(bot))
        for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
        {
            const uint32 questId = bot->GetQuestSlotQuestId(slot);
            if (!questId || bot->GetQuestStatus(questId) != QUEST_STATUS_INCOMPLETE || !CanAcceptQuestValue::QuestsWithoutWay().count(questId))
                continue;

            bot->SetQuestSlot(slot, 0);
            bot->TakeQuestSourceItem(questId, false);
            bot->SetQuestStatus(questId, QUEST_STATUS_NONE);
            bot->getQuestStatusMap()[questId].m_rewarded = false;
            sLog.outString("%s dropped quest %u: there is no way to do it", bot->GetName(), questId);
            totalQuests--;
        }

    if (MAX_QUEST_LOG_SIZE - totalQuests > 6)
        return true;

    if (AI_VALUE(bool, "can fight equal")) //Only drop gray quests when able to fight proper lvl quests.
    {
        DropQuestType(requester, totalQuests, MAX_QUEST_LOG_SIZE - 6); //Drop gray/red quests.
        DropQuestType(requester, totalQuests, MAX_QUEST_LOG_SIZE - 6, false, true); //Drop gray/red quests with progress.
    }

    //Completed ones only have to be handed in: "Melor Sends Word" was dropped 502 times in two days (2026-12-29).

    if (MAX_QUEST_LOG_SIZE - totalQuests > 4)
        return true;

    DropQuestType(requester, totalQuests, MAX_QUEST_LOG_SIZE - 4, true); //Drop quests without progress.

    if (MAX_QUEST_LOG_SIZE - totalQuests > 2)
        return true;

    DropQuestType(requester, totalQuests, MAX_QUEST_LOG_SIZE - 2, true, true); //Drop quests with progress.

    if (MAX_QUEST_LOG_SIZE - totalQuests > 0)
        return true;

    DropQuestType(requester, totalQuests, MAX_QUEST_LOG_SIZE - 1, true, true, true); //Drop completed quests.

    if (MAX_QUEST_LOG_SIZE - totalQuests > 0)
        return true;

    return false;
}

// After a restart a bot went back to where it had such a quest from first, and none of 14 warriors had their essence (2026-12-30).
void CleanQuestLogAction::TakeHelperQuests(Player* bot)
{
    uint8 totalQuests = 0;
    for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
        totalQuests += bot->GetQuestSlotQuestId(slot) != 0;

    for (Quest const* helper : ItemUsageValue::HelperQuests(bot))
    {
        // Those that are for no class are dropped again when the log fills up.
        const uint32 helperId = helper->GetQuestId();
        if (bot->GetQuestStatus(helperId) != QUEST_STATUS_NONE || totalQuests >= MAX_QUEST_LOG_SIZE - (helper->GetRequiredClasses() ? 0 : 6) ||
            !bot->CanTakeQuest(helper, false) || !bot->CanAddQuest(helper, false))
            continue;

        bot->AddQuest(helper, nullptr);
        if (bot->CanCompleteQuest(helperId))
            bot->CompleteQuest(helperId);
        totalQuests++;
    }
}

void CleanQuestLogAction::DropQuestType(Player* requester, uint8 &numQuest, uint8 wantNum, bool isGreen, bool hasProgress, bool isComplete)
{
    std::vector<uint8> slots;

    for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
        slots.push_back(slot);


    if (wantNum < 100)
    {
        std::shuffle(slots.begin(), slots.end(), *GetRandomGenerator());
    }

    for (uint8 slot : slots)
    {
        uint32 questId = bot->GetQuestSlotQuestId(slot);

        if (!questId)
            continue;

        Quest const* quest = sObjectMgr.GetQuestTemplate(questId);
        if (!quest)
            continue;

        //Counting pass: count every countable slot and drop nothing. Failed and
        //class specific quests hold a slot too, and dropping one here decremented
        //a counter that had not counted it, wrapping the uint8 to 255 - after
        //which every later pass saw a full log and pruned until it wrapped back.
        if (wantNum == 100)
        {
            numQuest++;
            continue;
        }

        if (bot->GetQuestStatus(questId) != QUEST_STATUS_FAILED)
        {
            if (quest->GetRequiredClasses()) //Do not drop class specific quests
                continue;

            int32 lowLevelDiff = sWorld.getConfig(CONFIG_INT32_QUEST_LOW_LEVEL_HIDE_DIFF);
            if (lowLevelDiff < 0 || bot->GetLevel() <= bot->GetQuestLevelForPlayer(quest) + uint32(lowLevelDiff)) //Quest is not gray
            {
                if (bot->GetLevel() + 5 > bot->GetQuestLevelForPlayer(quest)) //Quest is not red
                    if (!isGreen)
                        continue;
            }
            else //Quest is gray
            {
                if (isGreen)
                    continue;
            }

            if (HasProgress(bot, quest) && !hasProgress && bot->GetQuestStatus(questId) != QUEST_STATUS_FAILED)
                continue;

            if (bot->GetQuestStatus(questId) == QUEST_STATUS_COMPLETE && !isComplete)
                continue;

            if (numQuest <= wantNum)
                continue;
        }

        //Drop quest.
        bot->GetPlayerbotAI()->DropQuest(questId);

        if (numQuest)
            numQuest--;

        ai->TellPlayer(requester, BOT_TEXT("quest_remove") + " " + chat->formatQuest(quest), PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
    }
}

bool CleanQuestLogAction::HasProgress(Player* bot, Quest const* quest)
{
    uint32 questId = quest->GetQuestId();

    if (bot->GetQuestStatus(questId) == QUEST_STATUS_COMPLETE)
        return true;

    QuestStatusData questStatus = bot->getQuestStatusMap()[questId];

    for (int i = 0; i < QUEST_OBJECTIVES_COUNT; i++)
    {
        if (!quest->ObjectiveText[i].empty())
            return true;

        if (quest->ReqItemId[i])
        {
            int required = quest->ReqItemCount[i];
            int available = questStatus.m_itemcount[i];
            if (available > 0 && required > 0)
                return true;
        }

        if (quest->ReqCreatureOrGOId[i])
        {
            int required = quest->ReqCreatureOrGOCount[i];
            int available = questStatus.m_creatureOrGOcount[i];

            if (available > 0 && required > 0)
                return true;
        }
    }

    return false;
}