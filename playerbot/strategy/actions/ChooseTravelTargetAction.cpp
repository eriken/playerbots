
#include "playerbot/playerbot.h"
#include <random>
#include "playerbot/LootObjectStack.h"
#include "ChooseTravelTargetAction.h"
#include "DropQuestAction.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/strategy/values/TravelValues.h"
#include "playerbot/strategy/values/SharedValueContext.h"
#include "playerbot/strategy/values/GuildValues.h"
#include "playerbot/strategy/values/QuestValues.h"
#include "playerbot/strategy/values/FreeMoveValues.h"
#ifdef GenerateBotTests
#include "playerbot/strategy/tests/TravelProbe.h"
#endif
#include "Guilds/GuildMgr.h"
#include <iomanip>
#include "playerbot/strategy/values/VendorValues.h"
#include "Entities/Pet.h"
#include "playerbot/TripDanger.h"
#include "playerbot/TradeWork.h"

using namespace ai;

inline std::string GetTravelPurposeName(std::string purpose)
{
    if (Qualified::isValidNumberString(purpose) && TravelDestinationPurposeName.find(TravelDestinationPurpose(stoi(purpose))) != TravelDestinationPurposeName.end())
        return TravelDestinationPurposeName.at(TravelDestinationPurpose(stoi(purpose)));

    if (purpose.empty())
        return "quest";

    return purpose;
}

bool ChooseTravelTargetAction::Execute(Event& event)
{
    TravelTarget* travelTarget = AI_VALUE(TravelTarget*, "travel target");

    if(travelTarget->GetStatus() != TravelStatus::TRAVEL_STATUS_PREPARE)
        return false;

    Player* requester = event.getOwner() ? event.getOwner() : (GetMaster() ? GetMaster() : bot);
    FutureDestinations* futureDestinations = AI_VALUE(FutureDestinations*, "future travel destinations");
    std::string futureTravelPurpose = AI_VALUE2(std::string, "manual string", "future travel purpose");
    std::string futureTravelPurposeName = GetTravelPurposeName(futureTravelPurpose);
    uint32 targetRelevance = AI_VALUE2(int, "manual int", "future travel relevance");

    if (!futureDestinations->valid())
    {
        travelTarget->SetStatus(TravelStatus::TRAVEL_STATUS_NONE);
        context->ClearValues("no active travel destinations");        
        return false;
    }

    if (futureDestinations->wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return false;

    PartitionedTravelList destinationList;
    try
    {
        destinationList = futureDestinations->get();
    }
    catch (const std::exception& error)
    {
        sLog.outError("Playerbot travel search failed: %s", error.what());
        travelTarget->SetStatus(TravelStatus::TRAVEL_STATUS_NONE);
        context->ClearValues("no active travel destinations");
        return false;
    }
    catch (...)
    {
        sLog.outError("Playerbot travel search failed: unknown exception");
        travelTarget->SetStatus(TravelStatus::TRAVEL_STATUS_NONE);
        context->ClearValues("no active travel destinations");
        return false;
    }

    travelTarget->SetStatus(TravelStatus::TRAVEL_STATUS_NONE);

    ai->TellDebug(ai->GetMaster(), "Got " + std::to_string(destinationList.size()) + " new destination ranges for " + futureTravelPurposeName, "debug travel");

    TravelTarget newTarget = TravelTarget(ai);

    if (futureTravelPurpose == "pvp")
        newTarget.SetForced(true);

    if (AI_VALUE2(std::string, "manual string", "future travel condition") == "should travel named::guild meeting")
    {
        newTarget.SetForced(true);
        newTarget.SetRelevance(std::max<uint32>(targetRelevance, 199u));
    }
    else if (AI_VALUE2(std::string, "manual string", "future travel condition") == "should travel named::guild order")
    {
        newTarget.SetForced(true);
        newTarget.SetRelevance(std::max<uint32>(targetRelevance, 198u));
    }
    else
    {
        newTarget.SetRelevance(targetRelevance);
    }

    const bool onlyClassQuests = futureTravelPurpose == "quest" && AI_VALUE2(bool, "manual bool", "future travel only class quests");

    bool outdated = false;

    if (!SetBestTarget(requester, &newTarget, destinationList, true, &outdated))
    {
        // Only class quests were looked at, and none can be done now: the other quests for a while. Onjain (24) had two rogue quests
        // it could not do, and killed creatures of level 16 for hours (2026-12-25).
        if (onlyClassQuests && !outdated)
        {
            SET_AI_VALUE2(time_t, "manual time", "class quests out of reach until", time(0) + 10 * MINUTE);
            RESET_AI_VALUE(bool, "has class quest work");
            ai->TellDebug(ai->GetMaster(), "No class quest within reach", "debug travel");
            return false;
        }

        SET_AI_VALUE2(bool, "no active travel destinations", futureTravelPurpose, true);
        ai->TellDebug(ai->GetMaster(), "No target set", "debug travel");
        return false;
    }

    setNewTarget(requester, &newTarget, travelTarget);
    
    return true;
}

bool ChooseTravelTargetAction::isUseful()
{
    if (!ai->AllowActivity(TRAVEL_ACTIVITY))
        return false;

    if (!AI_VALUE(bool, "can move around"))
        return false;

    //Ask the target itself: "travel target active" is cached and can still say no after a new target was set.
    if (AI_VALUE(TravelTarget*, "travel target")->IsActive())
        return false;

    return true;
}

void ChooseTravelTargetAction::setNewTarget(Player* requester, TravelTarget* newTarget, TravelTarget* oldTarget)
{
    if (CanFreeMoveValue::CanFreeMoveTo(ai, newTarget->GetPosStr()))
        ReportTravelTarget(bot, requester, newTarget, oldTarget);

    //If we are heading to a creature/npc clear it from the ignore list. 
    if (oldTarget && oldTarget == newTarget && newTarget->GetEntry())
    {
        std::set<ObjectGuid>& ignoreList = context->GetValue<std::set<ObjectGuid>&>("ignore rpg target")->Get();

        for (auto& i : ignoreList)
        {
            if (i.GetEntry() == newTarget->GetEntry())
            {
                ignoreList.erase(i);
            }
        }

        context->GetValue<std::set<ObjectGuid>&>("ignore rpg target")->Set(ignoreList);
    }

    //Actually apply the new target to the travel target used by the bot.
    oldTarget->CopyTarget(newTarget);

    if (oldTarget->IsForced()) //Make sure travel goes into cooldown after getting to the destination.
        oldTarget->SetExpireIn(HOUR * IN_MILLISECONDS);

    if(!AI_VALUE2(std::string, "manual string", "future travel condition").empty())
        AI_VALUE(TravelTarget*, "travel target")->SetConditions({ AI_VALUE2(std::string, "manual string", "future travel condition")});

    if (QuestObjectiveTravelDestination* dest = dynamic_cast<QuestObjectiveTravelDestination*>(oldTarget->GetDestination()))
    {
        std::string condition = "group or::{following party,need quest objective::{" + std::to_string(dest->GetQuestId()) + "," + std::to_string((uint8)dest->GetObjective()) + "}}";
        oldTarget->AddCondition(condition);
    }
    else if (QuestRelationTravelDestination* dest = dynamic_cast<QuestRelationTravelDestination*>(oldTarget->GetDestination()))
    {
        std::string condition, qualifier = std::to_string(dest->GetEntry());
        if (dest->GetPurpose() == TravelDestinationPurpose::QuestGiver)

            condition = "group or::{following party,or::{can accept quest npc::" + qualifier + ",can accept quest low level npc::" + qualifier + "}}";
        else
            condition = "group or::{following party,can turn in quest npc::" + qualifier + "}";

        oldTarget->AddCondition(condition);
    }

    oldTarget->SetStatus(TravelStatus::TRAVEL_STATUS_READY);

    //Clear rpg and attack/grind target. We want to travel, not hang around some more.
    RESET_AI_VALUE(GuidPosition,"rpg target");
    RESET_AI_VALUE(std::set<ObjectGuid>&, "ignore rpg target");
    RESET_AI_VALUE(ObjectGuid,"attack target");
    RESET_AI_VALUE(bool, "travel target active");
    context->ClearValues("no active travel destinations");
    SET_AI_VALUE2(std::string, "manual string", "future travel detail", std::string());
};

//Tell the master what travel target we are moving towards.
//This should at some point be rewritten to be denser or perhaps logic moved to ->getTitle()
void ChooseTravelTargetAction::ReportTravelTarget(Player* bot, Player* requester, TravelTarget* newTarget, TravelTarget* oldTarget)
{
#ifdef GenerateBotTests
    TravelProbe::ReportFlip(bot, newTarget, oldTarget);
#endif

    PlayerbotAI* ai = bot->GetPlayerbotAI();
    AiObjectContext* context = ai->GetAiObjectContext();

    TravelDestination* destination = newTarget->GetDestination();

    TravelDestination* oldDestination = nullptr;

    if (oldTarget)
        oldDestination = oldTarget->GetDestination();

    std::ostringstream out;

    if (newTarget->IsForced())
        out << "(Forced) ";
        
    std::string futureTravelPurpose = AI_VALUE2(std::string, "manual string", "future travel purpose");
    std::string futureTravelPurposeName = GetTravelPurposeName(futureTravelPurpose);

    std::string futureTravelCondition = AI_VALUE2(std::string, "manual string", "future travel condition");
    bool isGuildMeeting = futureTravelCondition == "should travel named::guild meeting";

    std::string futureTravelDetail = AI_VALUE2(std::string, "manual string", "future travel detail");

    std::string shortName = destination->GetShortName();    

    if (typeid(*destination) == typeid(NullTravelDestination))
    {
        out.clear();
        if (!oldDestination || typeid(*oldDestination) != typeid(NullTravelDestination))
            out << "Nowhere to travel. Idling a bit.";
    }
    else
    {
        if (newTarget->GetStatus() == TravelStatus::TRAVEL_STATUS_WORK)
        {
            out << "Currently";

            if (newTarget->GetPosition() && !newTarget->GetPosition()->getAreaName().empty())
            {
                if (destination->DistanceTo(bot) < 100.0f)
                    out << " in ";
                else
                    out << " near ";

                out << newTarget->GetPosition()->getAreaName();
            }
            else
                out << " traveling";
        }
        else
        {
            if (bot->GetGroup() && !ai->IsGroupLeader() && (ai->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) || ai->HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT) || ai->HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT) || ai->HasStrategy("guard", BotState::BOT_STATE_NON_COMBAT)))
                out << "I want to travel";
            else if (newTarget->IsGroupCopy() && newTarget->GetGroupmember().GetPlayer())
                out << "Taking " << newTarget->GetGroupmember().GetPlayer()->GetName();
            else if (oldDestination && oldDestination == destination)
                out << "Continuing";
            else
                out << "Traveling";

            if (newTarget->GetPosition())
            {
                out << " " << round(newTarget->Distance(bot)) << "y";
                if (!newTarget->GetPosition()->getAreaName().empty())
                    out << " to " << newTarget->GetPosition()->getAreaName();
            }
        }

        if (shortName.find("quest") == 0)
        {
            QuestTravelDestination* QuestDestination = (QuestTravelDestination*)destination;
            out << " for " << QuestDestination->QuestTravelDestination::GetTitle();
            out << " to " << QuestDestination->GetTitle();
        }
        else if (shortName == "rpg")
        {
            out << " to " << destination->GetTitle();

            if (futureTravelPurpose == "city")
                out << " to hang around in the city";
            else if (futureTravelPurpose == "tabard")
                out << " to buy a tabard";
            else if (futureTravelPurpose == "petition")
                out << " to hand in a petition";
            else
                out << " to roleplay";
        }
        else
        {
            out << " to " << destination->GetTitle();
        }
    }

    if (newTarget->GetRetryCount(false))
        out << " (retry " << newTarget->GetRetryCount(false) << "/5)";
    if (out.str().empty())
        return;

    if (!isGuildMeeting)
        ai->TellPlayerNoFacing(requester, out, PlayerbotSecurityLevel::PLAYERBOT_SECURITY_TALK, false);

    if (!futureTravelDetail.empty())
        ai->TellDebug(requester, "Farming item: " + futureTravelDetail + " from " + destination->GetTitle(), "debug travel");

    std::string message = out.str().c_str();

    if (sPlayerbotAIConfig.hasLog("travel_map.csv"))
    {
        WorldPosition botPos(bot);
        WorldPosition destPos = *newTarget->GetPosition();

        std::ostringstream out;
        out << sPlayerbotAIConfig.GetTimestampStr() << "+00,";
        out << bot->GetName() << ",";
        out << std::fixed << std::setprecision(2);

        out << std::to_string(bot->getRace()) << ",";
        out << std::to_string(bot->getClass()) << ",";
        float subLevel = ai->GetLevelFloat();

        out << subLevel << ",";

        if (!destPos)
            destPos = botPos;

        botPos.printWKT({ botPos,destPos }, out, 1);

        if (typeid(*destination) == typeid(NullTravelDestination))
            out << "0,";
        else
            out << round(newTarget->GetDestination()->DistanceTo(botPos)) << ",";

        out << "new," << "\"" << destination->GetTitle() << "\",\"" << message << "\"";

        out << "," << futureTravelPurposeName;

        sPlayerbotAIConfig.logRaw("travel_map.csv", out.str());
    }
}

