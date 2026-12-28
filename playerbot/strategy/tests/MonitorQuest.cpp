#include "playerbot/playerbot.h"
#include "MonitorQuest.h"
#include "Quests/QuestDef.h"
#include "TestRegistry.h"

using namespace ai;

// =====================================================
// Helpers
// =====================================================
namespace
{
    uint32 ExtractLeadingId(const std::string& monitorStr)
    {
        size_t idStart = monitorStr.find_first_not_of(' ');
        if (idStart == std::string::npos)
            return 0;

        std::string idStr;
        size_t idEnd = monitorStr.find_first_of(" =><", idStart);
        if (idEnd == std::string::npos)
            idStr = monitorStr.substr(idStart);
        else
            idStr = monitorStr.substr(idStart, idEnd - idStart);

        char* endPtr = nullptr;
        unsigned long val = std::strtoul(idStr.c_str(), &endPtr, 10);
        if (endPtr == idStr.c_str() || val == 0)
            return 0;

        return static_cast<uint32>(val);
    }
}

// =====================================================
// MonitorQuestComplete
// Format: "quest complete <questId> => pass/fail \"message\""
// True when quest status is COMPLETE or has been rewarded
// =====================================================
bool MonitorQuestComplete::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    uint32 questId = ExtractLeadingId(monitorStr);
    if (!questId)
        return false;

    QuestStatus status = bot->GetQuestStatus(questId);
    if (status == QUEST_STATUS_COMPLETE)
        return true;

    // Also check rewarded
    auto it = bot->getQuestStatusMap().find(questId);
    if (it != bot->getQuestStatusMap().end() && it->second.m_rewarded)
        return true;

    return false;
}

// =====================================================
// MonitorQuestRewarded
// Format: "quest rewarded <questId> => pass/fail \"message\""
// True only when quest has been turned in and rewarded
// =====================================================
bool MonitorQuestRewarded::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    uint32 questId = ExtractLeadingId(monitorStr);
    if (!questId)
        return false;

    auto it = bot->getQuestStatusMap().find(questId);
    if (it != bot->getQuestStatusMap().end() && it->second.m_rewarded)
        return true;

    return false;
}

bool MonitorQuestTurnedIn::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    uint32 questId = ExtractLeadingId(monitorStr);
    if (!questId)
        return false;

    return bot->GetQuestStatus(questId) != QUEST_STATUS_COMPLETE;
}

// =====================================================
// MonitorQuestActive
// Format: "quest active <questId> => pass/fail \"message\""
// True when bot has the quest in their log (incomplete or complete, not rewarded/none)
// =====================================================
bool MonitorQuestActive::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    uint32 questId = ExtractLeadingId(monitorStr);
    if (!questId)
        return false;

    QuestStatus status = bot->GetQuestStatus(questId);
    return (status == QUEST_STATUS_INCOMPLETE || status == QUEST_STATUS_COMPLETE);
}

