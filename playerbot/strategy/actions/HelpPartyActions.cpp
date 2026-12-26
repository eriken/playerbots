#include "playerbot/playerbot.h"
#include "HelpPartyActions.h"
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
