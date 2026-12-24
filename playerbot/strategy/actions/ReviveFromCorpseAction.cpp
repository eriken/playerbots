
#include "playerbot/playerbot.h"
#include "ReviveFromCorpseAction.h"
#include "playerbot/PlayerbotFactory.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/FleeManager.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/values/DeadValues.h"

using namespace ai;

bool ReviveFromCorpseAction::Execute(Event& event)
{
    Player* requester = event.getOwner() ? event.getOwner() : GetMaster();
    Player* master = ai->GetGroupMaster();
    Corpse* corpse = bot->GetCorpse();

    // follow master when master revives
    WorldPacket& p = event.getPacket();
    if (!p.empty() && p.GetOpcode() == CMSG_RECLAIM_CORPSE && master && !corpse && sServerFacade.IsAlive(bot))
    {
        if (sServerFacade.IsDistanceLessThan(AI_VALUE2(float, "distance", "master target"), sPlayerbotAIConfig.farDistance))
        {
            std::string defaultMovementStrategy = ai->GetDefaultMovementStrategy();

            if (!ai->HasStrategy(defaultMovementStrategy, BotState::BOT_STATE_NON_COMBAT))
            {
                ai->TellPlayerNoFacing(requester, "Welcome back!", PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
                ai->ChangeStrategy("+" + defaultMovementStrategy + ",-stay", BotState::BOT_STATE_NON_COMBAT);
                return true;
            }
        }
    }

    if (!corpse)
        return false;

    if (corpse->GetGhostTime() + bot->GetCorpseReclaimDelay(corpse->GetType() == CORPSE_RESURRECTABLE_PVP) > time(nullptr))
        return false;

    if (master)
    {
        //Revive with master.
        if (bot != master && sServerFacade.UnitIsDead(master) && master->GetCorpse() && sServerFacade.IsDistanceLessThan(AI_VALUE2(float, "distance", "master target"), sPlayerbotAIConfig.farDistance))
            return false;
    }

    sLog.outDetail("Bot #%d %s:%d <%s> revives at body", bot->GetGUIDLow(), bot->GetTeam() == ALLIANCE ? "A" : "H", bot->GetLevel(), bot->GetName());

    ai->StopMoving();
    WorldPacket packet(CMSG_RECLAIM_CORPSE);
    packet << bot->GetObjectGuid();
    bot->GetSession()->HandleReclaimCorpseOpcode(packet);

    sPlayerbotAIConfig.logEvent(ai, "ReviveFromCorpseAction");

    return true;
}

float FindCorpseAction::Room(const WorldPosition& place)
{
    float room = 30.0f; // More makes no difference
    for (auto const& [unit, reach] : attackers)
        room = std::min(room, place.distance(unit) - reach);
    return room;
}

void FindCorpseAction::LookAround()
{
    // The lists of possible targets are for the living: a ghost has next to nothing in them.
    std::list<Unit*> units;
    MaNGOS::AnyUnitInObjectRangeCheck check(bot, 100.0f);
    MaNGOS::UnitListSearcher<MaNGOS::AnyUnitInObjectRangeCheck> searcher(units, check);
    Cell::VisitAllObjects(bot, searcher, 100.0f);

    attackers.clear();
    for (Unit* unit : units)
        if (unit->IsCreature() && unit->IsAlive() && sServerFacade.IsHostileTo(unit, bot) &&
            !(static_cast<Creature*>(unit)->GetCreatureInfo()->ExtraFlags & CREATURE_EXTRA_FLAG_NO_AGGRO_ON_SIGHT))
            attackers.push_back({ WorldPosition(unit), unit->GetAttackDistance(bot) });
}

WorldPosition FindCorpseAction::SafestSpot(const WorldPosition& body, float reach)
{
    std::vector<std::pair<float, WorldPosition>> spots = { { Room(body), body } };
    for (float distance : { reach / 3.0f, reach * 2.0f / 3.0f, reach - 2.0f })
        for (uint32 direction = 0; direction < 12; ++direction)
        {
            const float angle = direction * M_PI_F / 6.0f;
            float x = body.getX() + std::cos(angle) * distance, y = body.getY() + std::sin(angle) * distance, z = body.getZ() + 2.0f;
            bot->UpdateAllowedPositionZ(x, y, z);
            const WorldPosition spot(body.getMapId(), x, y, z);
            if (std::fabs(z - body.getZ()) < 10.0f && !spot.isInWater() && body.distance(spot) < reach)
                spots.push_back({ Room(spot), spot });
        }

    // The roomiest one that can be walked to
    std::stable_sort(spots.begin(), spots.end(), [](auto const& a, auto const& b) { return a.first > b.first; });
    uint32 tries = 6;
    for (auto const& [room, spot] : spots)
    {
        if (spot == body || (tries && body.canPathTo(spot, bot)))
            return spot;
        if (tries)
            --tries;
    }
    return body;
}

bool FindCorpseAction::Execute(Event& event)
{
    if (bot->InBattleGround())
        return false;

    Corpse* corpse = bot->GetCorpse();
    if (!corpse)
        return false;

    Player* master = ai->GetGroupMaster();
    if (master)
    {
        if (!master->GetPlayerbotAI() && sServerFacade.IsDistanceLessThan(AI_VALUE2(float, "distance", "master target"), sPlayerbotAIConfig.farDistance))
        {
            return false;
        }
    }

    WorldPosition botPos(bot), corpsePos(corpse), moveToPos = corpsePos, masterPos(master);
    float reclaimDist = CORPSE_RECLAIM_RADIUS - 5.0f;
    float corpseDist = botPos.distance(corpsePos);

    if (!corpsePos) //Corpse is at 0,0,0,0
        return false;

    //If player fell through terrain move corpse to player position.
    if (bot->isRealPlayer() && botPos.getMapId() == moveToPos.getMapId())
    {
        //Try to correct the position upward.
        if (!moveToPos.ClosestCorrectPoint(5.0f, 500.0f, bot->GetInstanceId()))
        {
            //Revive in place.
            corpse->Relocate(botPos.getX(), botPos.getY(), botPos.getZ());
            corpsePos = corpse;
            corpseDist = botPos.distance(corpsePos);
        }
        else
        {
            corpse->Relocate(moveToPos.getX(), moveToPos.getY(), moveToPos.getZ());
            corpsePos = corpse;
            corpseDist = botPos.distance(corpsePos);
        }
    }

    const int64 deadTime = time(nullptr) - corpse->GetGhostTime();

    bool moveToMaster = master && master != bot && masterPos.fDist(corpsePos) < reclaimDist;

    if (moveToMaster)
    {
        if (corpseDist < reclaimDist && botPos.fDist(masterPos) < sPlayerbotAIConfig.spellDistance) //We are near master.
            return false;
        if (corpseDist < sPlayerbotAIConfig.reactDistance)
            moveToPos = masterPos;
    }
    else if (corpseDist < reclaimDist + 10.0f && botPos.getMapId() == corpsePos.getMapId())
    {
        // Near enough to see who stands around the body: go to the safest spot from which it can be reclaimed, and get up there
        // when nothing would attack. Creatures wander, so wait a little for a better moment, but not forever.
        LookAround();
        WorldPosition& spot = ai->ghostPlan.spot;
        if (!spot)
            spot = SafestSpot(corpsePos, reclaimDist);

        if (botPos.distance(spot) < 5.0f)
        {
            time_t& waitsSince = ai->ghostPlan.waitsSince;
            if (!waitsSince)
                waitsSince = time(nullptr);

            if (Room(botPos) > 0.0f || time(nullptr) - waitsSince > 90)
                return false;

            const WorldPosition better = SafestSpot(corpsePos, reclaimDist);
            if (Room(better) < Room(botPos) + 5.0f || botPos.distance(better) < 5.0f)
                return true;

            spot = better;
        }
        moveToPos = spot;
    }

    //Actual mobing part.
    bool moved = false;

    if (!ai->AllowActivity(DETAILED_MOVE_ACTIVITY) && !ai->HasPlayerNearby(moveToPos))
    {
        uint32 delay = sServerFacade.GetDistance2d(bot, corpse) / bot->GetSpeed(MOVE_RUN); //Time a bot would take to travel to it's corpse.
        delay = std::min(delay, uint32(10 * MINUTE)); //Cap time to get to corpse at 10 minutes.

        if (deadTime > delay)
        {
            bot->GetMotionMaster()->Clear();
            PlayerbotAI::TeleportSafe(bot, moveToPos.getMapId(), moveToPos.getX(), moveToPos.getY(), moveToPos.getZ(), 0);
            if (bot->isRealPlayer())
                bot->SendHeartBeat();
        }

        moved = true;
    }
    else
    {
#ifndef MANGOSBOT_ZERO
        if (bot->IsMovingIgnoreFlying())
            moved = true;
#else
        if (bot->IsMoving())
            moved = true;
#endif
        else
        {

            moved = MoveTo(moveToPos.getMapId(), moveToPos.getX(), moveToPos.getY(), moveToPos.getZ(), false, false);

            //We could not move to the corpse. Try the spirit healer instead, but not for a single failed step.
            time_t& noWaySince = ai->ghostPlan.noWaySince;
            if (moved)
                noWaySince = 0;
            else
            {
                ai->ghostPlan.spot = WorldPosition();
                if (!noWaySince)
                    noWaySince = time(nullptr);
                else if (time(nullptr) - noWaySince > 20 && !ai->HasActivePlayerMaster())
                {
                    ai->ghostPlan.toHealer = true;
                    moved = ai->DoSpecificAction("spirit healer", Event(), true);
                }
            }
        }
    }

    return moved;
}

bool FindCorpseAction::isUseful()
{
    if (bot->InBattleGround())
        return false;

    return bot->GetCorpse();
}

bool SpiritHealerAction::Execute(Event& event)
{
    Player* requester = event.getOwner() ? event.getOwner() : GetMaster();
    Corpse* corpse = bot->GetCorpse();
    if (!corpse)
    {
        ai->TellPlayerNoFacing(requester, "I am not a spirit");
        return false;
    }

    uint32 dCount = AI_VALUE(uint32, "death count");
    GuidPosition grave = AI_VALUE(GuidPosition, "best graveyard");

    //something went wrong
    if (!grave)
    {
        //prevent doing weird stuff OR GOING TO 0,0,0
        sLog.outDetail(
            "ERROR: no graveyard in SpiritHealerAction for bot #%d %s:%d <%s>, evacuating to prevent weird behavior",
            bot->GetGUIDLow(),
            bot->GetTeam() == ALLIANCE ? "A" : "H",
            bot->GetLevel(),
            bot->GetName()
        );
        ai->DoSpecificAction("repop");
        return false;
    }

    if (grave && grave.fDist(bot) < sPlayerbotAIConfig.sightDistance)
    {
        bool foundSpiritHealer = false;
        std::list<ObjectGuid> npcs = AI_VALUE(std::list<ObjectGuid>, "nearest npcs");
        for (std::list<ObjectGuid>::iterator i = npcs.begin(); i != npcs.end(); i++)
        {
            Unit* unit = ai->GetUnit(*i);
            if (unit && unit->HasFlag(UNIT_NPC_FLAGS, UNIT_NPC_FLAG_SPIRITHEALER))
            {
                foundSpiritHealer = true;
                break;
            }
        }

        if (!foundSpiritHealer)
        {
            sLog.outDetail("Bot #%d %s:%d <%s> can't find a spirit healer", bot->GetGUIDLow(), bot->GetTeam() == ALLIANCE ? "A" : "H", bot->GetLevel(), bot->GetName());
            ai->TellPlayerNoFacing(requester, "Cannot find any spirit healer nearby");
        }


        sLog.outDetail("Bot #%d %s:%d <%s> revives at spirit healer", bot->GetGUIDLow(), bot->GetTeam() == ALLIANCE ? "A" : "H", bot->GetLevel(), bot->GetName());
        PlayerbotChatHandler ch(bot);
        bot->ResurrectPlayer(0.5f, !ai->HasCheat(BotCheatMask::repair));
        bot->DurabilityLossAll(0.25f, true);

        bot->SpawnCorpseBones();
        bot->SaveToDB();
        context->GetValue<ObjectGuid>("current target")->Set(ObjectGuid());
        bot->SetSelectionGuid(ObjectGuid());
        ai->TellPlayer(requester, BOT_TEXT("hello"), PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
        sPlayerbotAIConfig.logEvent(ai, "ReviveFromSpiritHealerAction");

        return true;
    }

    bool shouldTeleportToGY = false;

    const int64 deadTime = time(nullptr) - corpse->GetGhostTime();

    // Prevent taking too long to go to corpse (10 mins)
    // no need to wait longer, because bot is probably stuck in navigating issues
    shouldTeleportToGY = deadTime > uint32(10 * MINUTE);

    // Check if we can teleport to the graveyard when nobody is looking
    if (!shouldTeleportToGY && !ai->AllowActivity(DETAILED_MOVE_ACTIVITY) && !ai->HasPlayerNearby(WorldPosition(grave)))
    {
        //Time a bot would take to travel to it's corpse.
        uint32 delay = sServerFacade.GetDistance2d(bot, corpse) / bot->GetSpeed(MOVE_RUN);
        //Cap time to get to corpse at 10 minutes.
        delay = std::min(delay, uint32(10 * MINUTE));

        shouldTeleportToGY = deadTime > delay;
    }

    if (ai->HasStrategy("debug move", BotState::BOT_STATE_NON_COMBAT))
    {
        std::ostringstream out;
        out << "Moving towards graveyard.";
        ai->TellPlayerNoFacing(GetMaster(), out);
    }

    if (shouldTeleportToGY)
    {
        bot->GetMotionMaster()->Clear();
        PlayerbotAI::TeleportSafe(bot, grave.getMapId(), grave.getX(), grave.getY(), grave.getZ(), 0);
        if (bot->isRealPlayer())
            bot->SendHeartBeat();
        return true;
    }
    else
    {
        return MoveTo(grave.getMapId(), grave.getX(), grave.getY(), grave.getZ(), false, false);
    }
}

bool SpiritHealerAction::isUseful()
{
    if (bot->InBattleGround())
        return false;

    return bot->HasFlag(PLAYER_FLAGS, PLAYER_FLAGS_GHOST);
}
