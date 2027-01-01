
#include "playerbot/playerbot.h"
#include "LootStrategyValue.h"
#include "playerbot/strategy/values/ItemUsageValue.h"
#include "playerbot/TradeWork.h"

using namespace ai;

void LootStrategyValue::Set(std::string newValue)
{
    //Backwards compatibility
    if (newValue == "normal")
        newValue = "equip,vendor,quest,skill,use";
    if(newValue == "disenchant")
        newValue = "equip,vendor,disenchant,quest,skill,use";
    if (newValue == "gray")
        newValue = "equip,vendor,disenchant,quest,skill,use,vendor";
    if (newValue == "all")
        newValue = "equip,vendor,disenchant,quest,skill,use,vendor,trash";

    SubStrategyValue::Set(newValue);
}

bool LootStrategyValue::CanLoot(ItemQualifier& itemQualifier, PlayerbotAI* ai)
{
    AiObjectContext* context = ai->GetAiObjectContext();

    ItemUsage usage = AI_VALUE2(ItemUsage, "item usage", itemQualifier.GetQualifier());

    if (usage == ItemUsage::ITEM_USAGE_AMMO)
        return true;

    if(usage == ItemUsage::ITEM_USAGE_GUILD_TASK)
        return true;

    if (usage == ItemUsage::ITEM_USAGE_FORCE_NEED)
       return true;

    // What disenchanting gives, whether it was after that or after the rest of it: the item is gone either way.
    if (ItemUsageValue::IsEnchantingMaterial(itemQualifier.GetId()))
        return true;

    // Cloth for the tailors, also what the bot only keeps for bandages: it left it lying, and none was ever for sale (2027-01-01).
    // And what a miner smelts.
    if ((TradeWork::IsCloth(itemQualifier.GetId()) || TradeWork::IsOre(itemQualifier.GetId())) && usage != ItemUsage::ITEM_USAGE_NONE)
        return true;

    // The leather, herbs and stones it works with.
    if (usage == ItemUsage::ITEM_USAGE_KEEP && TradeWork::IsKept(ai->GetBot(), itemQualifier.GetId()))
        return true;

    if (usage == ItemUsage::ITEM_USAGE_FORCE_GREED)
        return true;

    std::vector<std::string> strategies = StrSplit(AI_VALUE(std::string, "loot strategy"), ",");
    
    for (std::string& strategy : strategies) //equip,quest,skill,disenchant,use,vendor,trash
    {
        if (strategy == "equip" && usage == ItemUsage::ITEM_USAGE_EQUIP)
            return true;
        if (strategy == "quest" && usage == ItemUsage::ITEM_USAGE_QUEST)
            return true;
        if (strategy == "skill" && usage == ItemUsage::ITEM_USAGE_SKILL)
            return true;
        if (strategy == "disenchant" && usage == ItemUsage::ITEM_USAGE_DISENCHANT)
            return true;
        if (strategy == "use" && usage == ItemUsage::ITEM_USAGE_USE)
            return true;
        if (strategy == "vendor" && (usage == ItemUsage::ITEM_USAGE_BAD_EQUIP || usage == ItemUsage::ITEM_USAGE_VENDOR || usage == ItemUsage::ITEM_USAGE_AH || usage == ItemUsage::ITEM_USAGE_BROKEN_AH))
            return true;
        if (strategy == "trash" && usage == ItemUsage::ITEM_USAGE_NONE)
            return true;
    }

    return false;
}