inline std::string PrintPartion(uint32 sqPartition)
{
    uint32 prevPartition = 0;
    for (auto& partition : travelPartitions)
    {
        if (sqrt(sqPartition) == partition)
            return std::to_string(prevPartition) + "-" + std::to_string(partition);

        prevPartition = partition;
    }

    return "> " + std::to_string(prevPartition);
}

//Sets the target to the best destination.
bool ChooseTravelTargetAction::SetBestTarget(Player* requester, TravelTarget* target, PartitionedTravelList& partitionedList, bool onlyActive, bool* outdated)
{
    TravelPoint picked = PickBestTarget(bot, requester, ai, target->IsForced(), PlayerTravelInfo(bot), partitionedList, outdated);

    if (!std::get<0>(picked))
        return false;

    target->SetTarget(std::get<0>(picked), std::get<1>(picked));

    ai->TellDebug(requester, "Point at " + std::to_string(uint32(target->Distance(bot))) + "y selected.", "debug travel");

    return true;
}

// Class quests are worth a long trip, but not a deadly one.
static bool IsForOwnClass(TravelDestination* destination)
{
    QuestTravelDestination* questDestination = dynamic_cast<QuestTravelDestination*>(destination);
    Quest const* quest = questDestination ? sObjectMgr.GetQuestTemplate(questDestination->GetQuestId()) : nullptr;
    const uint32 classes = quest ? quest->GetRequiredClasses() : 0;
    return classes && !(classes & (classes - 1));
}

// On its own a bot looks for work where the creatures are its level or lower (the user's wish, 2026-12-24: they die too often).
// Not for a vendor or trainer it can't do without, nor for its own class quests; a finished quest may be handed in two levels up.
// Nor does it pass the time with somebody who stands among such creatures: 16 bots of 15 to 25 died on the way to a dwarf in the caves
// before Uldaman, Lahmuse nine times in a night (2026-12-31). A flight master or a city that it needs is an errand with a name.
bool ChooseTravelTargetAction::IsAreaTooHigh(Player* bot, TravelDestination* destination, const WorldPosition& position)
{
    if (bot->GetGroup() || IsForOwnClass(destination))
        return false;

    AiObjectContext* context = bot->GetPlayerbotAI()->GetAiObjectContext();
    const std::string errand = AI_VALUE2(std::string, "manual string", "future travel purpose");
    const bool visit = destination->GetPurpose() == TravelDestinationPurpose::GenericRpg && (errand.empty() || Qualified::isValidNumberString(errand));

    const bool quest = dynamic_cast<QuestTravelDestination*>(destination);
    if (!quest && !visit && !dynamic_cast<GrindTravelDestination*>(destination) && !dynamic_cast<GatherTravelDestination*>(destination))
        return false;

    const uint32 above = visit || destination->GetPurpose() == TravelDestinationPurpose::QuestTaker ? MAX_LEVELS_ABOVE_ALONE : 0;
    return TripDanger::HostileLevel(position.getMapId(), position.getX(), position.getY(), position.getZ(), bot->GetTeam() == ALLIANCE) > bot->GetLevel() + above;
}

TravelPoint ChooseTravelTargetAction::PickBestTarget(Player* bot, Player* requester, PlayerbotAI* botAi, bool forced, const PlayerTravelInfo& info, PartitionedTravelList& partitionedList, bool* outdated)
{
    bool distanceCheck = true;
    std::unordered_map<TravelDestination*, bool> isActive;

    TravelPoint skipped; //The nearest point that was skipped for something farther, and how far that may be.
    uint32 skipLimit = 0;

    // Riho (24) took a boat and walked through Stranglethorn to a quest in Westfall, and died there four times in a night
    // (2026-12-24). The way there is looked at too, for a few destinations; a bot that is in danger already, or on the other
    // side's land without a hearthstone, takes the safest, or it would never get home. With one it stays until the stone is ready:
    // taking the safest led Riho from Westfall to Grom'gol through the same jungle, and back.
    const WorldPosition here(bot);
    const bool weighWay = !forced && bot->IsAlive() && !bot->GetGroup();
    const bool amongEnemies = here.HasFaction(bot->GetTeam() == ALLIANCE ? HORDE : ALLIANCE) && !here.HasFaction(bot->GetTeam()) && !bot->HasItemCount(6948, 1);
    const bool inDanger = weighWay && (amongEnemies || TripDanger::Factor(TripDanger::HostileLevel(here.getMapId(), here.getX(), here.getY(), here.getZ(), bot->GetTeam() == ALLIANCE), bot->GetLevel()) > 1.0f);
    TravelPoint safest;
    float safestDanger = FLT_MAX;
    uint32 waysLeft = 6;
    std::vector<std::pair<WorldPosition*, float>> waysSeen; // One quest can have more creatures in one place than there are ways left.

    for (auto& [partition, travelPointList] : partitionedList)
    {
        if (skipLimit && partition > skipLimit)
            break;

        botAi->TellDebug(requester, "Found " + std::to_string(travelPointList.size()) + " points at range " + PrintPartion(partition), "debug travel");

        for (auto& [destination, position, distance] : travelPointList)
        {
            if (!forced && isActive.find(destination) != isActive.end() && !isActive[destination])
                continue;

            if (distanceCheck) //Check if we have moved significantly after getting the destinations.
            {
                WorldPosition center(requester ? requester : bot);
                if (position->distance(center) > distance * 2 && position->distance(center) > 100)
                {
                    botAi->TellDebug(requester, "We had some destinations but we moved too far since. Trying to get a new list.", "debug travel");
                    if (outdated)
                        *outdated = true;
                    return {};
                }

                distanceCheck = false;
            }

            if (forced || (isActive[destination] = !botAi->deadlyGoals.Avoids(destination, bot->GetLevel()) && destination->IsActive(bot, info)))
            {
                if (!forced && (botAi->deadlyGoals.AvoidsPlace(destination, *position, bot->GetLevel()) || botAi->deadlyGoals.AvoidsWay(destination, here, *position, bot->GetLevel())))
                    continue;

                if (!forced && IsAreaTooHigh(bot, destination, *position))
                {
                    botAi->TellDebug(requester, "Creatures there are too high: " + destination->GetTitle(), "debug travel");
                    continue;
                }

                if (weighWay && position->distance(here) > 300.0f)
                {
                    auto seen = std::find_if(waysSeen.begin(), waysSeen.end(), [&, to = position](auto const& way) { return way.first->distance(*to) < 500.0f; });
                    if (seen == waysSeen.end() && !waysLeft)
                        return std::get<0>(skipped) || !inDanger ? skipped : safest;

                    const float danger = seen != waysSeen.end() ? seen->second : TripDanger::ExtraYardsToGo(bot, *position);
                    if (danger > TripDanger::TOO_MUCH)
                    {
                        if (seen == waysSeen.end())
                        {
                            --waysLeft;
                            waysSeen.push_back({ position, danger });
                        }
                        isActive[destination] = false;
                        if (danger < safestDanger)
                        {
                            safest = { destination, position, distance };
                            safestDanger = danger;
                        }
                        botAi->TellDebug(requester, "Too dangerous on the way: " + destination->GetTitle(), "debug travel");
                        continue;
                    }
                }

                if (partition != std::prev(partitionedList.end())->first && !urand(0, 10)) //10% chance to skip to a longer partition.
                {
                    botAi->TellDebug(requester, "Skipping range " + PrintPartion(partition), "debug travel");
                    if (!skipLimit)
                    {
                        skipped = { destination, position, distance };
                        skipLimit = std::max(1000u, partition * 3);
                    }
                    break;
                }

#ifdef MANGOSBOT_TWO
                if (GuidPosition* guidP = static_cast<GuidPosition*>(position))
                {
                    if (!bot->InSamePhase(guidP->GetPhaseMask()))
                    {
                        botAi->TellDebug(requester, "Not same phase: " + destination->GetTitle() + " " + std::to_string(round(destination->DistanceTo(bot))) + "y", "debug travel");
                        continue;
                    }
                }
#endif

                return { destination, position, distance };
            }
            else
            {
                botAi->TellDebug(requester, "Not active: " + destination->GetTitle() + " " + std::to_string((uint32)round(destination->DistanceTo(bot))) + "y", "debug travel");
            }

        }
    }

    return std::get<0>(skipped) || !inDanger ? skipped : safest;
}

