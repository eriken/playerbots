
#include "playerbot/playerbot.h"
#include "QuestValues.h"
#include "SharedValueContext.h"
#include "ItemUsageValue.h"
#include "NearestGameObjects.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/HelpParty.h"
#include "playerbot/TripDanger.h"
#include "playerbot/strategy/deathknight/DKActions.h"
#include "playerbot/ServerFacade.h"
#include "Server/SQLStorages.h"
#include "Grids/GridNotifiers.h"
#include "Grids/GridNotifiersImpl.h"
#include "Grids/CellImpl.h"
#include "DBScripts/ScriptMgr.h"
#include "AI/EventAI/CreatureEventAI.h"
#include "AI/EventAI/CreatureEventAIMgr.h"
#include "AI/ScriptDevAI/include/sc_grid_searchers.h"

using namespace ai;

namespace
{
	// Gossip scripts that give quest event credit: script id -> quest.
	std::map<uint32, uint32> GossipCreditScripts(ScriptMapType type = SCRIPT_TYPE_GOSSIP)
	{
		std::map<uint32, uint32> scripts;
		std::shared_ptr<ScriptMapMapName> scriptMaps = sScriptMgr.GetScriptMap(type);
		if (!scriptMaps)
			return scripts;

		for (auto& [scriptId, steps] : scriptMaps->second)
			for (auto& [delay, step] : steps)
				if (step && step->command == SCRIPT_COMMAND_QUEST_EXPLORED)
					scripts[scriptId] = step->questExplored.questId;

		return scripts;
	}

	// Whether this option of a conversation puts the item in the bags
	bool GossipScriptGives(uint32 scriptId, uint32 itemId)
	{
		std::shared_ptr<ScriptMapMapName> scriptMaps = scriptId ? sScriptMgr.GetScriptMap(SCRIPT_TYPE_GOSSIP) : nullptr;
		if (!scriptMaps)
			return false;

		auto steps = scriptMaps->second.find(scriptId);
		if (steps == scriptMaps->second.end())
			return false;

		for (auto& [delay, step] : steps->second)
			if (step && step->command == SCRIPT_COMMAND_CAST_SPELL)
				if (SpellEntry const* spell = sServerFacade.LookupSpellInfo(step->castSpell.spellId))
					for (uint32 i = 0; i < MAX_EFFECT_INDEX; ++i)
						if (spell->Effect[i] == SPELL_EFFECT_CREATE_ITEM && spell->EffectItemType[i] == itemId)
							return true;
		return false;
	}

	// item -> the vendors who only have a few of it at a time
	std::multimap<uint32, uint32> ScarceGoods()
	{
		std::multimap<uint32, uint32> goods;
		for (uint32 entry = 0; entry < sCreatureStorage.GetMaxEntry(); ++entry)
			if (CreatureInfo const* info = sCreatureStorage.LookupEntry<CreatureInfo>(entry))
				for (VendorItemData const* items : { sObjectMgr.GetNpcVendorItemList(entry), info->VendorTemplateId ? sObjectMgr.GetNpcVendorTemplateItemList(info->VendorTemplateId) : nullptr })
					if (items)
						for (auto const& item : items->m_items)
							if (item->maxcount)
								goods.emplace(item->item, entry);
		return goods;
	}

	bool GossipMenuLeadsTo(uint32 menuId, uint32 questId, const std::map<uint32, uint32>& scripts, uint32 depth)
	{
		if (!menuId || depth > 6)
			return false;

		GossipMenuItemsMapBounds bounds = sObjectMgr.GetGossipMenuItemsMapBounds(menuId);
		for (auto itr = bounds.first; itr != bounds.second; ++itr)
		{
			auto script = scripts.find(itr->second.action_script_id);
			if (script != scripts.end() && script->second == questId)
				return true;

			if (itr->second.action_menu_id > 0 && (uint32)itr->second.action_menu_id != menuId &&
				GossipMenuLeadsTo(itr->second.action_menu_id, questId, scripts, depth + 1))
				return true;
		}

		return false;
	}
}

const std::map<uint32, std::map<uint32, uint32>>& NeedQuestObjectiveValue::EmoteEventQuests()
{
	static const std::map<uint32, std::map<uint32, uint32>> quests = []()
	{
		std::map<uint32, std::map<uint32, uint32>> found;
		// Doc Mixilpixil takes his time over somebody who lies down: his emote starts a script that ends with the credit.
		const std::map<uint32, uint32> scripts = GossipCreditScripts(SCRIPT_TYPE_RELAY);
		if (auto const events = sEventAIMgr.GetCreatureEventEntryAIMap())
			for (auto const& [entry, list] : *events)
				for (CreatureEventAI_Event const& event : list)
					if (event.event_type == EVENT_T_RECEIVE_EMOTE)
						for (CreatureEventAI_Action const& action : event.action)
						{
							if (action.type == ACTION_T_QUEST_EVENT)
								found[action.quest_event.questId][entry] = event.receive_emote.emoteId;
							else if (action.type == ACTION_T_START_RELAY_SCRIPT && scripts.count(action.relayScript.relayId))
								found[scripts.at(action.relayScript.relayId)][entry] = event.receive_emote.emoteId;
						}
		return found;
	}();

	return quests;
}

bool NeedQuestObjectiveValue::OnlyEnemiesTake(Player* bot, uint32 questId)
{
	static const std::map<uint32, std::vector<uint32>> takers = []()
	{
		std::map<uint32, std::vector<uint32>> found;
		for (auto [entry, quest] : ((QuestObjectMgr*)&sObjectMgr)->GetCreatureQuestInvolvedRelationsMap())
			found[quest].push_back(entry);
		return found;
	}();

	auto const quest = takers.find(questId);
	return quest != takers.end() && std::all_of(quest->second.begin(), quest->second.end(),
		[bot](uint32 entry) { return GuidPosition(HIGHGUID_UNIT, entry).IsHostileTo(bot) && !CanWinOver(bot, entry); });
}

bool NeedQuestObjectiveValue::CanWinOver(Player* bot, uint32 creatureEntry)
{
	return creatureEntry == FIZZULE && bot->HasItemCount(FLARE_GUN, 1) && !bot->GetQuestRewardStatus(DEEP_COVER);
}

Creature* NeedQuestObjectiveValue::ToWinOver(Player* bot)
{
	Quest const* quest = sObjectMgr.GetQuestTemplate(DEEP_COVER);
	Quest const* next = sObjectMgr.GetQuestTemplate(AFTER_DEEP_COVER);
	if (bot->getClass() != CLASS_ROGUE || !quest || !next || bot->IsInCombat())
		return nullptr;

	const bool handIn = bot->HasItemCount(FLARE_GUN, 1) && bot->CanRewardQuest(quest, false);
	if (!handIn && !(bot->GetQuestRewardStatus(DEEP_COVER) && bot->CanTakeQuest(next, false)))
		return nullptr;

	Creature* taker = GetClosestCreatureWithEntry(bot, FIZZULE, handIn ? 70.0f : 20.0f);
	if (!taker || !taker->IsAlive() || taker->IsInCombat() || !bot->IsWithinLOSInMap(taker))
		return nullptr;

	return handIn || (!sServerFacade.IsHostileTo(taker, bot) && taker->HasFlag(UNIT_NPC_FLAGS, UNIT_NPC_FLAG_QUESTGIVER)) ? taker : nullptr;
}

const std::map<uint32, std::map<uint32, uint32>>& NeedQuestObjectiveValue::PocketQuests()
{
	static const std::map<uint32, std::map<uint32, uint32>> pockets = []()
	{
		DropMap const* drops = GAI_VALUE(DropMap*, "drop map"); // What a corpse has too (the Defias Tower Key) takes no thief
		std::map<uint32, std::pair<uint32, uint32>> wanted; // item -> quest, objective
		for (auto& [questId, quest] : sObjectMgr.GetQuestTemplates())
			if (quest->GetRequiredClasses() == (1 << (CLASS_ROGUE - 1)))
				for (uint32 objective = 0; objective < QUEST_OBJECTIVES_COUNT; ++objective)
					if (quest->ReqItemId[objective] && !drops->count(quest->ReqItemId[objective]))
						wanted[quest->ReqItemId[objective]] = { questId, objective };

		std::map<uint32, std::map<uint32, uint32>> found;
		for (uint32 entry = 0; entry < sCreatureStorage.GetMaxEntry(); ++entry)
		{
			CreatureInfo const* info = sCreatureStorage.LookupEntry<CreatureInfo>(entry);
			LootTemplateAccess const* loot = info && info->PickpocketLootId ? DropMapValue::GetLootTemplate(ObjectGuid(HIGHGUID_UNIT, entry, uint32(1)), LOOT_PICKPOCKETING) : nullptr;
			if (!loot)
				continue;

			LootStoreItemList items = loot->Entries;
			for (LootLootGroupAccess const& group : loot->Groups)
			{
				items.insert(items.end(), group.ExplicitlyChanced.begin(), group.ExplicitlyChanced.end());
				items.insert(items.end(), group.EqualChanced.begin(), group.EqualChanced.end());
			}

			for (LootStoreItem const& item : items)
				if (auto want = wanted.find(item.itemid); want != wanted.end())
					found[entry][want->second.first] = want->second.second;
		}
		return found;
	}();

	return pockets;
}

bool NeedQuestObjectiveValue::IsPocketToPick(Player* bot, uint32 creatureEntry)
{
	static constexpr uint32 PICK_POCKET = 921;
	if (bot->getClass() != CLASS_ROGUE || !bot->HasSpell(PICK_POCKET))
		return false;

	auto const pocket = PocketQuests().find(creatureEntry);
	if (pocket != PocketQuests().end())
		for (auto& [questId, objective] : pocket->second)
			if (bot->GetQuestStatus(questId) == QUEST_STATUS_INCOMPLETE)
				if (Quest const* quest = sObjectMgr.GetQuestTemplate(questId))
					if (!bot->HasItemCount(quest->ReqItemId[objective], quest->ReqItemCount[objective]))
						return true;
	return false;
}

Creature* NeedQuestObjectiveValue::PocketToPick(Player* bot)
{
	if (bot->getClass() != CLASS_ROGUE || bot->IsInCombat())
		return nullptr;

	for (auto& [entry, quests] : PocketQuests())
		if (IsPocketToPick(bot, entry))
			if (Creature* creature = GetClosestCreatureWithEntry(bot, entry, 50.0f))
				if (creature->IsAlive() && !creature->IsInCombat() && // Also behind a wall: it goes unseen before he sees it.
					(creature->GetLootStatus() != CREATURE_LOOT_STATUS_PICKPOCKETED || creature->CanRestockPickpocketLoot())) // Another thief was first
					return creature;
	return nullptr;
}

bool NeedQuestObjectiveValue::IsSneakingUp(Player* bot)
{
	if (bot->getClass() != CLASS_ROGUE || bot->IsInCombat() || bot->IsTaxiFlying())
		return false;

	PlayerbotAI* ai = bot->GetPlayerbotAI();
	AiObjectContext* context = ai->GetAiObjectContext();
	if (PocketToPick(bot))
		return true;

	TravelTarget* target = AI_VALUE(TravelTarget*, "travel target");
	if (!target->IsActive() || !target->GetPosition() || !IsPocketToPick(bot, target->GetEntry()))
		return false;

	return target->GetPosition()->getMapId() == bot->GetMapId() && target->GetPosition()->distance(WorldPosition(bot)) < 60.0f;
}

uint32 NeedQuestObjectiveValue::LockAbove(Player* bot, uint32 objectEntry)
{
	GameObjectInfo const* object = sObjectMgr.GetGameObjectInfo(objectEntry);
	LockEntry const* lock = object ? sLockStore.LookupEntry(object->GetLockId()) : nullptr;
	if (lock)
		for (uint32 i = 0; i < 8; ++i)
			if (lock->Type[i] == LOCK_KEY_SKILL && SkillByLockType(LockType(lock->Index[i])) == SKILL_LOCKPICKING && (bot->GetSkillValue(SKILL_LOCKPICKING) < lock->Skill[i] || !bot->HasItemCount(ItemUsageValue::THIEVES_TOOLS, 1)))
				return std::max(1u, uint32(lock->Skill[i]));
	return 0;
}

bool NeedQuestObjectiveValue::IsBeyondGathering(Player* bot, uint32 objectEntry)
{
	GameObjectInfo const* object = sObjectMgr.GetGameObjectInfo(objectEntry);
	LockEntry const* lock = object ? sLockStore.LookupEntry(object->GetLockId()) : nullptr;
	if (lock)
		for (uint32 i = 0; i < 8; ++i)
		{
			const uint32 skill = lock->Type[i] == LOCK_KEY_SKILL ? uint32(SkillByLockType(LockType(lock->Index[i]))) : 0;
			if ((skill == SKILL_MINING || skill == SKILL_HERBALISM) && lock->Skill[i] > 1 && bot->GetSkillValue(skill) < lock->Skill[i])
				return true;
			if (skill == SKILL_MINING && (!bot->HasSkill(SKILL_MINING) || !bot->HasItemCount(2901, 1))) // Mining Pick
				return true;
		}
	return false;
}

bool NeedQuestObjectiveValue::CatchesRiftSpawn(Player* bot)
{
	if (bot->getClass() != CLASS_MAGE || !bot->HasItemCount(COFFERS, 1) || !bot->HasItemCount(CANTATION, 1))
		return false;

	for (uint32 questId : { 1920, 1960 })
		if (bot->GetQuestStatus(questId) == QUEST_STATUS_INCOMPLETE)
			if (Quest const* quest = sObjectMgr.GetQuestTemplate(questId))
				if (bot->GetItemCount(quest->ReqItemId[0]) < quest->ReqItemCount[0])
					return true;
	return false;
}

static std::list<Unit*> LivingNear(Player* bot, uint32 entry, float range)
{
	std::list<Unit*> creatures;
	MaNGOS::AllCreaturesOfEntryInRangeCheck check(bot, entry, range);
	MaNGOS::UnitListSearcher<MaNGOS::AllCreaturesOfEntryInRangeCheck> searcher(creatures, check);
	Cell::VisitAllObjects(bot, searcher, range);
	creatures.remove_if([](Unit* creature) { return !creature->IsAlive(); });
	return creatures;
}

static std::list<Unit*> RiftSpawnsNear(Player* bot, float range) { return LivingNear(bot, NeedQuestObjectiveValue::RIFT_SPAWN, range); }

