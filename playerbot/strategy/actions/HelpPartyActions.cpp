#include "playerbot/playerbot.h"
#include "HelpPartyActions.h"
#include "Movement/MoveSpline.h"
#include "UseItemAction.h"
#include "playerbot/HelpParty.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/values/QuestValues.h"
#include "Grids/GridNotifiers.h"
#include "Grids/GridNotifiersImpl.h"
#include "Grids/CellImpl.h"

using namespace ai;

// Off to a place, by the same ways as to any other goal.
static void SetErrand(PlayerbotAI* ai, WorldPosition const& place, std::string const& condition)
{
    AiObjectContext* context = ai->GetAiObjectContext();
    TravelTarget* target = AI_VALUE(TravelTarget*, "travel target");
    target->SetTarget(TemporaryTravelDestination::Create(place));
    target->SetGroupCopy(GuidPosition());
    target->SetConditions(condition.empty() ? std::vector<std::string>() : std::vector<std::string>{ condition });
    target->SetForced(true);
    target->SetStatus(TravelStatus::TRAVEL_STATUS_TRAVEL);
    RESET_AI_VALUE(GuidPosition, "rpg target");
    RESET_AI_VALUE(bool, "travel target active");
}

static bool IsErrandTo(TravelTarget* target, WorldPosition const& place)
{
    return target->GetStatus() == TravelStatus::TRAVEL_STATUS_TRAVEL && target->GetPosition() && target->GetPosition()->getMapId() == place.getMapId() &&
        target->GetPosition()->distance(place) < 1.0f;
}

bool AskForHelpAction::Execute(Event& /*event*/)
{
    const HelpParty::Need need = HelpParty::NeedOf(bot);
    if (!need)
        return false;

    ai->RunInWorldThread([need](Player* bot) { HelpParty::Form(bot, need); });
    return true;
}

static Creature* FindCreature(Player* bot, uint32 entry, float range, bool alive)
{
    Creature* found = nullptr;
    MaNGOS::NearestCreatureEntryWithLiveStateInObjectRangeCheck check(*bot, entry, alive, !alive, range);
    MaNGOS::CreatureLastSearcher<MaNGOS::NearestCreatureEntryWithLiveStateInObjectRangeCheck> searcher(found, check);
    Cell::VisitGridObjects(bot, searcher, range);
    return found;
}

bool HelpPartyAction::BringElite(HelpParty::Party const& party)
{
    HelpParty::Need const& need = party.need;

    // "attack quest summons" sees to it, and then the leader loots.
    if (FindCreature(bot, need.elite, 100.0f, true))
        return false;
    if (Creature* corpse = FindCreature(bot, need.elite, 100.0f, false))
        if (corpse->HasFlag(UNIT_DYNAMIC_FLAGS, UNIT_DYNFLAG_LOOTABLE))
            return false;

    Creature* giver = FindCreature(bot, need.giver, 100.0f, true);
    if (!giver)
    {
        if (need.place.distance(WorldPosition(bot)) > 40.0f && !IsErrandTo(AI_VALUE(TravelTarget*, "travel target"), need.place))
            SetErrand(ai, need.place, "");
        return false;
    }

    const bool isHome = giver->HasFlag(UNIT_NPC_FLAGS, UNIT_NPC_FLAG_QUESTGIVER);
    if (bot->GetQuestStatus(need.quest) == QUEST_STATUS_INCOMPLETE)
    {
        // It was taken before, and the elite has come and gone: once more.
        if (isHome && time(nullptr) - taken > 15)
        {
            ai->DropQuest(need.quest);
            return true;
        }

        if (bot->GetDistance(giver) > 12.0f)
            return MoveNear(giver, 6.0f);
        SetDuration(1000);
        return true;
    }

    if (bot->GetDistance(giver) > INTERACTION_DISTANCE - 1.0f)
        return bot->IsMoving() ? false : MoveNear(giver, 2.0f);

    // Everybody here and rested.
    bool ready = isHome;
    for (ObjectGuid guid : party.members)
    {
        Player* member = sObjectMgr.GetPlayer(guid);
        ready = ready && member && member->IsInWorld() && member->IsAlive() && !member->IsInCombat() && member->GetMapId() == bot->GetMapId() &&
            bot->GetDistance(member) < 25.0f && member->GetHealthPercent() > 85.0f &&
            (member->GetPowerType() != POWER_MANA || member->GetPower(POWER_MANA) * 100 > member->GetMaxPower(POWER_MANA) * 85);
    }

    if (ready)
    {
        WorldPacket packet(CMSG_QUESTGIVER_ACCEPT_QUEST);
        packet << giver->GetObjectGuid();
        packet.rpos(0);
        ai->DoSpecificAction("accept all quests", Event("rpg action", packet), true);
        if (bot->GetQuestStatus(need.quest) == QUEST_STATUS_INCOMPLETE)
        {
            taken = time(nullptr);
            sLog.outString("[HelpParty] %s takes %s", bot->GetName(), sObjectMgr.GetQuestTemplate(need.quest)->GetTitle().c_str());
        }
    }

    SetDuration(1000);
    return true;
}