std::vector<std::string> split(const std::string& s, char delim);
char* strstri(const char* haystack, const char* needle);

//Find a destination based on (part of) it's name. Includes zones, ncps and mobs. Picks the closest one that matches.
DestinationList ChooseTravelTargetAction::FindDestination(PlayerTravelInfo info, std::string name, bool zones, bool npcs, bool quests, bool mobs, bool bosses, bool gather)
{
    DestinationList dests;

    //Quests
    if (quests)
    {
        for (auto& d : sTravelMgr.GetDestinations(info, (uint32)TravelDestinationPurpose::QuestGiver, {}, false, 1000000.0f))
        {
            if (strstri(d->GetTitle().c_str(), name.c_str()))
                dests.push_back(d);
        }
    }

    //Zones
    if (zones)
    {
        for (auto& d : sTravelMgr.GetDestinations(info, (uint32)TravelDestinationPurpose::Explore, {}, false, 1000000.0f))
        {
            if (strstri(d->GetTitle().c_str(), name.c_str()))
                dests.push_back(d);
        }
    }

    //Npcs
    if (npcs)
    {
        for (auto& d : sTravelMgr.GetDestinations(info, (uint32)TravelDestinationPurpose::GenericRpg, {}, false, 1000000.0f))
        {
            if (strstri(d->GetTitle().c_str(), name.c_str()))
                dests.push_back(d);
        }
    }

    //Mobs
    if (mobs)
    {
        for (auto& d : sTravelMgr.GetDestinations(info, (uint32)TravelDestinationPurpose::Grind, {}, false, 1000000.0f))
        {
            if (strstri(d->GetTitle().c_str(), name.c_str()))
                dests.push_back(d);
        }
    }

    //Bosses
    if (bosses)
    {
        for (auto& d : sTravelMgr.GetDestinations(info, (uint32)TravelDestinationPurpose::Boss, {}, false, 1000000.0f))
        {
            if (strstri(d->GetTitle().c_str(), name.c_str()))
                dests.push_back(d);
        }
    }

    //Gather
    if (gather)
    {
        for (auto& d : sTravelMgr.GetDestinations(info, (uint32)TravelDestinationPurpose::GatherSkinning, {}, false, 1000000.0f))
        {
            if (strstri(d->GetTitle().c_str(), name.c_str()))
                dests.push_back(d);
        }

        for (auto& d : sTravelMgr.GetDestinations(info, (uint32)TravelDestinationPurpose::GatherMining, {}, false, 1000000.0f))
        {
            if (strstri(d->GetTitle().c_str(), name.c_str()))
                dests.push_back(d);
        }

        for (auto& d : sTravelMgr.GetDestinations(info, (uint32)TravelDestinationPurpose::GatherHerbalism, {}, false, 1000000.0f))
        {
            if (strstri(d->GetTitle().c_str(), name.c_str()))
                dests.push_back(d);
        }
    }

    if (dests.empty())
        return {};

    return dests;
};

bool ChooseGroupTravelTargetAction::Execute(Event& event)
{
    std::vector<ObjectGuid> groupPlayers;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        if (ref->getSource() != bot)
        {
            groupPlayers.push_back(ref->getSource()->GetObjectGuid());
        }
    }

    std::shuffle(groupPlayers.begin(), groupPlayers.end(), *GetRandomGenerator());

    PlayerTravelInfo info(bot);

    std::vector<TravelTarget*> groupTargets;

    PartitionedTravelList travelList;

    std::unordered_map<TravelDestination*, std::vector<std::string>> conditions;
    std::unordered_map<TravelDestination*, Player*> playerDesitnations;

    Player* requester = event.getOwner() ? event.getOwner() : GetMaster();

    //Find targets of the group.
    for (auto& member : groupPlayers)
    {
        Player* player = sObjectMgr.GetPlayer(member);

        if (!player)
            continue;

        if (!ai->IsSafe(player))
            continue;

        if (!player->GetPlayerbotAI())
            continue;

        if (!player->GetPlayerbotAI()->GetAiObjectContext())
            continue;

        TravelTarget* groupTarget = PAI_VALUE(TravelTarget*, "travel target");

        if (groupTarget->IsGroupCopy())
            continue;

        if (!groupTarget->IsActive())
            continue;

        if (groupTarget->IsForced())
            continue;

        if (!groupTarget->GetDestination()->IsActive(player, PlayerTravelInfo(player)) || !groupTarget->IsConditionsActive())
        {
            player->GetPlayerbotAI()->TellDebug(requester,"Target is cooling down because a group member found it to be inactive.", "debug travel");
            groupTarget->SetStatus(TravelStatus::TRAVEL_STATUS_COOLDOWN);
            continue;
        }

        groupTargets.push_back(groupTarget);        
        playerDesitnations[groupTarget->GetDestination()] = player;
        conditions[groupTarget->GetDestination()] = groupTarget->GetConditions();
    }

    std::sort(groupTargets.begin(), groupTargets.end(), [](TravelTarget* i, TravelTarget* j) {return i->GetRelevance() > j->GetRelevance(); });

    ai->TellDebug(requester, std::to_string(groupTargets.size()) + " group targets found.", "debug travel");

    for (auto& groupTarget : groupTargets)
    {
        travelList[0].push_back(TravelPoint(groupTarget->GetDestination(), groupTarget->GetPosition(), groupTarget->GetPosition()->distance(bot)));

        ai->TellDebug(requester, playerDesitnations[groupTarget->GetDestination()]->GetName() + std::string(": ") + groupTarget->GetDestination()->GetShortName() + std::string(" (") + std::to_string(groupTarget->GetRelevance()) + std::string(")"), "debug travel");
    }

    if (travelList[0].empty())
        return false;

    TravelTarget* oldTarget = AI_VALUE(TravelTarget*, "travel target");

    TravelTarget newTarget = TravelTarget(ai);

    if (!SetBestTarget(requester, &newTarget, travelList))
        return false;
    
    newTarget.SetGroupCopy(playerDesitnations[newTarget.GetDestination()]);

    setNewTarget(requester, &newTarget, oldTarget);

    oldTarget->SetConditions(conditions[newTarget.GetDestination()]);

    return true;
}

bool ChooseGroupTravelTargetAction::isUseful()
{
    if (bot->InBattleGround())
        return false;

    if (!bot->GetGroup())
        return false;

    if (!ChooseTravelTargetAction::isUseful())
        return false;

    if (AI_VALUE(TravelTarget*, "travel target")->GetStatus() == TravelStatus::TRAVEL_STATUS_PREPARE)
        return false;

    if (urand(0, 100) < 50)
        return false;

    return true;
}

bool RefreshTravelTargetAction::Execute(Event& event)
{
    TravelTarget* target = AI_VALUE(TravelTarget*, "travel target");

    TravelDestination* oldDestination = target->GetDestination();

    Player* requester = event.getOwner() ? event.getOwner() : GetMaster();

    if (target->IsMaxRetry(false))
    {
        ai->TellDebug(requester, "Old destination was tried too many times.", "debug travel");
        return false;
    }

    if (!oldDestination) //Does this target have a destination?
        return false;

    if (!target->IsDestinationActive()) //Is the destination still valid?
    {
        ai->TellDebug(requester, "Old destination was no longer valid.", "debug travel");
        return false;
    }

    PlayerTravelInfo info(bot);
    
    WorldPosition* newPosition;

    for (uint8 i = 0; i < 5; i++)
    {
        std::list<uint8> chancesToGoFar = { 10,20,90 }; //Closest map, grid, cell.
        newPosition = oldDestination->GetNextPoint(*target->GetPosition(), chancesToGoFar);
        if (newPosition && sTravelMgr.IsLocationLevelValid(*newPosition, info))
            break;        
    }

    if (!newPosition)
    {
        ai->TellDebug(requester, "No new locations found for old destination.", "debug travel");
        return false;
    }

    SET_AI_VALUE2(bool, "manual bool", "is travel refresh", true);
    bool conditionsStillActive = AI_VALUE(TravelTarget*, "travel target")->IsConditionsActive(true);
    RESET_AI_VALUE2(bool, "manual bool", "is travel refresh");

    if (!conditionsStillActive)
        return false;

    target->SetTarget(oldDestination, newPosition);

    target->SetStatus(TravelStatus::TRAVEL_STATUS_READY);
    target->IncRetry(false);

    RESET_AI_VALUE(bool, "travel target active");    
    context->ClearValues("no active travel destinations");
    SET_AI_VALUE2(std::string, "manual string", "future travel detail", std::string());

    ai->TellDebug(requester, "Refreshed travel target", "debug travel");
    ReportTravelTarget(bot, requester, target, target);

    return false;
}

