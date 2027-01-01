
#include "playerbot/playerbot.h"
#include "GrindTargetValue.h"
#include "PullRiskValue.h"
#include "playerbot/TripDanger.h"
#include "playerbot/TradeWork.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/RandomPlayerbotMgr.h"
#include "playerbot/ServerFacade.h"
#include "AttackersValue.h"
#include "PossibleAttackTargetsValue.h"
#include "QuestValues.h"
#include "NearestUnitsValue.h"
#include "playerbot/strategy/actions/ChooseTargetActions.h"
#include "playerbot/strategy/values/FreeMoveValues.h"
#include "Tools/Formulas.h"
#include "MotionGenerators/PathFinder.h"

using namespace ai;

ObjectGuid GrindTargetValue::Calculate()
{
    longDetour.clear();

    // A bot nearby that is losing its fight comes first.
    if (ObjectGuid help = AI_VALUE(ObjectGuid, "help target"))
        return help;

    // Nor is another one looked for while something hits the bot. For a moment it can seem to be out of the fight: Marnea
    // (2026-12-27) left a raider at full health for a second one, and died to the two.
    if (Unit* attacker = PossibleAttackTargetsValue::AttackerAlone(ai))
    {
        // One the bot gave up on, mostly in the water, is fought once it is here, and until then there is no second one.
        const bool here = !ai->IsStuckDroppedTarget(attacker->GetObjectGuid()) || bot->GetDistance(attacker) < 10.0f;
        return here ? attacker->GetObjectGuid() : ObjectGuid();
    }

    uint32 memberCount = 1;
    Group* group = bot->GetGroup();
    if (group)
        memberCount = group->GetMembersCount();

    Unit* target = NULL;
    uint32 assistCount = 0;
    while (!target && assistCount < memberCount)
    {
        target = FindTargetForGrinding(assistCount++);
    }

    return target ? target->GetObjectGuid() : ObjectGuid();
}

