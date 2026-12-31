#include "playerbot/playerbot.h"
#include "HelpParty.h"
#include "FlightPoints.h"
#include "TravelMgr.h"
#include "TripDanger.h"
#include "playerbot/strategy/values/QuestValues.h"
#include "Groups/Group.h"
#include <atomic>
#include <mutex>

using namespace ai;

namespace
{
    std::mutex lock;
    std::vector<HelpParty::Party> parties;
    std::atomic<uint32> partyCount{ 0 }; // Every bot asks all the time, and nearly always there is no party
    std::map<ObjectGuid, time_t> asksAgain, helpsAgain;

    constexpr int LEVELS_ABOVE_LEADER = 3;
    constexpr int HELPER_LEVELS_ABOVE = 10;
    constexpr uint32 BEAR_FORM = 5487;

    // Quests whose giver summons the elite as soon as they are taken. Qumollo was the first to take The Summoning, and Cyclonian
    // killed him in 43 seconds (2026-12-31).
    struct Summoning { uint32 quest, elite, giver; };
    constexpr Summoning summonings[] = { { 1713, 6239, 6176 } };

    std::vector<HelpParty::Party>::iterator Find(ObjectGuid guid)
    {
        return std::find_if(parties.begin(), parties.end(), [guid](HelpParty::Party const& party)
            { return std::find(party.members.begin(), party.members.end(), guid) != party.members.end(); });
    }

    // How well the class does it, as extra yards of the way: none for one who has the talents, -1 for one who can't.
    float TankPenalty(Player* bot)
    {
        if (PlayerbotAI::IsTank(bot))
            return 0.0f;
        const bool can = bot->getClass() == CLASS_WARRIOR || bot->getClass() == CLASS_PALADIN || (bot->getClass() == CLASS_DRUID && bot->HasSpell(BEAR_FORM));
        return can ? 5000.0f : -1.0f;
    }

    float HealerPenalty(Player* bot)
    {
        if (PlayerbotAI::IsHeal(bot))
            return 0.0f;
        const bool can = bot->getClass() == CLASS_PRIEST || bot->getClass() == CLASS_DRUID || bot->getClass() == CLASS_SHAMAN || bot->getClass() == CLASS_PALADIN;
        return can ? 5000.0f : -1.0f;
    }

    bool CanHelp(Player* bot, Player* leader, HelpParty::Need const& need)
    {
        PlayerbotAI* ai = bot->GetPlayerbotAI();
        if (!ai || ai->IsRealPlayer() || bot == leader || !bot->IsInWorld() || bot->IsBeingTeleported() || !bot->IsAlive() || bot->IsInCombat() ||
            bot->GetGroup() || bot->GetGroupInvite() || bot->IsTaxiFlying() || bot->GetTransport() || bot->InBattleGround() || bot->InBattleGroundQueue())
            return false;

        if (bot->GetTeam() != leader->GetTeam() || bot->GetMapId() != leader->GetMapId())
            return false;

        // Test bots keep to themselves
        if (!sRandomPlayerbotMgr.GetValue(bot, "temporary") != !sRandomPlayerbotMgr.GetValue(leader, "temporary"))
            return false;

        CreatureInfo const* elite = ObjectMgr::GetCreatureTemplate(need.elite);
        if (!elite || bot->GetLevel() + 1 < elite->MaxLevel || bot->GetLevel() > leader->GetLevel() + HELPER_LEVELS_ABOVE)
            return false;

        AiObjectContext* context = ai->GetAiObjectContext();
        return AI_VALUE(bool, "can fight equal") && !AI_VALUE(bool, "should sell") && !AI_VALUE(bool, "should repair");
    }

    // The flight master nearest to the elite, in an area not too dangerous for the leader.
    WorldPosition MeetingPlace(Player* leader, WorldPosition const& elite)
    {
        WorldPosition best;
        float bestDistance = FLT_MAX;
        for (FlightPoints::Point const& point : FlightPoints::ForTeam(leader->GetTeam()))
        {
            if (point.position.getMapId() != elite.getMapId() || FlightPoints::IsForDruids(point.node) || point.level > int32(leader->GetLevel()) + 5)
                continue;
            const float distance = point.position.distance(elite);
            if (distance < bestDistance)
            {
                bestDistance = distance;
                best = point.position;
            }
        }

        return best;
    }