bool RefreshTravelTargetAction::isUseful()
{
    if (bot->InBattleGround())
        return false;

    if (!ChooseTravelTargetAction::isUseful())
        return false;

    if (AI_VALUE(TravelTarget*, "travel target")->GetStatus() == TravelStatus::TRAVEL_STATUS_PREPARE)
        return false;

    if (!WorldPosition(bot).isOverworld())
        return false;

    if (urand(1, 100) <= 10)
        return false;

    // One round of gathering, then back to the quests
    const uint32 gathering = (uint32)TravelDestinationPurpose::GatherMining | (uint32)TravelDestinationPurpose::GatherSkinning |
        (uint32)TravelDestinationPurpose::GatherHerbalism | (uint32)TravelDestinationPurpose::GatherFishing;
    if (((uint32)AI_VALUE(TravelTarget*, "travel target")->GetDestination()->GetPurpose() & gathering) && NeedQuestObjectiveValue::HasQuestWork(ai))
        return false;

    TravelDestination* destination = AI_VALUE(TravelTarget*, "travel target")->GetDestination();
    if (ai->deadlyGoals.Avoids(destination, bot->GetLevel()) || !destination->IsActive(bot, PlayerTravelInfo(bot)))
        return false;

    return true;
}

bool ResetTargetAction::Execute(Event& event)
{
    TravelTarget* oldTarget = AI_VALUE(TravelTarget*, "travel target");

    context->ClearValues("no active travel destinations");

    TravelTarget newTarget = TravelTarget(ai);
    Player* requester = event.getOwner() ? event.getOwner() : GetMaster();
    setNewTarget(requester, &newTarget, oldTarget);

    oldTarget->SetStatus(TravelStatus::TRAVEL_STATUS_COOLDOWN);
    oldTarget->SetExpireIn(60000); //1 minute;

    ai->TellDebug(requester, "Cleared travel target fetches", "debug travel");

    return true;
}

bool ResetTargetAction::isUseful()
{
    if (bot->InBattleGround())
        return false;

    if (!ChooseTravelTargetAction::isUseful())
        return false;

    if (AI_VALUE(TravelTarget*, "travel target")->GetStatus() == TravelStatus::TRAVEL_STATUS_PREPARE)
        return false;

    return true;
}

bool RequestTravelTargetAction::Execute(Event& event)
{
    TravelDestinationPurpose actionPurpose = TravelDestinationPurpose(stoi(getQualifier()));

    WorldPosition center = event.getOwner() ? event.getOwner() : (GetMaster() ? GetMaster() : bot);

    ai->TellDebug(ai->GetMaster(), "Getting new destination ranges for " + TravelDestinationPurposeName.at(actionPurpose), "debug travel");

    *AI_VALUE(FutureDestinations*, "future travel destinations") = std::async(std::launch::async, [partitions = travelPartitions, travelInfo = PlayerTravelInfo(bot), center, purpose = actionPurpose]() { return sTravelMgr.GetPartitions(center, partitions, travelInfo, (uint32)purpose); });

    AI_VALUE(TravelTarget*, "travel target")->SetStatus(TravelStatus::TRAVEL_STATUS_PREPARE);
    SET_AI_VALUE2(std::string, "manual string", "future travel purpose", getQualifier());
    SET_AI_VALUE2(std::string, "manual string", "future travel condition", event.getSource());
    SET_AI_VALUE2(int, "manual int", "future travel relevance", relevance * 100);

    return true;
}

bool RequestTravelTargetAction::isUseful() {
    if (bot->InBattleGround())
        return false;

    if (!ai->AllowActivity(TRAVEL_ACTIVITY))
        return false;

    if (AI_VALUE(TravelTarget*, "travel target")->GetStatus() == TravelStatus::TRAVEL_STATUS_PREPARE)
        return false;

    //Ask the target itself: "travel target active" is cached and can still say no after a new target was set.
    if (AI_VALUE(TravelTarget*, "travel target")->IsActive())
        return false;

    if (AI_VALUE2(bool, "no active travel destinations", (getQualifier().empty() ? "quest" : getQualifier())))
        return false;

    if (!AI_VALUE(bool, "can move around"))
        return false;

    // Worn-out gear first: bots with a broken weapon went for ammunition, reagents or the bank, which rank above the repair
    // (2026-12-24). Not when there is no repairer to go to, or nothing to pay one with.
    if (!bot->GetGroup() && AI_VALUE(bool, "should repair"))
    {
        const bool sellFirst = AI_VALUE(bool, "too poor to repair");
        const std::string mending = std::to_string(uint32(sellFirst ? TravelDestinationPurpose::Vendor : TravelDestinationPurpose::Repair));
        if (getQualifier() != mending && AI_VALUE(bool, sellFirst ? "can sell" : "can repair") && !AI_VALUE2(bool, "no active travel destinations", mending))
        {
            ai->TellDebug(ai->GetMaster(), "Skipped " + GetTravelPurposeName(qualifier) + " (the gear needs repair)", "debug travel");
            return false;
        }
    }

    if (!isAllowed())
    {
        ai->TellDebug(ai->GetMaster(), "Skipped " + GetTravelPurposeName(qualifier) + " because of skip chance", "debug travel");
        return false;
    }

    if (Qualified::isValidNumberString(getQualifier()))
    {
        TravelDestinationPurpose purposeHint = TravelDestinationPurpose(stoi(getQualifier()));

        if (purposeHint == TravelDestinationPurpose::Repair || purposeHint == TravelDestinationPurpose::Vendor ||
            purposeHint == TravelDestinationPurpose::AH || purposeHint == TravelDestinationPurpose::Mail)
        {
            bool urgent = (purposeHint == TravelDestinationPurpose::Repair && AI_VALUE(bool, "should repair")) ||
                ((purposeHint == TravelDestinationPurpose::Vendor || purposeHint == TravelDestinationPurpose::AH) && AI_VALUE(uint8, "bag space") > 90);

            // Potions alone aren't worth a long way, but for a bot that has none left to heal itself: without any, bots died twice
            // as often (1.56 against 0.71 an hour, 2026-12-24). 4000 yards reach a capital from the zones around it.
            const bool outOfPotions = purposeHint == TravelDestinationPurpose::AH && AI_VALUE(bool, "should buy potions");
            const float budget = outOfPotions ? std::max(sPlayerbotAIConfig.choreTravelBudget, sPlayerbotAIConfig.potionTravelBudget) : sPlayerbotAIConfig.choreTravelBudget;
            const bool onlyPotions = purposeHint == TravelDestinationPurpose::AH && !(AI_VALUE(bool, "should ah sell") && AI_VALUE(bool, "can ah sell"));

            if (!urgent && (onlyPotions || NeedQuestObjectiveValue::HasIncompleteObjective(ai)) &&
                sTravelMgr.GetDestinations(PlayerTravelInfo(bot), (uint32)purposeHint, {}, true, budget).empty())
            {
                ai->TellDebug(ai->GetMaster(), "Skipped " + GetTravelPurposeName(qualifier) + " (nearest destination is beyond the chore travel budget)", "debug travel");
                return false;
            }
        }
    }

    return true;
}

bool RequestTravelTargetAction::isAllowed() const
{
    TravelDestinationPurpose actionPurpose = TravelDestinationPurpose(stoi(getQualifier()));

    switch (actionPurpose)
    {
    case TravelDestinationPurpose::Repair:
        if (AI_VALUE(bool, "should repair")) // Never off to something else with broken gear
            return true;
        [[fallthrough]];
    case TravelDestinationPurpose::Vendor:
    case TravelDestinationPurpose::AH:
        return urand(1, 100) < 90;
    case TravelDestinationPurpose::Mail:
        if (!AI_VALUE(bool, "should get money") && !AI_VALUE(bool, "potions in mail"))
            return urand(1, 100) < 30;
        else
            return true;
    case TravelDestinationPurpose::GatherSkinning:
    case TravelDestinationPurpose::GatherMining:
    case TravelDestinationPurpose::GatherHerbalism:
    case TravelDestinationPurpose::GatherFishing:
        // Quests come after gathering in line. With several skills to raise, a bot hardly ever got to them.
        if (NeedQuestObjectiveValue::HasQuestWork(ai))
            return urand(1, 100) <= 5;
        if (bot->GetGroup())
            return urand(1, 100) < 50;
        else
            return urand(1, 100) < 90;
    case TravelDestinationPurpose::Boss:
        return urand(1, 100) < 50;
    case TravelDestinationPurpose::Explore:
        return urand(1, 100) < 10;
    case TravelDestinationPurpose::GenericRpg:
        return urand(1, 100) < 50;
    case TravelDestinationPurpose::Grind:
        return true;
    default:
        return true;
    }
}

