#include "playerbot/playerbot.h"
#include "HelpPartyActions.h"
#include "UseItemAction.h"
#include "playerbot/HelpParty.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/values/QuestValues.h"

using namespace ai;

// Off to a place, by the same ways as to any other goal.
static void SetErrand(PlayerbotAI* ai, WorldPosition const& place, std::string const& condition)
{
    AiObjectContext* context = ai->GetAiObjectContext();
    TravelTarget* target = AI_VALUE(TravelTarget*, "travel target");
    target->SetTarget(TemporaryTravelDestination::Create(place));
    target->SetGroupCopy(GuidPosition());
    target->SetConditions({ condition });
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
    const bool walksOut = isLeader && party->gathered && bot->GetQuestStatus(party->need.quest) == QUEST_STATUS_COMPLETE &&
        party->need.place.distance(WorldPosition(bot)) < HelpParty::OUT_OF_DANGER;

    if (over.empty() && isLeader && !walksOut && bot->GetQuestStatus(party->need.quest) != QUEST_STATUS_INCOMPLETE)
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
    if (walksOut)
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
    {
        // Not there yet, or there before him.
        if (AI_VALUE(TravelTarget*, "travel target")->GetStatus() != TravelStatus::TRAVEL_STATUS_WORK)
            return false;
        SetDuration(2000);
        return true;
    }

    if (bot->IsWithinDistInMap(target, INTERACTION_DISTANCE - 1.0f))
    {
        ai->StopMoving();
        sServerFacade.SetFacingTo(bot, target);
        bot->CastSpell(target, PICK_POCKET, TRIGGERED_NONE);
        SetDuration(2000);
        return true;
    }

    float x, y, z;
    target->GetClosePoint(x, y, z, bot->GetObjectBoundingRadius(), 2.0f, M_PI_F);
    return MoveTo(target->GetMapId(), x, y, z, false, false);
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