    void StartAnew(Player* bot, Player* master)
    {
        PlayerbotAI* ai = bot->GetPlayerbotAI();
        AiObjectContext* context = ai->GetAiObjectContext();
        ai->SetMaster(master);
        ai->ResetStrategies();
        if (master)
            ai->EnsureDefaultMovementStrategy();
        ai->ChangeStrategy("-lfg,-bg", BotState::BOT_STATE_NON_COMBAT);
        ai->Reset();
        AI_VALUE(TravelTarget*, "travel target")->SetForced(false);
        sTravelMgr.SetNullTravelTarget(AI_VALUE(TravelTarget*, "travel target"));
        RESET_AI_VALUE(bool, "travel target active");
        SET_AI_VALUE(focusQuestTravelList, "focus travel target", focusQuestTravelList());
    }
}

HelpParty::Need HelpParty::NeedOf(Player* bot)
{
    PlayerbotAI* ai = bot->GetPlayerbotAI();
    AiObjectContext* context = ai->GetAiObjectContext();
    const WorldPosition botPos(bot);

    for (Summoning const& summoning : summonings)
    {
        Quest const* quest = sObjectMgr.GetQuestTemplate(summoning.quest);
        CreatureInfo const* elite = ObjectMgr::GetCreatureTemplate(summoning.elite);
        const QuestStatus status = bot->GetQuestStatus(summoning.quest);
        if (!quest || !elite || bot->GetQuestRewardStatus(summoning.quest) || elite->MaxLevel > bot->GetLevel() + LEVELS_ABOVE_LEADER ||
            (status == QUEST_STATUS_NONE ? !bot->CanTakeQuest(quest, false) : status != QUEST_STATUS_INCOMPLETE))
            continue;

        for (TravelDestination* destination : sTravelMgr.GetDestinations(PlayerTravelInfo(bot), (uint32)TravelDestinationPurpose::QuestGiver, { (int32)summoning.quest }, false, 0))
            for (WorldPosition* point : destination->GetPoints())
                if (destination->GetEntry() == int32(summoning.giver) && point->getMapId() == bot->GetMapId())
                    return { summoning.quest, summoning.elite, *point, summoning.giver };
    }

    for (auto& [questId, status] : bot->getQuestStatusMap())
    {
        if (status.m_rewarded || status.m_status != QUEST_STATUS_INCOMPLETE)
            continue;

        Quest const* quest = sObjectMgr.GetQuestTemplate(questId);
        const uint32 classes = quest ? quest->GetRequiredClasses() : 0;
        if (!classes || (classes & (classes - 1)))
            continue;

        struct Objective { bool easier = false; Need need; float distance = FLT_MAX; };
        std::map<std::pair<uint8, bool>, Objective> objectives; // One number stands for creatures to kill and an item to get
        bool canFinish = true;
        for (TravelDestination* destination : sTravelMgr.GetDestinations(PlayerTravelInfo(bot), (uint32)TravelDestinationPurpose::QuestAllObjective, { (int32)questId }, false, 0))
        {
            QuestObjectiveTravelDestination* source = dynamic_cast<QuestObjectiveTravelDestination*>(destination);
            if (!source || !AI_VALUE2(bool, "need quest objective", std::to_string(questId) + "," + std::to_string(source->GetObjective())))
                continue;

            if (source->GetEntry() < 0 && NeedQuestObjectiveValue::LockAbove(bot, -source->GetEntry()))
                canFinish = false;

            // Only the bot itself can see to this, and before the others make a noise.
            if (source->GetEntry() > 0 && NeedQuestObjectiveValue::IsPocketToPick(bot, source->GetEntry()))
                canFinish = false;

            const uint8 index = source->GetObjective();
            const bool isKill = quest->ReqCreatureOrGOId[index] == source->GetEntry();
            if (isKill ? status.m_creatureOrGOcount[index] >= quest->ReqCreatureOrGOCount[index] : bot->HasItemCount(quest->ReqItemId[index], quest->ReqItemCount[index]))
                continue;

            Objective& objective = objectives[{ index, isKill }];
            CreatureInfo const* creature = source->GetEntry() > 0 ? source->GetCreatureInfo() : nullptr;
            if (!creature || creature->Rank != CREATURE_ELITE_ELITE)
            {
                objective.easier = true;
                continue;
            }

            if (creature->MaxLevel > bot->GetLevel() + LEVELS_ABOVE_LEADER)
                continue;

            for (WorldPosition* point : source->GetPoints())
                if (point->getMapId() == bot->GetMapId() && point->isOverworld() && point->distance(botPos) < objective.distance)
                {
                    objective.distance = point->distance(botPos);
                    objective.need = { questId, creature->Entry, *point };
                }
        }

        if (canFinish)
            for (auto& [index, objective] : objectives)
                if (!objective.easier && objective.need)
                    return objective.need;
    }

    return {};
}

