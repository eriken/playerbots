#include "CraftValues.h"
#include "ItemUsageValue.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/RandomItemMgr.h"

using namespace ai;

std::vector<uint32> CraftSpellsValue::Calculate()
{
    std::vector<uint32> spellIds;

    PlayerSpellMap const& spellMap = bot->GetSpellMap();

    for (auto& spell : spellMap)
    {
        uint32 spellId = spell.first;

        if (spell.second.state == PLAYERSPELL_REMOVED || spell.second.disabled || IsPassiveSpell(spellId))
            continue;

        const SpellEntry* pSpellInfo = sServerFacade.LookupSpellInfo(spellId);
        if (!pSpellInfo)
            continue;

#ifdef MANGOSBOT_TWO
        if (pSpellInfo->Effect[0] == SPELL_EFFECT_CREATE_ITEM_2 && spellId == 61288 && bot->IsSpellReady(61288)) //Todo handle other item_2 spells
        {
            spellIds.push_back(spellId);
            continue;
        }
#endif

        if (pSpellInfo->Effect[0] != SPELL_EFFECT_CREATE_ITEM)
            continue;      

        for (uint8 i = 0; i < MAX_EFFECT_INDEX; i++)
        {
            if (pSpellInfo->EffectItemType[i])
            {
                spellIds.push_back(spellId);
                break;
            }
        }
    }

    return spellIds;
}

std::vector<uint32> EnchantSpellsValue::Calculate()
{
    std::vector<uint32> spellIds;

    PlayerSpellMap const& spellMap = bot->GetSpellMap();

    for (auto& spell : spellMap)
    {
        uint32 spellId = spell.first;

        if (spell.second.state == PLAYERSPELL_REMOVED || spell.second.disabled || IsPassiveSpell(spellId))
            continue;

        const SpellEntry* pSpellInfo = sServerFacade.LookupSpellInfo(spellId);
        if (!pSpellInfo)
            continue;

        if (pSpellInfo->Effect[0] != SPELL_EFFECT_ENCHANT_ITEM || !pSpellInfo->ReagentCount[0])
            continue;


        spellIds.push_back(spellId);
        break;
    }

    return spellIds;
}

ItemCounts EnchantingWantedValue::Calculate()
{
    ItemCounts wanted;
    if (!ai->HasSkill(SKILL_ENCHANTING))
        return wanted;

    const uint32 spec = sRandomItemMgr.GetPlayerSpecId(bot);
    auto improves = [&](SpellEntry const* recipe)
    {
        if (recipe->Effect[0] == SPELL_EFFECT_CREATE_ITEM)
        {
            ItemQualifier made(recipe->EffectItemType[0]);
            return made.GetProto() && ItemUsageValue::QueryItemUsageForEquip(made, bot) == ItemUsage::ITEM_USAGE_EQUIP;
        }

        const uint32 weight = sRandomItemMgr.CalculateEnchantWeight(bot->getClass(), spec, recipe->EffectMiscValue[0]);
        for (uint8 slot = EQUIPMENT_SLOT_START; weight && slot < EQUIPMENT_SLOT_END; ++slot)
        {
            Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
            if (item && item->IsFitToSpellRequirements(recipe) &&
                weight > sRandomItemMgr.CalculateEnchantWeight(bot->getClass(), spec, item->GetEnchantmentId(PERM_ENCHANTMENT_SLOT)))
                return true;
        }
        return false;
    };

    for (auto const& [spellId, known] : bot->GetSpellMap())
    {
        SpellEntry const* recipe = known.state != PLAYERSPELL_REMOVED && !known.disabled ? sServerFacade.LookupSpellInfo(spellId) : nullptr;
        if (!recipe || !ItemUsageValue::IsEnchantingRecipe(recipe) || (recipe->Effect[0] != SPELL_EFFECT_ENCHANT_ITEM && recipe->Effect[0] != SPELL_EFFECT_CREATE_ITEM))
            continue;

        uint32 times = 1;
        if (spellId == ItemUsageValue::RUNED_COPPER_ROD_RECIPE)
        {
            if (ItemUsageValue::HasRunedRod(bot))
                continue;
        }
        else if (ShouldCraftSpellValue::SpellGivesSkillUp(spellId, bot))
            times = 3;
        else if (!improves(recipe))
            continue;

        // The rest of what it takes is bought once the materials are there. What no shop has it must have come across.
        bool possible = true, ready = true;
        for (uint32 i = 0; i < MAX_SPELL_REAGENTS; ++i)
        {
            ItemPrototype const* reagent = recipe->Reagent[i] > 0 ? sObjectMgr.GetItemPrototype(recipe->Reagent[i]) : nullptr;
            if (!reagent || bot->HasItemCount(reagent->ItemId, recipe->ReagentCount[i]))
                continue;
            if (ItemUsageValue::IsEnchantingMaterial(reagent->ItemId))
                ready = false;
            else if (!ItemUsageValue::IsItemSoldByAnyVendor(reagent))
                possible = false;
        }
        if (!possible)
            continue;

        for (uint32 i = 0; i < MAX_SPELL_REAGENTS; ++i)
        {
            if (recipe->Reagent[i] <= 0)
                continue;
            const bool material = ItemUsageValue::IsEnchantingMaterial(recipe->Reagent[i]);
            if (material || ready)
                wanted[recipe->Reagent[i]] = std::max(wanted[recipe->Reagent[i]], recipe->ReagentCount[i] * (material ? times : 1));
        }
    }

    return wanted;
}

