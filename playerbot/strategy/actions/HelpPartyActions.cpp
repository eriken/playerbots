#include "playerbot/playerbot.h"
#include "HelpPartyActions.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/values/QuestValues.h"

using namespace ai;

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
