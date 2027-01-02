
#include "playerbot/playerbot.h"
#include "playerbot/strategy/values/QuestValues.h"
#include "ChooseRpgTargetAction.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/strategy/values/PossibleRpgTargetsValue.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/FlightPoints.h"
#include "playerbot/strategy/values/BudgetValues.h"
#include "GuildCreateActions.h"
#include "RpgSubActions.h"
#include "playerbot/strategy/values/ItemUsageValue.h"
#include "playerbot/strategy/values/MountValues.h"
#include "playerbot/TradeWork.h"
#include "playerbot/strategy/values/PositionValue.h"
#include "playerbot/strategy/values/TravelValues.h"
#include "playerbot/strategy/values/FreeMoveValues.h"
#include "Grids/GridNotifiers.h"
#include "Grids/GridNotifiersImpl.h"
#include "Grids/CellImpl.h"
#include "AI/ScriptDevAI/include/sc_grid_searchers.h"
#include <iomanip>

using namespace ai;

bool ChooseRpgTargetAction::HasSameTarget(ObjectGuid guid, uint32 max, std::list<ObjectGuid>& nearGuids)
{
    if (ai->HasRealPlayerMaster())
        return false;

    uint32 num = 0;

    for (auto& i : nearGuids)
    {
        Player* player = sObjectMgr.GetPlayer(i);

        if (!player)
            continue;

        if (!ai->IsSafe(player))
            continue;

        PlayerbotAI* ai = player->GetPlayerbotAI();

        if (!ai)
            continue;

        if (!ai->AllowActivity(GRIND_ACTIVITY))
            continue;

        if (PAI_VALUE(GuidPosition,"rpg target") != guid)
            continue;

        num++;

        if (num >= max)
            return true;
    }

    return false;
}

#define SkipRpgTarget(reason){ if(debug) debugTargets[guidP] = reason; continue;}