Creature* NeedQuestObjectiveValue::SummonedFoe(Player* bot)
{
	if (bot->getClass() == CLASS_ROGUE && bot->GetQuestStatus(PLUNDERING) == QUEST_STATUS_INCOMPLETE)
		for (Unit* polly : LivingNear(bot, SMALL_POLLY, 30.0f))
			if ((!polly->GetVictim() || polly->GetVictim() == bot) && bot->IsWithinLOSInMap(polly))
				return static_cast<Creature*>(polly);

	// One made visible by the cantation. It is far below most of the mages and doesn't always attack by itself.
	if (CatchesRiftSpawn(bot))
		for (Unit* spawn : RiftSpawnsNear(bot, 30.0f))
			if (spawn->HasAura(RIFT_SEEN) && !spawn->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_UNINTERACTIBLE) && (!spawn->GetVictim() || spawn->GetVictim() == bot) && bot->IsWithinLOSInMap(spawn))
				return static_cast<Creature*>(spawn);

	// The elite that came to a help party: the leader attacks it, and the others help.
	if (auto party = HelpParty::Of(bot->GetObjectGuid()))
		if (party->gathered && party->need.giver && party->leader == bot->GetObjectGuid() && bot->GetQuestStatus(party->need.quest) == QUEST_STATUS_INCOMPLETE)
		{
			std::list<Unit*> creatures;
			MaNGOS::AllCreaturesOfEntryInRangeCheck check(bot, party->need.elite, 40.0f);
			MaNGOS::UnitListSearcher<MaNGOS::AllCreaturesOfEntryInRangeCheck> searcher(creatures, check);
			Cell::VisitAllObjects(bot, searcher, 40.0f);
			for (Unit* creature : creatures)
				if (creature->IsAlive() && bot->IsWithinLOSInMap(creature))
					return static_cast<Creature*>(creature);
		}

	for (auto& [questId, objectives] : SummonAtFocusQuests())
	{
		if (bot->GetQuestStatus(questId) != QUEST_STATUS_INCOMPLETE)
			continue;

		Quest const* quest = sObjectMgr.GetQuestTemplate(questId);
		QuestStatusData const& status = bot->getQuestStatusMap().at(questId);
		for (auto& [objective, objects] : objectives)
		{
			if (objective >= QUEST_OBJECTIVES_COUNT || quest->ReqCreatureOrGOId[objective] <= 0 || status.m_creatureOrGOcount[objective] >= quest->ReqCreatureOrGOCount[objective])
				continue;

			std::list<Unit*> creatures;
			MaNGOS::AllCreaturesOfEntryInRangeCheck check(bot, quest->ReqCreatureOrGOId[objective], 30.0f);
			MaNGOS::UnitListSearcher<MaNGOS::AllCreaturesOfEntryInRangeCheck> searcher(creatures, check);
			Cell::VisitAllObjects(bot, searcher, 30.0f);
			for (Unit* creature : creatures)
				if (creature->IsAlive() && static_cast<Creature*>(creature)->IsTemporarySummon() && (!creature->GetVictim() || creature->GetVictim() == bot) && bot->IsWithinLOSInMap(creature))
					return static_cast<Creature*>(creature);
		}
	}
	return nullptr;
}

bool NeedQuestObjectiveValue::IsAtGuardedBarrel(Player* bot)
{
	return bot->GetMapId() == 0 && bot->GetQuestStatus(BITTER_RIVALS) == QUEST_STATUS_COMPLETE && !bot->GetQuestRewardStatus(BITTER_RIVALS) &&
		bot->GetDistance2d(-5607.2f, -547.9f) < 150.0f;
}

bool NeedQuestObjectiveValue::IsAtCalledObject(uint32 questId)
{
	static const std::set<uint32> quests = []()
	{
		// Objects that a script brings have a negative spawn time.
		std::set<uint32> called, standing;
		for (auto& [questId, objectives] : SummonAtFocusQuests())
			for (auto& [objective, objects] : objectives)
				for (uint32 entry : objects)
					for (GameObjectDataPair const* spawn : WorldPosition().getGameObjectsNear(0, entry))
						(spawn->second.spawntimesecsmin < 0 ? called : standing).insert(entry);

		std::set<uint32> found;
		for (auto& [questId, objectives] : SummonAtFocusQuests())
			for (auto& [objective, objects] : objectives)
				if (std::any_of(objects.begin(), objects.end(), [&](uint32 entry) { return called.count(entry); }) &&
					std::none_of(objects.begin(), objects.end(), [&](uint32 entry) { return standing.count(entry); }))
					found.insert(questId);
		return found;
	}();
	return quests.count(questId);
}

bool NeedQuestObjectiveValue::TakerComesWhenCalled(uint32 questId)
{
	static const std::set<uint32> quests = []()
	{
		std::map<uint32, bool> standing; // Quest -> whether anybody who takes it stands somewhere
		for (uint32 entry = 1; entry < sCreatureStorage.GetMaxEntry(); ++entry)
		{
			auto bounds = sObjectMgr.GetCreatureQuestInvolvedRelationsMapBounds(entry);
			for (auto itr = bounds.first; itr != bounds.second; ++itr)
			{
				Quest const* quest = sObjectMgr.GetQuestTemplate(itr->second);
				if (!quest || !quest->IsActive() || !quest->GetQuestStartScript())
					continue;

				bool& stands = standing[itr->second];
				stands = stands || !WorldPosition().getCreaturesNear(0, entry).empty();
			}
		}

		for (uint32 entry = 1; entry < sGOStorage.GetMaxEntry(); ++entry)
		{
			auto bounds = sObjectMgr.GetGOQuestInvolvedRelationsMapBounds(entry);
			for (auto itr = bounds.first; itr != bounds.second; ++itr)
				standing.erase(itr->second);
		}

		std::set<uint32> found;
		for (auto& [questId, stands] : standing)
			if (!stands)
				found.insert(questId);
		return found;
	}();
	return quests.count(questId);
}

uint32 NeedQuestObjectiveValue::KeyToAllSources(uint32 itemId)
{
	uint32 keyId = 0;
	for (int32 source : GAI_VALUE2(std::list<int32>, "item drop list", itemId))
	{
		GameObjectInfo const* object = source < 0 ? sObjectMgr.GetGameObjectInfo(-source) : nullptr;
		LockEntry const* lock = object ? sLockStore.LookupEntry(object->GetLockId()) : nullptr;
		uint32 key = 0;
		if (lock)
			for (uint32 i = 0; i < 8; ++i)
			{
				if (lock->Type[i] == LOCK_KEY_SKILL) // Opened in another way too
					return 0;
				if (lock->Type[i] == LOCK_KEY_ITEM && !key)
					key = lock->Index[i];
			}

		if (!key || (keyId && key != keyId))
			return 0;
		keyId = key;
	}
	return keyId;
}

uint32 NeedQuestObjectiveValue::EmoteToEvent(uint32 questId, uint32 creatureEntry)
{
	auto const quest = EmoteEventQuests().find(questId);
	if (quest == EmoteEventQuests().end())
		return 0;

	auto const creature = quest->second.find(creatureEntry);
	return creature == quest->second.end() ? 0 : creature->second;
}

const std::map<uint32, std::set<uint32>>& NeedQuestObjectiveValue::GossipEventQuests()
{
	static const std::map<uint32, std::set<uint32>> quests = []()
	{
		std::map<uint32, std::set<uint32>> found;
		const std::map<uint32, uint32> scripts = GossipCreditScripts();
		std::set<uint32> questIds;
		for (auto& [scriptId, questId] : scripts)
		{
			Quest const* quest = sObjectMgr.GetQuestTemplate(questId);
			if (quest && quest->HasSpecialFlag(QUEST_SPECIAL_FLAG_EXPLORATION_OR_EVENT))
				questIds.insert(questId);
		}

		for (uint32 entry = 0; entry < sCreatureStorage.GetMaxEntry(); ++entry)
		{
			CreatureInfo const* info = sCreatureStorage.LookupEntry<CreatureInfo>(entry);
			if (!info || !info->GossipMenuId)
				continue;

			for (uint32 questId : questIds)
				if (GossipMenuLeadsTo(info->GossipMenuId, questId, scripts, 0))
					found[questId].insert(entry);
		}

		for (auto& [questId, creatures] : EmoteEventQuests())
			for (auto& [entry, emote] : creatures)
				found[questId].insert(entry);

		return found;
	}();

	return quests;
}

const std::map<uint32, std::vector<AreaTriggerEntry const*>>& NeedQuestObjectiveValue::QuestSpots()
{
	static const std::map<uint32, std::vector<AreaTriggerEntry const*>> spots = []()
	{
		// These two the server's scripts look after: the Rite of Cunning at Ravenholdt, and the ambush of Huldar and Miran.
		const std::map<uint32, uint32> scripted = { { 3066, 6681 }, { 171, 273 } };

		std::map<uint32, std::vector<AreaTriggerEntry const*>> found;
		for (uint32 id = 0; id < sAreaTriggerStore.GetNumRows(); ++id)
		{
			AreaTriggerEntry const* trigger = sAreaTriggerStore.LookupEntry(id);
			if (!trigger)
				continue;

			auto script = scripted.find(id);
			const uint32 questId = script != scripted.end() ? script->second : sObjectMgr.GetQuestForAreaTrigger(id);
			if (questId && sObjectMgr.GetQuestTemplate(questId))
				found[questId].push_back(trigger);
		}
		return found;
	}();
	return spots;
}

bool NeedQuestObjectiveValue::IsSpotToVisit(uint32 questId)
{
	// The Defias Traitor leads the way in The Defias Brotherhood, and at Ravenholdt a creature marks the place.
	if (questId == 155 || questId == 6681)
		return false;

	auto spots = QuestSpots().find(questId);
	return spots != QuestSpots().end() && std::any_of(spots->second.begin(), spots->second.end(),
		[](AreaTriggerEntry const* spot) { return WorldPosition(spot->mapid, spot->x, spot->y, spot->z).isOverworld(); });
}

uint32 NeedQuestObjectiveValue::EventItem(Quest const* quest)
{
	if (!quest->HasSpecialFlag(QUEST_SPECIAL_FLAG_EXPLORATION_OR_EVENT) || quest->GetSrcItemId())
		return quest->GetSrcItemId();

	for (uint32 itemId : quest->ReqSourceId)
	{
		ItemPrototype const* proto = itemId ? sObjectMgr.GetItemPrototype(itemId) : nullptr;
		if (!proto)
			continue;

		for (auto& spell : proto->Spells)
		{
			SpellEntry const* spellInfo = spell.SpellId ? sServerFacade.LookupSpellInfo(spell.SpellId) : nullptr;
			if (spellInfo && spellInfo->RequiresSpellFocus)
				for (uint32 i = 0; i < MAX_EFFECT_INDEX; ++i)
					if (spellInfo->Effect[i] == SPELL_EFFECT_QUEST_COMPLETE && spellInfo->EffectMiscValue[i] == (int32)quest->GetQuestId())
						return itemId;
		}
	}

	return 0;
}

const std::map<uint32, std::set<uint32>>& NeedQuestObjectiveValue::FocusEventQuests()
{
	static const std::map<uint32, std::set<uint32>> quests = []()
	{
		std::map<uint32, std::set<uint32>> focusObjects;
		for (uint32 entry = 0; entry < sGOStorage.GetMaxEntry(); ++entry)
		{
			GameObjectInfo const* info = sGOStorage.LookupEntry<GameObjectInfo>(entry);
			if (info && info->type == GAMEOBJECT_TYPE_SPELL_FOCUS)
				focusObjects[info->spellFocus.focusId].insert(entry);
		}

		std::map<uint32, std::set<uint32>> found;
		for (auto& [questId, questPtr] : sObjectMgr.GetQuestTemplates())
		{
			Quest const* quest = questPtr.get();
			const uint32 itemId = quest->HasSpecialFlag(QUEST_SPECIAL_FLAG_EXPLORATION_OR_EVENT) ? EventItem(quest) : 0;
			ItemPrototype const* proto = itemId ? sObjectMgr.GetItemPrototype(itemId) : nullptr;
			if (!proto)
				continue;

			for (auto& spell : proto->Spells)
			{
				SpellEntry const* spellInfo = spell.SpellId ? sServerFacade.LookupSpellInfo(spell.SpellId) : nullptr;
				if (!spellInfo || !spellInfo->RequiresSpellFocus)
					continue;

				auto objects = focusObjects.find(spellInfo->RequiresSpellFocus);
				if (objects != focusObjects.end())
					found[questId].insert(objects->second.begin(), objects->second.end());
			}
		}

		return found;
	}();

	return quests;
}

const std::map<uint32, std::map<uint32, std::set<uint32>>>& NeedQuestObjectiveValue::SummonAtFocusQuests()
{
	static const std::map<uint32, std::map<uint32, std::set<uint32>>> quests = []()
	{
		std::map<uint32, std::map<uint32, std::set<uint32>>> found;
		std::shared_ptr<ScriptMapMapName> scriptMaps = sScriptMgr.GetScriptMap(SCRIPT_TYPE_EVENT);
		if (!scriptMaps)
			return found;

		std::map<uint32, std::set<uint32>> focusObjects;
		for (uint32 entry = 0; entry < sGOStorage.GetMaxEntry(); ++entry)
		{
			GameObjectInfo const* info = sGOStorage.LookupEntry<GameObjectInfo>(entry);
			if (info && info->type == GAMEOBJECT_TYPE_SPELL_FOCUS)
				focusObjects[info->spellFocus.focusId].insert(entry);
		}

		for (auto& [questId, questPtr] : sObjectMgr.GetQuestTemplates())
		{
			Quest const* quest = questPtr.get();
			ItemPrototype const* proto = quest->GetSrcItemId() ? sObjectMgr.GetItemPrototype(quest->GetSrcItemId()) : nullptr;
			if (!proto)
				continue;

			for (auto& spell : proto->Spells)
			{
				SpellEntry const* spellInfo = spell.SpellId ? sServerFacade.LookupSpellInfo(spell.SpellId) : nullptr;
				auto objects = spellInfo && spellInfo->RequiresSpellFocus ? focusObjects.find(spellInfo->RequiresSpellFocus) : focusObjects.end();
				if (objects == focusObjects.end())
					continue;

				std::set<uint32> summoned;
				for (uint32 i = 0; i < MAX_EFFECT_INDEX; ++i)
				{
					if (spellInfo->Effect[i] != SPELL_EFFECT_SEND_EVENT)
						continue;

					auto script = scriptMaps->second.find(spellInfo->EffectMiscValue[i]);
					if (script != scriptMaps->second.end())
						for (auto& [delay, step] : script->second)
							if (step && step->command == SCRIPT_COMMAND_TEMP_SPAWN_CREATURE)
								summoned.insert(step->summonCreature.creatureEntry);
				}

				for (uint32 objective = 0; objective < QUEST_OBJECTIVES_COUNT; objective++)
					if (quest->ReqCreatureOrGOId[objective] > 0 && summoned.count(quest->ReqCreatureOrGOId[objective]))
						found[questId][objective].insert(objects->second.begin(), objects->second.end());
			}
		}

		return found;
	}();

	return quests;
}

const std::map<uint32, std::map<uint32, NeedQuestObjectiveValue::CombinedItem>>& NeedQuestObjectiveValue::CombineQuests()
{
	static const std::map<uint32, std::map<uint32, CombinedItem>> quests = []()
	{
		std::map<uint32, std::set<uint32>> focusObjects;
		for (uint32 entry = 0; entry < sGOStorage.GetMaxEntry(); ++entry)
		{
			GameObjectInfo const* info = sGOStorage.LookupEntry<GameObjectInfo>(entry);
			if (info && info->type == GAMEOBJECT_TYPE_SPELL_FOCUS)
				focusObjects[info->spellFocus.focusId].insert(entry);
		}

		std::map<uint32, std::map<uint32, CombinedItem>> found;
		for (auto& [questId, questPtr] : sObjectMgr.GetQuestTemplates())
		{
			Quest const* quest = questPtr.get();
			if (quest->ReqCreatureOrGOId[3] || quest->ReqItemId[3]) // That one stands for the items to fetch.
				continue;

			for (uint32 objective = 0; objective < 3; objective++)
			{
				if (!quest->ReqItemId[objective] || !GAI_VALUE2(std::list<int32>, "item drop list", quest->ReqItemId[objective]).empty())
					continue;

				// Also the item that comes with the quest. Twelve shamans had an empty waterskin for the Call of Water, and no world bot had
				// done any quest like it: druids' samplers, mages' flasks, the phials of Teldrassil (2027-01-01).
				std::set<uint32> makers(std::begin(quest->ReqSourceId), std::end(quest->ReqSourceId));
				makers.insert(quest->GetSrcItemId());

				for (uint32 itemId : makers)
				{
					ItemPrototype const* proto = itemId ? sObjectMgr.GetItemPrototype(itemId) : nullptr;
					SpellEntry const* spellInfo = proto && proto->Spells[0].SpellId ? sServerFacade.LookupSpellInfo(proto->Spells[0].SpellId) : nullptr;
					auto objects = spellInfo && spellInfo->RequiresSpellFocus ? focusObjects.find(spellInfo->RequiresSpellFocus) : focusObjects.end();
					if (objects == focusObjects.end())
						continue;

					for (uint32 i = 0; i < MAX_EFFECT_INDEX; ++i)
						if (spellInfo->Effect[i] == SPELL_EFFECT_CREATE_ITEM && spellInfo->EffectItemType[i] == quest->ReqItemId[objective])
							found[questId][objective] = { itemId, objects->second };
				}
			}
		}

		return found;
	}();

	return quests;
}