Unit* GrindTargetValue::FindTargetForGrinding(int assistCount)
{
    // A thief passes them by unseen.
    if (NeedQuestObjectiveValue::IsSneakingUp(bot))
        return nullptr;

    uint32 memberCount = 1;
    Group* group = bot->GetGroup();
    Player* master = GetMaster();

    if (master && (master == bot || master->GetMapId() != bot->GetMapId() || master->IsBeingTeleported() || !master->GetPlayerbotAI()))
        master = nullptr;

    std::list<ObjectGuid> attackers = context->GetValue<std::list<ObjectGuid>>("possible attack targets")->Get();
    for (std::list<ObjectGuid>::iterator i = attackers.begin(); i != attackers.end(); i++)
    {
        Unit* unit = ai->GetUnit(*i);
        if (!unit || !sServerFacade.IsAlive(unit))
            continue;

        if (!bot->InBattleGround() && !CanFreeMoveValue::CanFreeTarget(ai, GuidPosition(unit)))
        {
            if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + "(hostile) ignored (out of free range).");
            continue;
        }

        if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
            ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) +"(hostile) selected.");
       
        return unit;
    }

    std::list<ObjectGuid> targets = *context->GetValue<std::list<ObjectGuid> >("possible targets");

    if (targets.empty())
        return NULL;

    float distance = 0;
    float resultDetour = 0;
    Unit* result = NULL;
    Unit* crowdedResult = NULL;
    float crowdedWeight = 0;

    bool travelTargetWorking = AI_VALUE(bool, "travel target working");
    bool travelTargetTraveling = AI_VALUE(bool, "travel target traveling");
    TravelTarget* travelTarget = AI_VALUE(TravelTarget*, "travel target");
    bool isGrindTravelDest = travelTarget && travelTarget->GetDestination() && typeid(*travelTarget->GetDestination()) == typeid(GrindTravelDestination);

    struct MemberInfo {
        Player* player;
        float x, y;
    };
    std::vector<MemberInfo> groupMembers;
    if (group)
    {
        Group::MemberSlotList const& groupSlot = group->GetMemberSlots();
        groupMembers.reserve(groupSlot.size());
        for (Group::member_citerator itr = groupSlot.begin(); itr != groupSlot.end(); itr++)
        {
            Player* member = sObjectMgr.GetPlayer(itr->guid);
            if (member && sServerFacade.IsAlive(member))
                groupMembers.push_back({ member, member->GetPositionX(), member->GetPositionY() });
        }
    }

    std::unordered_map<uint32, bool> needForQuestCache;

    // On its own a bot minds the company its target keeps: more than one extra often means death.
    const bool mindCompany = !group && !bot->InBattleGround() && !bot->GetMap()->IsDungeon();
    const bool mayPull = mindCompany && SoloPull::Allowed(ai);
    std::list<Creature*> around;
    if (mindCompany)
        around = PullRisk::Around(bot, sPlayerbotAIConfig.sightDistance + 45.0f);

    for (std::list<ObjectGuid>::iterator tIter = targets.begin(); tIter != targets.end(); tIter++)
    {
        Unit* unit = ai->GetUnit(*tIter);
        if (!unit)
            continue;

        if (ai->IsAvoidedDroppedTarget(unit))
            continue;

#ifdef MANGOSBOT_TWO 
        if (bot->GetMapId() == 609)
        {
            switch (unit->GetEntry())
            {
            case 28605: //Havenshire Stallion
            case 28606: //Havenshire Mare
            case 28607: //Havenshire Cotl
            case 28891: //Scarlet Miner
            case 28819: //Scarlet Miner
            case 28769: //Shadowy tormentor
            case 28768: //Dark Rider of Archeus
                continue;
            case 29080: //Scarlet Champion
            case 29029: //Scarlet Inquisitor
            case 29000: //Scarlet Commander Rodrick
            case 28940: //Scarlet Crusader
            case 28939: //Scarlet Preacher
            case 28936: //Scarlet Commander
            case 28898: //Scarlet Captain
            case 28896: //Scarlet Infantryman
            case 28895: //Scarlet Medic
            case 28892: //Scarlet Peasant
            case 28610: //Scarlet Marksman
                if (AI_VALUE2(bool, "need quest objective", "12680,0"))
                    continue;
                if (AI_VALUE2(bool, "need quest objective", "12701"))
                    continue;
                if (AI_VALUE2(bool, "need quest objective", "12727"))
                    continue;
                if (AI_VALUE2(bool, "need quest objective", "12754"))
                    continue;                
                break;
            case 29102: //HearthglenCrusader
            case 29103: //Tirisfal Crusader
            case 29104: //Scarlet Ballista
                if (AI_VALUE2(bool, "need quest objective", "12779"))
                {
                    if (AI_VALUE2(bool, "trigger active", "in vehicle") && bot->IsWithinDistInMap(unit, sPlayerbotAIConfig.sightDistance))
                        return unit;
                    continue;
                }
                break;
            case 28834: //Scarlet Fleet Defender
            case 28850: //Scarlet Land Canon
            case 28856: //Scarlet Fleet Guardian
                if (AI_VALUE2(bool, "need quest objective", "12701,0"))
                {
                    if (AI_VALUE2(bool, "trigger active", "in vehicle::Scarlet Cannon") && !urand(0, 5))
                        return unit;
                    continue;
                }
            }
        }
#endif

        if (abs(bot->GetPositionZ() - unit->GetPositionZ()) > sPlayerbotAIConfig.spellDistance)
        {
            if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " ignored (to far above/below).");
            continue;
        }

        if (!bot->InBattleGround() && !CanFreeMoveValue::CanFreeTarget(ai, GuidPosition(unit))) //Do not grind mobs far away from master.
        {
            if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " ignored (out of free range).");
            continue;
        }

        if (!bot->InBattleGround() && master &&
            (ai->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) ||
             ai->HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT)) &&
            sServerFacade.GetDistance2d(master, unit) > sPlayerbotAIConfig.proximityDistance)
        {
            if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " ignored (far from master).");
            continue;
        }

        // One that is at it already comes anyway.
        const int levelsAbove = bot->GetGroup() || unit->GetVictim() == bot ? 4 : MAX_LEVELS_ABOVE_ALONE;
        if (!bot->InBattleGround() && (int)unit->GetLevel() - (int)bot->GetLevel() > levelsAbove && !unit->GetObjectGuid().IsPlayer())
        {
            if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " ignored (" + std::to_string((int)unit->GetLevel() - (int)bot->GetLevel()) + " levels above bot).");
            continue;
        }

        Creature* creature = dynamic_cast<Creature*>(unit);
        if (creature && creature->GetCreatureInfo() && creature->GetCreatureInfo()->Rank > CREATURE_ELITE_NORMAL && !AI_VALUE(bool, "can fight elite") &&
            !AI_VALUE2(bool, "trigger active", "in vehicle"))
        {
            if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " ignored (can not fight elites currently).");
            continue;
        }

        if (!AttackersValue::IsValid(unit, bot, nullptr, false, false))
        {
            if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " ignored (is pet or evading/unkillable).");
            continue;
        }

        if (!PossibleAttackTargetsValue::IsPossibleTarget(unit, bot, sPlayerbotAIConfig.sightDistance, false))
        {
            if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " ignored (tapped, cced or out of range).");
            continue;
        }

        // No experience and next to no loot, unless a quest wants it (Dig Rat Stew). One that attacks the bot is fought all the same.
        // One time in eleven they went for it until 2026-12-25.
        if (creature && creature->IsCritter() && unit->GetVictim() != bot && !AI_VALUE2(bool, "need for quest", std::to_string(unit->GetEntry())))
        {
            if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " ignored (ignore critters).");
            continue;
        }

        // The beast a Taming Rod is for counts as needed for the quest, which brought the bot here: the rod is used
        // on it (when it is not fighting), so it is not one to kill. Before 2026-12-21 hunters killed their scorpid.
        // Likewise a beast a hunter without a pet would tame.
        if ((unit->GetEntry() && NeedQuestObjectiveValue::IsStartItemTarget(bot, unit->GetEntry())) ||
            (unit->GetVictim() != bot && (TameableBeastValue::IsTameFor(bot, unit) || NeedQuestObjectiveValue::IsPocketToPick(bot, unit->GetEntry()))))
        {
            if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " ignored (to be tamed, or a quest item is to be used on it).");
            continue;
        }

        float newdistance = sServerFacade.GetDistance2d(bot, unit);

        uint32 entry = unit->GetEntry();
        bool needForQuest = false;
        if (entry)
        {
            auto cacheIt = needForQuestCache.find(entry);
            if (cacheIt != needForQuestCache.end())
            {
                needForQuest = cacheIt->second;
            }
            else
            {
                needForQuest = AI_VALUE2(bool, "need for quest", std::to_string(entry)) || TradeWork::IsHunted(bot, entry);
                needForQuestCache[entry] = needForQuest;
            }
        }

        // Nothing to learn from it: only if it starts the fight. It was one time in 51 for each creature at every look around until
        // 2026-12-31, and a fifth of all fights gave no experience.
        if (creature && !needForQuest && unit->GetVictim() != bot && creature->GetLevel() <= MaNGOS::XP::GetGrayLevel(bot->GetLevel()))
        {
            if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " ignored (gives no experience).");
            continue;
        }

        if (entry && !needForQuest)
        {
            if (urand(0, 100) < 99 && travelTargetWorking && !isGrindTravelDest)
            {
                if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                    ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " ignored (not needed for active quest).");

                continue;
            }
            else if (creature && !MaNGOS::XP::Gain(bot, creature) && urand(0, 50))
            {
                if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                    if ((AI_VALUE(bool, "travel target traveling") && typeid(*AI_VALUE(TravelTarget*, "travel target")->GetDestination()) != typeid(GrindTravelDestination)))
                        ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " ignored (not xp and not needed for quest).");

                continue;
            }
            else if (urand(0, 100) < 75)
            {
                if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                    if (AI_VALUE(bool, "travel target traveling") && typeid(*AI_VALUE(TravelTarget*, "travel target")->GetDestination()) != typeid(GrindTravelDestination))
                        ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " increased distance (not needed for quest).");

                newdistance += 20;
            }
        }

        if (needForQuest)
        {
            if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " reduced distance (needed for active quest objective).");

            newdistance *= 0.5f;
        }

        // One that is at it already comes anyway.
        float detour = 0.0f;
        if (mindCompany && unit->GetVictim() != bot)
        {
            PullRisk risk = PullRisk::Assess(ai, unit, around);
            if (risk.one > 0.3f && mayPull)
                if (SoloPull::Plan plan = SoloPull::Make(ai, unit, around, risk))
                    risk = plan.risk;
            if (risk.TooMany())
            {
                if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                    ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " ignored (too much company).");
                continue;
            }

            // Left alone if anything else will do, see below.
            if (risk.Crowded())
            {
                if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                    ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " put off (has company).");
                if (travelTargetWorking && (!crowdedResult || risk.weight < crowdedWeight) && !IsLongDetour(unit))
                {
                    crowdedResult = unit;
                    crowdedWeight = risk.weight;
                }
                continue;
            }

            detour = risk.Detour();
            newdistance += detour;
        }

        if (!bot->InBattleGround() && GetTargetingPlayerCount(unit) > assistCount)
        {
            if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
                ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " increased distance (" + std::to_string(GetTargetingPlayerCount(unit)) + " bots already targeting).");

            newdistance += GetTargetingPlayerCount(unit) * 5;
        }

        if (group)
        {
            Group::MemberSlotList const& groupSlot = group->GetMemberSlots();
            for (Group::member_citerator itr = groupSlot.begin(); itr != groupSlot.end(); itr++)
            {
                Player* member = sObjectMgr.GetPlayer(itr->guid);
                if (!member || !sServerFacade.IsAlive(member))
                    continue;

                float memberDistance = sServerFacade.GetDistance2d(member, unit);
                if (needForQuest)
                    memberDistance *= 0.5f;

                if ((!result || memberDistance < distance) && !IsLongDetour(unit))
                {
                    distance = memberDistance;
                    result = unit;
                }
            }
        }
        else
        {
            // A mob that is just nearer is taken by chance, one with much less company always.
            const bool better = newdistance < distance &&
                (detour + 20.0f < resultDetour || urand(0, abs(distance - newdistance)) > sPlayerbotAIConfig.sightDistance * 0.1);
            const bool worse = result && resultDetour + 20.0f < detour;
            if ((!result || (better && !worse)) && !IsLongDetour(unit))
            {
                distance = newdistance;
                resultDetour = detour;
                result = unit;
            }
        }
    }

    // Only on its way a bot never takes on a crowd. Where it has to be, it waits for something better to turn up, and then
    // takes the mob with the least company for a while: some quests have nothing but camps.
    if (result)
        crowdedSince = 0;
    else if (crowdedResult)
    {
        const time_t now = time(nullptr);
        if (!crowdedSince || crowdedSeen + 60 < now || crowdedSince + 240 < now)
            crowdedSince = now;
        crowdedSeen = now;
        if (crowdedSince + 30 <= now)
            result = crowdedResult;
    }

    if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
    {
        if(result)
        {
            ai->TellPlayer(GetMaster(), chat->formatWorldobject(result) + " selected.");
        }
        else
        {
            ai->TellPlayer(GetMaster(), "No grind target found.");
        }
    }

    return result;
}