std::unordered_map<ObjectGuid, float> ChooseRpgTargetAction::GetTargets(Player* requester, bool debug)
{
    TravelTarget* travelTarget = AI_VALUE(TravelTarget*, "travel target");
    focusQuestTravelList focusList = AI_VALUE(focusQuestTravelList, "focus travel target");

    GuidPosition masterRpgTarget;
    if (requester && ai->IsSafe(requester) && requester->GetPlayerbotAI())
    {
        Player* player = requester;
        masterRpgTarget = PAI_VALUE(GuidPosition, "rpg target");
    }

    std::unordered_map<ObjectGuid, float> targets;
    std::vector<ObjectGuid> targetList;

    //Gather all nearby npc's (+some creatures), game objects and players.
    std::list<ObjectGuid> possibleTargets = AI_VALUE(std::list<ObjectGuid>, "possible rpg targets");
    std::list<ObjectGuid> possibleObjects = bot->GetMap()->IsDungeon() ? AI_VALUE(std::list<ObjectGuid>, "nearest game objects") : AI_VALUE(std::list<ObjectGuid>, "nearest game objects no los");
    std::list<ObjectGuid> possiblePlayers = AI_VALUE(std::list<ObjectGuid>, "nearest friendly players");

    //List of targets that we rpg'ed with before and should be ignored.
    std::set<ObjectGuid>& ignoreList = AI_VALUE(std::set<ObjectGuid>&, "ignore rpg target");

    //Add all targets with an initial priority of 0.
    for (auto target : possibleTargets)
        targets[target] = -1.0f;

    for (auto target : possibleObjects)
        targets[target] = -1.0f;

    //Add up to 5 random players.
    for (uint32 i = 0; i < 5 && possiblePlayers.size(); i++)
    {
        auto p = possiblePlayers.begin();
        std::advance(p, urand(0, possiblePlayers.size() - 1));
        if (ignoreList.find(*p) != ignoreList.end())
            continue;

        targets[*p] = -1.0f;
        possiblePlayers.erase(p);
    }

    if (targets.empty())
        return targets;

    uint32 ignored = 0;

    //1 in 10 chance to skip the ignore list. Otherwise remove targets that should be ignored.
    if (urand(0, 9))
    {
        for (auto target : ignoreList)
        {
            targets.erase(target);
            ignored++;
        }
    }

    if (debug || ai->HasStrategy("debug rpg", BotState::BOT_STATE_NON_COMBAT))
    {
        std::ostringstream out;
        out << "Rpg: found ";
        out << std::to_string(possibleTargets.size()) + " targets,";
        out << std::to_string(possibleObjects.size()) + " objects,";
        out << std::to_string(possiblePlayers.size()) + " players.";
        out << " Of which " + std::to_string(ignored) + " are ignored.";
        ai->TellPlayerNoFacing(requester, out);
    }

    //Force RpgTrigger to be active even if we aren't currently close to the rpg target.
    SET_AI_VALUE(std::string, "next rpg action", this->getName());

    bool hasGoodRelevance = false;
    rgpActionReason.clear();

    //Shuffle the target list to randomly process it each time.
    for (auto& target : targets)
        targetList.push_back(target.first);

    std::shuffle(targetList.begin(), targetList.end(), *GetRandomGenerator());

    //Only check up to 50 targets. Selfbots and bots with a real master can check more.
    uint16 checked = 0, sametarget = 0, maxCheck = 50;
    if (ai->HasRealPlayerMaster())
        maxCheck = 500;

    std::unordered_map<ObjectGuid, std::string> debugTargets;

    for (auto& guid : targetList)
    {
        GuidPosition guidP(guid, bot->GetMapId(), bot->GetInstanceId());        

        if (!guidP)
            SkipRpgTarget("not found on map/instance.");       

        int32 travelEntry = guidP.IsGameObject() ? -(int32)guidP.GetEntry() : (int32)guidP.GetEntry();
        bool isTravelTarget = (travelEntry == travelTarget->GetEntry());

        //Stop to save peformance.
        if (checked >= maxCheck && !isTravelTarget)
            continue;

        //Check if we are allowed to move to this position. This is based on movement strategies follow, free, guard, stay. Bots are limited to finding targets near the center of those movement strategies.
        //For bots with real players they are also slightly limited in range unless the player stands still for a while. See free move values.
        if (guidP.GetWorldObject(bot->GetInstanceId()) && !CanFreeMoveValue::CanFreeMoveTo(ai, guidP))
            SkipRpgTarget("Can not free move to.");

        if (guidP.IsGameObject())
        {
            //Ignore game objects that are not spawned or being used by others.
            GameObject* go = guidP.GetGameObject(bot->GetInstanceId());
            if (!go || !sServerFacade.isSpawned(go)
                || go->IsInUse()
                || (go->GetGoState() != GO_STATE_READY && go->GetGoType() != GAMEOBJECT_TYPE_QUESTGIVER)) //The Sealed Crate in Stormwind always stands open: nobody handed in there (2026-12-27).
                SkipRpgTarget("Go is not spawned, ready or is in use.");

            //Ignore objects that are too high or low compared to the bot.
            if (fabs(go->GetPositionZ() - bot->GetPositionZ()) > 20.f)
                SkipRpgTarget("Go is too high/low compared to bot.");
        }
        else if (guidP.IsPlayer())
        {
            Player* player = guidP.GetPlayer();

            //Ignore players that can not be found.
            if (!player)
                SkipRpgTarget("Can not find player.");

            //Ignore yourself.
            if (player == bot)
                SkipRpgTarget("Player is bot.");

            if (!ai->IsSafe(player))
                SkipRpgTarget("Player is not safe.");

            if (player->GetPlayerbotAI())
            {
                GuidPosition guidPP = PAI_VALUE(GuidPosition, "rpg target");

                //Ignore bots that are rpg'ing with another player. This is to prevent two bots rpg-ing with eachother.
                if (guidPP.IsPlayer())
                    SkipRpgTarget("Player has bot as rpg target.");

                //Leaders are not allowed to rpg with groupmembers to prevent follow from making members run away.
                if (bot->GetGroup() && player->GetGroup() == bot->GetGroup() && bot->GetGroup()->IsLeader(bot->GetObjectGuid()))
                    SkipRpgTarget("Player is group member and I am leader of same group.");
            }
        }

        //Limit the amount of bots that can rpg with 1 target. Only if the calculation doesn't involve checking 200+ players.
        if (possiblePlayers.size() < 200 && HasSameTarget(guidP, urand(5, 15), possiblePlayers))
        {
            sametarget++;
            SkipRpgTarget("Too many bots are rpging with this npc.");
        }

        //For all rpg actions that are triggered/possible for this target get the highest relevance.
        float relevance = getMaxRelevance(guidP);

        bool travelHasQuest = false;
        if (isTravelTarget && guidP.GetEntry())
        {
            int32 qEntry = guidP.IsGameObject() ? -(int32)guidP.GetEntry() : (int32)guidP.GetEntry();
            travelHasQuest = AI_VALUE2(bool, "can accept quest npc", qEntry)
                || AI_VALUE2(bool, "can accept quest low level npc", qEntry)
                || AI_VALUE2(bool, "can turn in quest npc", qEntry)
                || (guidP.IsCreature() && (NeedQuestObjectiveValue::NeededGossipEventQuest(bot, guidP.GetEntry()) || NeedQuestObjectiveValue::NeededGarmentsQuest(bot, guidP.GetEntry())));
        }

        //A bot that came to hand in a quest does that first.
        const bool handsInHere = isTravelTarget && guidP.GetEntry() && AI_VALUE2(bool, "can turn in quest npc", guidP.IsGameObject() ? -(int32)guidP.GetEntry() : (int32)guidP.GetEntry());

        //A bot that came to this vendor for something, like a reagent for a quest, goes there before it looks around.
        const bool buysHere = isTravelTarget && guidP.HasNpcFlag(UNIT_NPC_FLAG_VENDOR) && AI_VALUE(bool, "can buy") && AI_VALUE2(bool, "vendor has useful item", guidP.GetEntry());

        //A bot that came here with broken gear goes to the repairer first.
        const bool needsRepairHere = isTravelTarget && guidP.HasNpcFlag(UNIT_NPC_FLAG_REPAIR) && AI_VALUE(bool, "should repair") && AI_VALUE(bool, "can repair");

        //A bot that came to its class trainer learns first. In the inn of Brill one looked around for five minutes instead (2026-12-25).
        bool learnsHere = false;
        if (isTravelTarget && guidP.HasNpcFlag(UNIT_NPC_FLAG_TRAINER) && AI_VALUE2(bool, "should travel named", "trainer class"))
        {
            std::vector<int32> trainers = AI_VALUE2(std::vector<int32>, "available trainers", (uint32)TRAINER_TYPE_CLASS);
            learnsHere = std::find(trainers.begin(), trainers.end(), (int32)guidP.GetEntry()) != trainers.end();
        }

        //Nor does one that has the money for riding or a mount: Ohjosh strolled around Sen'jin for minutes with it (2026-12-30).
        const bool mountHere = guidP.IsCreature() && (guidP.HasNpcFlag(UNIT_NPC_FLAG_TRAINER) || guidP.HasNpcFlag(UNIT_NPC_FLAG_VENDOR)) && !MountValue::ErrandAt(ai, guidP.GetEntry()).empty();

        //Nor a tailor or miner who came for a lesson or for thread: among the hundred people around it in Stormwind the trainer was never picked.
        const bool tradeHere = guidP.IsCreature() && !TradeWork::ActionAt(bot, guidP.GetEntry()).empty();

        //Short of potions near an auctioneer, or potions waiting in the mailbox: that before looking around.
        const bool potionsHere = (guidP.HasNpcFlag(UNIT_NPC_FLAG_AUCTIONEER) && (AI_VALUE(bool, "should buy potions") || AI_VALUE(bool, "can top up potions"))) ||
            (guidP.isGoType(GAMEOBJECT_TYPE_MAILBOX) && AI_VALUE(bool, "potions in mail"));
        //Nor does a rogue or warrior pass by the weapon master who can teach it to shoot.
        bool shootingHere = false;
        if (guidP.HasNpcFlag(UNIT_NPC_FLAG_TRAINER))
        {
            std::vector<int32> trainers = AI_VALUE(std::vector<int32>, "ranged trainers");
            shootingHere = std::find(trainers.begin(), trainers.end(), (int32)guidP.GetEntry()) != trainers.end();
        }

        if (guidP.HasNpcFlag(UNIT_NPC_FLAG_VENDOR) && !shootingHere) //Or by the vendor who has the weapon.
        {
            std::vector<int32> vendors = AI_VALUE(std::vector<int32>, "ranged vendors");
            shootingHere = std::find(vendors.begin(), vendors.end(), (int32)guidP.GetEntry()) != vendors.end();

            if (!shootingHere) //Or the arrows or bullets it is short of.
            {
                vendors = AI_VALUE(std::vector<int32>, "ammo vendors");
                shootingHere = std::find(vendors.begin(), vendors.end(), (int32)guidP.GetEntry()) != vendors.end();
            }
        }

        //Nor does any bot pass by a flight master who can teach it a flight point.
        const bool flightHere = guidP.HasNpcFlag(UNIT_NPC_FLAG_FLIGHTMASTER) && FlightPoints::NewFrom(bot, guidP.GetEntry());

        //Nor by who gives an item that a quest of its own waits for.
        const bool questItemHere = guidP.IsCreature() && NeedQuestObjectiveValue::GivesAwaitedItem(bot, guidP.GetEntry());

        if (potionsHere || shootingHere || flightHere || mountHere || tradeHere || questItemHere)
            relevance *= 100.0f;

        //If this rpg target is our travel target increase the relevance by 50% to make it more likely to be picked.
        if (isTravelTarget)
        {
            if (needsRepairHere || flightHere || handsInHere || learnsHere || mountHere || tradeHere || questItemHere)
                relevance *= 1000.0f;
            else if (focusList.empty() && !travelHasQuest && !buysHere)
                relevance *= 1.5f;
            else
                relevance *= 10.0f;
        }

        //If we already had a different target with a relevance above 1 and this only has 1 (trivial) skip this target.
        if (!hasGoodRelevance || relevance > 1.0f)
        {
            float newRelevance = relevance;

            //Scale relevance based on distance
            hasGoodRelevance = true;

            bool skipDistanceScaling = needsRepairHere || learnsHere || mountHere || tradeHere || (isTravelTarget && flightHere) || (isTravelTarget && (!focusList.empty() || travelHasQuest || buysHere));
            if (!skipDistanceScaling)
            {
                newRelevance = newRelevance / (1 + sqrt(guidP.sqDistance(bot)) / 30);

                if (relevance > 1.0f && newRelevance <= 1.0f)
                    newRelevance = 1.01f;
            }

            targets[guidP] = newRelevance;
        }

        checked++;
    }

    if (debug)
    {
        std::sort(targetList.begin(), targetList.end(), [targets](ObjectGuid i, ObjectGuid j) {return targets.at(i) < targets.at(j); });

        for (auto& target : targetList)
        {
            GuidPosition guidP(target, bot->GetMapId(), bot->GetInstanceId());
            std::ostringstream out;
            out << chat->formatGuidPosition(guidP, bot) << " " << targets.at(target) << " ";

            if (debugTargets[target].empty())
                out << rgpActionReason[target];
            else
                out << debugTargets[target];

            ai->TellPlayerNoFacing(requester, out);
        }
    }

    return targets;
}