bool HelpPartyAction::Execute(Event& /*event*/)
{
    const std::optional<HelpParty::Party> party = HelpParty::Of(bot->GetObjectGuid());
    if (!party)
        return false;

    const bool isLeader = party->leader == bot->GetObjectGuid();
    const time_t now = time(nullptr);
    std::string over;
    bool allHere = true;
    for (ObjectGuid guid : party->members)
    {
        Player* member = sObjectMgr.GetPlayer(guid);
        if (!member || !bot->GetGroup() || !bot->GetGroup()->IsMember(guid))
            over = "a member is gone";
        else if (!member->IsInWorld() || member->GetMapId() != party->meeting.getMapId() || !member->IsAlive() ||
            party->meeting.distance(WorldPosition(member)) > HelpParty::MEETING_RANGE * 1.5f)
            allHere = false;
    }

    // Done, they first walk out together: a healer left alone in Gallywix's tower was killed by the next Lookouts.
    const bool walksOut = isLeader && party->gathered && !party->need.giver && bot->GetQuestStatus(party->need.quest) == QUEST_STATUS_COMPLETE &&
        party->need.place.distance(WorldPosition(bot)) < HelpParty::OUT_OF_DANGER;

    const bool notTaken = party->need.giver && bot->GetQuestStatus(party->need.quest) == QUEST_STATUS_NONE;
    if (over.empty() && isLeader && !walksOut && !notTaken && bot->GetQuestStatus(party->need.quest) != QUEST_STATUS_INCOMPLETE)
        over = bot->GetQuestStatus(party->need.quest) == QUEST_STATUS_COMPLETE ? "the quest is done" : "the quest is gone";
    if (over.empty() && party->deaths >= HelpParty::MOST_DEATHS)
        over = "too many deaths";
    if (over.empty() && !party->gathered && now - party->started > HelpParty::TIME_TO_GATHER)
        over = "not everybody came";
    if (over.empty() && now - party->started > HelpParty::TIME_IN_ALL)
        over = "it took too long";

    if (!over.empty())
    {
        ai->RunInWorldThread([leader = party->leader, over](Player* /*bot*/) { HelpParty::Dissolve(leader, over); });
        return true;
    }

    TravelTarget* target = AI_VALUE(TravelTarget*, "travel target");
    if (!party->gathered)
    {
        if (isLeader && allHere)
        {
            sLog.outString("[HelpParty] %s and the helpers have met and set out", bot->GetName());
            HelpParty::SetGathered(bot->GetObjectGuid());
            return true;
        }

        if (party->meeting.getMapId() != bot->GetMapId() || party->meeting.distance(WorldPosition(bot)) > HelpParty::MEETING_RANGE)
        {
            if (!IsErrandTo(target, party->meeting))
                SetErrand(ai, party->meeting, "help party gathers");
            return false; // The way itself is up to "move to travel target".
        }

        // Here they wait.
        if (bot->IsMoving())
            ai->StopMoving();
        SetDuration(2000);
        return true;
    }

    // The leader does the quest and nothing else, and the helpers follow.
    if (isLeader && party->need.giver)
    {
        if (!bot->IsInCombat() && BringElite(*party))
            return true;
    }
    else if (walksOut)
    {
        if (!IsErrandTo(target, party->meeting))
            SetErrand(ai, party->meeting, "help party walks out");
    }
    else if (target->IsForced())
    {
        target->SetForced(false);
        sTravelMgr.SetNullTravelTarget(target);
        RESET_AI_VALUE(bool, "travel target active");
    }
    if (isLeader && AI_VALUE(focusQuestTravelList, "focus travel target").empty())
    {
        SET_AI_VALUE(focusQuestTravelList, "focus travel target", focusQuestTravelList({ party->need.quest }));
        context->ClearValues("no active travel destinations");
        RESET_AI_VALUE(bool, "has focus travel target");
    }

    if (!isLeader || bot->IsInCombat())
        return false;

    // Nobody is left behind. The first party strung out over 130 yards, and the tank and the healer got into fights of their own.
    Player* last = nullptr;
    float distance = bot->IsMoving() ? 25.0f : 12.0f;
    for (ObjectGuid guid : party->members)
    {
        Player* member = sObjectMgr.GetPlayer(guid);
        if (!member || member == bot || !member->IsInWorld() || member->GetMapId() != bot->GetMapId())
            continue;

        // On another floor it is farther than it looks.
        const float away = bot->GetDistance(member) + 2.0f * std::abs(bot->GetPositionZ() - member->GetPositionZ());
        if (away > distance)
        {
            last = member;
            distance = away;
        }
    }

    if (!last)
        return false;

    if (last->IsAlive() && (last->IsInCombat() || distance > 60.0f))
        return MoveNear(last, 5.0f);

    if (bot->IsMoving())
        ai->StopMoving();
    SetDuration(1000);
    return true;
}