// An item to use on a creature that comes with another quest, and again from a repeatable one that asks for nothing. Human and dwarf
// paladins had the Symbol of Life from the step before, and threw it out as no quest of theirs named it: all six were stuck (2027-01-01).
static NeedQuestObjectiveValue::FetchedItem GivenItem(Quest const* quest, uint32 spellId)
{
	for (auto& [otherId, other] : sObjectMgr.GetQuestTemplates())
	{
		if (!other->IsRepeatable() || !other->IsAutoComplete() || !other->RewItemId[0] || other->GetRequiredClasses() != quest->GetRequiredClasses() ||
			other->GetRequiredRaces() != quest->GetRequiredRaces() || other->ReqItemId[0] || other->ReqCreatureOrGOId[0])
			continue;

		ItemPrototype const* proto = sObjectMgr.GetItemPrototype(other->RewItemId[0]);
		if (!proto || proto->Class != ITEM_CLASS_QUEST || proto->Spells[0].SpellId != spellId)
			continue;

		NeedQuestObjectiveValue::FetchedItem item;
		item.itemId = proto->ItemId;
		item.given = true;
		for (uint32 entry = 1; entry < sCreatureStorage.GetMaxEntry(); ++entry)
		{
			auto bounds = sObjectMgr.GetCreatureQuestInvolvedRelationsMapBounds(entry);
			for (auto itr = bounds.first; itr != bounds.second; ++itr)
				if (itr->second == otherId)
					item.sources.insert(entry);
		}

		if (!item.sources.empty())
			return item;
	}

	return {};
}

const std::map<uint32, std::map<uint32, std::vector<NeedQuestObjectiveValue::FetchedItem>>>& NeedQuestObjectiveValue::FetchQuests()
{
	static const std::map<uint32, std::map<uint32, std::vector<FetchedItem>>> quests = []()
	{
		std::map<uint32, std::map<uint32, std::vector<FetchedItem>>> found;
		for (auto& [questId, questPtr] : sObjectMgr.GetQuestTemplates())
		{
			Quest const* quest = questPtr.get();
			if (quest->ReqCreatureOrGOId[3] || quest->ReqItemId[3])
				continue;

			if (questId == PLUNDERING)
			{
				found[questId][0].push_back({ CRACKER, { int32(CRACKER_MACHINE) }, true });
				continue;
			}

			// The druids' Trial of the Lake: find a bauble in the lake, then use it at the shrine. None of 21 had got through it, and
			// some had let its half hour run out sixty times (2026-12-29). The place of use is the third objective.
			if (const uint32 itemId = quest->GetSrcItemId() ? 0 : EventItem(quest))
			{
				std::list<int32> sources = GAI_VALUE2(std::list<int32>, "item drop list", itemId);
				if (!sources.empty())
					found[questId][2].push_back({ itemId, std::set<int32>(sources.begin(), sources.end()) });
				continue;
			}

			// The druids' Trial of the Sea Lion: the halves of a pendant lie in two seas, and are joined at the shrine.
			auto const combined = CombineQuests().find(questId);
			if (combined != CombineQuests().end())
			{
				for (auto& [objective, item] : combined->second)
				{
					std::set<uint32> parts = { item.usedItemId };
					SpellEntry const* spellInfo = sServerFacade.LookupSpellInfo(sObjectMgr.GetItemPrototype(item.usedItemId)->Spells[0].SpellId);
					for (int32 reagent : spellInfo->Reagent)
						if (reagent > 0)
							parts.insert(reagent);

					for (uint32 itemId : parts)
					{
						std::list<int32> sources = GAI_VALUE2(std::list<int32>, "item drop list", itemId);
						if (!sources.empty())
							found[questId][objective].push_back({ itemId, std::set<int32>(sources.begin(), sources.end()) });
					}
				}
				continue;
			}

			// What only lies in a locked chest: first the key, where something drops it (2026-12-31, the Worn Chest of Raene's Cleansing).
			for (uint32 objective = 0; objective < 3; objective++)
			{
				const uint32 keyId = quest->ReqItemId[objective] ? KeyToAllSources(quest->ReqItemId[objective]) : 0;
				if (!keyId || keyId == quest->GetSrcItemId())
					continue;

				std::list<int32> sources = GAI_VALUE2(std::list<int32>, "item drop list", keyId);
				if (!sources.empty())
					found[questId][objective].push_back({ keyId, std::set<int32>(sources.begin(), sources.end()) });
			}

			for (uint32 objective = 0; objective < 3; objective++)
			{
				const uint32 itemId = quest->ReqSourceId[objective];

				// Dragonmaw Shinbones: each is bent, and one in five turns out sturdy. All twelve warriors of the Horde were stuck (2027-01-01).
				ItemPrototype const* source = itemId ? sObjectMgr.GetItemPrototype(itemId) : nullptr;
				if (source && source->Spells[0].SpellId == BENDING_SHINBONE && quest->ReqItemId[objective])
				{
					std::list<int32> sources = GAI_VALUE2(std::list<int32>, "item drop list", itemId);
					found[questId][objective].push_back({ itemId, std::set<int32>(sources.begin(), sources.end()), false, true });
					continue;
				}

				if (!itemId && !quest->GetSrcItemId() && quest->ReqCreatureOrGOId[objective] > 0 && quest->ReqSpell[objective])
				{
					FetchedItem given = GivenItem(quest, quest->ReqSpell[objective]);
					if (given.itemId)
						found[questId][objective].push_back(given);
				}

				if (!itemId || itemId == quest->GetSrcItemId() || !quest->ReqCreatureOrGOId[objective] || !quest->ReqSpell[objective])
					continue;

				std::list<int32> sources = GAI_VALUE2(std::list<int32>, "item drop list", itemId);
				if (!sources.empty())
					found[questId][objective].push_back({ itemId, std::set<int32>(sources.begin(), sources.end()) });
			}
		}

		return found;
	}();

	return quests;
}

NeedQuestObjectiveValue::FetchedItem const* NeedQuestObjectiveValue::ItemToFetch(Player* bot, uint32 questId, uint32 objective)
{
	auto quest = FetchQuests().find(questId);
	if (quest == FetchQuests().end())
		return nullptr;

	auto items = quest->second.find(objective);
	if (items == quest->second.end())
		return nullptr;

	Quest const* questTemplate = sObjectMgr.GetQuestTemplate(questId);
	auto status = bot->getQuestStatusMap().find(questId);
	if (status == bot->getQuestStatusMap().end() || status->second.m_status != QUEST_STATUS_INCOMPLETE)
		return nullptr;

	if (questTemplate->ReqItemCount[objective])
	{
		if (bot->HasItemCount(questTemplate->ReqItemId[objective], questTemplate->ReqItemCount[objective]))
			return nullptr;
	}
	else if (questTemplate->ReqCreatureOrGOCount[objective] ? status->second.m_creatureOrGOcount[objective] >= questTemplate->ReqCreatureOrGOCount[objective] :
		status->second.m_explored)
		return nullptr;

	for (FetchedItem const& item : items->second)
		if (item.usedUp || !bot->HasItemCount(item.itemId, 1))
			return &item;

	return nullptr;
}

bool NeedQuestObjectiveValue::IsSourceToFetch(Player* bot, uint32 questId, int32 entry)
{
	auto quest = FetchQuests().find(questId);
	if (quest != FetchQuests().end())
		for (auto& [objective, items] : quest->second)
			if (ItemToFetch(bot, questId, objective))
				for (FetchedItem const& item : items)
					if (item.sources.count(entry) && (item.usedUp || !bot->HasItemCount(item.itemId, 1)))
						return true;

	return false;
}

bool NeedQuestObjectiveValue::IsGiverToFetch(uint32 questId, int32 entry)
{
	auto quest = FetchQuests().find(questId);
	if (quest != FetchQuests().end())
		for (auto& [objective, items] : quest->second)
			for (FetchedItem const& item : items)
				if (item.given && item.sources.count(entry))
					return true;

	return false;
}

bool NeedQuestObjectiveValue::GivesAwaitedItem(Player* bot, int32 entry)
{
	for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
		if (const uint32 questId = bot->GetQuestSlotQuestId(slot))
			if (IsGiverToFetch(questId, entry) && IsSourceToFetch(bot, questId, entry))
				return true;

	return false;
}

bool NeedQuestObjectiveValue::IsFetchedItem(uint32 questId, uint32 itemId)
{
	auto quest = FetchQuests().find(questId);
	if (quest != FetchQuests().end())
		for (auto& [objective, items] : quest->second)
			for (FetchedItem const& item : items)
				if (item.itemId == itemId)
					return true;

	return false;
}

int32 NeedQuestObjectiveValue::GossipOptionToEvent(Player* bot, uint32 questId)
{
	if (!bot->GetPlayerMenu())
		return -1;

	static const std::map<uint32, uint32> scripts = GossipCreditScripts();
	GossipMenu& menu = bot->GetPlayerMenu()->GetGossipMenu();

	for (uint32 i = 0; i < menu.MenuItemCount(); ++i)
	{
		GossipMenuItemData const* data = menu.GetItemData(i);
		if (!data)
			continue;

		if (questId == PLUNDERING && GossipScriptGives(data->m_gAction_script, CRACKER))
			return i;

		auto script = scripts.find(data->m_gAction_script);
		if (script != scripts.end() && script->second == questId)
			return i;

		if (data->m_gAction_menu > 0 && GossipMenuLeadsTo(data->m_gAction_menu, questId, scripts, 0))
			return i;
	}

	return -1;
}

Creature* NeedQuestObjectiveValue::SummonedGossipCreature(PlayerbotAI* ai)
{
	AiObjectContext* context = ai->GetAiObjectContext();
	for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "nearest npcs"))
	{
		Creature* creature = ai->GetCreature(guid);
		if (!creature || !creature->IsTemporarySummon() || !creature->IsAlive())
			continue;

		if (creature->isGossip() && NeededGossipEventQuest(ai->GetBot(), creature->GetEntry()))
			return creature;

		// Or who came to take a quest, as the Minor Manifestation of Water.
		auto bounds = sObjectMgr.GetCreatureQuestInvolvedRelationsMapBounds(creature->GetEntry());
		for (auto itr = bounds.first; itr != bounds.second; ++itr)
			if (TakerComesWhenCalled(itr->second) && ai->GetBot()->GetQuestStatus(itr->second) == QUEST_STATUS_COMPLETE && !ai->GetBot()->GetQuestRewardStatus(itr->second))
				return creature;
	}

	return nullptr;
}

uint32 NeedQuestObjectiveValue::NeededGossipEventQuest(Player* bot, uint32 creatureEntry)
{
	for (auto& [questId, creatures] : GossipEventQuests())
	{
		if (!creatures.count(creatureEntry) || bot->GetQuestStatus(questId) != QUEST_STATUS_INCOMPLETE)
			continue;

		QuestStatusMap::const_iterator status = bot->getQuestStatusMap().find(questId);
		if (status != bot->getQuestStatusMap().end() && !status->second.m_explored)
			return questId;
	}

	return creatureEntry == CRACKER_MACHINE && IsSourceToFetch(bot, PLUNDERING, creatureEntry) ? PLUNDERING : 0;
}

uint32 NeedQuestObjectiveValue::NeededGarmentsQuest(Player* bot, uint32 creatureEntry)
{
	static const std::map<uint32, uint32> guards = { { 12429, 5621 }, { 12423, 5624 }, { 12427, 5625 }, { 12430, 5648 }, { 12428, 5650 } };
	auto guard = guards.find(creatureEntry);
	if (guard == guards.end() || bot->GetQuestStatus(guard->second) != QUEST_STATUS_INCOMPLETE)
		return 0;

	return guard->second;
}