bool RequestNamedTravelTargetAction::Execute(Event& event)
{
    std::string travelName = getQualifier();

    WorldPosition center = event.getOwner() ? event.getOwner() : (GetMaster() ? GetMaster() : bot);

    ai->TellDebug(ai->GetMaster(), "Getting new destination ranges for travel " + getQualifier(), "debug travel");

    if (travelName == "pvp")
    {
        std::string WorldPvpLocation;

        //Number between 0 and 100 synced for all bots that shifts 1 every 10 minutes.
        uint32 pvpLocationNumber = ai->GetFixedBotNumber(BotTypeNumber::WORLD_PVP_LOCATION, 100, 0.1f, true);

        if (pvpLocationNumber < 20) //First 200 minutes
            WorldPvpLocation = "Tarren Mill";
        else if (pvpLocationNumber >= 20 && pvpLocationNumber < 40) //Second 200 minutes
            WorldPvpLocation = "The Barrens";
        else if (pvpLocationNumber >= 40 && pvpLocationNumber < 60) //Third 200 minutes
            WorldPvpLocation = "Silithus";
        else if (pvpLocationNumber >= 60 && pvpLocationNumber < 80) //Fourth 200 minutes
            WorldPvpLocation = "Eastern Plaguelands";
        else                                                        //Last 200 minutes
            WorldPvpLocation = "Strangletorn Vale";

        *AI_VALUE(FutureDestinations*, "future travel destinations") = std::async(std::launch::async, [travelInfo = PlayerTravelInfo(bot), center, WorldPvpLocation]()
            {
                PartitionedTravelList list;
                for (auto& destination : ChooseTravelTargetAction::FindDestination(travelInfo, WorldPvpLocation, true, false, false, false, false, false))
                {
                    std::list<uint8> chancesToGoFar = { 10,50,90 }; //Closest map, grid, cell.
                    WorldPosition* point = destination->GetNextPoint(center, chancesToGoFar);

                    if (!point)
                        continue;

                    list[0].push_back(TravelPoint(destination, point, point->distance(center)));
                }

                return list;
            }
        );
    }
    else if (travelName == "guild meeting")
    {
        // Parse guild MOTD for the meeting time.
        // Meeting: <location> <start time> <end time>
        std::string meetingLocation;
        if (bot->GetGuildId())
        {
            Guild* guild = sGuildMgr.GetGuildById(bot->GetGuildId());
            if (guild)
            {
                std::string motd = guild->GetMOTD();
                auto pos = motd.find("Meeting:");
                if (pos != std::string::npos)
                {
                    std::string body = motd.substr(pos + 8);
                    body.erase(body.begin(), std::find_if(body.begin(), body.end(), [](unsigned char ch) { return !std::isspace(ch); }));
                    std::vector<std::string> tokens;
                    { std::istringstream iss(body); std::string t; while (iss >> t) tokens.push_back(t); }
                    if (tokens.size() >= 3)
                    {
                        tokens.pop_back(); // end time
                        tokens.pop_back(); // start time
                        std::ostringstream loc;
                        for (size_t i = 0; i < tokens.size(); ++i) { if (i) loc << " "; loc << tokens[i]; }
                        meetingLocation = loc.str();
                    }
                }
            }
        }

        if (meetingLocation.empty())
        {
            ai->TellDebug(ai->GetMaster(), "No meeting location found in guild MOTD", "debug travel");
            return false;
        }

        *AI_VALUE(FutureDestinations*, "future travel destinations") = std::async(std::launch::async, [travelInfo = PlayerTravelInfo(bot), center, meetingLocation]()
            {
                PartitionedTravelList list;
                for (auto& destination : ChooseTravelTargetAction::FindDestination(travelInfo, meetingLocation, true, false, false, false, false, false))
                {
                    std::list<uint8> chancesToGoFar = { 10,50,90 };
                    WorldPosition* point = destination->GetNextPoint(center, chancesToGoFar);

                    if (!point)
                        continue;

                    list[0].push_back(TravelPoint(destination, point, point->distance(center)));
                }

                return list;
            }
        );
    }
    else if (travelName == "guild order")
    {
        GuildOrder order = AI_VALUE(GuildOrder, "guild order");

        if (!order.IsTravelOrder())
        {
            ai->TellDebug(ai->GetMaster(), "No valid guild travel order found", "debug travel");
            return false;
        }

        std::string orderTarget = order.target;

        ai->TellDebug(ai->GetMaster(), "Guild order: " + order.GetTypeName() + " " + orderTarget, "debug travel");

        if (order.type == GuildOrderType::QuestReward)
        {
            uint32 questId = order.questId;
            if (!questId)
            {
                ai->TellDebug(ai->GetMaster(), "QuestReward order has no questId", "debug travel");
                return false;
            }

            QuestStatus questStatus = bot->GetQuestStatus(questId);
            bool questComplete = false;
            bool questInProgress = false;

            if (questStatus == QUEST_STATUS_COMPLETE)
                questComplete = true;
            else if (questStatus == QUEST_STATUS_INCOMPLETE)
                questInProgress = true;

            if (!questComplete && questStatus == QUEST_STATUS_INCOMPLETE)
            {
                Quest const* quest = sObjectMgr.GetQuestTemplate(questId);
                if (quest && bot->CanRewardQuest(quest, false))
                    questComplete = true;
            }

            std::vector<int32> objectiveEntries;
            std::vector<int32> questGiverEntries;
            std::vector<int32> questTakerEntries;

            if (questInProgress && !questComplete)
            {
                Quest const* quest = sObjectMgr.GetQuestTemplate(questId);
                if (quest)
                {
                    for (uint32 objective = 0; objective < QUEST_OBJECTIVES_COUNT; objective++)
                    {
                        std::vector<std::string> qualifier = { std::to_string(questId), std::to_string(objective) };
                        if (!AI_VALUE2(bool, "need quest objective", Qualified::MultiQualify(qualifier, ",")))
                            continue;

                        if (quest->ReqCreatureOrGOId[objective])
                            objectiveEntries.push_back(quest->ReqCreatureOrGOId[objective]);

                        if (quest->ReqItemId[objective])
                        {
                            std::list<int32> dropList = GAI_VALUE2(std::list<int32>, "item drop list", quest->ReqItemId[objective]);
                            for (int32 entry : dropList)
                                objectiveEntries.push_back(entry);

                            std::list<int32> vendorList = GAI_VALUE2(std::list<int32>, "item vendor list", quest->ReqItemId[objective]);
                            for (int32 entry : vendorList)
                                objectiveEntries.push_back(entry);
                        }
                    }
                }
            }

            *AI_VALUE(FutureDestinations*, "future travel destinations") = std::async(std::launch::async,
                [partitions = travelPartitions, travelInfo = PlayerTravelInfo(bot), center, questId,
                questComplete, questInProgress, objectiveEntries]()
                {
                    PartitionedTravelList list;

                    Quest const* quest = sObjectMgr.GetQuestTemplate(questId);
                    if (!quest)
                        return list;

                    if (questComplete)
                    {
                        PartitionedTravelList subList = sTravelMgr.GetPartitions(center, partitions, travelInfo,
                            (uint32)TravelDestinationPurpose::QuestTaker, {}, false, 1000000.0f);
                        for (auto& [partition, points] : subList)
                        {
                            for (auto& point : points)
                            {
                                QuestTravelDestination* questDest = dynamic_cast<QuestTravelDestination*>(std::get<TravelDestination*>(point));
                                if (questDest && questDest->GetQuestId() == questId)
                                    list[partition].push_back(point);
                            }
                        }
                    }
                    else if (questInProgress && !objectiveEntries.empty())
                    {
                        uint32 allObjectiveFlags = (uint32)TravelDestinationPurpose::QuestAllObjective;
                        PartitionedTravelList subList = sTravelMgr.GetPartitions(center, partitions, travelInfo,
                            allObjectiveFlags, objectiveEntries, false, 1000000.0f);
                        for (auto& [partition, points] : subList)
                            list[partition].insert(list[partition].end(), points.begin(), points.end());

                        if (list.empty())
                        {
                            subList = sTravelMgr.GetPartitions(center, partitions, travelInfo,
                                (uint32)TravelDestinationPurpose::Grind, objectiveEntries, false, 1000000.0f);
                            for (auto& [partition, points] : subList)
                                list[partition].insert(list[partition].end(), points.begin(), points.end());
                        }
                    }
                    else
                    {
                        PartitionedTravelList subList = sTravelMgr.GetPartitions(center, partitions, travelInfo,
                            (uint32)TravelDestinationPurpose::QuestGiver, {}, false, 1000000.0f);
                        for (auto& [partition, points] : subList)
                        {
                            for (auto& point : points)
                            {
                                QuestTravelDestination* questDest = dynamic_cast<QuestTravelDestination*>(std::get<TravelDestination*>(point));
                                if (questDest && questDest->GetQuestId() == questId)
                                    list[partition].push_back(point);
                            }
                        }
                    }

                    return list;
                }
            );

            SET_AI_VALUE2(std::string, "manual string", "future travel detail", orderTarget);
        }
        else if (order.type == GuildOrderType::Farm || order.type == GuildOrderType::Kill)
        {
            *AI_VALUE(FutureDestinations*, "future travel destinations") = std::async(std::launch::async, [travelInfo = PlayerTravelInfo(bot), center, orderTarget, partitions = travelPartitions]()
                {
                    PartitionedTravelList list;

                    uint32 foundItemId = GuildOrderValue::FindItemByName(orderTarget);

                    if (foundItemId)
                    {
                        std::list<int32> dropEntries = GAI_VALUE2(std::list<int32>, "item drop list", foundItemId);

                        if (!dropEntries.empty())
                        {
                            std::vector<int32> gatherEntries, mobEntries;
                            for (int32 entry : dropEntries)
                            {
                                if (entry < 0)
                                    gatherEntries.push_back(entry);
                                else
                                    mobEntries.push_back(entry);
                            }

                            // Check which gathering skills the bot actually has.
                            bool hasHerbalism = travelInfo.GetCurrentSkill(SKILL_HERBALISM) > 0;
                            bool hasMining = travelInfo.GetCurrentSkill(SKILL_MINING) > 0;
                            bool hasSkinning = travelInfo.GetCurrentSkill(SKILL_SKINNING) > 0;
                            bool hasAnyGathering = hasHerbalism || hasMining || hasSkinning;

                            // Bot has a gathering skill: prioritize gather nodes.
                            if (!gatherEntries.empty() && hasAnyGathering)
                            {
                                // Only query gather purposes the bot can actually use.
                                if (hasHerbalism)
                                {
                                    PartitionedTravelList gatherList = sTravelMgr.GetPartitions(center, partitions, travelInfo, (uint32)TravelDestinationPurpose::GatherHerbalism, gatherEntries, true);
                                    for (auto& [partition, points] : gatherList)
                                        list[partition].insert(list[partition].end(), points.begin(), points.end());
                                }
                                if (hasMining)
                                {
                                    PartitionedTravelList gatherList = sTravelMgr.GetPartitions(center, partitions, travelInfo, (uint32)TravelDestinationPurpose::GatherMining, gatherEntries, true);
                                    for (auto& [partition, points] : gatherList)
                                        list[partition].insert(list[partition].end(), points.begin(), points.end());
                                }
                                if (hasSkinning)
                                {
                                    PartitionedTravelList gatherList = sTravelMgr.GetPartitions(center, partitions, travelInfo, (uint32)TravelDestinationPurpose::GatherSkinning, gatherEntries, true);
                                    for (auto& [partition, points] : gatherList)
                                        list[partition].insert(list[partition].end(), points.begin(), points.end());
                                }
                            }

                            // If entry-based gather lookup failed, try unfiltered gather by purpose
                            // (the travel manager may index nodes by their own entry, not drop-source entry).
                            if (list.empty() && hasAnyGathering && !gatherEntries.empty())
                            {
                                if (hasHerbalism)
                                {
                                    PartitionedTravelList gatherList = sTravelMgr.GetPartitions(center, partitions, travelInfo, (uint32)TravelDestinationPurpose::GatherHerbalism);
                                    for (auto& [partition, points] : gatherList)
                                        list[partition].insert(list[partition].end(), points.begin(), points.end());
                                }
                                if (list.empty() && hasMining)
                                {
                                    PartitionedTravelList gatherList = sTravelMgr.GetPartitions(center, partitions, travelInfo, (uint32)TravelDestinationPurpose::GatherMining);
                                    for (auto& [partition, points] : gatherList)
                                        list[partition].insert(list[partition].end(), points.begin(), points.end());
                                }
                                if (list.empty() && hasSkinning)
                                {
                                    PartitionedTravelList gatherList = sTravelMgr.GetPartitions(center, partitions, travelInfo, (uint32)TravelDestinationPurpose::GatherSkinning);
                                    for (auto& [partition, points] : gatherList)
                                        list[partition].insert(list[partition].end(), points.begin(), points.end());
                                }
                            }

                            // Fall back to mob drops only if no gather nodes were found or bot has no gathering skill.
                            if (list.empty() && !mobEntries.empty() && !hasAnyGathering)
                            {
                                uint32 mobPurpose = (uint32)TravelDestinationPurpose::Grind;

                                list = sTravelMgr.GetPartitions(center, partitions, travelInfo, mobPurpose, mobEntries, false);
                            }
                        }
                    }

                    // Fall back by name: if bot has gathering skills, try gather-only first.
                    if (list.empty())
                    {
                        bool hasHerbalism = travelInfo.GetCurrentSkill(SKILL_HERBALISM) > 0;
                        bool hasMining = travelInfo.GetCurrentSkill(SKILL_MINING) > 0;
                        bool hasSkinning = travelInfo.GetCurrentSkill(SKILL_SKINNING) > 0;
                        bool hasAnyGathering = hasHerbalism || hasMining || hasSkinning;

                        // Try gather nodes by name first if bot can gather.
                        if (hasAnyGathering)
                        {
                            for (auto& destination : ChooseTravelTargetAction::FindDestination(travelInfo, orderTarget, false, false, false, false, false, true))
                            {
                                std::list<uint8> chancesToGoFar = { 10,50,90 };
                                WorldPosition* point = destination->GetNextPoint(center, chancesToGoFar);
                                if (!point) continue;
                                list[0].push_back(TravelPoint(destination, point, point->distance(center)));
                            }
                        }

                        // If still empty, fall back to mobs, bosses and gather nodes.
                        if (list.empty())
                        {
                            bool includeMobs = !hasAnyGathering;
                            for (auto& destination : ChooseTravelTargetAction::FindDestination(travelInfo, orderTarget, false, includeMobs, false, includeMobs, includeMobs, true))
                            {
                                std::list<uint8> chancesToGoFar = { 10,50,90 };
                                WorldPosition* point = destination->GetNextPoint(center, chancesToGoFar);
                                if (!point) continue;
                                list[0].push_back(TravelPoint(destination, point, point->distance(center)));
                            }
                        }
                    }

                    return list;
                }
            );
        }
        else if (order.type == GuildOrderType::Explore)
        {
            *AI_VALUE(FutureDestinations*, "future travel destinations") = std::async(std::launch::async, [travelInfo = PlayerTravelInfo(bot), center, orderTarget]()
                {
                    PartitionedTravelList list;
                    for (auto& destination : ChooseTravelTargetAction::FindDestination(travelInfo, orderTarget, true, false, false, false, false, false))
                    {
                        std::list<uint8> chancesToGoFar = { 10,50,90 };
                        WorldPosition* point = destination->GetNextPoint(center, chancesToGoFar);
                        if (!point) continue;
                        list[0].push_back(TravelPoint(destination, point, point->distance(center)));
                    }

                    return list;
                }
            );
        }
        else if (order.type == GuildOrderType::AuctionHouse)
        {
            *AI_VALUE(FutureDestinations*, "future travel destinations") = std::async(std::launch::async, [partitions = travelPartitions, travelInfo = PlayerTravelInfo(bot), center]()
                {
                    PartitionedTravelList list = sTravelMgr.GetPartitions(center, partitions, travelInfo, (uint32)TravelDestinationPurpose::GenericRpg);

                    for (auto& [partition, travelPoints] : list)
                    {
                        travelPoints.erase(std::remove_if(travelPoints.begin(), travelPoints.end(), [](TravelPoint point)
                            {
                                EntryTravelDestination* dest = (EntryTravelDestination*)std::get<TravelDestination*>(point);
                                if (!dest->GetCreatureInfo())
                                    return true;

                                if (dest->GetCreatureInfo()->NpcFlags & UNIT_NPC_FLAG_AUCTIONEER)
                                    return false;

                                return true;
                            }), travelPoints.end());
                    }
                    return list;
                });
        }
        else
        {
            return false;
        }

        SET_AI_VALUE2(std::string, "manual string", "future travel detail", orderTarget);
    }
    else if (travelName.find("trainer") == 0)
    {
        TrainerType type = TRAINER_TYPE_CLASS;

        if (travelName == "trainer mount")
            type = TRAINER_TYPE_MOUNTS;
        if (travelName == "trainer trade")
            type = TRAINER_TYPE_TRADESKILLS;
        if (travelName == "trainer pet")
            type = TRAINER_TYPE_PETS;

        std::vector<int32> trainerEntries = travelName == "trainer ranged" ? AI_VALUE(std::vector<int32>, "ranged trainers") :
            AI_VALUE2(std::vector <int32>, "available trainers", type);

        if (trainerEntries.empty())
        {
            ai->TellDebug(ai->GetMaster(), "No trainer entries found for " + getQualifier(), "debug travel");
            return false;
        }

        *AI_VALUE(FutureDestinations*, "future travel destinations") = std::async(std::launch::async, [entries = trainerEntries, partitions = travelPartitions, travelInfo = PlayerTravelInfo(bot), center]()
            {
                return sTravelMgr.GetPartitions(center, partitions, travelInfo, (uint32)TravelDestinationPurpose::Trainer, entries, false);
            });
    }
    else if (travelName == "mount" || travelName == "ranged vendor" || travelName == "ammo vendor")
    {
        std::vector<int32> mountVendorEntries = travelName == "ammo vendor" ? AI_VALUE(std::vector<int32>, "ammo vendors") :
            travelName == "ranged vendor" ? AI_VALUE(std::vector<int32>, "ranged vendors") :
            AI_VALUE(std::vector <int32>, "available mount vendors");

        if (mountVendorEntries.empty())
        {
            ai->TellDebug(ai->GetMaster(), "No vendor entries found for " + getQualifier(), "debug travel");
            return false;
        }

        *AI_VALUE(FutureDestinations*, "future travel destinations") = std::async(std::launch::async, [entries = mountVendorEntries, partitions = travelPartitions, travelInfo = PlayerTravelInfo(bot), center]()
            {
                return sTravelMgr.GetPartitions(center, partitions, travelInfo, (uint32)TravelDestinationPurpose::Vendor, entries, false);
            });
    }
    else if (travelName == "flight master")
    {
        std::vector<int32> flightMasters = AI_VALUE(std::vector<int32>, "new flight masters");
        if (flightMasters.empty())
            return false;

        // Without the zone level check of GetPartitions: these are close by, and FlightPoints has a limit of its own. A bot of
        // level 12 in the Barrens was kept from the Crossroads (15).
        *AI_VALUE(FutureDestinations*, "future travel destinations") = std::async(std::launch::async, [entries = flightMasters, travelInfo = PlayerTravelInfo(bot), center]()
            {
                PartitionedTravelList list;
                std::list<uint8> nearest = { 0 };
                for (TravelDestination* destination : sTravelMgr.GetDestinations(travelInfo, (uint32)TravelDestinationPurpose::GenericRpg, entries, false, 1000.0f))
                    if (WorldPosition* point = destination->GetNextPoint(center, nearest))
                        list[0].push_back(TravelPoint(destination, point, point->distance(center)));

                return list;
            });
    }
    else if (travelName == "trade errand")
    {
        const TradeWork::Plan plan = AI_VALUE(TradeWork::Plan, "trade plan");
        if (plan.entries.empty())
            return false;

        const TravelDestinationPurpose purpose = plan.errand == TradeWork::Errand::Lesson ? TravelDestinationPurpose::Trainer :
            plan.errand == TradeWork::Errand::Vendor ? TravelDestinationPurpose::Vendor : plan.errand == TradeWork::Errand::Forge ? TravelDestinationPurpose::GenericRpg :
            plan.errand == TradeWork::Errand::Mine ? TravelDestinationPurpose::GatherMining :
            plan.errand == TradeWork::Errand::Herb ? TravelDestinationPurpose::GatherHerbalism : TravelDestinationPurpose::Grind;
        const bool gathers = plan.errand == TradeWork::Errand::Mine || plan.errand == TradeWork::Errand::Herb;
        // What Find Minerals shows a player on the minimap: the veins around that are really there.
        static constexpr float MINIMAP = 100.0f;
        std::vector<WorldPosition> veins;
        if (gathers)
            veins = TradeWork::VeinsNear(bot, plan.entries, MINIMAP);

        // None left here to kill for cloth: on to another place.
        const bool huntedOut = plan.errand == TradeWork::Errand::Hunt && !TradeWork::HuntedInSight(bot);

        *AI_VALUE(FutureDestinations*, "future travel destinations") = std::async(std::launch::async, [entries = plan.entries, partitions = travelPartitions, travelInfo = PlayerTravelInfo(bot), center, purpose, veins, gathers, huntedOut]()
            {
                if (!gathers && !huntedOut)
                    return sTravelMgr.GetPartitions(center, partitions, travelInfo, (uint32)purpose, entries, false);

                // A vein grows now here and now there: not to a place close by where there is none. Nor where there is nothing left to hunt.
                // GetPartitions gives one spot for each kind, a close one. With that one left out, a smith in Durotar ran 5000 yards
                // for the one other kind of copper vein, past a hundred of its own (2027-01-02). So a few of each, the nearest that remain.
                static constexpr size_t SPOTS = 6;
                const float range = huntedOut ? sPlayerbotAIConfig.sightDistance : MINIMAP;
                std::mt19937 random(std::random_device{}());
                PartitionedTravelList list, near;
                for (TravelDestination* destination : sTravelMgr.GetDestinations(travelInfo, (uint32)purpose, entries, false, 0))
                {
                    std::map<uint32, std::vector<TravelPoint>> spots;
                    for (WorldPosition* spot : destination->GetPoints())
                    {
                        const float distance = spot->distance(center);
                        for (WorldPosition const& vein : veins)
                            if (spot->getMapId() == vein.getMapId() && spot->distance(vein) < 3.0f)
                                near[partitions.front()].emplace_back(destination, spot, distance);
                        auto partition = std::find_if(partitions.begin(), partitions.end(), [distance](uint32 limit) { return distance < limit; });
                        if (distance >= range && partition != partitions.end() && *partition <= 50000)
                            spots[*partition * *partition].emplace_back(destination, spot, distance);
                    }

                    size_t left = SPOTS;
                    for (auto& [partition, points] : spots)
                    {
                        std::shuffle(points.begin(), points.end(), random);
                        for (size_t i = 0; left && i < points.size(); ++i, --left)
                            list[partition].push_back(points[i]);
                    }
                }
                for (auto& [partition, points] : list)
                    std::shuffle(points.begin(), points.end(), random);
                return near.empty() ? list : near;
            });
    }
    else if (travelName == "pet food vendor")
    {
        // Vendors that sell food the hunter's pet eats and still gains happiness from.
        std::set<int32> foodVendorEntrySet;
        Pet* pet = bot->GetPet();
        VendorMap* vendorMap = GAI_VALUE(VendorMap*, "vendor map");
        if (pet && vendorMap)
            for (auto& [itemId, vendorEntry] : *vendorMap)
                if (ItemPrototype const* proto = sObjectMgr.GetItemPrototype(itemId))
                    if (pet->HaveInDiet(proto) && pet->GetCurrentFoodBenefitLevel(proto->ItemLevel) && proto->ItemLevel <= pet->GetLevel() + 5)
                        foodVendorEntrySet.insert(vendorEntry);

        std::vector<int32> foodVendorEntries(foodVendorEntrySet.begin(), foodVendorEntrySet.end());

        if (foodVendorEntries.empty())
        {
            ai->TellDebug(ai->GetMaster(), "No pet food vendor entries found", "debug travel");
            return false;
        }

        *AI_VALUE(FutureDestinations*, "future travel destinations") = std::async(std::launch::async, [entries = foodVendorEntries, partitions = travelPartitions, travelInfo = PlayerTravelInfo(bot), center]()
            {
                return sTravelMgr.GetPartitions(center, partitions, travelInfo, (uint32)TravelDestinationPurpose::Vendor, entries, false);
            });
    }
    else if (travelName == "tame beast")
    {
        // The spawns of beasts this hunter would tame: tameable, at most its level and no more than 7 below
        // (TameableBeastValue). Once one is in sight, the tame actions take over.
        uint32 const level = bot->GetLevel(), lowest = level > 8 ? level - 7 : 1;
        std::vector<int32> beastEntries;
        for (uint32 id = 0; id < sCreatureStorage.GetMaxEntry(); ++id)
            if (CreatureInfo const* info = sCreatureStorage.LookupEntry<CreatureInfo>(id))
                if (info->isTameable() && info->MinLevel <= level && info->MaxLevel >= lowest)
                    beastEntries.push_back(id);

        if (beastEntries.empty())
        {
            ai->TellDebug(ai->GetMaster(), "No tameable beast entries found", "debug travel");
            return false;
        }

        *AI_VALUE(FutureDestinations*, "future travel destinations") = std::async(std::launch::async, [entries = beastEntries, partitions = travelPartitions, travelInfo = PlayerTravelInfo(bot), center]()
            {
                return sTravelMgr.GetPartitions(center, partitions, travelInfo, (uint32)TravelDestinationPurpose::Grind, entries, false);
            });
    }
    else if (travelName == "reagent vendor")
    {
        std::set<int32> reagentVendorEntrySet;
        std::vector<uint32> missingReagents = NeedsProfessionReagentsValue::GetMissingReagents(ai);
        for (uint32 reagentId : missingReagents)
        {
            std::list<int32> vendorEntries = GAI_VALUE2(std::list<int32>, "item vendor list", reagentId);
            for (int32 entry : vendorEntries)
                reagentVendorEntrySet.insert(entry);
        }

        std::vector<int32> reagentVendorEntries(reagentVendorEntrySet.begin(), reagentVendorEntrySet.end());

        if (reagentVendorEntries.empty())
        {
            ai->TellDebug(ai->GetMaster(), "No reagent vendor entries found", "debug travel");
            return false;
        }

        *AI_VALUE(FutureDestinations*, "future travel destinations") = std::async(std::launch::async, [entries = reagentVendorEntries, partitions = travelPartitions, travelInfo = PlayerTravelInfo(bot), center]()
            {
                return sTravelMgr.GetPartitions(center, partitions, travelInfo, (uint32)TravelDestinationPurpose::Vendor, entries, false);
            });
    }
    else
    {
        uint32 useFlags;

        if (travelName == "city")
            useFlags = NPCFlags::UNIT_NPC_FLAG_BANKER | NPCFlags::UNIT_NPC_FLAG_BATTLEMASTER | NPCFlags::UNIT_NPC_FLAG_AUCTIONEER;
        else if (travelName == "tabard")
            useFlags = NPCFlags::UNIT_NPC_FLAG_TABARDDESIGNER;
        else if (travelName == "petition")
            useFlags = NPCFlags::UNIT_NPC_FLAG_PETITIONER;


        *AI_VALUE(FutureDestinations*, "future travel destinations") = std::async(std::launch::async, [cityFlags = useFlags, partitions = travelPartitions, travelInfo = PlayerTravelInfo(bot), center]()
            {
                PartitionedTravelList list = sTravelMgr.GetPartitions(center, partitions, travelInfo, (uint32)TravelDestinationPurpose::GenericRpg);

                for (auto& [partition, travelPoints] : list)
                {
                    travelPoints.erase(std::remove_if(travelPoints.begin(), travelPoints.end(), [cityFlags](TravelPoint point)
                        {
                            EntryTravelDestination* dest = (EntryTravelDestination*)std::get<TravelDestination*>(point);
                            if (!dest->GetCreatureInfo())
                                return true;

                            if (dest->GetCreatureInfo()->NpcFlags & cityFlags)
                                return false;

                            return true;
                        }), travelPoints.end());
                }
                return list;
            });
    }

    AI_VALUE(TravelTarget*, "travel target")->SetStatus(TravelStatus::TRAVEL_STATUS_PREPARE);
    SET_AI_VALUE2(std::string, "manual string", "future travel purpose", getQualifier());
    SET_AI_VALUE2(std::string, "manual string", "future travel condition",
        travelName == "guild meeting" ? "should travel named::guild meeting" :
        travelName == "guild order" ? "should travel named::guild order" :
        event.getSource());
    SET_AI_VALUE2(int, "manual int", "future travel relevance", relevance * 100);

    return true;
}