bool HelpParty::BringsElite(uint32 quest)
{
    return std::any_of(std::begin(summonings), std::end(summonings), [quest](Summoning const& summoning) { return summoning.quest == quest; });
}

bool HelpParty::MayTake(Player* bot, uint32 quest)
{
    if (!BringsElite(quest))
        return true;

    const std::optional<Party> party = Of(bot->GetObjectGuid());
    return party && party->gathered && party->leader == bot->GetObjectGuid() && party->need.quest == quest;
}

bool HelpParty::MayAsk(Player* bot)
{
    if (partyCount >= MOST_AT_ONCE || bot->GetGroup() || !WorldPosition(bot).isOverworld() || bot->IsTaxiFlying())
        return false;

    std::lock_guard<std::mutex> guard(lock);
    auto again = asksAgain.find(bot->GetObjectGuid());
    return again == asksAgain.end() || again->second < time(nullptr);
}

std::optional<HelpParty::Party> HelpParty::Of(ObjectGuid guid)
{
    if (!partyCount)
        return std::nullopt;

    std::lock_guard<std::mutex> guard(lock);
    auto party = Find(guid);
    return party == parties.end() ? std::nullopt : std::optional<Party>(*party);
}

bool HelpParty::IsGathering(ObjectGuid guid)
{
    if (!partyCount)
        return false;

    std::lock_guard<std::mutex> guard(lock);
    auto party = Find(guid);
    return party != parties.end() && !party->gathered;
}

bool HelpParty::IsWaiting(Player* bot)
{
    const std::optional<Party> party = Of(bot->GetObjectGuid());
    return party && !party->gathered && party->meeting.getMapId() == bot->GetMapId() && party->meeting.distance(WorldPosition(bot)) <= MEETING_RANGE * 1.5f;
}

bool HelpParty::HasMet(ObjectGuid guid)
{
    if (!partyCount)
        return false;

    std::lock_guard<std::mutex> guard(lock);
    auto party = Find(guid);
    return party != parties.end() && party->gathered;
}

void HelpParty::SetGathered(ObjectGuid guid)
{
    std::lock_guard<std::mutex> guard(lock);
    auto party = Find(guid);
    if (party != parties.end())
        party->gathered = true;
}

void HelpParty::Died(ObjectGuid guid)
{
    if (!partyCount)
        return;

    std::lock_guard<std::mutex> guard(lock);
    auto party = Find(guid);
    if (party != parties.end())
        ++party->deaths;
}