bool PractiseLocksAction::isUseful()
{
    if (bot->GetGroup())
        return false;

    return !AI_VALUE(bool, "travel target active") && AI_VALUE(TravelTarget*, "travel target")->GetStatus() != TravelStatus::TRAVEL_STATUS_PREPARE;
}

bool PractiseLocksAction::Execute(Event& /*event*/)
{
    const WorldPosition boxes = NeedsLockPracticeValue::Boxes(bot);
    if (!boxes)
        return false;

    SetErrand(ai, boxes, "needs lock practice");
    // On arrival it is busy with the boxes for some minutes, and then looks again.
    AI_VALUE(TravelTarget*, "travel target")->SetForced(false);
    AI_VALUE(TravelTarget*, "travel target")->SetExpireIn(30 * MINUTE * IN_MILLISECONDS);
    return true;
}

// He is not there, or somebody else has just emptied his pockets. Lanthir and Kittleblezz waited on the very spot where Sethir
// the Ancient appears, and killed him each time he came back (2026-12-27): most of all for want of stealth, but that close
// a hidden one is seen too. So they wait some yards off, from where he can be reached.
bool PickPocketAction::WaitOutOfReach(TravelTarget* goal)
{
    static constexpr float NEAREST = 10.0f, FURTHEST = 18.0f;
    if (!goal->GetPosition())
        return false;

    const WorldPosition place = *goal->GetPosition();
    const WorldPosition here(bot);
    if (here.distance(place) > FURTHEST || (goal->GetStatus() != TravelStatus::TRAVEL_STATUS_WORK && !here.canPathTo(place, bot)))
        return false; // Still on the way

    if (goal->GetStatus() != TravelStatus::TRAVEL_STATUS_WORK)
        goal->SetStatus(TravelStatus::TRAVEL_STATUS_WORK);

    if (here.distance(place) < NEAREST && !bot->IsMoving())
        for (uint32 direction = 0; direction < 12; ++direction)
        {
            const float angle = place.getAngleTo(here) + (direction % 2 ? 1.0f : -1.0f) * ((direction + 1) / 2) * M_PI_F / 6.0f;
            const float distance = (NEAREST + FURTHEST) / 2.0f;
            float x = place.getX() + std::cos(angle) * distance, y = place.getY() + std::sin(angle) * distance, z = place.getZ() + 2.0f;
            bot->UpdateAllowedPositionZ(x, y, z);
            const WorldPosition spot(place.getMapId(), x, y, z);
            if (std::fabs(z - place.getZ()) < 8.0f && !spot.isInWater() && here.canPathTo(spot, bot) && MoveTo(spot.getMapId(), x, y, z, false, false))
                return true;
        }

    // Standing still is the point here, so it must not count as being stuck.
    RESET_AI_VALUE(WorldPosition, "current position");
    RESET_AI_VALUE(uint32, "progress");
    SetDuration(1000);
    return true;
}