uint32 HasReagentsForValue::Calculate()
{
    uint32 spellId = stoi(getQualifier());

    const SpellEntry* pSpellInfo = sServerFacade.LookupSpellInfo(spellId);

    if (!pSpellInfo)
        return false;

    if (ai->HasCheat(BotCheatMask::item) && !PlayerbotAI::PaysReagents(pSpellInfo))
        return true;

    if (pSpellInfo->Totem[0] && ItemUsageValue::IsRunedRod(pSpellInfo->Totem[0]) && !ItemUsageValue::HasRunedRod(bot))
        return 0;

    uint32 craftCount = 9999;

    for (uint8 i = 0; i < MAX_SPELL_REAGENTS; i++)
    {
        if (pSpellInfo->ReagentCount[i] > 0 && pSpellInfo->Reagent[i])
        {
            const ItemPrototype* reqProto = sObjectMgr.GetItemPrototype(pSpellInfo->Reagent[i]);

            uint32 count = AI_VALUE2(uint32, "item count", ChatHelper::formatItem(reqProto));

            if (count < pSpellInfo->ReagentCount[i])
                return 0;

            if (craftCount > count / pSpellInfo->ReagentCount[i])
                craftCount = count / pSpellInfo->ReagentCount[i];
        }
    }

    return craftCount;
}

bool CanCraftSpellValue::Calculate()
{
    uint32 spellId = stoi(getQualifier());

    const SpellEntry* pSpellInfo = sServerFacade.LookupSpellInfo(spellId);

    if (!pSpellInfo)
        return false;

    if (AI_VALUE2(uint32, "has reagents for", spellId) == 0)
        return false;

    return true;
}

bool ShouldCraftSpellValue::Calculate()
{
    uint32 spellId = stoi(getQualifier());

    if (SpellGivesSkillUp(spellId, bot))
        return true;

    const SpellEntry* pSpellInfo = sServerFacade.LookupSpellInfo(spellId);
    if (!pSpellInfo)
        return false;

#ifdef MANGOSBOT_TWO
    if (pSpellInfo->Effect[0] == SPELL_EFFECT_CREATE_ITEM_2) //todo proper check what items are created and if they are needed.
        return true;
#endif

    for (uint8 i = 0; i < MAX_EFFECT_INDEX; i++)
    {
        if (pSpellInfo->EffectItemType[i])
        {
            ItemUsage usage = AI_VALUE2_LAZY(ItemUsage, "item usage", std::to_string(pSpellInfo->EffectItemType[i]));

            bool needItem = false;

            switch (usage)
            {
                case ItemUsage::ITEM_USAGE_EQUIP:
                case ItemUsage::ITEM_USAGE_BAD_EQUIP:
                case ItemUsage::ITEM_USAGE_QUEST:
                case ItemUsage::ITEM_USAGE_USE:
                case ItemUsage::ITEM_USAGE_FORCE_NEED:
                {
                    needItem = true;
                    break;
                }
                case ItemUsage::ITEM_USAGE_SKILL:
                case ItemUsage::ITEM_USAGE_AMMO:
                case ItemUsage::ITEM_USAGE_DISENCHANT:
                case ItemUsage::ITEM_USAGE_AH:
                case ItemUsage::ITEM_USAGE_BROKEN_AH:
                case ItemUsage::ITEM_USAGE_VENDOR:
                case ItemUsage::ITEM_USAGE_FORCE_GREED:
                {
                    needItem = !ai->HasCheat(BotCheatMask::item);
                    break;
                }
                case ItemUsage::ITEM_USAGE_NONE:
                case ItemUsage::ITEM_USAGE_KEEP:
                case ItemUsage::ITEM_USAGE_BROKEN_EQUIP:
                case ItemUsage::ITEM_USAGE_GUILD_TASK:
                {
                    needItem = false;
                    break;
                }
                default:
                {
                    needItem = false;
                    break;
                }
            }

            if (needItem)
                return true;
        }
    }

    return false;
}

inline int SkillGainChance(uint32 SkillValue, uint32 GrayLevel, uint32 GreenLevel, uint32 YellowLevel)
{
    if (SkillValue >= GrayLevel)
        return sWorld.getConfig(CONFIG_UINT32_SKILL_CHANCE_GREY) * 10;
    else if (SkillValue >= GreenLevel)
        return sWorld.getConfig(CONFIG_UINT32_SKILL_CHANCE_GREEN) * 10;
    else if (SkillValue >= YellowLevel)
        return sWorld.getConfig(CONFIG_UINT32_SKILL_CHANCE_YELLOW) * 10;

    return sWorld.getConfig(CONFIG_UINT32_SKILL_CHANCE_ORANGE) * 10;
}

bool ShouldCraftSpellValue::SpellGivesSkillUp(uint32 spellId, Player* bot)
{
    SkillLineAbilityMapBounds bounds = sSpellMgr.GetSkillLineAbilityMapBoundsBySpellId(spellId);
    for (SkillLineAbilityMap::const_iterator _spell_idx = bounds.first; _spell_idx != bounds.second; ++_spell_idx)
    {
        SkillLineAbilityEntry const* skill = _spell_idx->second;
        if (skill->skillId)
        {
            uint32 skillValue = bot->GetSkillValuePure(skill->skillId);
            uint32 maxSkillValue = bot->GetSkillMaxPure(skill->skillId);

            if (maxSkillValue <= skillValue)
                continue;

            uint32 craft_skill_gain = sWorld.getConfig(CONFIG_UINT32_SKILL_GAIN_CRAFTING);

            if (SkillGainChance(skillValue,
                skill->max_value,
                (skill->max_value + skill->min_value) / 2,
                skill->min_value) > 0)
                return true;
        }
    }

    return false;
}