//What kind of a relation does this entry have with this quest.
EntryQuestRelationMap EntryQuestRelationMapValue::Calculate()
{
	EntryQuestRelationMap rMap;

	//Quest givers takers
	QuestObjectMgr* questObjectMgr = (QuestObjectMgr*)&sObjectMgr;

	for (auto [entry, questId] : questObjectMgr->GetCreatureQuestRelationsMap())
		rMap[entry][questId] |= (uint8)TravelDestinationPurpose::QuestGiver;

	for (auto [entry, questId] : questObjectMgr->GetCreatureQuestInvolvedRelationsMap())
		rMap[entry][questId] |= (uint8)TravelDestinationPurpose::QuestTaker;

	for (auto [entry, questId] : questObjectMgr->GetGOQuestRelationsMap())
		rMap[-(int32)entry][questId] |= (uint8)TravelDestinationPurpose::QuestGiver;

	for (auto [entry, questId] : questObjectMgr->GetGOQuestInvolvedRelationsMap())
		rMap[-(int32)entry][questId] |= (uint8)TravelDestinationPurpose::QuestTaker;

	//Quest objectives
	ObjectMgr::QuestMap const& questMap = sObjectMgr.GetQuestTemplates();

	for (auto& [questId, questPtr] : questMap)
	{
		Quest* quest = questPtr.get();

		for (uint32 objective = 0; objective < QUEST_OBJECTIVES_COUNT; objective++)
		{
			uint32 relationFlag = 1 << (objective+1);

			//Kill objective
			if (quest->ReqCreatureOrGOId[objective])
				rMap[quest->ReqCreatureOrGOId[objective]][questId] |= relationFlag;

			//Loot objective
			bool isLooted = false;
			if (quest->ReqItemId[objective])
			{
				uint32 itemId = quest->ReqItemId[objective];
				while (itemId)
				{
					ItemPrototype const* proto = sObjectMgr.GetItemPrototype(itemId);

					if (proto)
					{
						for (auto& entry : GAI_VALUE2(std::list<int32>, "item drop list", itemId))
						{
							std::string chanceQualifier = std::to_string(entry) + " " + std::to_string(itemId);
							if (proto->Class == ITEM_CLASS_QUEST || GAI_VALUE2(float, "loot chance", chanceQualifier) > 5.0f)
							{
								rMap[entry][questId] |= relationFlag;
								isLooted = true;
							}
						}
					}

					itemId = ItemUsageValue::ItemCreatedFrom(itemId);
				}
			}

			//Buy from vendor objective
			if (quest->ReqItemId[objective])
			{
				std::list<int32> const& vendors = GAI_VALUE2(std::list<int32>, "item vendor list", quest->ReqItemId[objective]);
				for (auto& entry : vendors)
					rMap[entry][questId] |= relationFlag;

				// The vendor list leaves out what is in short supply. But the Bronze Tube, two to a vendor, only drops now and then.
				if (vendors.empty() && !isLooted)
				{
					static const std::multimap<uint32, uint32> scarce = ScarceGoods();
					auto const sellers = scarce.equal_range(quest->ReqItemId[objective]);
					for (auto seller = sellers.first; seller != sellers.second; ++seller)
						rMap[seller->second][questId] |= relationFlag;
				}
			}
		}

		//Target entry of source item of quest. 
		if (quest->GetSrcItemId())
		{
			ItemRequiredTargetMapBounds bounds = sObjectMgr.GetItemRequiredTargetMapBounds(quest->GetSrcItemId());

			if (bounds.first != bounds.second) //Add target of source item to second quest objective.
				for (ItemRequiredTargetMap::const_iterator itr = bounds.first; itr != bounds.second; ++itr)
					rMap[itr->second.m_uiTargetEntry][questId] |= (uint8)TravelDestinationPurpose::QuestObjective2;
		}
	}

	//Event quests completed through a creature's gossip: talking to that creature is the first objective.
	for (auto& [questId, creatures] : NeedQuestObjectiveValue::GossipEventQuests())
		for (uint32 entry : creatures)
			rMap[entry][questId] |= (uint8)TravelDestinationPurpose::QuestObjective1;

	//Event quests done by using the start item at an object (Body and Heart): that object is the third objective.
	for (auto& [questId, objects] : NeedQuestObjectiveValue::FocusEventQuests())
		for (uint32 entry : objects)
			rMap[-(int32)entry][questId] |= (uint8)TravelDestinationPurpose::QuestObjective3;

	//What is in somebody's pocket.
	for (auto& [entry, quests] : NeedQuestObjectiveValue::PocketQuests())
		for (auto& [questId, objective] : quests)
			rMap[entry][questId] |= (uint8)(1 << (objective + 1));

	//Creatures that only come when the start item is used at an object: that object stands for them.
	for (auto& [questId, objectives] : NeedQuestObjectiveValue::SummonAtFocusQuests())
		for (auto& [objective, objects] : objectives)
			for (uint32 entry : objects)
				rMap[-(int32)entry][questId] |= (uint8)(1 << (objective + 1));

	//What is caught at the mana rifts.
	for (auto& [questId, questPtr] : questMap)
		if (NeedQuestObjectiveValue::IsRiftQuest(questId))
			rMap[-(int32)NeedQuestObjectiveValue::MANA_RIFT][questId] |= (uint8)TravelDestinationPurpose::QuestObjective1;

	//Items to fetch before they can be used at another objective: what drops them is the fourth objective.
	for (auto& [questId, objectives] : NeedQuestObjectiveValue::FetchQuests())
		for (auto& [objective, items] : objectives)
			for (auto& item : items)
				for (int32 entry : item.sources)
					rMap[entry][questId] |= (uint8)TravelDestinationPurpose::QuestObjective4;

	//An item to make out of those: where that is done.
	for (auto& [questId, objectives] : NeedQuestObjectiveValue::CombineQuests())
		for (auto& [objective, item] : objectives)
			for (uint32 entry : item.objects)
				rMap[-(int32)entry][questId] |= (uint8)(1 << (objective + 1));

	//The box that brings out Polly, who has what Plundering the Plunderers wants (2381). All nine rogues of the Horde were stuck there.
	rMap[-(int32)NeedQuestObjectiveValue::POLLY_BOX][NeedQuestObjectiveValue::PLUNDERING] |= (uint8)TravelDestinationPurpose::QuestObjective1;

	//Hard coded:
#ifdef MANGOSBOT_TWO
	rMap[28406][12733] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Death Knight Initiate][Death's Challenge]
	rMap[28605][12680] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Havenshire Stallion][Grand Theft Palomino]
	rMap[28606][12680] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Havenshire Mare][Grand Theft Palomino]
	rMap[28607][12680] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Havenshire Cotl][Grand Theft Palomino]
	rMap[28653][12680] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Salanar the Horseman][Grand Theft Palomino]	

	rMap[28909][12687] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Dark Rider of Acherus][Into the Realm of Shadows]	
	rMap[28782][12687] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Acherus Deathcharger][Into the Realm of Shadows]	
	rMap[29501][12687] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Scourge Gryphon][Into the Realm of Shadows]	
	
	rMap[28577][12678] |= (uint8)TravelDestinationPurpose::QuestObjective2; //[Citizen of Havenshire][If Chaos Drives, Let Suffering Hold The Reins]
	rMap[28576][12678] |= (uint8)TravelDestinationPurpose::QuestObjective2; //[Citizen of Havenshire][If Chaos Drives, Let Suffering Hold The Reins]

	rMap[28658][12698] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Gothic the Harvester][The Gift That Keeps On Giving]	
	rMap[28819][12698] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Scarlet Miner][The Gift That Keeps On Giving]	

	rMap[-190767][12701] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Inconspicuous mine car][Massacre At Light's Point]	
	rMap[28833][12701] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Scarlet Cannon][Massacre At Light's Point]	

	rMap[28941][12722] |= (uint8)TravelDestinationPurpose::QuestObjective2; //[Citizen of New Avalon][Lambs To The Slaughter]
    rMap[28942][12722] |= (uint8)TravelDestinationPurpose::QuestObjective2; //[Citizen of Havenshire][Lambs To The Slaughter]

	rMap[28912][12727] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Koltira Deathweaver][Bloody Breakout]

	rMap[28936][12754] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Scarlet Commander][Ambush At The Overlook]
    rMap[29076][12754] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Scarlet Courier][Ambush At The Overlook]    


	rMap[29102][12779] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[HearthglenCrusader][An End To All Things]    
	rMap[29103][12779] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Tirisfal Crusader][An End To All Things]    
	rMap[29104][12779] |= (uint8)TravelDestinationPurpose::QuestObjective2; //[Scarlet Ballista][An End To All Things]    

	rMap[29173][12801] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Highlord Darion Mograine][The Light of Dawn]    
	rMap[29175][12801] |= (uint8)TravelDestinationPurpose::QuestObjective1; //[Highlord Tirion Fordring][The Light of Dawn]    
	
#endif
	return rMap;
}


//Get all the objective entries for a specific quest.
void FindQuestObjectData::GetObjectiveEntries()
{
	relationMap = GAI_VALUE(EntryQuestRelationMap, "entry quest relation");
}

//Data worker. Checks for a specific creature what quest they are needed for and puts them in the proper place in the quest map.
bool FindQuestObjectData::operator()(CreatureDataPair const& dataPair)
{
	for (CreatureInfo const* info : TripDanger::SpawnsOf(dataPair))
		for (auto& [questId, flag] : relationMap[info->Entry])
			data[questId][flag][info->Entry].push_back(GuidPosition(ObjectGuid(HIGHGUID_UNIT, info->Entry, dataPair.first), WorldPosition(&dataPair)));

	return false;
}

//GameObject data worker. Checks for a specific gameObject what quest they are needed for and puts them in the proper place in the quest map.
bool FindQuestObjectData::operator()(GameObjectDataPair const& dataPair)
{
	for (uint32 object : TripDanger::SpawnsOf(dataPair))
		for (auto& [questId, flag] : relationMap[-(int32)object])
			data[questId][flag][-(int32)object].push_back(GuidPosition(ObjectGuid(HIGHGUID_GAMEOBJECT, object, dataPair.first), WorldPosition(&dataPair)));

	return false;
}

//Goes past all creatures and gameobjects and creatures the full quest guid map.
questGuidpMap QuestGuidpMapValue::Calculate()
{
	FindQuestObjectData worker;
	sObjectMgr.DoCreatureData(worker);
	sObjectMgr.DoGOData(worker);
	return worker.GetResult();
}

//Selects all questgivers for a specific level (range).
questGiverMap QuestGiversValue::Calculate()
{
	uint32 level = 0;
	std::string q = getQualifier();
	bool hasQualifier = !q.empty();

	if (hasQualifier)
		level = stoi(q);

	questGuidpMap questMap = GAI_VALUE(questGuidpMap, "quest guidp map");

	questGiverMap guidps;

	for (auto& [questId, questRelationGuidps]: questMap)
	{
		for (auto& entry : questRelationGuidps[(uint8)TravelDestinationPurpose::QuestGiver])
		{
			for (auto& guidp : entry.second)
			{
				if (hasQualifier)
				{
					Quest const* quest = sObjectMgr.GetQuestTemplate(questId);

					if (quest && (level < quest->GetMinLevel() || (int32)level > quest->GetQuestLevel() + 10))
						continue;
				}

				guidps[questId].push_back(guidp);
			}
		}
	}

	return guidps;
}

std::list<GuidPosition> ActiveQuestGiversValue::Calculate()
{
	questGiverMap qGivers = GAI_VALUE2(questGiverMap, "quest givers", bot->GetLevel());

	std::list<GuidPosition> retQuestGivers;

	for (auto& [questId, guidPs] :qGivers)
	{
		Quest const* quest = sObjectMgr.GetQuestTemplate(questId);

		if (!quest || !quest->IsActive())
		{
			continue;
		}

		if (!bot->CanTakeQuest(quest, false) || !CanAcceptQuestValue::IsWorthTaking(bot, quest))
			continue;

		QuestStatus status = bot->GetQuestStatus(questId);

		if (status != QUEST_STATUS_NONE)
			continue;

		for (auto& guidp : guidPs)
		{
			CreatureInfo const* creatureInfo = guidp.GetCreatureTemplate();

			if (creatureInfo)
			{
				if (!ai->IsFriendlyTo(creatureInfo->Faction))
					continue;
			}

			if (guidp.isDead(bot->GetInstanceId()))
				continue;

			retQuestGivers.push_back(guidp);
		}
	}

	return retQuestGivers;
}

std::list<GuidPosition> ActiveQuestTakersValue::Calculate()
{
	questGuidpMap questMap = GAI_VALUE(questGuidpMap, "quest guidp map");

	std::list<GuidPosition> retQuestTakers;

	QuestStatusMap& questStatusMap = bot->getQuestStatusMap();

	for (auto& [questId, questStatusData]: questStatusMap)
	{
		Quest const* quest = sObjectMgr.GetQuestTemplate(questId);

		if (!quest || !quest->IsActive())
		{
			continue;
		}

		QuestStatus status = questStatusData.m_status;

		if ((status != QUEST_STATUS_COMPLETE || bot->GetQuestRewardStatus(questId)) && (!quest->IsAutoComplete() || !bot->CanTakeQuest(quest, false)))
			continue;

		auto q = questMap.find(questId);

		if (q == questMap.end())
			continue;

		auto qt = q->second.find((uint8)TravelDestinationPurpose::QuestTaker);

		if (qt == q->second.end())
			continue;		

		for (auto& [entry, guidps] : qt->second)
		{
			if (entry > 0)
			{
				CreatureInfo const* info = sObjectMgr.GetCreatureTemplate(entry);

				if (info)
				{
					if (!ai->IsFriendlyTo(info->Faction) && !NeedQuestObjectiveValue::CanWinOver(bot, entry))
						continue;
				}
			}

			for (auto& guidp : guidps)
			{
				if (guidp.isDead(bot->GetInstanceId()))
					continue;

				retQuestTakers.push_back(guidp);
			}
		}
	}

	return retQuestTakers;
}

std::list<GuidPosition> ActiveQuestObjectivesValue::Calculate()
{
	questGuidpMap questMap = GAI_VALUE(questGuidpMap, "quest guidp map");

	std::list<GuidPosition> retQuestObjectives;

	QuestStatusMap& questStatusMap = bot->getQuestStatusMap();

	for (auto& [questId, questStatusData] : questStatusMap)
	{		
		Quest const* quest = sObjectMgr.GetQuestTemplate(questId);

		if (!quest || !quest->IsActive())
		{
			continue;
		}

		if (questStatusData.m_status != QUEST_STATUS_INCOMPLETE)
			continue;

		for (uint32 objective = 0; objective < QUEST_OBJECTIVES_COUNT; objective++)
		{
			if (quest->ReqItemCount[objective])
			{
				uint32  reqCount = quest->ReqItemCount[objective];
				uint32  hasCount = questStatusData.m_itemcount[objective];

				if (!reqCount || hasCount >= reqCount)
					continue;
			}

			if (quest->ReqCreatureOrGOCount[objective])
			{
				uint32 reqCount = quest->ReqCreatureOrGOCount[objective];
				uint32 hasCount = questStatusData.m_creatureOrGOcount[objective];

				if (!reqCount || hasCount >= reqCount)
					continue;
			}

			// Not yet to where a fetched item is used, nor any longer to what drops it.
			if (NeedQuestObjectiveValue::ItemToFetch(bot, questId, objective))
				continue;

			if (objective == 3 && NeedQuestObjectiveValue::FetchQuests().count(questId) &&
				!AI_VALUE2(bool, "need quest objective", std::to_string(questId) + "," + std::to_string(objective)))
				continue;

			auto q = questMap.find(questId);

			if (q == questMap.end())
				continue;

			auto qt = q->second.find((uint8)TravelDestinationPurpose(1<<(objective+1)));

			if (qt == q->second.end())
				continue;

			for (auto& entry : qt->second)
			{
				for (auto& guidp : entry.second)
				{
					if (guidp.isDead(bot->GetInstanceId()))
						continue;

					retQuestObjectives.push_back(guidp);
				}
			}
		}
	}

	return retQuestObjectives;
}

bool NeedQuestObjectiveValue::IsUsedUp(uint32 questId, uint32 itemId)
{
	auto quest = FetchQuests().find(questId);
	if (quest != FetchQuests().end())
		for (auto& [objective, items] : quest->second)
			for (FetchedItem const& item : items)
				if (item.usedUp && item.itemId == itemId)
					return true;

	return false;
}

uint32 NeedQuestObjectiveValue::SpiritCatcher(Quest const* quest, uint32 objective)
{
	ItemPrototype const* proto = quest->GetSrcItemId() && quest->ReqItemId[objective] ? sObjectMgr.GetItemPrototype(quest->GetSrcItemId()) : nullptr;
	SpellEntry const* spellInfo = proto && proto->Spells[0].SpellId ? sServerFacade.LookupSpellInfo(proto->Spells[0].SpellId) : nullptr;
	if (spellInfo)
		for (uint32 i = 0; i < MAX_EFFECT_INDEX; ++i)
			if (spellInfo->EffectApplyAuraName[i] == SPELL_AURA_CHANNEL_DEATH_ITEM && spellInfo->EffectItemType[i] == quest->ReqItemId[objective])
				return proto->ItemId;
	return 0;
}

bool NeedQuestObjectiveValue::IsNeeded(PlayerbotAI* ai, uint32 questId, uint32 objective, int32 entry)
{
	if (objective >= QUEST_OBJECTIVES_COUNT)
		return false;

	Quest const* quest = sObjectMgr.GetQuestTemplate(questId);

	if (!quest || !quest->IsActive() || !ai->GetBot()->IsActiveQuest(questId))
		return false;

	QuestStatusData& questStatus = ai->GetBot()->getQuestStatusMap().at(questId);

	if (questStatus.m_status != QUEST_STATUS_INCOMPLETE)
		return false;

	// What drops an item to fetch, until the bot has it. The place to use it only after that.
	if (objective == 3 && IsSourceToFetch(ai->GetBot(), questId, entry))
		return true;

	if (ItemToFetch(ai->GetBot(), questId, objective))
		return false;

	int32 reqEntry = quest->ReqCreatureOrGOId[objective];
	uint32 reqCount = quest->ReqCreatureOrGOCount[objective];

	if (reqEntry != 0 && entry == reqEntry && reqCount != 0 && questStatus.m_creatureOrGOcount[objective] < reqCount)
		return true;

	uint32 itemReq = quest->ReqItemCount[objective];
	uint32 itemHas = questStatus.m_itemcount[objective];

	if (itemReq && itemHas < itemReq)
	{
		std::list<int32> drops = GAI_VALUE2(std::list<int32>, "item drop list", quest->ReqItemId[objective]);
		if (std::find(drops.begin(), drops.end(), entry) != drops.end())
		{
			// As in the relations above: what everybody can loot is looked for where it drops often, if there is such a place. One Mangy
			// Wolf in 5000 carries Linen Cloth, and paladins hunted them for The Tome of Divinity (2026-12-31).
			auto const dropsOften = [&](int32 source)
			{
				return GAI_VALUE2(float, "loot chance", std::to_string(source) + " " + std::to_string(quest->ReqItemId[objective])) > 5.0f;
			};

			ItemPrototype const* proto = sObjectMgr.GetItemPrototype(quest->ReqItemId[objective]);
			if (!proto || proto->Class == ITEM_CLASS_QUEST || dropsOften(entry) || std::none_of(drops.begin(), drops.end(), dropsOften))
				return true;
		}

		if (objective == 0 && entry == -(int32)MANA_RIFT && IsRiftQuest(questId) && CatchesRiftSpawn(ai->GetBot()))
			return true;

		if (const uint32 catcher = entry > 0 ? SpiritCatcher(quest, objective) : 0)
		{
			ItemRequiredTargetMapBounds bounds = sObjectMgr.GetItemRequiredTargetMapBounds(catcher);
			for (ItemRequiredTargetMap::const_iterator itr = bounds.first; itr != bounds.second; ++itr)
				if (itr->second.m_uiTargetEntry == uint32(entry))
					return ai->GetBot()->HasItemCount(catcher, 1);
		}

		auto combined = CombineQuests().find(questId);
		if (combined != CombineQuests().end() && combined->second.count(objective) && entry < 0 && combined->second.at(objective).objects.count(-entry))
			return true;
	}

	return false;
}