bool PickPocketAction::Execute(Event& /*event*/)
{
    static constexpr uint32 PICK_POCKET = 921;
    Creature* target = NeedQuestObjectiveValue::PocketToPick(bot);
    if (!target && !NeedQuestObjectiveValue::IsSneakingUp(bot))
        return false;

    if (!bot->HasStealthAura())
    {
        ai->StopMoving();
        if (bot->IsMounted())
            ai->Unmount();
        SetDuration(1500);
        ai->CastSpell("stealth", bot);
        return true; // Also while stealth is not ready: it waits out of sight.
    }

    if (!target)
        return WaitOutOfReach(AI_VALUE(TravelTarget*, "travel target"));

    // Whether it is in reach only the spell knows: by the measures of a blow it can be, and each try fails. So he walks on
    // until one succeeds.
    if (bot->CanReachWithMeleeAttack(target))
    {
        if (!bot->IsMoving())
            sServerFacade.SetFacingTo(bot, target);
        const SpellCastResult result = bot->CastSpell(target, PICK_POCKET, TRIGGERED_NONE);
        if (result != SPELL_CAST_OK && result != SPELL_FAILED_OUT_OF_RANGE)
            sLog.outString("[PickPocket] %s can't rob %s: %u", bot->GetName(), target->GetName(), uint32(result));
        if (result == SPELL_CAST_OK)
        {
            sLog.outString("[PickPocket] %s robs %s", bot->GetName(), target->GetName());
            ai->StopMoving();
            SetDuration(2000);
            return true;
        }
    }

    // Often it walks on, not much slower than a thief who sneaks: going again and again to where it was, Lanthir stayed a few
    // yards behind Sethir the Ancient until that one turned round and saw him (2026-12-27). So he goes to where it will be.
    float x, y, z;
    target->GetClosePoint(x, y, z, bot->GetObjectBoundingRadius(), 0.5f, M_PI_F);
    if (target->IsMoving() && !target->movespline->Finalized())
    {
        // Its orientation is still the one it had before it walked off
        const Movement::Vector3 goal = target->movespline->CurrentDestination();
        const float left = std::hypot(goal.x - target->GetPositionX(), goal.y - target->GetPositionY());
        const float seconds = std::min(bot->GetDistance(target) / std::max(bot->GetSpeed(MOVE_RUN), 1.0f) + 1.0f, 4.0f);
        const float part = left > 0.1f ? std::min(target->GetSpeedInMotion() * seconds / left, 1.0f) : 1.0f;
        x = target->GetPositionX() + (goal.x - target->GetPositionX()) * part;
        y = target->GetPositionY() + (goal.y - target->GetPositionY()) * part;
        z = target->GetPositionZ() + (goal.z - target->GetPositionZ()) * part;
    }
    // The common way to move stops short of a goal this near
    if (bot->IsWithinDistInMap(target, 15.0f) && ai->CanMove() && !bot->IsInWater())
        bot->GetMotionMaster()->MovePoint(0, x, y, z, FORCED_MOVEMENT_RUN);
    else if (!MoveTo(target->GetMapId(), x, y, z, false, false))
        return false;
    SetDuration(300);
    return true;
}

bool WinOverQuestTakerAction::Execute(Event& /*event*/)
{
    Creature* taker = NeedQuestObjectiveValue::ToWinOver(bot);
    if (!taker)
        return false;

    if (sServerFacade.IsHostileTo(taker, bot))
    {
        ai->StopMoving();
        sServerFacade.SetFacingTo(bot, taker);
        if (SpellEntry const* flare = sServerFacade.LookupSpellInfo(NeedQuestObjectiveValue::FLARE))
            bot->CastSpell(taker, flare, TRIGGERED_NONE);
        SetDuration(1500);
        return true;
    }

    if (!bot->IsWithinDistInMap(taker, INTERACTION_DISTANCE))
        return MoveTo(taker->GetMapId(), taker->GetPositionX(), taker->GetPositionY(), taker->GetPositionZ(), false, false);

    ai->StopMoving();
    sServerFacade.SetFacingTo(bot, taker);
    if (!taker->HasFlag(UNIT_NPC_FLAGS, UNIT_NPC_FLAG_QUESTGIVER))
    {
        if (EmotesTextEntry const* salute = sEmotesTextStore.LookupEntry(TEXTEMOTE_SALUTE))
            bot->HandleEmote(salute->textid);
        if (taker->AI())
            taker->AI()->ReceiveEmote(bot, TEXTEMOTE_SALUTE);
        SetDuration(1500);
        return true;
    }

    const bool handIn = !bot->GetQuestRewardStatus(NeedQuestObjectiveValue::DEEP_COVER);
    WorldPacket packet(handIn ? CMSG_QUESTGIVER_COMPLETE_QUEST : CMSG_QUESTGIVER_ACCEPT_QUEST);
    packet << taker->GetObjectGuid();
    packet.rpos(0);
    SetDuration(1500);
    return ai->DoSpecificAction(handIn ? "talk to quest giver" : "accept all quests", Event("rpg action", packet), true);
}
