
#include "playerbot/playerbot.h"
#include "GossipHelloAction.h"
#include "playerbot/strategy/values/QuestValues.h"

#include "playerbot/ServerFacade.h"
#include "AI/ScriptDevAI/ScriptDevAIMgr.h"


using namespace ai;

bool GossipHelloAction::Execute(Event& event)
{
	ObjectGuid guid;

    Player* requester = event.getOwner() ? event.getOwner() : GetMaster();
	WorldPacket &p = event.getPacket();
	if (p.empty())
	{
		if (requester)
			guid = requester->GetSelectionGuid();
	}
	else
	{
		p.rpos(0);
		p >> guid;
	}

	if (!guid)
		return false;

	Creature *pCreature = bot->GetNPCIfCanInteractWith(guid, UNIT_NPC_FLAG_NONE);
	if (!pCreature)
	{
		DEBUG_LOG("[PlayerbotMgr]: HandleMasterIncomingPacket - Received  CMSG_GOSSIP_HELLO %s not found or you can't interact with him.", guid.GetString().c_str());
		return false;
	}

	// One of our quests wants a salute, a dance or the like in front of this creature.
	const uint32 emoteQuest = event.getSource().find("rpg action") == 0 ? NeedQuestObjectiveValue::NeededGossipEventQuest(bot, pCreature->GetEntry()) : 0;
	if (const uint32 textEmote = emoteQuest ? NeedQuestObjectiveValue::EmoteToEvent(emoteQuest, pCreature->GetEntry()) : 0)
	{
		// Doc Mixilpixil only examines those who took his quest in the last three minutes, and has no quests to give meanwhile. If he
		// has, it is too late, and the quest has to be taken again: five rogues carried it and the Touch of Zanzil for days (2026-12-27).
		if (textEmote == TEXTEMOTE_LAYDOWN && pCreature->HasFlag(UNIT_NPC_FLAGS, UNIT_NPC_FLAG_QUESTGIVER) && pCreature->HasQuest(emoteQuest))
		{
			ai->DropQuest(emoteQuest);
			WorldPacket accept(CMSG_QUESTGIVER_ACCEPT_QUEST);
			accept << guid << emoteQuest << uint32(0);
			bot->GetSession()->HandleQuestgiverAcceptQuestOpcode(accept);
			SetDuration(6000); // He begins after four seconds
			return true;
		}

		sServerFacade.SetFacingTo(bot, pCreature);
		if (EmotesTextEntry const* text = sEmotesTextStore.LookupEntry(textEmote))
		{
			if (textEmote == TEXTEMOTE_LAYDOWN) // A client lies down by itself
			{
				ai->StopMoving();
				bot->SetStandState(UNIT_STAND_STATE_SLEEP);
				SetDuration(18000); // The examination
			}
			else
				bot->HandleEmote(text->textid);
		}
		if (pCreature->AI())
			pCreature->AI()->ReceiveEmote(bot, textEmote);
		return true;
	}

	GossipMenuItemsMapBounds pMenuItemBounds = sObjectMgr.GetGossipMenuItemsMapBounds(pCreature->GetCreatureInfo()->GossipMenuId);
	if (pMenuItemBounds.first == pMenuItemBounds.second)
		return false;

    std::string text = event.getParam();
	int menuToSelect = -1;
    if (event.getSource().find("rpg action") == 0)
    {
        Creature* pCreature = bot->GetNPCIfCanInteractWith(guid, UNIT_NPC_FLAG_NONE);

        if (pCreature)
        {
            if (!sScriptDevAIMgr.OnGossipHello(bot, pCreature))
            {
                bot->PrepareGossipMenu(pCreature, pCreature->GetDefaultGossipMenuId());
            }
        }

        // Talking to this creature is a step of one of our quests (Great Bear Spirit): follow its options there.
        if (uint32 questId = pCreature ? NeedQuestObjectiveValue::NeededGossipEventQuest(bot, pCreature->GetEntry()) : 0)
        {
            for (uint32 step = 0; step < 6 && NeedQuestObjectiveValue::NeededGossipEventQuest(bot, pCreature->GetEntry()); ++step)
            {
                int32 option = NeedQuestObjectiveValue::GossipOptionToEvent(bot, questId);
                if (option < 0)
                    break;

                ProcessGossip(nullptr, guid, option, true);

                // What it gives comes a moment later.
                if (questId == NeedQuestObjectiveValue::PLUNDERING)
                    break;
            }
        }
        else
            ProcessGossip(requester, guid, -1);
    }
	else if (text.empty())
	{
        WorldPacket p1;
        p1 << guid;
        bot->GetSession()->HandleGossipHelloOpcode(p1);
        sServerFacade.SetFacingTo(bot, pCreature);

        std::ostringstream out; out << "--- " << pCreature->GetName() << " ---";
        ai->TellPlayerNoFacing(requester, out.str());

        TellGossipMenus(requester);
	}
	else if (!bot->GetPlayerMenu())
	{
	    ai->TellPlayerNoFacing(requester, "I need to talk first");
	    return false;
	}
	else
	{
	    menuToSelect = atoi(text.c_str());
	    if (menuToSelect > 0) menuToSelect--;
        ProcessGossip(requester, guid, menuToSelect);
	}

	bot->TalkedToCreature(pCreature->GetEntry(), pCreature->GetObjectGuid());
	return true;
}