bool RequestNamedTravelTargetAction::isUseful()
{
	if (!RequestTravelTargetAction::isUseful())
		return false;

	std::string travelName = getQualifier();
	bool objectivePending = NeedQuestObjectiveValue::HasIncompleteObjective(ai);

	if (objectivePending && (travelName == "city" || travelName == "pvp"))
	{
		ai->TellDebug(ai->GetMaster(), "Skipped " + GetTravelPurposeName(qualifier) + " (a quest objective still needs work)", "debug travel");
		return false;
	}

	// To shoot is a convenience, but for hunters: with a quest objective to work on, only for what is close by.
	const bool forAmmo = travelName == "ammo vendor" && bot->getClass() != CLASS_HUNTER &&
		!ItemUsageValue::IsOutOfMeals(bot, false) && !ItemUsageValue::IsOutOfMeals(bot, true);
	const bool toVendor = travelName == "ranged vendor" || forAmmo;
	if (objectivePending && (toVendor || travelName == "trainer ranged"))
	{
		std::vector<int32> entries = forAmmo ? AI_VALUE(std::vector<int32>, "ammo vendors") : toVendor ? AI_VALUE(std::vector<int32>, "ranged vendors") : AI_VALUE(std::vector<int32>, "ranged trainers");
		if (sTravelMgr.GetDestinations(PlayerTravelInfo(bot), (uint32)(toVendor ? TravelDestinationPurpose::Vendor : TravelDestinationPurpose::Trainer),
			entries, false, sPlayerbotAIConfig.choreTravelBudget).empty())
		{
			ai->TellDebug(ai->GetMaster(), "Skipped " + GetTravelPurposeName(qualifier) + " (none within the chore travel budget)", "debug travel");
			return false;
		}
	}

	if (objectivePending && (travelName.find("trainer") == 0 || travelName == "mount"))
	{
		if (sTravelMgr.GetDestinations(PlayerTravelInfo(bot), (uint32)TravelDestinationPurpose::GenericRpg, {}, true, sPlayerbotAIConfig.choreTravelBudget).empty())
		{
			ai->TellDebug(ai->GetMaster(), "Skipped " + GetTravelPurposeName(qualifier) + " (no trainer or mount vendor within the chore travel budget)", "debug travel");
			return false;
		}
	}

	return true;
}