bool CanUseItemOn::IsQuestItemForEntry(PlayerbotAI* ai, uint32 itemId, int32 entry)
{
	QuestStatusMap& questStatusMap = ai->GetBot()->getQuestStatusMap();

	for (auto& [questId, questStatusData] : questStatusMap)
	{
		Quest const* quest = sObjectMgr.GetQuestTemplate(questId);

		if (!quest || !quest->IsActive() || questStatusData.m_status != QUEST_STATUS_INCOMPLETE)
			continue;

		if (quest->GetSrcItemId() != itemId && !NeedQuestObjectiveValue::IsFetchedItem(questId, itemId))
			continue;

		for (uint32 objective = 0; objective < QUEST_OBJECTIVES_COUNT; objective++)
			if (NeedQuestObjectiveValue::IsNeeded(ai, questId, objective, entry))
				return true;
	}

	return false;
}

std::list<Item*> CanUseItemOn::GetQuestSourceItems(PlayerbotAI* ai)
{
	std::list<Item*> sourceItems;
	std::set<uint32> itemIds;

	for (auto& [questId, questStatusData] : ai->GetBot()->getQuestStatusMap())
	{
		if (questStatusData.m_status != QUEST_STATUS_INCOMPLETE)
			continue;

		Quest const* quest = sObjectMgr.GetQuestTemplate(questId);

		if (!quest || !quest->IsActive())
			continue;

		std::vector<uint32> questItems = { quest->GetSrcItemId() };
		auto fetched = NeedQuestObjectiveValue::FetchQuests().find(questId);
		if (fetched != NeedQuestObjectiveValue::FetchQuests().end())
			for (auto& [objective, items] : fetched->second)
				for (auto& fetchedItem : items)
					questItems.push_back(fetchedItem.itemId);

		for (uint32 itemId : questItems)
		{
			if (!itemId || !itemIds.insert(itemId).second)
				continue;

			Item* item = ai->GetBot()->GetItemByEntry(itemId);

			// Not one with no charges left (a used-up Taming Rod): the quest log cleanup drops its quest.
			if (item && item->GetProto()->Spells[0].SpellCharges > 0 && item->GetSpellCharges(0) == 0)
				continue;

			if (item && ai->GetBot()->CanUseItem(item->GetProto()) == EQUIP_ERR_OK)
				sourceItems.push_back(item);
		}
	}

	return sourceItems;
}

bool CanUseItemOn::HasQuestItemForEntry(PlayerbotAI* ai, int32 entry)
{
	std::list<Item*> questItems = GetQuestSourceItems(ai);

	for (Item* item : questItems)
	{
		if (!item)
			continue;

		if (IsQuestItemForEntry(ai, item->GetProto()->ItemId, entry))
			return true;
	}

	return false;
}

float CanUseItemOn::GetScriptTargetRadius(SpellEntry const* spellInfo, Map* map)
{
	float radius = spellInfo->EffectRadiusIndex[EFFECT_INDEX_0]
		? GetSpellRadius(sSpellRadiusStore.LookupEntry(spellInfo->EffectRadiusIndex[EFFECT_INDEX_0]))
		: GetSpellMaxRange(sSpellRangeStore.LookupEntry(spellInfo->rangeIndex));

	if (radius == 50000.f)
		radius = 200.f;
	else if (radius == 0.f)
		radius = map->IsDungeon() ? DEFAULT_VISIBILITY_INSTANCE : DEFAULT_VISIBILITY_DISTANCE;

	return radius;
}

namespace
{
	bool HasSpellFocusNearby(Player* bot, SpellEntry const* spellInfo)
	{
		if (!spellInfo->RequiresSpellFocus)
			return true;

		GameObject* focus = nullptr;
		MaNGOS::GameObjectFocusCheck focusCheck(bot, spellInfo->RequiresSpellFocus);
		MaNGOS::GameObjectSearcher<MaNGOS::GameObjectFocusCheck> focusSearcher(focus, focusCheck);
		Cell::VisitGridObjects(bot, focusSearcher, bot->GetMap()->GetVisibilityDistance());

		return focus != nullptr;
	}

	std::vector<int32> PendingObjectiveEntries(PlayerbotAI* ai, uint32 itemId)
	{
		std::vector<int32> entries;

		for (auto& [questId, questStatusData] : ai->GetBot()->getQuestStatusMap())
		{
			Quest const* quest = sObjectMgr.GetQuestTemplate(questId);

			if (!quest || !quest->IsActive() || questStatusData.m_status != QUEST_STATUS_INCOMPLETE)
				continue;

			if (quest->GetSrcItemId() != itemId && !NeedQuestObjectiveValue::IsFetchedItem(questId, itemId))
				continue;

			for (uint32 objective = 0; objective < QUEST_OBJECTIVES_COUNT; objective++)
			{
				int32 entry = quest->ReqCreatureOrGOId[objective];

				if (!entry || !quest->ReqCreatureOrGOCount[objective])
					continue;

				if (questStatusData.m_creatureOrGOcount[objective] >= quest->ReqCreatureOrGOCount[objective])
					continue;

				entries.push_back(entry);
			}

			// An event quest done by using its start item on a creature (Taming the Beast): that creature.
			if (quest->HasSpecialFlag(QUEST_SPECIAL_FLAG_EXPLORATION_OR_EVENT) && !questStatusData.m_explored)
			{
				ItemRequiredTargetMapBounds bounds = sObjectMgr.GetItemRequiredTargetMapBounds(itemId);
				for (ItemRequiredTargetMap::const_iterator itr = bounds.first; itr != bounds.second; ++itr)
					entries.push_back(itr->second.m_uiTargetEntry);
			}

			// An event quest done by using its start item at an object (Body and Heart): that object.
			auto focusQuest = NeedQuestObjectiveValue::FocusEventQuests().find(questId);
			if (focusQuest != NeedQuestObjectiveValue::FocusEventQuests().end() && !questStatusData.m_explored)
				for (uint32 entry : focusQuest->second)
					entries.push_back(-(int32)entry);

			// An item to make out of others at an object (the Pendant of the Sea Lion), once the bot has them all: that object.
			auto combined = NeedQuestObjectiveValue::CombineQuests().find(questId);
			if (combined != NeedQuestObjectiveValue::CombineQuests().end())
				for (auto& [objective, item] : combined->second)
					if (item.usedItemId == itemId && !NeedQuestObjectiveValue::ItemToFetch(ai->GetBot(), questId, objective))
						for (uint32 entry : item.objects)
							entries.push_back(-(int32)entry);
		}

		return entries;
	}

	std::vector<int32> ScriptTargetEntries(PlayerbotAI* ai, uint32 itemId, uint32 spellId, uint32 wantedType)
	{
		std::vector<int32> entries;

		SQLMultiStorage::SQLMSIteratorBounds<SpellTargetEntry> bounds = sSpellScriptTargetStorage.getBounds<SpellTargetEntry>(spellId);

		for (SQLMultiStorage::SQLMultiSIterator<SpellTargetEntry> scriptTarget = bounds.first; scriptTarget != bounds.second; ++scriptTarget)
		{
			if (scriptTarget->type != wantedType || scriptTarget->CanNotHitWithSpellEffect(EFFECT_INDEX_0))
				continue;

			int32 entry = (int32)scriptTarget->targetEntry;

			if (wantedType == SPELL_TARGET_TYPE_GAMEOBJECT)
				entry = -entry;

			if (CanUseItemOn::IsQuestItemForEntry(ai, itemId, entry))
				entries.push_back(entry);
		}

		return entries;
	}

	bool IsHereUseTarget(uint32 target)
	{
		switch (target)
		{
		case TARGET_NONE:
		case TARGET_UNIT_CASTER:
		case TARGET_LOCATION_CASTER_HOME_BIND:
		case TARGET_LOCATION_DATABASE:
		case TARGET_LOCATION_CASTER_DEST:
		case TARGET_LOCATION_CASTER_SRC:
		case TARGET_LOCATION_UNIT_MINION_POSITION:
		case TARGET_LOCATION_SCRIPT_NEAR_CASTER:
		case TARGET_LOCATION_CASTER_FRONT:
		case TARGET_LOCATION_CASTER_BACK:
		case TARGET_LOCATION_CASTER_LEFT:
		case TARGET_LOCATION_CASTER_RIGHT:
		case TARGET_LOCATION_CASTER_FRONT_RIGHT:
		case TARGET_LOCATION_CASTER_BACK_RIGHT:
		case TARGET_LOCATION_CASTER_BACK_LEFT:
		case TARGET_LOCATION_CASTER_FRONT_LEFT:
		case TARGET_LOCATION_CASTER_FRONT_LEAP:
#ifndef MANGOSBOT_ZERO
		case TARGET_LOCATION_CASTER_RANDOM_SIDE:
		case TARGET_LOCATION_CASTER_RANDOM_CIRCUMFERENCE:
		case TARGET_LOCATION_RANDOM_SIDE:
		case TARGET_LOCATION_CURRENT_REFERENCE:
		case TARGET_LOCATION_RANDOM_CIRCUMFERENCE:
#endif
		case TARGET_LOCATION_UNIT_POSITION:
		case TARGET_LOCATION_CASTER_TARGET_POSITION:
			return true;
		}

		return false;
	}

	class NeededEntryUnits
	{
	public:
		NeededEntryUnits(WorldObject const* obj, float range, std::set<uint32> const& entries, bool dead) :
			i_obj(obj), i_range(range), i_entries(entries), i_dead(dead) {}

		WorldObject const& GetFocusObject() const { return *i_obj; }

		bool operator()(Unit* unit) const
		{
			return unit && unit->IsAlive() != i_dead && unit->IsInWorld() && i_entries.count(unit->GetEntry()) &&
				i_obj->IsWithinDistInMap(unit, i_range);
		}

	private:
		WorldObject const* i_obj;
		float i_range;
		std::set<uint32> const& i_entries;
		bool i_dead;
	};

	class NeededEntryObjects
	{
	public:
		NeededEntryObjects(WorldObject const* obj, float range, std::set<uint32> const& entries) :
			i_obj(obj), i_range(range), i_entries(entries) {}

		WorldObject const& GetFocusObject() const { return *i_obj; }

		bool operator()(GameObject* object) const
		{
			return object && object->IsSpawned() && i_entries.count(object->GetEntry()) &&
				i_obj->IsWithinDistInMap(object, i_range);
		}

	private:
		WorldObject const* i_obj;
		float i_range;
		std::set<uint32> const& i_entries;
	};

	Unit* NearestNeededUnit(Player* bot, std::vector<int32> const& entries, float radius,
		std::map<ObjectGuid, time_t> const& usedTargets, time_t now, bool dead = false)
	{
		std::set<uint32> wanted;

		for (int32 entry : entries)
			if (entry > 0)
				wanted.insert((uint32)entry);

		if (wanted.empty())
			return nullptr;

		std::list<Unit*> units;
		NeededEntryUnits unitCheck(bot, radius, wanted, dead);
		MaNGOS::UnitListSearcher<NeededEntryUnits> unitSearcher(units, unitCheck);
		Cell::VisitAllObjects(bot, unitSearcher, radius);

		Unit* best = nullptr;
		float bestDistance = radius;

		for (Unit* unit : units)
		{
			auto used = usedTargets.find(unit->GetObjectGuid());

			if (used != usedTargets.end() && used->second > now)
				continue;

			float distance = bot->GetDistance(unit);

			if (distance <= bestDistance)
			{
				best = unit;
				bestDistance = distance;
			}
		}

		return best;
	}

	GameObject* NearestNeededGameObject(Player* bot, std::vector<int32> const& entries, float radius)
	{
		std::set<uint32> wanted;

		for (int32 entry : entries)
			if (entry < 0)
				wanted.insert((uint32)(-entry));

		if (wanted.empty())
			return nullptr;

		std::list<GameObject*> objects;
		NeededEntryObjects objectCheck(bot, radius, wanted);
		MaNGOS::GameObjectListSearcher<NeededEntryObjects> objectSearcher(objects, objectCheck);
		Cell::VisitAllObjects(bot, objectSearcher, radius);

		GameObject* best = nullptr;
		float bestDistance = radius;

		for (GameObject* object : objects)
		{
			float distance = bot->GetDistance(object);

			if (distance <= bestDistance)
			{
				best = object;
				bestDistance = distance;
			}
		}

		return best;
	}
}

namespace
{
	// The kinds of invisibility the creatures a quest wants dead have: quest -> creature -> kinds (a mask).
	const std::map<uint32, std::map<uint32, uint32>>& VeiledTargets()
	{
		static const std::map<uint32, std::map<uint32, uint32>> quests = []()
		{
			std::map<uint32, uint32> veiled;
			for (uint32 entry = 1; entry < sCreatureStorage.GetMaxEntry(); ++entry)
			{
				CreatureDataAddon const* addon = ObjectMgr::GetCreatureTemplateAddon(entry);
				for (uint32 const* aura = addon ? addon->auras : nullptr; aura && *aura; ++aura)
					if (SpellEntry const* spellInfo = sServerFacade.LookupSpellInfo(*aura))
						for (uint32 i = 0; i < MAX_EFFECT_INDEX; ++i)
							if (spellInfo->EffectApplyAuraName[i] == SPELL_AURA_MOD_INVISIBILITY)
								veiled[entry] |= 1 << (spellInfo->EffectMiscValue[i] & 31);
			}

			std::map<uint32, std::map<uint32, uint32>> found;
			for (auto& [questId, questPtr] : sObjectMgr.GetQuestTemplates())
				for (uint32 objective = 0; objective < QUEST_OBJECTIVES_COUNT; objective++)
				{
					std::list<int32> targets = { questPtr->ReqCreatureOrGOId[objective] };
					if (questPtr->ReqItemId[objective])
						for (int32 source : GAI_VALUE2(std::list<int32>, "item drop list", questPtr->ReqItemId[objective]))
							targets.push_back(source);

					for (int32 target : targets)
						if (target > 0 && veiled.count(target))
							found[questId][target] = veiled[target];
				}

			return found;
		}();

		return quests;
	}

	// The spirits of a shaman's trials are only seen after drinking a sapta at their shrine. All six shamans stood beside the
	// Minor Manifestation of Fire, sapta in their bags, and got no fire totem (2026-12-23).
	Item* SaptaToDrink(PlayerbotAI* ai)
	{
		Player* bot = ai->GetBot();
		if (bot->HasAuraType(SPELL_AURA_MOD_INVISIBILITY_DETECTION))
			return nullptr;

		for (auto& [questId, questStatus] : bot->getQuestStatusMap())
		{
			if (questStatus.m_status != QUEST_STATUS_INCOMPLETE)
				continue;

			auto quest = VeiledTargets().find(questId);
			if (quest == VeiledTargets().end())
				continue;

			for (auto& [entry, kinds] : quest->second)
			{
				bool needed = false;
				for (uint32 objective = 0; objective < QUEST_OBJECTIVES_COUNT; objective++)
					needed = needed || NeedQuestObjectiveValue::IsNeeded(ai, questId, objective, entry);

				if (!needed || !NearestNeededUnit(bot, { int32(entry) }, 40.0f, {}, 0))
					continue;

				std::vector<Item*> items;
				for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
					items.push_back(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));
				for (uint8 slot = INVENTORY_SLOT_BAG_START; slot < INVENTORY_SLOT_BAG_END; ++slot)
					if (Bag* bag = dynamic_cast<Bag*>(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot)))
						for (uint32 i = 0; i < bag->GetBagSize(); ++i)
							items.push_back(bag->GetItemByPos(i));

				for (Item* item : items)
				{
					if (!item)
						continue;

					ItemPrototype const* proto = item->GetProto();
					SpellEntry const* spellInfo = proto->Class == ITEM_CLASS_CONSUMABLE && proto->Spells[0].SpellId ? sServerFacade.LookupSpellInfo(proto->Spells[0].SpellId) : nullptr;
					if (!spellInfo || spellInfo->EffectApplyAuraName[EFFECT_INDEX_0] != SPELL_AURA_MOD_INVISIBILITY_DETECTION ||
						!(kinds & (1 << (spellInfo->EffectMiscValue[EFFECT_INDEX_0] & 31))))
						continue;

					if (sServerFacade.IsSpellReady(bot, spellInfo->Id, proto->ItemId) && bot->CanUseItem(proto) == EQUIP_ERR_OK && HasSpellFocusNearby(bot, spellInfo))
						return item;
				}
			}
		}

		return nullptr;
	}
}