void GossipHelloAction::TellGossipText(Player* requester, uint32 textId)
{
    if (!textId)
        return;

    GossipText const* text = sObjectMgr.GetGossipText(textId);
    if (text)
    {
        for (int i = 0; i < MAX_GOSSIP_TEXT_OPTIONS; i++)
        {
            std::string text0 = text->Options[i].Text_0;
            if (!text0.empty()) ai->TellPlayerNoFacing(requester, text0);
            std::string text1 = text->Options[i].Text_1;
            if (!text1.empty()) ai->TellPlayerNoFacing(requester, text1);
        }
    }
}

void GossipHelloAction::TellGossipMenus(Player* requester)
{
    if (!bot->GetPlayerMenu())
        return;

     GossipMenu& menu = bot->GetPlayerMenu()->GetGossipMenu();

     if (requester)
     {
         Creature* pCreature = bot->GetNPCIfCanInteractWith(requester->GetSelectionGuid(), UNIT_NPC_FLAG_NONE);

         if (pCreature)
         {
             uint32 textId = bot->GetGossipTextId(menu.GetMenuId(), pCreature);
             TellGossipText(requester, textId);
         }
     }

    for (unsigned int i = 0; i < menu.MenuItemCount(); i++)
    {
        GossipMenuItem const& item = menu.GetItem(i);
        std::ostringstream out; out << "[" << (i+1) << "] " << item.m_gMessage;
        ai->TellPlayerNoFacing(requester, out.str());
    }
}

bool GossipHelloAction::ProcessGossip(Player* requester, ObjectGuid creatureGuid, int menuToSelect, bool silent)
{
    GossipMenu& menu = bot->GetPlayerMenu()->GetGossipMenu();

    bool noFeedback = silent || (menuToSelect == -1);

    int actualMenuToSelect = menuToSelect;

    if (actualMenuToSelect == -1)
    {
        actualMenuToSelect = urand(0, menu.MenuItemCount() - 1);
    }

    if (actualMenuToSelect >= 0 && (unsigned int)actualMenuToSelect >= menu.MenuItemCount())
    {
        ai->TellError(requester, "Unknown gossip option");
        return false;
    }
    GossipMenuItem const& item = menu.GetItem(actualMenuToSelect);
    WorldPacket p;
    std::string code;
    p << creatureGuid;
#ifdef MANGOSBOT_ZERO
    p << actualMenuToSelect;
#else
    p << menu.GetMenuId() << actualMenuToSelect;
#endif
    p << code;
    bot->GetSession()->HandleGossipSelectOptionOpcode(p);

    if(!noFeedback)
        TellGossipMenus(requester);
    return true;
}