// =====================================================
// MonitorQuestObjective
// Format: "quest objective <questId> <objIndex> done => pass/fail \"message\""
// True when a specific objective (0-3) is fully satisfied
// =====================================================
bool MonitorQuestObjective::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    size_t idStart = monitorStr.find_first_not_of(' ');
    if (idStart == std::string::npos)
        return false;

    size_t idEnd = monitorStr.find(' ', idStart);
    if (idEnd == std::string::npos)
        return false;

    std::string idStr = monitorStr.substr(idStart, idEnd - idStart);
    uint32 questId = static_cast<uint32>(std::strtoul(idStr.c_str(), nullptr, 10));
    if (!questId)
        return false;

    // Extract objective index
    size_t objStart = monitorStr.find_first_not_of(' ', idEnd);
    if (objStart == std::string::npos)
        return false;

    size_t objEnd = monitorStr.find_first_of(" =><", objStart);
    std::string objStr;
    if (objEnd == std::string::npos)
        objStr = monitorStr.substr(objStart);
    else
        objStr = monitorStr.substr(objStart, objEnd - objStart);

    uint32 objIndex = static_cast<uint32>(std::strtoul(objStr.c_str(), nullptr, 10));
    if (objIndex >= QUEST_OBJECTIVES_COUNT)
        return false;

    Quest const* quest = sObjectMgr.GetQuestTemplate(questId);
    if (!quest)
        return false;

    auto it = bot->getQuestStatusMap().find(questId);
    if (it == bot->getQuestStatusMap().end())
        return false;

    const QuestStatusData& statusData = it->second;

    // Optional "count <op> <N>" form (partial progress), e.g. "quest objective 123 2 count > 0 => pass".
    // Without it the objective must be fully satisfied ("done").
    size_t tokStart = monitorStr.find_first_not_of(" \t", objEnd == std::string::npos ? monitorStr.size() : objEnd);
    if (tokStart != std::string::npos && monitorStr.compare(tokStart, 5, "count") == 0)
    {
        size_t cmpStart = monitorStr.find_first_not_of(" \t", tokStart + 5);
        if (cmpStart == std::string::npos)
            return false;

        std::string op;
        std::string valueStr;
        std::string valueName;
        std::string parseMessage;
        if (TryParseComparisonValue(monitorStr.substr(cmpStart), valueName, op, valueStr, parseMessage, GetName()) != TestResult::PASS)
            return false;

        uint32 threshold = 0;
        if (TryParseUInt32Strict(valueStr, threshold, parseMessage, GetName()) != TestResult::PASS)
            return false;

        uint32 progress = 0;
        if (quest->ReqCreatureOrGOId[objIndex])
            progress = statusData.m_creatureOrGOcount[objIndex];
        else if (objIndex < QUEST_ITEM_OBJECTIVES_COUNT && quest->ReqItemId[objIndex])
            progress = bot->GetItemCount(quest->ReqItemId[objIndex], true);
        else
            return false;

        if (op == ">")
            return progress > threshold;
        if (op == "<")
            return progress < threshold;
        if (op == "==")
            return progress == threshold;
        if (op == "!=")
            return progress != threshold;

        return false;
    }

    // Check creature/GO count objective
    if (quest->ReqCreatureOrGOId[objIndex])
    {
        return statusData.m_creatureOrGOcount[objIndex] >= quest->ReqCreatureOrGOCount[objIndex];
    }

    // Check item count objective (if objIndex < QUEST_ITEM_OBJECTIVES_COUNT)
    if (objIndex < QUEST_ITEM_OBJECTIVES_COUNT && quest->ReqItemId[objIndex])
    {
        uint32 itemCount = bot->GetItemCount(quest->ReqItemId[objIndex], true);
        return itemCount >= quest->ReqItemCount[objIndex];
    }

    return false;
}

// =====================================================
// MonitorHasItem
// Format: "has item <itemId> => pass/fail \"message\""
// True when bot has at least 1 of the item, or with "has item <itemId> < <count>" fewer than that many
// =====================================================
bool MonitorWears::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    if (monitorStr.find("second weapon") != std::string::npos && monitorStr.find("second weapon") < monitorStr.find("=>"))
    {
        Item const* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
        return item && item->GetProto()->Class == ITEM_CLASS_WEAPON;
    }

    uint32 const itemId = ExtractLeadingId(monitorStr);
    for (uint8 slot = EQUIPMENT_SLOT_START; slot < INVENTORY_SLOT_BAG_END; ++slot)
        if (Item const* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            if (item->GetEntry() == itemId)
                return true;

    return false;
}

bool MonitorHasItem::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    uint32 itemId = ExtractLeadingId(monitorStr);
    if (!itemId)
        return false;

    const uint32 count = bot->GetItemCount(itemId, true);
    const size_t less = monitorStr.find('<');
    if (less != std::string::npos && less < monitorStr.find("=>"))
        return count < (uint32)atoi(monitorStr.c_str() + less + 1);

    const size_t more = monitorStr.find('>');
    if (more != std::string::npos && more > 0 && monitorStr[more - 1] != '=')
        return count > (uint32)atoi(monitorStr.c_str() + more + 1);

    return count > 0;
}

// =====================================================
// MonitorOnMap
// Format: "on map <mapId> => pass/fail \"message\""
// True when bot is on the specified map
// =====================================================
bool MonitorOnMap::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    uint32 mapId = ExtractLeadingId(monitorStr);
    if (!mapId && (" " + monitorStr + " ").find(" 0 ") == std::string::npos) // map 0 is valid, also at the end
        return false;

    return bot->GetMapId() == mapId;
}

// =====================================================
// MonitorHasPet
// Format: "has pet => pass/fail \"message\""
// True when the bot has a living hunter pet out
// =====================================================
bool MonitorHasPet::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    Pet* pet = bot->GetPet();
    return pet && pet->IsAlive() && pet->getPetType() == HUNTER_PET;
}

bool MonitorPetFights::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    Pet* pet = bot->GetPet();
    return pet && pet->IsAlive() && pet->GetVictim();
}

bool MonitorDemonOut::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    Pet* pet = bot->GetPet();
    return pet && pet->IsAlive() && pet->GetEntry() == ExtractLeadingId(monitorStr);
}