//This method will temporary set the rpg target and finds the highest rpg action relevance that 'could' be triggered when near the target.
float ChooseRpgTargetAction::getMaxRelevance(GuidPosition guidP)
{
    GuidPosition currentRpgTarget = AI_VALUE(GuidPosition, "rpg target");
    SET_AI_VALUE(GuidPosition, "rpg target", guidP);

    Strategy* rpgStrategy;

    std::list<TriggerNode*> triggerNodes;

    float maxRelevance = 0.0f;

    //Loop over all strategies containing rpg that are enabled.
    std::set<std::string> strategies;
    ai->GetAiObjectContext()->GetSupportedStrategies(strategies);
    for (auto& strategy : strategies)
    {
        if (strategy.find("rpg") == std::string::npos)
            continue;

        if (!ai->HasStrategy(strategy, BotState::BOT_STATE_NON_COMBAT))
            continue;

        rpgStrategy = ai->GetAiObjectContext()->GetStrategy(strategy);

        rpgStrategy->InitTriggers(triggerNodes, BotState::BOT_STATE_NON_COMBAT);

        //Loop over all triggers of this strategy.
        for (auto& triggerNode : triggerNodes)
        {
            Trigger* trigger = context->GetTrigger(triggerNode->getName());

            if (trigger)
            {
                triggerNode->setTrigger(trigger);

                if (triggerNode->getFirstRelevance() < maxRelevance || triggerNode->getFirstRelevance() > 2.0f)
                    continue;

                Trigger* trigger = triggerNode->getTrigger();

                if (!trigger->IsActive())
                    continue;

                NextAction** nextActions = triggerNode->getHandlers();

                bool isRpg = false;

                //Loop over all actions triggered by this trigger and check if any is an 'rpg action'.
                for (int32 i = 0; i < NextAction::size(nextActions); i++)
                {
                    NextAction* nextAction = nextActions[i];

                    Action* action = ai->GetAiObjectContext()->GetAction(nextAction->getName());

                    if (dynamic_cast<RpgEnabled*>(action))
                        isRpg = true;

                    RpgSubAction* subAction = dynamic_cast<RpgSubAction*>(action);

                    if (subAction)
                        rgpActionReason[guidP] = subAction->GetRpgActionName();
                }
                NextAction::destroy(nextActions);

                //Note the highest relevance of this node and the reason it triggers.
                if (isRpg)
                {
                    maxRelevance = triggerNode->getFirstRelevance();
                    if (rgpActionReason[guidP].empty())
                        rgpActionReason[guidP] = triggerNode->getName();
                }
            }
        }

        for (std::list<TriggerNode*>::iterator i = triggerNodes.begin(); i != triggerNodes.end(); i++)
        {
            TriggerNode* trigger = *i;
            delete trigger;
        }

        triggerNodes.clear();
    }

    SET_AI_VALUE(GuidPosition,"rpg target", currentRpgTarget);

    if (!maxRelevance)
        return 0.0;

    //Normalize the relevances from normal engine level to rpg level for better comparison with distance.
    //Ie. trivial actions have 1.001f => 1, normal actions have 1.050f => 50.
    return floor((maxRelevance - 1.0) * 1000.0f);
}