// A mob on another level of a cave can be near in a straight line and far on foot. Going for it leads the bot
// away until it loses sight of the mob and returns to its route, where it sees the mob again, and so on.
bool GrindTargetValue::IsLongDetour(Unit* unit)
{
    const float straight = bot->GetDistance(unit);
    if (straight < 15.0f || bot->IsFlying() || bot->IsInWater() || unit->IsInWater() || bot->GetTransport())
        return false;

    auto known = longDetour.find(unit->GetObjectGuid());
    if (known != longDetour.end())
        return known->second;

    PathFinder path(bot);
    path.calculate(unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ());

    bool result = false;
    if (path.getPathType() & PATHFIND_NOPATH)
        result = true;
    else if (!(path.getPathType() & PATHFIND_NOT_USING_PATH))
    {
        float onFoot = 0.0f;
        const PointsArray& points = path.getPath();
        for (size_t i = 1; i < points.size(); ++i)
            onFoot += (points[i] - points[i - 1]).length();

        // What an incomplete path leaves open counts as well: it may end right below the mob.
        if (!points.empty())
            onFoot += 3.0f * (points.back() - G3D::Vector3(unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ())).length();

        result = onFoot > straight * 1.5f + 15.0f;
    }

    longDetour[unit->GetObjectGuid()] = result;
    if (result && ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
        ai->TellPlayer(GetMaster(), chat->formatWorldobject(unit) + " ignored (near, but far to walk).");

    return result;
}

int GrindTargetValue::GetTargetingPlayerCount( Unit* unit )
{
    Group* group = bot->GetGroup();
    if (!group)
        return 0;

    int count = 0;
    Group::MemberSlotList const& groupSlot = group->GetMemberSlots();
    for (Group::member_citerator itr = groupSlot.begin(); itr != groupSlot.end(); itr++)
    {
        Player *member = sObjectMgr.GetPlayer(itr->guid);
        if( !member || !sServerFacade.IsAlive(member) || member == bot)
            continue;

        PlayerbotAI* ai = member->GetPlayerbotAI();
        if ((ai && ai->GetAiObjectContext()->GetValue<ObjectGuid>("current target")->Get() == unit->GetObjectGuid()) ||
            (!ai && member->GetSelectionGuid() == unit->GetObjectGuid()))
            count++;
    }

    return count;
}