bool RequestNamedTravelTargetAction::isAllowed() const
{
    std::string name = getQualifier();
    if (name == "city")
    {
        if (urand(1, 100) > 10)
            return false;
        return true;
    }
    else if (name == "pvp")
    {
        if (urand(0, 4))
            return false;
        return true;
    }
    else if (name == "guild meeting")
        return true;
    else if (name == "reagent vendor" || name == "ranged vendor" || name == "ammo vendor" || name == "pet food vendor" || name == "tame beast" || name == "flight master" || name == "trade errand")
        return true;
    else if (name == "guild order")
        return true;
    else if (name == "mount")
    {
        if (urand(1, 100) > 100)
            return false;
        return true;
    }
    else if (name.find("trainer") == 0)
    {
        if (urand(1, 100) > 100)
            return false;
        return true;
    }
    else if (name == "tabard")
        return true;
    else if (name == "petition")
        return true;

    return false;
}

PartitionedTravelList RequestQuestTravelTargetAction::FindTrips(const WorldPosition& center, const std::vector<uint32>& partitions, const PlayerTravelInfo& info, const QuestFetches& fetches, bool weigh)
{
    PartitionedTravelList list;
    std::vector<std::pair<TravelPoint, float>> trips; //With how far the bot would go for it
    for (auto [purpose, questId, range] : fetches)
    {
        PartitionedTravelList subList = sTravelMgr.GetPartitions(center, partitions, info, purpose, { questId }, true, range);

        for (auto& [partition, points] : subList)
        {
            if (!weigh)
                list[partition].insert(list[partition].end(), points.begin(), points.end());
            else
                for (TravelPoint& point : points)
                    trips.emplace_back(point, range);
        }
    }

    for (auto& [point, range] : trips)
    {
        auto& [destination, position, distance] = point;

        std::set<uint32> questsThere;
        for (auto& [other, otherRange] : trips)
            if (std::get<1>(other)->getMapId() == position->getMapId() && std::get<1>(other)->distance(*position) < 400.0f)
                if (QuestTravelDestination* questDestination = dynamic_cast<QuestTravelDestination*>(std::get<0>(other)))
                    questsThere.insert(questDestination->GetQuestId());

        float cost = TravelMgr::GetTripCost(center, *position, distance, info, questsThere.size());
        if (cost > range)
        {
            // A class quest is worth the trip however far it is (a druid to Moonglade): it goes in as the farthest choice.
            QuestTravelDestination* questDestination = dynamic_cast<QuestTravelDestination*>(destination);
            Quest const* quest = questDestination ? sObjectMgr.GetQuestTemplate(questDestination->GetQuestId()) : nullptr;
            const uint32 classes = quest ? quest->GetRequiredClasses() : 0;
            if (!classes || (classes & (classes - 1)) || partitions.empty())
                continue;

            cost = partitions.back();
        }

        auto partition = std::lower_bound(partitions.begin(), partitions.end(), cost);
        if (partition != partitions.end())
            list[*partition].push_back(point);
    }

    for (auto& [partition, points] : list)
        TravelMgr::ShuffleTravelPoints(points);

    return list;
}