bool ChooseRpgTargetAction::Execute(Event& event)
{
    Player* requester = event.getOwner() ? event.getOwner() : GetMaster();
    std::unordered_map<ObjectGuid, float> targets = GetTargets(requester);

    if (targets.empty())
        return false;

    GuidPosition masterRpgTarget;
    if (requester && ai->IsSafe(requester) && requester->GetPlayerbotAI())
    {
        Player* player = requester;
        masterRpgTarget = PAI_VALUE(GuidPosition, "rpg target");
    }

    //Enable range check for rpg triggers.
    SET_AI_VALUE(std::string, "next rpg action", "");

    bool hasGoodRelevance = false;
    for (auto& [target, relevance] : targets)
    {
        if (relevance > 1.0f)
        {
            hasGoodRelevance = true;
            break;
        }
    }

    uint32 checked = 0;
    for (auto it = begin(targets); it != end(targets);)
    {        
        if (it->second >= 0)
            checked++;

        bool shouldErase = false;
        if (it->second <= 0) //Remove empty targets.
            shouldErase = true;
        else if (hasGoodRelevance && it->second <= 1.0)  //Remove useless targets if there's any good ones.
            shouldErase = true;
        else if (!hasGoodRelevance && requester && requester != bot && (!masterRpgTarget || it->first != masterRpgTarget)) //Remove useless targets if it's not masters target. This prevents group members running all over the place to emote with random npc's which aren't near the master.
            shouldErase = true;

        if (shouldErase)
            it = targets.erase(it);
        else
            ++it;
    }

    //We have no targets. Quit.
    if (targets.empty())
    {
        if (ai->HasStrategy("debug rpg", BotState::BOT_STATE_NON_COMBAT))
        {
            std::ostringstream out;
            out << "found: no targets, " << checked << " checked.";
            ai->TellPlayerNoFacing(requester, out);
        }
        RESET_AI_VALUE(std::set<ObjectGuid>&,"ignore rpg target");
        RESET_AI_VALUE(GuidPosition, "rpg target");
        return false;
    }

    //Report the list of potential targets and their relevance and reason for interaction.
    if (ai->HasStrategy("debug rpg", BotState::BOT_STATE_NON_COMBAT))
    {
        std::vector<std::pair<ObjectGuid, float>> sortedTargets(targets.begin(), targets.end());

        std::sort(sortedTargets.begin(), sortedTargets.end(), [](std::pair<ObjectGuid, float>i, std::pair<ObjectGuid, float> j) {return i.second > j.second; });

        ai->TellPlayerNoFacing(requester, "------" + std::to_string(targets.size()) + "------");

        uint32 checked = 0;

        for (auto target : sortedTargets)
        {
            GuidPosition guidP(target.first, bot->GetMapId(), bot->GetInstanceId());

            if (!guidP.GetWorldObject(bot->GetInstanceId()))
                continue;

            std::ostringstream out;
            out << chat->formatWorldobject(guidP.GetWorldObject(bot->GetInstanceId()));

            out << std::fixed << std::setprecision(2);
            out << " " << rgpActionReason[guidP] << " " << target.second;

            ai->TellPlayerNoFacing(requester, out);

            checked++;

            if (checked >= 10)
            {
                std::ostringstream out;
                out << "and " << (sortedTargets.size()-checked) << " more...";
                ai->TellPlayerNoFacing(requester, out);
                break;
            }
        }
    }

    std::set<ObjectGuid>& ignoreList = AI_VALUE(std::set<ObjectGuid>&, "ignore rpg target");

    std::vector<ObjectGuid> guidps;
    std::vector<float> relevances;

    //If we have only trivial targets ignore them all the next time we look for a new target.
    for (auto& target : targets)
    {
        if (!target.second || target.second < 0)
            continue;

        guidps.push_back(target.first);
        relevances.push_back(target.second);

        if (target.second == 1)
            ignoreList.insert(target.first);
    }

    //If we can't find a target clear ignore list and try again later.
    if (guidps.empty())
    {
        RESET_AI_VALUE(std::set<ObjectGuid>&, "ignore rpg target");
        RESET_AI_VALUE(GuidPosition, "rpg target");
        return false;
    }

    //We pick a random target from the list with targets having a higher relevance of being picked.
    std::mt19937 gen(time(0));
    WeightedShuffle(guidps.begin(), guidps.end(), relevances.begin(), relevances.end(), gen);
    GuidPosition guidP(guidps.front(),bot->GetMapId(), bot->GetInstanceId());

    //If we can't find a target clear ignore list and try again later.
    if (!guidP)
    {
        RESET_AI_VALUE(std::set<ObjectGuid>&, "ignore rpg target");
        RESET_AI_VALUE(GuidPosition, "rpg target");
        return false;
    }

    //Report the target that was found.
    if ((ai->HasStrategy("debug", BotState::BOT_STATE_NON_COMBAT) || ai->HasStrategy("debug rpg", BotState::BOT_STATE_NON_COMBAT)) && guidP.GetWorldObject(bot->GetInstanceId()))
    {
        std::ostringstream out;
        out << "found: ";
        out << chat->formatWorldobject(guidP.GetWorldObject(bot->GetInstanceId()));

        out << std::fixed << std::setprecision(2);
        out << " " << rgpActionReason[guidP] << " " << targets[guidP];

        ai->TellPlayerNoFacing(requester, out);
    }

    //Save the current rpg target and the ignorelist.
    SET_AI_VALUE(GuidPosition, "rpg target", guidP);
    ignoreList.clear();

    return true;
}