bool IsTargetValidForItemUse(uint32 itemID, Unit* target);

// For Polly, as soon as she is out of her box.
static CanUseItemOn::ItemUse CrackerUse(Player* bot)
{
	using Need = NeedQuestObjectiveValue;
	CanUseItemOn::ItemUse result;
	if (bot->getClass() != CLASS_ROGUE || bot->GetQuestStatus(Need::PLUNDERING) != QUEST_STATUS_INCOMPLETE || !bot->HasItemCount(Need::CRACKER, 1))
		return result;

	for (Unit* polly : LivingNear(bot, Need::POLLY, 20.0f))
		if (bot->IsWithinLOSInMap(polly))
		{
			result.item = bot->GetItemByEntry(Need::CRACKER);
			result.unit = polly;
			break;
		}
	return result;
}

// At a mana rift: a coffer for one that lies stunned, else the cantation close to one that nobody sees yet.
static CanUseItemOn::ItemUse RiftItemUse(PlayerbotAI* ai)
{
	using Need = NeedQuestObjectiveValue;
	CanUseItemOn::ItemUse result;
	Player* bot = ai->GetBot();
	if (!Need::CatchesRiftSpawn(bot))
		return result;

	Item* coffers = bot->GetItemByEntry(Need::COFFERS);
	Item* cantation = bot->GetItemByEntry(Need::CANTATION);
	SpellEntry const* capture = coffers ? sServerFacade.LookupSpellInfo(coffers->GetProto()->Spells[0].SpellId) : nullptr;
	if (!capture || !cantation || !HasSpellFocusNearby(bot, capture))
		return result;

	const std::list<Unit*> spawns = RiftSpawnsNear(bot, 40.0f);
	auto cofferBy = [](Unit* unit, float range)
	{
		return GetClosestGameObjectWithEntry(unit, Need::EMPTY_COFFER, range) || GetClosestGameObjectWithEntry(unit, Need::FILLED_COFFER, range);
	};

	for (Unit* spawn : spawns)
		if (spawn->HasAura(Need::RIFT_STUNNED) && bot->GetDistance(spawn) < 18.0f && bot->IsWithinLOSInMap(spawn) && !cofferBy(spawn, 8.0f))
		{
			result.item = coffers;
			result.about = spawn;
			return result;
		}

	if (bot->IsInCombat() || bot->GetLootGuid() || bot->GetHealthPercent() < 60.0f || bot->GetPowerPercent() < 40.0f)
		return result;

	const std::map<ObjectGuid, time_t> used = ai->GetAiObjectContext()->GetValue<std::map<ObjectGuid, time_t>>("quest item used targets")->Get();
	const time_t now = time(nullptr);

	// Not before the last one is dealt with and in the bags. Others may be at it here too: their coffers are no reason to wait.
	for (auto& [guid, until] : used)
		if (guid.IsCreature() && guid.GetEntry() == Need::RIFT_SPAWN && until > now)
			return result;

	Unit* nearest = nullptr;
	for (Unit* spawn : spawns)
	{
		if (spawn->HasAura(Need::RIFT_SEEN))
		{
			if (bot->IsWithinLOSInMap(spawn) && !spawn->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_UNINTERACTIBLE)) // Beaten: it is gone in half a minute
				return result;
			continue;
		}

		if (!nearest || bot->GetDistance(spawn) < bot->GetDistance(nearest))
			nearest = spawn;
	}

	if (!nearest)
		return result;

	result.item = cantation;
	result.about = nearest;
	result.tooFar = bot->GetDistance(nearest) > 7.0f || !bot->IsWithinLOSInMap(nearest);
	return result;
}

// A gem that catches the spirit of a demon, for the warlocks' shards: on one that is about to die, and that dies during the channel.
// Fifteen had the quest and had killed demon after demon without it (2027-01-01).
static CanUseItemOn::ItemUse SpiritItemUse(PlayerbotAI* ai)
{
	CanUseItemOn::ItemUse result;
	Player* bot = ai->GetBot();
	if (bot->getClass() != CLASS_WARLOCK || !bot->IsInCombat())
		return result;

	Unit* target = ai->GetUnit(ai->GetAiObjectContext()->GetValue<ObjectGuid>("current target")->Get());
	if (!target || !target->IsAlive() || !target->IsCreature() || target->GetHealthPercent() > 30.0f || target->getAttackers().empty() ||
		!bot->IsWithinDistInMap(target, 28.0f) || !bot->IsWithinLOSInMap(target))
		return result;

	for (auto& [questId, status] : bot->getQuestStatusMap())
	{
		Quest const* quest = status.m_status == QUEST_STATUS_INCOMPLETE ? sObjectMgr.GetQuestTemplate(questId) : nullptr;
		if (!quest)
			continue;

		for (uint32 objective = 0; objective < QUEST_OBJECTIVES_COUNT; objective++)
			if (const uint32 catcher = NeedQuestObjectiveValue::SpiritCatcher(quest, objective))
				if (NeedQuestObjectiveValue::IsNeeded(ai, questId, objective, target->GetEntry()))
				{
					result.item = bot->GetItemByEntry(catcher);
					result.unit = target;
					return result;
				}
	}

	return result;
}

// What is used up one by one for a quest, wherever the bot is: shinbones to bend.
static Item* ItemToUseUp(Player* bot)
{
	if (bot->IsInCombat() || bot->GetLootGuid() || bot->IsNonMeleeSpellCasted(true))
		return nullptr;

	for (auto& [questId, objectives] : NeedQuestObjectiveValue::FetchQuests())
		for (auto& [objective, items] : objectives)
			for (auto& item : items)
				if (item.usedUp && NeedQuestObjectiveValue::ItemToFetch(bot, questId, objective))
					if (Item* found = bot->GetItemByEntry(item.itemId))
						return found;

	return nullptr;
}

// On the way to something else, past the place where an item is used up to call a creature or the like. A druid short of food
// called Lunaclaw as it passed the Moonkin Stone and walked on to the shop: the lunardust was gone (2026-12-30).
static bool IsPassingBy(PlayerbotAI* ai, ItemPrototype const* proto, SpellEntry const* spellInfo)
{
	if (proto->Spells[0].SpellCharges >= 0 || !spellInfo->RequiresSpellFocus)
		return false;

	for (uint32 i = 0; i < MAX_EFFECT_INDEX; ++i)
		if (spellInfo->Effect[i] == SPELL_EFFECT_QUEST_COMPLETE)
			return false;

	TravelTarget* target = ai->GetAiObjectContext()->GetValue<TravelTarget*>("travel target")->Get();
	if (!target || !target->IsActive() || !target->GetDestination())
		return false;

	QuestTravelDestination* destination = dynamic_cast<QuestTravelDestination*>(target->GetDestination());
	const uint32 goal = destination ? destination->GetQuestId() : 0;

	// Only quests with their own trip to that place.
	for (auto& [questId, objects] : NeedQuestObjectiveValue::FocusEventQuests())
		if (questId != goal && ai->GetBot()->IsActiveQuest(questId))
			if (Quest const* quest = sObjectMgr.GetQuestTemplate(questId))
				if (NeedQuestObjectiveValue::EventItem(quest) == proto->ItemId)
					return true;

	return false;
}

CanUseItemOn::ItemUse CanUseItemOn::GetQuestItemUse(PlayerbotAI* ai)
{
	ItemUse result;

	Player* bot = ai->GetBot();

	if (!bot->IsInWorld() || bot->IsBeingTeleported())
		return result;

	// In combat only a Taming Rod (an item made for one kind of creature) on its own beast while that beast fights the bot:
	// an Armored Scorpid attacks first, and Ohjosh then killed every one of them instead of taming it (2026-12-21).
	const bool inCombat = bot->IsInCombat();

	result = CrackerUse(bot);
	if (result.item)
		return result;

	result = RiftItemUse(ai);
	if (result.item)
		return result;

	result = SpiritItemUse(ai);
	if (result.item)
		return result;

	if (Item* toUseUp = ItemToUseUp(bot))
	{
		result.item = toUseUp;
		return result;
	}

	if (!inCombat)
		if (Item* sapta = SaptaToDrink(ai))
		{
			result.item = sapta;
			return result;
		}

	std::list<Item*> questItems = GetQuestSourceItems(ai);

	if (questItems.empty())
		return result;

	std::map<ObjectGuid, time_t> usedTargets = ai->GetAiObjectContext()->GetValue<std::map<ObjectGuid, time_t>>("quest item used targets")->Get();
	time_t now = time(nullptr);

	for (Item* item : questItems)
	{
		if (!item)
			continue;

		ItemPrototype const* proto = item->GetProto();
		uint32 spellId = proto->Spells[0].SpellId;

		if (!spellId)
			continue;

#ifdef MANGOSBOT_ZERO
		if (proto->Spells[0].SpellTrigger != ITEM_SPELLTRIGGER_ON_USE && proto->Spells[0].SpellTrigger != ITEM_SPELLTRIGGER_ON_NO_DELAY_USE)
#else
		if (proto->Spells[0].SpellTrigger != ITEM_SPELLTRIGGER_ON_USE)
#endif
			continue;

		SpellEntry const* spellInfo = sServerFacade.LookupSpellInfo(spellId);

		if (!spellInfo)
			continue;

		if (!sServerFacade.IsSpellReady(bot, spellId) || !sServerFacade.IsSpellReady(bot, spellId, proto->ItemId))
			continue;

		std::vector<int32> neededEntries = PendingObjectiveEntries(ai, proto->ItemId);

		if (neededEntries.empty() || IsPassingBy(ai, proto, spellInfo))
			continue;

		float radius = GetScriptTargetRadius(spellInfo, bot->GetMap());
		float castRange = GetSpellMaxRange(sSpellRangeStore.LookupEntry(spellInfo->rangeIndex));

		if (castRange > 0.f && castRange < 50000.f && castRange < radius)
			radius = castRange;

		uint32 targetType = spellInfo->EffectImplicitTargetA[EFFECT_INDEX_0];
		uint32 secondType = spellInfo->EffectImplicitTargetB[EFFECT_INDEX_0];

		bool picksUnit = targetType == TARGET_UNIT || targetType == TARGET_UNIT_ENEMY;
		ItemRequiredTargetMapBounds requiredTargets = sObjectMgr.GetItemRequiredTargetMapBounds(proto->ItemId);

		if (inCombat && (!picksUnit || requiredTargets.first == requiredTargets.second))
			continue;

		if (targetType == TARGET_UNIT_SCRIPT_NEAR_CASTER)
		{
			std::vector<int32> scriptEntries = ScriptTargetEntries(ai, proto->ItemId, spellId, SPELL_TARGET_TYPE_CREATURE);

			if (scriptEntries.empty() || !HasSpellFocusNearby(bot, spellInfo))
				continue;

			Unit* unit = NearestNeededUnit(bot, scriptEntries, radius, usedTargets, now);

			if (!unit)
				continue;

			result.item = item;
			result.unit = unit;
			return result;
		}

		if (targetType == TARGET_GAMEOBJECT || targetType == TARGET_GAMEOBJECT_SCRIPT_NEAR_CASTER ||
			secondType == TARGET_GAMEOBJECT || secondType == TARGET_GAMEOBJECT_SCRIPT_NEAR_CASTER)
		{
			if (!HasSpellFocusNearby(bot, spellInfo))
				continue;

			std::vector<int32> objectEntries = neededEntries;

			for (int32 entry : ScriptTargetEntries(ai, proto->ItemId, spellId, SPELL_TARGET_TYPE_GAMEOBJECT))
				objectEntries.push_back(entry);

			// Also one a short walk away: a bot sent to Marla's Grave stopped short of the 5 yards the item reaches.
			GameObject* object = NearestNeededGameObject(bot, objectEntries, std::max(radius, 30.f));

			if (!object)
				continue;

			result.tooFar = bot->GetDistance(object) > radius;

			auto used = usedTargets.find(object->GetObjectGuid());

			if (used != usedTargets.end() && used->second > now)
			{
				result.tooFar = false;
				continue;
			}

			result.item = item;
			result.gameObject = object;
			return result;
		}

		// An item made for one kind of creature, such as a Taming Rod: the nearest such creature in range.
		if (picksUnit && requiredTargets.first != requiredTargets.second)
		{
			std::vector<int32> targetEntries;
			for (ItemRequiredTargetMap::const_iterator itr = requiredTargets.first; itr != requiredTargets.second; ++itr)
				if (std::find(neededEntries.begin(), neededEntries.end(), (int32)itr->second.m_uiTargetEntry) != neededEntries.end())
					targetEntries.push_back(itr->second.m_uiTargetEntry);

			// Some want it dead: nobody finished Druid of the Claw, as the Voodoo Charm was kept for a living Rageclaw (2026-12-24).
			const bool dead = requiredTargets.first->second.m_uiType == ITEM_TARGET_TYPE_DEAD;
			if (dead && inCombat)
				continue;

			Unit* unit = NearestNeededUnit(bot, targetEntries, std::min(radius, 30.f), usedTargets, now, dead);

			// Not one that fights someone else; one that fights the bot is fine, also when the bot is not in combat yet.
			if (!unit || (unit->IsInCombat() && unit->GetVictim() != bot) || (inCombat && unit->GetVictim() != bot)
				|| !IsTargetValidForItemUse(proto->ItemId, unit))
				continue;

			result.item = item;
			result.unit = unit;
			return result;
		}

		if (!picksUnit && (IsHereUseTarget(targetType) || (spellInfo->Targets & TARGET_FLAG_DEST_LOCATION)))
		{
			if (!HasSpellFocusNearby(bot, spellInfo))
				continue;

			auto usedSelf = usedTargets.find(bot->GetObjectGuid());

			if (usedSelf != usedTargets.end() && usedSelf->second > now)
				continue;

			float hereRadius = std::min(radius, 40.f);

			if (!spellInfo->RequiresSpellFocus &&
				!NearestNeededUnit(bot, neededEntries, hereRadius, usedTargets, now) &&
				!NearestNeededGameObject(bot, neededEntries, hereRadius))
				continue;

			result.item = item;
			return result;
		}
	}

	return result;
}