bool HelpParty::Form(Player* leader, Need const& need)
{
    if (!MayAsk(leader) || leader->GetMapId() != need.place.getMapId())
        return false;

    const time_t now = time(nullptr);
    const WorldPosition meeting = MeetingPlace(leader, need.place);
    Player* tank = nullptr;
    Player* healer = nullptr;
    if (meeting)
    {
        std::map<ObjectGuid, time_t> resting;
        {
            std::lock_guard<std::mutex> guard(lock);
            resting = helpsAgain;
        }

        std::vector<Player*> helpers;
        for (auto& [guid, bot] : sRandomPlayerbotMgr.GetAllBots())
            if (bot && (!resting.count(bot->GetObjectGuid()) || resting[bot->GetObjectGuid()] < now) && CanHelp(bot, leader, need))
                helpers.push_back(bot);

        const auto pick = [&](float (*penalty)(Player*), Player* taken)
        {
            Player* best = nullptr;
            float bestWay = FLT_MAX;
            for (Player* bot : helpers)
            {
                const float extra = bot == taken ? -1.0f : penalty(bot);
                const float way = extra + WorldPosition(bot).distance(meeting);
                if (extra >= 0.0f && way < bestWay)
                {
                    best = bot;
                    bestWay = way;
                }
            }
            return best;
        };
        tank = pick(TankPenalty, nullptr);
        healer = pick(HealerPenalty, tank);
    }

    if (!tank || !healer)
    {
        std::lock_guard<std::mutex> guard(lock);
        asksAgain[leader->GetObjectGuid()] = now + 3 * MINUTE;
        sLog.outString("[HelpParty] %s (%u) finds no %s for %s", leader->GetName(), leader->GetLevel(), tank ? "healer" : "tank",
            sObjectMgr.GetQuestTemplate(need.quest)->GetTitle().c_str());
        return false;
    }

    Group* group = new Group;
    if (!group->Create(leader->GetObjectGuid(), leader->GetName()))
    {
        delete group;
        return false;
    }
    // By turns, a corpse on a helper's turn stayed shut: he saw nothing in it for himself, and Gallywix's head was out of reach.
    group->SetLootMethod(FREE_FOR_ALL);
    sObjectMgr.AddGroup(group);

    Party party;
    party.leader = leader->GetObjectGuid();
    party.members = { leader->GetObjectGuid() };
    party.need = need;
    party.meeting = meeting;
    party.started = now;
    for (Player* helper : { tank, healer })
        if (group->AddMember(helper->GetObjectGuid(), helper->GetName()))
            party.members.push_back(helper->GetObjectGuid());

    {
        std::lock_guard<std::mutex> guard(lock);
        parties.push_back(party);
        partyCount = parties.size();
    }

    StartAnew(leader, nullptr);
    for (Player* helper : { tank, healer })
        StartAnew(helper, leader);

    sLog.outString("[HelpParty] %s (%u) asks %s (%u, tank) and %s (%u, healer) for help with %s: they meet in %s", leader->GetName(), leader->GetLevel(),
        tank->GetName(), tank->GetLevel(), healer->GetName(), healer->GetLevel(), sObjectMgr.GetQuestTemplate(need.quest)->GetTitle().c_str(), WorldPosition(meeting).getAreaName().c_str());
    return true;
}

void HelpParty::Dissolve(ObjectGuid leaderGuid, std::string const& why)
{
    Party party;
    {
        std::lock_guard<std::mutex> guard(lock);
        auto found = Find(leaderGuid);
        if (found == parties.end())
            return;

        party = *found;
        parties.erase(found);
        partyCount = parties.size();

        const time_t now = time(nullptr);
        for (ObjectGuid member : party.members)
            (member == party.leader ? asksAgain : helpsAgain)[member] = now + (member == party.leader ? LEADER_WAITS : HELPER_RESTS);
    }

    sLog.outString("[HelpParty] The party for %s parts after %u minutes: %s", sObjectMgr.GetQuestTemplate(party.need.quest)->GetTitle().c_str(),
        uint32((time(nullptr) - party.started) / MINUTE), why.c_str());

    // The leader last: the group is gone with the last but one.
    for (auto member = party.members.rbegin(); member != party.members.rend(); ++member)
    {
        Player* bot = sObjectMgr.GetPlayer(*member);
        if (!bot || !bot->GetPlayerbotAI())
            continue;

        if (Group* group = bot->GetGroup())
            if (group->IsMember(party.leader))
                Player::RemoveFromGroup(group, bot->GetObjectGuid());
        StartAnew(bot, nullptr);
    }
}