bool GoToSummonedGossipCreatureAction::Execute(Event& event)
{
    Creature* creature = NeedQuestObjectiveValue::SummonedGossipCreature(ai);
    if (!creature)
        return false;

    TravelTarget* travelTarget = AI_VALUE(TravelTarget*, "travel target");
    travelTarget->SetStatus(TravelStatus::TRAVEL_STATUS_COOLDOWN);
    travelTarget->SetExpireIn(MINUTE * IN_MILLISECONDS);
    RESET_AI_VALUE(bool, "travel target traveling");

    SET_AI_VALUE(std::string, "next rpg action", "");
    SET_AI_VALUE(GuidPosition, "rpg target", GuidPosition(creature));
    return true;
}

bool DistractBarrelGuardAction::isUseful()
{
    return time(nullptr) >= restUntil && AI_VALUE(bool, "can move around") && bot->GetMoney() >= 50;
}

bool DistractBarrelGuardAction::Execute(Event& event)
{
    using Need = NeedQuestObjectiveValue;

    // Something is wrong if it takes that long: other work first.
    const time_t now = time(nullptr);
    if (now - since > 15 * MINUTE)
        since = now;
    if (now - since > 10 * MINUTE)
    {
        restUntil = now + 30 * MINUTE;
        return false;
    }

    if (bot->IsMounted() && bot->GetDistance2d(-5607.2f, -547.9f) < 30.0f)
        ai->Unmount();

    std::list<GameObject*> barrels;
    MaNGOS::GameObjectEntryInPosRangeCheck check(*bot, Need::FREE_BARREL, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), 60.0f);
    MaNGOS::GameObjectListSearcher<MaNGOS::GameObjectEntryInPosRangeCheck> searcher(barrels, check);
    Cell::VisitGridObjects(bot, searcher, 60.0f);
    for (GameObject* barrel : barrels)
    {
        if (!barrel->IsSpawned())
            continue;

        if (!bot->GetGameObjectIfCanInteractWith(barrel->GetObjectGuid(), MAX_GAMEOBJECT_TYPE))
            return MoveTo(barrel->GetMapId(), barrel->GetPositionX(), barrel->GetPositionY(), barrel->GetPositionZ());

        ai->StopMoving();
        WorldPacket reward(CMSG_QUESTGIVER_CHOOSE_REWARD);
        reward << barrel->GetObjectGuid() << uint32(Need::BITTER_RIVALS) << uint32(0);
        bot->GetSession()->HandleQuestgiverChooseRewardOpcode(reward);
        since = 0;
        sLog.outString("[Barrel] %s (%u) hands in Bitter Rivals: %s", bot->GetName(), bot->GetLevel(), bot->GetQuestRewardStatus(Need::BITTER_RIVALS) ? "done" : "refused");
        return true;
    }

    const bool hasAle = bot->HasItemCount(Need::THUNDER_ALE, 1);
    Creature* goal = GetClosestCreatureWithEntry(bot, hasAle ? Need::JARVEN : Need::ALE_SELLER, 150.0f);
    if (!goal)
        return false;

    // Guarding, he takes the ale. On his round he takes nothing, and the barrel is about to be free.
    const bool away = hasAle && !goal->HasFlag(UNIT_NPC_FLAGS, UNIT_NPC_FLAG_QUESTGIVER);
    if (!bot->GetNPCIfCanInteractWith(goal->GetObjectGuid(), UNIT_NPC_FLAG_NONE) && !away)
        return MoveTo(goal->GetMapId(), goal->GetPositionX(), goal->GetPositionY(), goal->GetPositionZ());

    if (away)
    {
        SetDuration(1000);
        return true;
    }

    ai->StopMoving();
    sServerFacade.SetFacingTo(bot, goal);
    if (!hasAle)
    {
        // What it returns only says whether the vendor has a limited number of them.
        bot->BuyItemFromVendor(goal->GetObjectGuid(), Need::THUNDER_ALE, 1, NULL_BAG, NULL_SLOT);
        return bot->HasItemCount(Need::THUNDER_ALE, 1);
    }

    if (bot->GetQuestStatus(Need::DISTRACTING_JARVEN) != QUEST_STATUS_COMPLETE)
    {
        WorldPacket accept(CMSG_QUESTGIVER_ACCEPT_QUEST);
        accept << goal->GetObjectGuid() << uint32(Need::DISTRACTING_JARVEN) << uint32(0);
        bot->GetSession()->HandleQuestgiverAcceptQuestOpcode(accept);
    }

    WorldPacket reward(CMSG_QUESTGIVER_CHOOSE_REWARD);
    reward << goal->GetObjectGuid() << uint32(Need::DISTRACTING_JARVEN) << uint32(0);
    bot->GetSession()->HandleQuestgiverChooseRewardOpcode(reward);
    sLog.outString("[Barrel] %s (%u) gives Jarven an ale: %s", bot->GetName(), bot->GetLevel(), bot->HasItemCount(Need::THUNDER_ALE, 1) ? "refused" : "done");
    SetDuration(2000);
    return true;
}