bool NeedQuestObjectiveValue::HasIncompleteObjective(PlayerbotAI* ai)
{
	QuestStatusMap& questStatusMap = ai->GetBot()->getQuestStatusMap();

	for (auto& [questId, questStatusData] : questStatusMap)
	{
		Quest const* quest = sObjectMgr.GetQuestTemplate(questId);

		if (!quest || !quest->IsActive() || questStatusData.m_status != QUEST_STATUS_INCOMPLETE)
			continue;

		// Put off after dying for it: no reason to leave other work undone.
		if (ai->deadlyGoals.AvoidsObjectives(questId, ai->GetBot()->GetLevel()))
			continue;

		for (uint32 objective = 0; objective < QUEST_OBJECTIVES_COUNT; objective++)
		{
			if (quest->ReqCreatureOrGOId[objective] != 0 && quest->ReqCreatureOrGOCount[objective] != 0 &&
				questStatusData.m_creatureOrGOcount[objective] < quest->ReqCreatureOrGOCount[objective])
				return true;

			if (quest->ReqItemCount[objective] != 0 &&
				questStatusData.m_itemcount[objective] < quest->ReqItemCount[objective])
				return true;
		}

		// An event step bots know how to do: talking to a creature, or using the start item on a creature or at an object.
		if (quest->HasSpecialFlag(QUEST_SPECIAL_FLAG_EXPLORATION_OR_EVENT) && !questStatusData.m_explored)
		{
			if (GossipEventQuests().count(questId))
				return true;

			const uint32 sourceItem = quest->GetSrcItemId();
			if (sourceItem && ai->GetBot()->HasItemCount(sourceItem, 1))
			{
				ItemRequiredTargetMapBounds bounds = sObjectMgr.GetItemRequiredTargetMapBounds(sourceItem);
				if (bounds.first != bounds.second || FocusEventQuests().count(questId))
					return true;
			}
		}
	}

	return false;
}

bool NeedQuestObjectiveValue::HasQuestWork(PlayerbotAI* ai)
{
	for (auto& [questId, questStatusData] : ai->GetBot()->getQuestStatusMap())
	{
		Quest const* quest = sObjectMgr.GetQuestTemplate(questId);

		if (quest && quest->IsActive() && !questStatusData.m_rewarded && questStatusData.m_status == QUEST_STATUS_COMPLETE)
			return true;
	}

	return HasIncompleteObjective(ai);
}

bool NeedForQuestValue::Calculate()
{
	if (!Qualified::isValidNumberString(getQualifier()))
		return false;

	int32 entry = stoi(getQualifier());

	QuestStatusMap& questStatusMap = bot->getQuestStatusMap();

	for (auto& [questId, questStatusData] : questStatusMap)
	{
		Quest const* quest = sObjectMgr.GetQuestTemplate(questId);

		if (!quest || !quest->IsActive() || questStatusData.m_status != QUEST_STATUS_INCOMPLETE)
			continue;

		for (uint32 objective = 0; objective < QUEST_OBJECTIVES_COUNT; objective++)
		{
			if (!NeedQuestObjectiveValue::IsNeeded(ai, questId, objective, entry))
				continue;

			return true;
		}
	}

	return false;
}

WorldPosition NeedsLockPracticeValue::Boxes(Player* bot)
{
	// At Alther's Mill in Redridge, and on the wreck off Ratchet
	static const std::vector<WorldPosition> places = { WorldPosition(0, -9230.0f, -2700.0f, 89.0f), WorldPosition(1, -1458.0f, -3969.0f, 8.0f) };
	for (WorldPosition const& place : places)
		if (place.getMapId() == bot->GetMapId() && (bot->GetTeam() == HORDE) == (place.getMapId() == 1))
			return place;
	return WorldPosition();
}

bool NeedsLockPracticeValue::Calculate()
{
	static constexpr uint32 PICK_LOCK = 1804;
	if (bot->getClass() != CLASS_ROGUE || !bot->HasSpell(PICK_LOCK) || !bot->HasItemCount(ItemUsageValue::THIEVES_TOOLS, 1) || bot->GetSkillValue(SKILL_LOCKPICKING) >= ENOUGH || !Boxes(bot))
		return practising = false;

	if (practising)
		return true;

	for (auto& [questId, status] : bot->getQuestStatusMap())
	{
		Quest const* quest = status.m_rewarded || status.m_status != QUEST_STATUS_INCOMPLETE ? nullptr : sObjectMgr.GetQuestTemplate(questId);
		if (!quest || quest->GetRequiredClasses() != bot->getClassMask())
			continue;

		for (TravelDestination* destination : sTravelMgr.GetDestinations(PlayerTravelInfo(bot), (uint32)TravelDestinationPurpose::QuestAllObjective, { (int32)questId }, false, 0))
			if (destination->GetEntry() < 0 && NeedQuestObjectiveValue::LockAbove(bot, -destination->GetEntry()))
				return practising = true;
	}

	return false;
}

bool HasClassQuestWorkValue::Calculate()
{
	// None of it could be reached safely when the bot last looked: other quests and errands meanwhile.
	if (AI_VALUE2(time_t, "manual time", "class quests out of reach until") > time(0))
		return false;

	for (auto& [questId, questStatus] : bot->getQuestStatusMap())
	{
		if (questStatus.m_rewarded || (questStatus.m_status != QUEST_STATUS_INCOMPLETE && questStatus.m_status != QUEST_STATUS_COMPLETE))
			continue;

		Quest const* quest = sObjectMgr.GetQuestTemplate(questId);
		if (!quest || !quest->GetRequiredClasses() || (quest->GetRequiredClasses() & (quest->GetRequiredClasses() - 1)))
			continue;

		if (bot->CanRewardQuest(quest, false) && !NeedQuestObjectiveValue::OnlyEnemiesTake(bot, questId))
			return true;

		for (uint32 objective = 0; objective < QUEST_OBJECTIVES_COUNT; objective++)
			if (AI_VALUE2(bool, "need quest objective", std::to_string(questId) + "," + std::to_string(objective)))
				return true;
	}

	// A class quest waiting at its giver counts too (2026-12-21): hunters left Training the Beast at the trainer, and
	// with it Feed Pet and Revive Pet, while their pets went hungry.
	return !AI_VALUE(std::vector<uint32>, "available class quests").empty();
}

// The first quest that gives gear or a spell, from this one on along its chain.
static Quest const* ClassQuestReward(Quest const* quest, uint32& spell, uint32& item)
{
	for (uint32 step = 0; quest && step < 10; ++step)
	{
		spell = quest->GetRewSpellCast() ? quest->GetRewSpellCast() : quest->GetRewSpell();
		ItemPrototype const* proto = quest->RewItemId[0] ? sObjectMgr.GetItemPrototype(quest->RewItemId[0]) : nullptr;
		item = proto && proto->InventoryType != INVTYPE_NON_EQUIP ? proto->ItemId : 0;
		if (spell || item)
			return quest;

		const uint32 next = quest->GetBreadcrumbForQuestId() ? quest->GetBreadcrumbForQuestId() : quest->GetNextQuestInChain();
		quest = next ? sObjectMgr.GetQuestTemplate(next) : nullptr;
	}

	return nullptr;
}

bool AvailableClassQuestsValue::HasOtherVersion(Player* bot, Quest const* quest)
{
	uint32 spell = 0, item = 0;
	Quest const* reward = ClassQuestReward(quest, spell, item);
	if (!reward)
		return false;

	for (auto const& [otherId, status] : bot->getQuestStatusMap())
	{
		if (status.m_status == QUEST_STATUS_NONE && !status.m_rewarded)
			continue;

		Quest const* other = sObjectMgr.GetQuestTemplate(otherId);
		if (!other || other->GetRequiredClasses() != bot->getClassMask())
			continue;

		// A rewarded step counts only when it gave the reward itself, or two versions half done would block each other.
		uint32 otherSpell = 0, otherItem = 0;
		Quest const* otherReward = ClassQuestReward(other, otherSpell, otherItem);
		if (!otherReward || otherReward == reward || (status.m_rewarded && otherReward != other))
			continue;

		if ((spell && spell == otherSpell) || (item && item == otherItem))
			return true;
	}

	return false;
}

std::vector<uint32> AvailableClassQuestsValue::Calculate()
{
	std::vector<uint32> quests;

	for (auto const& [questId, quest] : sObjectMgr.GetQuestTemplates())
	{
		// Open to this class alone: Vile Familiars, open to five, is a starting quest in the Valley of Trials.
		if (quest->GetRequiredClasses() != bot->getClassMask() || !quest->IsActive())
			continue;

		if (bot->GetQuestStatus(questId) != QUEST_STATUS_NONE || !bot->CanTakeQuest(quest.get(), false))
			continue;

		// Every Alliance city has its own version. Ridu, a dwarf with the dagger of the dwarven rogues, crossed the Wetlands
		// at level 12 for the same dagger in Darnassus, and died there again and again (2026-12-25).
		if (HasOtherVersion(bot, quest.get()))
			continue;

		quests.push_back(questId);
	}

	return quests;
}

uint8 FreeQuestLogSlotValue::Calculate()
{
	uint8 numQuest = 0;
	for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
	{
		uint32 questId = bot->GetQuestSlotQuestId(slot);

		if (!questId)
			continue;

		Quest const* quest = sObjectMgr.GetQuestTemplate(questId);
		if (!quest)
			continue;

		numQuest++;
	}

	return MAX_QUEST_LOG_SIZE - numQuest;
}

uint32 DialogStatusValue::getDialogStatus(Player* bot, int32 questgiver, uint32 questId)
{
	uint32 dialogStatus = DIALOG_STATUS_NONE;

	QuestRelationsMapBounds rbounds;                        // QuestRelations (quest-giver)
	QuestRelationsMapBounds irbounds;                       // InvolvedRelations (quest-finisher)

	if (questgiver > 0)
	{
		rbounds = sObjectMgr.GetCreatureQuestRelationsMapBounds(questgiver);
		irbounds = sObjectMgr.GetCreatureQuestInvolvedRelationsMapBounds(questgiver);
	}
	else
	{
		rbounds = sObjectMgr.GetGOQuestRelationsMapBounds(questgiver * -1);
		irbounds = sObjectMgr.GetGOQuestInvolvedRelationsMapBounds(questgiver * -1);
	}

	// Check markings for quest-finisher
	for (QuestRelationsMap::const_iterator itr = irbounds.first; itr != irbounds.second; ++itr)
	{
		if (questId && itr->second != questId)
			continue;

		Quest const* pQuest = sObjectMgr.GetQuestTemplate(itr->second);

		uint32 dialogStatusNew = DIALOG_STATUS_NONE;

		if (!pQuest || !pQuest->IsActive())
		{
			continue;
		}

		QuestStatus status = bot->GetQuestStatus(itr->second);

		if ((status == QUEST_STATUS_COMPLETE && !bot->GetQuestRewardStatus(itr->second)) ||
			(pQuest->IsAutoComplete() && bot->CanTakeQuest(pQuest, false)))
		{
			if (pQuest->IsAutoComplete() && pQuest->IsRepeatable())
			{
				dialogStatusNew = DIALOG_STATUS_REWARD_REP;
			}
			else
			{
				dialogStatusNew = DIALOG_STATUS_REWARD2;
			}
		}
		else if (status == QUEST_STATUS_INCOMPLETE)
		{
			dialogStatusNew = DIALOG_STATUS_INCOMPLETE;
		}

		if (dialogStatusNew > dialogStatus)
		{
			dialogStatus = dialogStatusNew;
		}
	}

	// check markings for quest-giver
	for (QuestRelationsMap::const_iterator itr = rbounds.first; itr != rbounds.second; ++itr)
	{
		if (questId && itr->second != questId)
			continue;

		Quest const* pQuest = sObjectMgr.GetQuestTemplate(itr->second);

		uint32 dialogStatusNew = DIALOG_STATUS_NONE;

		if (!pQuest || !pQuest->IsActive())
		{
			continue;
		}

		QuestStatus status = bot->GetQuestStatus(itr->second);

		if (status == QUEST_STATUS_NONE)                    // For all other cases the mark is handled either at some place else, or with involved-relations already
		{
			if (bot->CanSeeStartQuest(pQuest) && CanAcceptQuestValue::IsWorthTaking(bot, pQuest))
			{
				if (bot->SatisfyQuestLevel(pQuest, false))
				{
					int32 lowLevelDiff = sWorld.getConfig(CONFIG_INT32_QUEST_LOW_LEVEL_HIDE_DIFF);
					if (pQuest->IsAutoComplete() || (pQuest->IsRepeatable() && bot->getQuestStatusMap()[itr->second].m_rewarded))
					{
						dialogStatusNew = DIALOG_STATUS_REWARD_REP;
					}
                    else if (lowLevelDiff < 0 || bot->GetLevel() <= bot->GetQuestLevelForPlayer(pQuest) + uint32(lowLevelDiff) || pQuest->GetRequiredClasses())
					{
						dialogStatusNew = DIALOG_STATUS_AVAILABLE;
					}
					else
					{
#ifndef MANGOSBOT_TWO
						dialogStatusNew = DIALOG_STATUS_CHAT;
#else
						dialogStatusNew = DIALOG_STATUS_LOW_LEVEL_AVAILABLE;
#endif
					}
				}
				else
				{
					dialogStatusNew = DIALOG_STATUS_UNAVAILABLE;
				}
			}
		}

		if (dialogStatusNew > dialogStatus)
		{
			dialogStatus = dialogStatusNew;
		}
	}

	return dialogStatus;
}

const std::set<uint32>& CanAcceptQuestValue::QuestsWithoutWay()
{
	static const std::set<uint32> without = []()
	{
		// What some bot has finished can be done after all, if by chance, such as an escort whose npc walked where the bot fought.
		std::set<uint32> done;
		std::ostringstream accounts;
		for (uint32 account : sPlayerbotAIConfig.randomBotAccounts)
			accounts << (accounts.tellp() > 0 ? "," : "") << account;
		if (accounts.tellp() > 0)
			if (auto result = CharacterDatabase.Query(("SELECT DISTINCT q.quest FROM character_queststatus q JOIN characters c ON c.guid = q.guid "
				"WHERE q.rewarded = 1 AND c.account IN (" + accounts.str() + ")").c_str()))
				do done.insert(result->Fetch()[0].GetUInt32()); while (result->NextRow());

		EntryGuidps const places = GAI_VALUE(EntryGuidps, "entry guidps");
		auto hasPlace = [&places](int32 entry)
		{
			auto const at = places.find(entry);
			return at != places.end() && !at->second.empty();
		};

		std::unordered_map<uint32, uint32> known;
		for (auto& [entry, relation] : GAI_VALUE(EntryQuestRelationMap, "entry quest relation"))
			if (hasPlace(entry))
				for (auto& [questId, flag] : relation)
					known[questId] |= flag;

		constexpr uint32 QUEST_GOALS = (uint32)TravelDestinationPurpose::QuestObjective1 | (uint32)TravelDestinationPurpose::QuestObjective2 |
			(uint32)TravelDestinationPurpose::QuestObjective3 | (uint32)TravelDestinationPurpose::QuestObjective4;
		std::set<uint32> found;
		for (auto& [questId, questPtr] : sObjectMgr.GetQuestTemplates())
		{
			Quest const* quest = questPtr.get();
			if (!quest->IsActive() || quest->IsAutoComplete() || quest->GetRequiredClasses() || done.count(questId))
				continue;

			bool hasGoal = false, missing = false;
			for (uint32 objective = 0; objective < QUEST_OBJECTIVES_COUNT && !missing; objective++)
			{
				const uint32 itemId = quest->ReqItemId[objective] != quest->GetSrcItemId() ? quest->ReqItemId[objective] : 0;
				if (!itemId && !quest->ReqCreatureOrGOId[objective])
					continue;

				hasGoal = true;
				if (known[questId] & (1 << (objective + 1)))
					continue;

				if (itemId)
				{
					// Trade goods can be made or bought, and what drops now and then comes along with the fights.
					ItemPrototype const* proto = sObjectMgr.GetItemPrototype(itemId);
					if (proto && proto->Class != ITEM_CLASS_QUEST && proto->Bonding != BIND_QUEST_ITEM && proto->Bonding != BIND_WHEN_PICKED_UP)
						continue;

					std::list<int32> const sources = GAI_VALUE2(std::list<int32>, "item drop list", itemId);
					if (std::any_of(sources.begin(), sources.end(), hasPlace))
						continue;
				}
				missing = true;
			}

			if (missing || (!hasGoal && quest->HasSpecialFlag(QUEST_SPECIAL_FLAG_EXPLORATION_OR_EVENT) && !(known[questId] & QUEST_GOALS) &&
				!NeedQuestObjectiveValue::IsSpotToVisit(questId)))
				found.insert(questId);
		}

		std::ostringstream out;
		for (uint32 questId : found)
			out << " " << questId;
		sLog.outString("%u quests bots leave alone, with no way to do them:%s", (uint32)found.size(), out.str().c_str());
		return found;
	}();

	return without;
}