bool RequestQuestTravelTargetAction::Execute(Event& event)
{
    WorldPosition center = event.getOwner() ? event.getOwner() : (GetMaster() ? GetMaster() : bot);

    ai->TellDebug(ai->GetMaster(), "Getting new destination ranges for travel quest", "debug travel");

    if (sRandomPlayerbotMgr.IsRandomBot(bot) && !ai->HasActivePlayerMaster())
        CleanQuestLogAction::TakeHelperQuests(bot);

    QuestFetches destinationFetches = { {(uint32)TravelDestinationPurpose::QuestGiver, 0, 400 + bot->GetLevel() * 10} };

    for (ObjectGuid guid : AI_VALUE(std::list<ObjectGuid>, "group members"))
    {
        Player* player = sObjectMgr.GetPlayer(guid);

        if (!player)
            continue;

        if (player->GetMapId() != bot->GetMapId())
            continue;

        if (!player->GetPlayerbotAI())
            continue;

        QuestStatusMap& questMap = player->getQuestStatusMap();

        // Class quests teach what makes the class (a druid's Bear Form, a shaman's totems), so they come first three
        // times in four (one in eleven before 2026-12-21); the fourth leaves a bot whose class quest it can't finish
        // the rest of its quests.
        const bool outOfReach = AI_VALUE2(time_t, "manual time", "class quests out of reach until") > time(0);
        bool onlyClassQuest = bot == player && !outOfReach && urand(0, 3);
        bool classMode = false;

        // Open to one class only: quests for several (Vile Familiars) are ordinary ones.
        const auto isClassQuest = [](Quest const* quest) { return quest->GetRequiredClasses() && !(quest->GetRequiredClasses() & (quest->GetRequiredClasses() - 1)); };

        // One that is finished is handed in before anything else, nine times in ten in case the bot can't get there: two shamans
        // went about with the last step of Call of Fire done, and no fire totem (2026-12-23).
        bool onlyHandIn = false;
        if (bot == player && !outOfReach && urand(0, 9))
            for (auto& [questId, questStatus] : questMap)
                if (Quest const* quest = questStatus.m_rewarded ? nullptr : sObjectMgr.GetQuestTemplate(questId))
                    onlyHandIn = onlyHandIn || (isClassQuest(quest) && player->CanRewardQuest(quest, false) && !NeedQuestObjectiveValue::OnlyEnemiesTake(player, questId));
        onlyClassQuest = onlyClassQuest || onlyHandIn;

        //Find destinations related to the active quests.
        for (auto& [questId, questStatus] : questMap)
        {
            uint32 flag = 0;
            if (questStatus.m_rewarded)
                continue;

            Quest const* questTemplate = sObjectMgr.GetQuestTemplate(questId);

            if (!questTemplate)
                continue;

            if (NeedQuestObjectiveValue::OnlyEnemiesTake(player, questId) && player->CanRewardQuest(questTemplate, false))
                continue;

            if (player->CanRewardQuest(questTemplate, false))
                flag = (uint32)TravelDestinationPurpose::QuestTaker;
            else
            {
                for (uint32 objective = 0; objective < 4; objective++)
                {
                    TravelDestinationPurpose purposeFlag = (TravelDestinationPurpose)(1 << (objective + 1));

                    std::vector<std::string> qualifier = { std::to_string(questId), std::to_string(objective) };

                    if (AI_VALUE2(bool, "group or", "following party,need quest objective::" + Qualified::MultiQualify(qualifier, ","))) //Noone needs the quest objective.
                        flag = flag | (uint32)purposeFlag;
                }
            }

            if (!flag || (onlyHandIn && flag != (uint32)TravelDestinationPurpose::QuestTaker))
                continue;

            // Only class quests, when the bot has any: they alone go on the list, without the nearby quest givers
            // either. A class quest is often far away (a druid's spirit in Moonglade) and went in as the farthest
            // choice, so a quest giver nearby always came first and brought more ordinary quests.
            if (onlyClassQuest)
            {
                const bool classQuest = isClassQuest(questTemplate);
                if (classMode && !classQuest)
                    continue;
                if (!classMode && classQuest)
                {
                    destinationFetches.clear();
                    classMode = true;
                }
            }

            destinationFetches.push_back({ flag, questId, 1000 + (bot->GetLevel() * bot->GetLevel()) * 75 });
        }

        // Givers of class quests the player can pick up now count as class quests as well.
        if (onlyClassQuest && !onlyHandIn)
        {
            std::vector<uint32> available = PAI_VALUE(std::vector<uint32>, "available class quests");
            if (!available.empty() && !classMode)
            {
                destinationFetches.clear();
                classMode = true;
            }
            for (uint32 questId : available)
                destinationFetches.push_back({ (uint32)TravelDestinationPurpose::QuestGiver, questId, 1000 + (bot->GetLevel() * bot->GetLevel()) * 75 });
        }

        if (bot == player)
            SET_AI_VALUE2(bool, "manual bool", "future travel only class quests", classMode);
    }

    *AI_VALUE(FutureDestinations*, "future travel destinations") = std::async(std::launch::async, [partitions = travelPartitions, travelInfo = PlayerTravelInfo(bot), center, destinationFetches]()
        {
            PartitionedTravelList list = FindTrips(center, partitions, travelInfo, destinationFetches);

            if (list.empty())
            {
                // A new bot doesn't leave its land for that: at level 2 Shihkym set out from Durotar for Mulgore (2026-12-24). The next
                // town is within 1,200 yards of every starting valley.
                const float farthest = travelInfo.GetLevel() < 10 ? 2000.0f : 10000.0f;
                list = sTravelMgr.GetPartitions(center, partitions, travelInfo, (uint32)TravelDestinationPurpose::QuestGiver, {}, true, farthest);
            }

            return list;
        }
    );

    AI_VALUE(TravelTarget*, "travel target")->SetStatus(TravelStatus::TRAVEL_STATUS_PREPARE);
    SET_AI_VALUE2(std::string, "manual string", "future travel purpose", "quest");
    SET_AI_VALUE2(std::string, "manual string", "future travel condition", event.getSource());
    SET_AI_VALUE2(int, "manual int", "future travel relevance", relevance * 100);

    return true;
}

bool RequestQuestTravelTargetAction::isAllowed() const
{
#ifdef GenerateBotTests
    if (AI_VALUE2(bool, "manual bool", "is running test"))
        return true;
#endif
    if (AI_VALUE(bool, "has focus travel target"))
        return true;

    if (AI_VALUE(bool, "should get money"))
        return urand(1, 100) < 90;
    else
        return urand(1, 100) < 95;

    return false;
}

bool FocusTravelTargetAction::Execute(Event& event)
{
    Player* requester = event.getOwner() ? event.getOwner() : GetMaster();
    std::string text = event.getParam();

    if (text == "?")
    {
        std::set<uint32> questIds = AI_VALUE(focusQuestTravelList, "focus travel target");
        std::ostringstream out;
        if (questIds.empty())
            out << "No quests selected.";
        else
        {
            out << "I will try to only do the following " << questIds.size() << " quests:";

            for (auto questId : questIds)
            {
                const Quest* quest = sObjectMgr.GetQuestTemplate(questId);

                if (quest)
                    out << ChatHelper::formatQuest(quest);
            }

        }
        ai->TellPlayerNoFacing(requester, out.str(), PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
        return true;
    }

    std::set<uint32> questIds = ChatHelper::ExtractAllQuestIds(text);

    if (questIds.empty() && !text.empty())
    {
        if (Qualified::isValidNumberString(text))
            questIds.insert(stoi(text));
        else
        {
            std::vector<std::string> qualifiers = Qualified::getMultiQualifiers(text, ",");

            for (auto& qualifier : qualifiers)
                if (Qualified::isValidNumberString(qualifier))
                    questIds.insert(stoi(text));
        }
    }

    SET_AI_VALUE(focusQuestTravelList, "focus travel target", questIds);

    if (!ai->HasStrategy("travel", BotState::BOT_STATE_NON_COMBAT))
        ai->TellError(requester, "travel strategy disabled bot needs this to actually do the quest.");

    if (!ai->HasStrategy("rpg quest", BotState::BOT_STATE_NON_COMBAT))
        ai->TellError(requester, "rpg quest strategy disabled bot needs this to actually do the quest.");

    std::ostringstream out;
    if (questIds.empty())
        out << "I will now do all quests.";
    else
    {
        out << "I will now only try to do the following " << questIds.size() << " quests:";

        for (auto questId : questIds)
        {
            const Quest* quest = sObjectMgr.GetQuestTemplate(questId);

            if (quest)
                out << ChatHelper::formatQuest(quest);
        }

    }
    ai->TellPlayerNoFacing(requester, out.str(), PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);

    TravelTarget* oldTarget = AI_VALUE(TravelTarget*, "travel target");

    oldTarget->SetExpireIn(1000);
    
    return true;
}