bool ChooseRpgTargetAction::isUseful()
{
    if (!ai->AllowActivity(RPG_ACTIVITY))
        return false;

    GuidPosition guidP = AI_VALUE(GuidPosition, "rpg target");

    if (guidP && guidP.distance(bot) < sPlayerbotAIConfig.reactDistance * 2)
        return false;

    if (AI_VALUE(bool, "travel target traveling"))
        return false;

    //Among enemies there is nobody to talk to, but there may be the object it came for: bots stood by the Dragonmaw Catapult with
    //a finished quest until the orcs were back (2026-12-28).
    if (AI_VALUE(std::list<ObjectGuid>, "possible rpg targets").empty() && AI_VALUE(TravelTarget*, "travel target")->GetEntry() >= 0)
        return false;

    //Not stay, not guard, not combat, not trading and group ready.
    if (!AI_VALUE(bool, "can move around"))
        return false;

    //Check if nearby rpg targets (max rpg distance) can be inside the free move range at al.
    float range = AI_VALUE(float, "free move range");
    if(range)
    {
        GuidPosition center(AI_VALUE(GuidPosition, "free move center"));

        if (center.getMapId() != bot->GetMapId())
            return false;

        if (center.sqDistance2d(bot) > range * range + sPlayerbotAIConfig.rpgDistance * sPlayerbotAIConfig.rpgDistance)
            return false;
    }

    return true;
}