bool CanAcceptQuestValue::IsWorthTaking(Player* bot, Quest const* quest)
{
	PlayerbotAI* ai = bot->GetPlayerbotAI();
	if (ai && sRandomPlayerbotMgr.IsRandomBot(bot) && !ai->HasActivePlayerMaster() && !HelpParty::MayTake(bot, quest->GetQuestId()))
		return false;

	if (!ai || !sRandomPlayerbotMgr.IsRandomBot(bot) || ai->HasActivePlayerMaster() || quest->GetRequiredClasses() || quest->IsAutoComplete())
		return true;

	if (QuestsWithoutWay().count(quest->GetQuestId()))
		return false;

	uint8 held = 0;
	for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
		held += bot->GetQuestSlotQuestId(slot) != 0;

	// Above this the log is cleaned (CleanQuestLogAction), of quests that are too hard or too easy first.
	if (held < MAX_QUEST_LOG_SIZE - 6)
		return true;

	// One it has dropped before waits until there is room again. The record of it stays, also over a restart. In two days the bots
	// had dropped 8320 quests and finished 4689; four in ten were the same bot's fourth time or more (2026-12-29).
	auto const known = bot->getQuestStatusMap().find(quest->GetQuestId());
	if (known != bot->getQuestStatusMap().end() && known->second.m_status == QUEST_STATUS_NONE && !known->second.m_rewarded)
		return false;

	AiObjectContext* context = ai->GetAiObjectContext();
	const int32 level = bot->GetLevel();
	const int32 questLevel = bot->GetQuestLevelForPlayer(quest);
	const int32 lowLevelDiff = sWorld.getConfig(CONFIG_INT32_QUEST_LOW_LEVEL_HIDE_DIFF);
	const bool isGray = lowLevelDiff >= 0 && level > questLevel + lowLevelDiff;
	const bool isRed = level + 5 <= questLevel;
	return !(isGray || isRed) || !AI_VALUE(bool, "can fight equal");
}

bool CanAcceptQuestValue::CanAcceptAutoCompleteQuest(Player* bot, int32 questgiver)
{
	QuestRelationsMapBounds rbounds;

	if (questgiver > 0)
		rbounds = sObjectMgr.GetCreatureQuestRelationsMapBounds(questgiver);
	else
		rbounds = sObjectMgr.GetGOQuestRelationsMapBounds(questgiver * -1);

	for (QuestRelationsMap::const_iterator itr = rbounds.first; itr != rbounds.second; ++itr)
	{
		Quest const* pQuest = sObjectMgr.GetQuestTemplate(itr->second);

		if (!pQuest || !pQuest->IsActive() || !pQuest->IsAutoComplete())
			continue;

		if (bot->GetQuestStatus(itr->second) != QUEST_STATUS_NONE)
			continue;

		if (bot->CanRewardQuest(pQuest, false))
			continue;

		if (pQuest->IsRepeatable() && bot->getQuestStatusMap()[itr->second].m_rewarded)
			continue;

		if (bot->CanSeeStartQuest(pQuest) && bot->SatisfyQuestLevel(pQuest, false))
			return true;
	}

	return false;
}


bool NeedQuestRewardValue::Calculate()
{
	uint32 questId = stoi(getQualifier());
	Quest const* pQuest = sObjectMgr.GetQuestTemplate(questId);

	if (pQuest->GetRequiredClasses()) //Always try to do class quests.
        return true;

	for (uint8 i = 0; i < pQuest->GetRewChoiceItemsCount(); ++i)
	{
		ItemUsage usage = AI_VALUE2_LAZY(ItemUsage, "item usage", pQuest->RewChoiceItemId[i]);
		if (usage == ItemUsage::ITEM_USAGE_EQUIP || usage == ItemUsage::ITEM_USAGE_BAD_EQUIP)
			return true;
	}

	return false;
}

bool NeedQuestObjectiveValue::CanGetItemSomewhere(const uint32 itemId, const uint32 reqCount, Player* bot)
{
    if (!GAI_VALUE2(std::list<int32>, "item drop list", itemId).empty()) //Can get it from drop.
        return true;

    if (GAI_VALUE2(std::list<int32>, "item vendor list", itemId).empty()) //Can not get it from vendor.
        return true;

    ItemPrototype const* proto = sObjectMgr.GetItemPrototype(itemId);

    if (!proto)
        return true;

    if (bot->GetMoney() > proto->BuyPrice * reqCount) //Bot has money to buy item from vendor.
        return true;

	return false;
}

bool NeedQuestObjectiveValue::Calculate()
{
	uint32 questId = getMultiQualifierInt(getQualifier(),0,",");
	if (!bot->IsActiveQuest(questId))
		return false;

	QuestStatusData& questStatus = bot->getQuestStatusMap().at(questId);

	if (getQualifier().find("reward") != std::string::npos)
    {
        return !questStatus.m_rewarded; //Still need the reward
    }

	if (questStatus.m_status != QUEST_STATUS_INCOMPLETE)
		return false;

	if (getQualifier().find(",") == std::string::npos) //Status of entire quest.
		return true;

#ifdef MANGOSBOT_TWO        
		switch (questId) {
		case 12687: //Into the Realm of Shadows
			return true; //No objectives for this quest.
		}
#endif

	Quest const* pQuest = sObjectMgr.GetQuestTemplate(questId);

	uint32 objective = getMultiQualifierInt(getQualifier(), 1, ",");

	uint32  reqCount = pQuest->ReqItemCount[objective];
	uint32  hasCount = questStatus.m_itemcount[objective];

	bool needItems = false;
    bool needCreatures = false;

	if (reqCount && hasCount < reqCount)
	{
		uint32 itemId = pQuest->ReqItemId[objective];

        if (CanGetItemSomewhere(itemId, reqCount, bot) && !ItemToFetch(bot, questId, objective))
            needItems = true;
	}

	reqCount = pQuest->ReqCreatureOrGOCount[objective];
	hasCount = questStatus.m_creatureOrGOcount[objective];

	if (reqCount && hasCount < reqCount && !ItemToFetch(bot, questId, objective))
        needCreatures = true;

	if (objective == 3)
		for (uint32 other = 0; other < 3; other++)
			if (ItemToFetch(bot, questId, other))
				needCreatures = true;

	// An event quest done by using its start item on a creature, such as Taming the Beast: that creature is
	// the second objective in the "entry quest relation" map, wanted until the event has happened.
	bool needEvent = false;
	if (objective == 1 && pQuest->HasSpecialFlag(QUEST_SPECIAL_FLAG_EXPLORATION_OR_EVENT) && !questStatus.m_explored)
	{
		const uint32 sourceItem = pQuest->GetSrcItemId();
		ItemRequiredTargetMapBounds bounds = sObjectMgr.GetItemRequiredTargetMapBounds(sourceItem);
		needEvent = sourceItem && bounds.first != bounds.second && bot->HasItemCount(sourceItem, 1);
	}

	if (objective == 0 && pQuest->HasSpecialFlag(QUEST_SPECIAL_FLAG_EXPLORATION_OR_EVENT) && !questStatus.m_explored &&
		GossipEventQuests().count(questId))
		needEvent = true;

	// An event quest done by using its start item at an object, such as Body and Heart: that object is the third.
	if (objective == 2 && !questStatus.m_explored && FocusEventQuests().count(questId) && bot->HasItemCount(EventItem(pQuest), 1))
		needEvent = true;

	if (objective == 3 && !questStatus.m_explored && pQuest->HasSpecialFlag(QUEST_SPECIAL_FLAG_EXPLORATION_OR_EVENT) && IsSpotToVisit(questId))
		needEvent = true;

	return needItems || needCreatures || needEvent;
}

bool NeedQuestObjectiveValue::IsStartItemTarget(Player* bot, uint32 entry)
{
	for (auto& [questId, questStatus] : bot->getQuestStatusMap())
	{
		if (questStatus.m_status != QUEST_STATUS_INCOMPLETE || questStatus.m_explored)
			continue;

		Quest const* quest = sObjectMgr.GetQuestTemplate(questId);
		if (!quest || !quest->HasSpecialFlag(QUEST_SPECIAL_FLAG_EXPLORATION_OR_EVENT) || !quest->GetSrcItemId() || !bot->HasItemCount(quest->GetSrcItemId(), 1))
			continue;

		ItemRequiredTargetMapBounds bounds = sObjectMgr.GetItemRequiredTargetMapBounds(quest->GetSrcItemId());
		for (ItemRequiredTargetMap::const_iterator itr = bounds.first; itr != bounds.second; ++itr)
			if (itr->second.m_uiTargetEntry == entry && itr->second.m_uiType != ITEM_TARGET_TYPE_DEAD) // one it is used on alive
				return true;
	}

	return false;
}

bool CanUseItemOn::Calculate()
{
	uint32 itemId = getMultiQualifierInt(getQualifier(), 0, ",");
	std::string guidPString = getMultiQualifierStr(getQualifier(), 1, ",");
	GuidPosition guidP(guidPString);

	Unit* unit = nullptr;
	GameObject* gameObject = nullptr;

	if (!guidP)
		return false;

	switch (itemId)
    {
        case 17117:                                                                                                                 //Rat Catcher's Flute
            return guidP.IsCreature() && guidP.GetEntry() == 13016;                                                                 //Deeprun Rat
        case 52566:                                                                                                                 //Motivate-a-Tron (currently broken?)
            return guidP.IsCreature() && guidP.GetEntry() == 39623;                                                                 //Gnome Citizen
        case 38607:                                                                                                                 //Battle-worn Sword
            return guidP.IsGameObject() && (std::find(RUNEFORGES.begin(), RUNEFORGES.end(), guidP.GetEntry()) != RUNEFORGES.end()); //Runeforge
        case 39253:                                                                                                                 //Gift of the Harester
            return guidP.IsCreature() && guidP.GetEntry() == 28819;                                                                 //Scarlet Miner
        case 39645:                                                                                                                 //Makeshift Cover
            return guidP.IsCreature() && guidP.GetEntry() == 28936;                                                                 //Scarlet Commander
            /*        case 39700:                                                                                                                 //Horn of the Frostbrood
        
			switch (AI_VALUE(TravelTarget*, "travel target")->GetEntry())
            case 29102: //HearthglenCrusader
            case 29103: //Tirisfal Crusader
            case 29104: //Scarlet Ballista
		
            return !AI_VALUE2(bool, "trigger active", "in vehicle") && AI_VALUE2(bool, "need quest objective", "12779"); //Mount up!
		*/
    }

	if (guidP.IsUnit())
		unit = guidP.GetUnit(bot->GetInstanceId());
	else if (guidP.IsGameObject())
		gameObject = guidP.GetGameObject(bot->GetInstanceId());

	ItemPrototype const* proto = sObjectMgr.GetItemPrototype(itemId);

	if (!proto)
		return false;

	bool tryRandomCast = !urand(0, 20);

	uint32 spellId = proto->Spells[0].SpellId;
	if (spellId)
	{
		SpellEntry const* spellInfo = sServerFacade.LookupSpellInfo(spellId);

		if (unit)
		{
			if (spellInfo->Effect[0] == SPELL_EFFECT_DUMMY && spellInfo->Id == 19938)  // Awaken Lazy Peon (hardcoded in core!)
			{
				// 17743 = Lazy Peon Sleep | 10556 = Lazy Peon
				if (!unit->HasAura(17743) || unit->GetEntry() != 10556)
					return false;

				return true;
			}

			if (ai->CanCastSpell(spellId, unit, 0, false, nullptr, true))
			{
				if (CanUseItemOn::IsQuestItemForEntry(ai, itemId, (int32)guidP.GetEntry()))
					return true;

				return tryRandomCast;
			}
		}
		else if (gameObject)
		{
			if (ai->CanCastSpell(spellId, gameObject, 0, false, true))
				return tryRandomCast;
		}
	}

	return false;
};

bool HasNearbyQuestTakerValue::Calculate()
{
	std::list<ObjectGuid> possibleTargets = AI_VALUE(std::list<ObjectGuid>, "possible rpg targets");

	int32 travelEntry = AI_VALUE(TravelTarget*, "travel target")->GetEntry();
	
	for (auto& target : possibleTargets)
	{
		if (target.GetEntry() == travelEntry)
			continue;

		if(AI_VALUE2(bool, "can turn in quest npc", target.GetEntry()))
			return true;
	}

	std::list<ObjectGuid> possibleObjects = bot->GetMap()->IsDungeon() ? AI_VALUE(std::list<ObjectGuid>, "nearest game objects") : AI_VALUE(std::list<ObjectGuid>, "nearest game objects no los");

	for (auto& target : possibleObjects)
	{
		if (int32(target.GetEntry()) == (travelEntry * -1))
			continue;

		// Objects count below zero. A shaman with the ember in hand walked off from its brazier (2026-12-31).
		if (AI_VALUE2(bool, "can turn in quest npc", -int32(target.GetEntry())))
			return true;
	}

	return false;
};

// These have a dialog status of their own, so a bot never went anywhere to hand one in: Riho did other quests for nine hours with all
// 24 charms for the cauldron in Alterac in the bags (2026-12-31).
bool CanTurnInQuestValue::HasFinishedRepeatable(Player* bot, int32 questTaker)
{
	auto bounds = questTaker > 0 ? sObjectMgr.GetCreatureQuestInvolvedRelationsMapBounds(questTaker) : sObjectMgr.GetGOQuestInvolvedRelationsMapBounds(-questTaker);
	for (auto itr = bounds.first; itr != bounds.second; ++itr)
	{
		Quest const* quest = sObjectMgr.GetQuestTemplate(itr->second);
		if (!quest || !quest->IsActive() || !quest->IsAutoComplete() || !quest->IsRepeatable() || bot->GetQuestStatus(itr->second) != QUEST_STATUS_COMPLETE ||
			!bot->CanRewardQuest(quest, false))
			continue;

		bool room = true;
		for (uint32 i = 0; i < quest->GetRewItemsCount() && room; ++i)
		{
			ItemPosCountVec dest;
			room = !quest->RewItemId[i] || bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, quest->RewItemId[i], quest->RewItemCount[i]) == EQUIP_ERR_OK;
		}

		if (room)
			return true;
	}

	return false;
}

// Only for a reward the bot has room for: a shaman with the one Fire Sapta it can carry asked Telf Joolam for another without
// end, instead of going on with its trial (2026-12-23).
bool CanRepeatQuestValue::Calculate()
{
	if (AI_VALUE2(uint32, "dialog status", getQualifier()) != DIALOG_STATUS_REWARD_REP)
		return false;

	auto bounds = sObjectMgr.GetCreatureQuestInvolvedRelationsMapBounds(uint32(atoi(getQualifier().c_str())));
	for (auto itr = bounds.first; itr != bounds.second; ++itr)
	{
		Quest const* quest = sObjectMgr.GetQuestTemplate(itr->second);
		if (!quest || !quest->IsAutoComplete() || !bot->CanTakeQuest(quest, false) || !bot->CanRewardQuest(quest, false))
			continue;

		bool room = true;
		for (uint32 i = 0; i < quest->GetRewItemsCount() && room; ++i)
		{
			ItemPosCountVec dest;
			room = !quest->RewItemId[i] || bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, quest->RewItemId[i], quest->RewItemCount[i]) == EQUIP_ERR_OK;
		}

		if (room)
			return true;
	}

	return false;
}