// =====================================================
// MonitorHasAura, MonitorLacksAura
// Format: "has aura <spellId> => pass/fail \"message\""
// =====================================================
bool MonitorStopped::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    float x, y, fromX, fromY;
    const size_t ahead = monitorStr.find("ahead of ");
    const size_t past = monitorStr.find("past ");
    const size_t start = ahead != std::string::npos ? ahead + 9 : past != std::string::npos ? past + 5 : std::string::npos;
    if (start == std::string::npos || sscanf(monitorStr.c_str() + start, "%f %f from %f %f", &x, &y, &fromX, &fromY) != 4)
        return false;

    const float botX = bot->GetPositionX() - x, botY = bot->GetPositionY() - y;
    if (bot->IsMoving() || std::hypot(botX, botY) > INTERACTION_DISTANCE + 1.0f)
        return false;

    const bool onNearSide = botX * (fromX - x) + botY * (fromY - y) > 0;
    return onNearSide == (ahead != std::string::npos);
}

bool MonitorKnows::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    uint32 spellId = ExtractLeadingId(monitorStr);
    return spellId && bot->HasSpell(spellId);
}

bool MonitorHasAura::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    uint32 spellId = ExtractLeadingId(monitorStr);
    return spellId && bot->HasAura(spellId);
}

bool MonitorLacksAura::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    const uint32 spellId = ExtractLeadingId(monitorStr);
    return spellId && !bot->HasAura(spellId);
}

bool MonitorGaveBuff::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    PlayerbotAI* ai = bot->GetPlayerbotAI();
    const size_t npc = monitorStr.find("npc ");
    const uint32 entry = npc == std::string::npos ? 0 : std::atoi(monitorStr.c_str() + npc + 4);
    for (const ObjectGuid& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>(entry ? "nearest npcs" : "nearest friendly players")->Get())
    {
        Unit* unit = ai->GetUnit(guid);
        if (!unit || unit == bot || (entry && unit->GetEntry() != entry))
            continue;
        for (auto const& [id, holder] : unit->GetSpellAuraHolderMap())
            if (holder->GetCasterGuid() == bot->GetObjectGuid())
                return true;
    }
    return false;
}

// =====================================================
// MonitorPetFed
// Format: "pet fed => pass/fail \"message\""
// True while the bot's hunter pet eats what it was fed (Feed Pet Effect)
// =====================================================
bool MonitorPetFed::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    Pet* pet = bot->GetPet();
    return pet && pet->IsAlive() && pet->getPetType() == HUNTER_PET && pet->HasAura(1539);
}

// =====================================================
// MonitorHasMount
// Format: "has mount => pass/fail \"message\""
// True when bot knows a mount spell
// =====================================================
bool MonitorHasMount::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    // Check common DK mount spell (Acherus Deathcharger)
    // SpellID 48778 = Acherus Deathcharger
    if (bot->HasSpell(48778))
        return true;

    // Check generic mount spells - any riding skill mount
    const PlayerSpellMap& spellMap = bot->GetSpellMap();
    for (const auto& pair : spellMap)
    {
        if (pair.second.state == PLAYERSPELL_REMOVED)
            continue;

        SpellEntry const* spellInfo = sSpellTemplate.LookupEntry<SpellEntry>(pair.first);
        if (!spellInfo)
            continue;

        // Check if it's a mount spell (has SPELL_AURA_MOUNTED effect)
        for (int i = 0; i < 3; ++i)
        {
            if (spellInfo->EffectApplyAuraName[i] == SPELL_AURA_MOUNTED)
                return true;
        }
    }

    return false;
}

// =====================================================
// MonitorNpcDead
// Format: "npc dead <location> => abort \"message\""
// True when the named creature location has no live unit on the bot's map
// (giver/taker died or despawned mid-test). GameObject locations are not
// covered, mirroring the setup-time require.
// =====================================================
bool MonitorNpcDead::IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const
{
    std::string locName = monitorStr;
    size_t arrow = locName.find("=>");
    if (arrow != std::string::npos)
        locName = locName.substr(0, arrow);
    size_t nameStart = locName.find_first_not_of(" \t");
    if (nameStart == std::string::npos)
        return false;
    size_t nameEnd = locName.find_last_not_of(" \t");
    locName = locName.substr(nameStart, nameEnd - nameStart + 1);
    if (locName.empty())
        return false;

    GuidPosition loc;
    if (!TestRegistry::ParseLocation(locName, loc))
        return false;

    if (!loc || !loc.IsCreature() || !loc.GetEntry())
        return false;

    if (!bot->IsInWorld() || !bot->GetMap())
        return false;

    uint32 instanceId = bot->GetMapId() == loc.getMapId() ? bot->GetInstanceId() : 0;

    Creature* liveNpc = loc.GetCreature(instanceId);
    if (!liveNpc)
        return false;

    if (!liveNpc->IsAlive())
        return true;

    return false;
}
