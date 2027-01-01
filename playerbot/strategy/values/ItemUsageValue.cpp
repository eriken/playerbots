
#include "playerbot/playerbot.h"
#include "Entities/Pet.h"
#include "Entities/Bag.h"
#include "Mails/Mail.h"
#include "ItemUsageValue.h"
#include "playerbot/TradeWork.h"
#include "CraftValues.h"
#include "MountValues.h"
#include "BudgetValues.h"
#include "GuildValues.h"
#include "QuestValues.h"
#include "SharedValueContext.h"

#include "playerbot/RandomItemMgr.h"
#include "playerbot/ServerFacade.h"

using namespace ai;

std::unordered_map<uint32, std::unordered_set<uint32>> ItemUsageValue::m_reagentItemIdsForCraftingSkills;
std::unordered_set<uint32> ItemUsageValue::m_allReagentItemIdsForCraftingSkills;
std::unordered_map<uint32, std::vector<ItemUsageValue::DisenchantResult>> ItemUsageValue::m_disenchantResults;
std::unordered_set<uint32> ItemUsageValue::m_enchantingMaterials;
std::vector<uint32> ItemUsageValue::m_allReagentItemIdsForCraftingSkillsVector;

std::unordered_map<uint32, std::vector<std::pair<uint32, uint32>>> ItemUsageValue::m_craftingReagentItemIdsForCraftableItem;

std::unordered_set<uint32> ItemUsageValue::m_allItemIdsSoldByAnyVendors;
std::unordered_set<uint32> ItemUsageValue::m_itemIdsSoldByAnyVendorsWithLimitedMaxCount;

ItemQualifier::ItemQualifier(std::string qualifier, bool linkQualifier) : itemId(0), enchantId(0), randomPropertyId(0), gem1(0), gem2(0), gem3(0), gem4(0), proto(nullptr) {
    std::vector<std::string> numbers = Qualified::getMultiQualifiers(qualifier, ":");

    if (numbers.empty())
        return;

    if (!std::all_of(numbers[0].begin(), numbers[0].end(), ::isdigit))
        return;

    itemId = stoi(numbers[0]);

#ifdef MANGOSBOT_ZERO
    uint32 propertyPosition = linkQualifier ? 2 : 6;
#else
    uint32 propertyPosition = linkQualifier ? 6 : 6;
#endif

    if (numbers.size() > 1 && !numbers[1].empty())
        enchantId = stoi(numbers[1]);

    if (numbers.size() > propertyPosition && !numbers[propertyPosition].empty())
        randomPropertyId = stoi(numbers[propertyPosition]);

#ifndef MANGOSBOT_ZERO
    uint8 gemPosition = linkQualifier ? 2 : 2;

    if (numbers.size() > gemPosition + 3)
    {
        if (!numbers[gemPosition].empty())
            gem1 = stoi(numbers[gemPosition]);
        if (!numbers[gemPosition + 1].empty())
            gem2 = stoi(numbers[gemPosition + 1]);
        if (!numbers[gemPosition + 2].empty())
            gem3 = stoi(numbers[gemPosition + 2]);
        if (!numbers[gemPosition + 3].empty())
            gem4 = stoi(numbers[gemPosition + 3]);
    }
#endif
}

uint32 ItemQualifier::GemId(Item* item, uint8 gemSlot)
{
#ifdef MANGOSBOT_ZERO
    return 0;
#else
    uint32 enchantId = item->GetEnchantmentId(EnchantmentSlot(SOCK_ENCHANTMENT_SLOT + gemSlot));

    if (!enchantId)
        return 0;

    return enchantId;
#endif
}

// The cloths bandages are made of, and the First Aid skill from which they are.
static constexpr std::pair<uint32, uint32> BANDAGE_CLOTHS[] = { { 2589, 0 }, { 2592, 80 }, { 4306, 150 }, { 4338, 210 }, { 14047, 260 } };

static bool IsClothForSkill(size_t cloth, uint32 skill, uint32 early)
{
    return skill + early >= BANDAGE_CLOTHS[cloth].second && (cloth + 1 == std::size(BANDAGE_CLOTHS) || skill < BANDAGE_CLOTHS[cloth + 1].second);
}

ItemUsage ItemUsageValue::Calculate()
{
    ItemQualifier itemQualifier(qualifier, false);
    uint32 itemId = itemQualifier.GetId();
    if (!itemId)
        return ItemUsage::ITEM_USAGE_NONE;

    const ItemPrototype* proto = sObjectMgr.GetItemPrototype(itemId);
    if (!proto)
        return ItemUsage::ITEM_USAGE_NONE;

    //FORCE
    ForceItemUsage forceUsage = AI_VALUE2_EXISTS(ForceItemUsage, "force item usage", proto->ItemId, ForceItemUsage::FORCE_USAGE_NONE);

    if (forceUsage == ForceItemUsage::FORCE_USAGE_GREED)
        return ItemUsage::ITEM_USAGE_FORCE_GREED;

    if (forceUsage == ForceItemUsage::FORCE_USAGE_NEED)
        return ItemUsage::ITEM_USAGE_FORCE_NEED;

    if (forceUsage == ForceItemUsage::FORCE_USAGE_KEEP)
    {
        ItemUsage equip = QueryItemUsageForEquip(itemQualifier, bot);
        if (equip == ItemUsage::ITEM_USAGE_EQUIP || equip == ItemUsage::ITEM_USAGE_BAD_EQUIP || equip == ItemUsage::ITEM_USAGE_BROKEN_EQUIP)
            return equip;
        return ItemUsage::ITEM_USAGE_KEEP;
    }

    if (forceUsage == ForceItemUsage::FORCE_USAGE_EQUIP)
    {
        ItemUsage equip = QueryItemUsageForEquip(itemQualifier, bot);
        if (equip == ItemUsage::ITEM_USAGE_EQUIP || equip == ItemUsage::ITEM_USAGE_BAD_EQUIP || equip == ItemUsage::ITEM_USAGE_BROKEN_EQUIP)
            return equip;
        if (bot->CanUseItem(proto) == EQUIP_ERR_OK && proto->InventoryType != INVTYPE_NON_EQUIP)
            return ItemUsage::ITEM_USAGE_EQUIP;
        return ItemUsage::ITEM_USAGE_KEEP;
    }

    if (forceUsage == ForceItemUsage::FORCE_USAGE_BAG)
        return ItemUsage::ITEM_USAGE_KEEP;

    if (bot->GetGuildId())
    {
        std::vector<GuildShareItemEntry> shareList = AI_VALUE(std::vector<GuildShareItemEntry>, "guild share list");
        if (!shareList.empty())
        {
            for (const auto& entry : shareList)
            {
                if (entry.itemId == itemId)
                    return ItemUsage::ITEM_USAGE_KEEP;

                ItemPrototype const* craftProto = sObjectMgr.GetItemPrototype(entry.itemId);
                if (craftProto)
                {
                    std::vector<std::pair<uint32, uint32>> reagents = GetAllReagentItemIdsForCraftingItem(craftProto);
                    for (const auto& [reagentId, reagentCount] : reagents)
                    {
                        if (reagentId == itemId)
                            return ItemUsage::ITEM_USAGE_KEEP;
                    }
                }
            }
        }
    }

    //KEEP HEARTHSTONE/SCOURGESTONE
    if (proto->ItemId == 6948 || proto->ItemId == 40582)
        return ItemUsage::ITEM_USAGE_KEEP;

    // A first wand it will soon have the level for, such as the one new casters start with, is not for sale.
    if (proto->Class == ITEM_CLASS_WEAPON && proto->SubClass == ITEM_SUBCLASS_WEAPON_WAND &&
        (bot->getClass() == CLASS_PRIEST || bot->getClass() == CLASS_MAGE || bot->getClass() == CLASS_WARLOCK) &&
        proto->RequiredLevel > bot->GetLevel() && proto->RequiredLevel <= bot->GetLevel() + 5 &&
        !bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED))
        return ItemUsage::ITEM_USAGE_KEEP;

    //WARLOCKS GOT TO KEEP SOULSHARDS (keep at least 10)
    if (bot->getClass() == CLASS_WARLOCK && proto->ItemId == 6265 && CurrentStacks(ai, proto) <= 10)
        return ItemUsage::ITEM_USAGE_KEEP;

    //SKILL
    if (!ai->HasActivePlayerMaster() && ai->HasSkill(SKILL_ENCHANTING))
    {
        const uint32 count = bot->GetItemCount(proto->ItemId);
        if (proto->ItemId == COPPER_ROD && !HasRunedRod(bot))
            return count ? ItemUsage::ITEM_USAGE_KEEP : ItemUsage::ITEM_USAGE_SKILL;

        const uint32 wanted = EnchantingWanted(bot, proto->ItemId);
        if (count < wanted)
            return ItemUsage::ITEM_USAGE_SKILL;

        if (IsEnchantingMaterial(proto->ItemId))
        {
            for (Item* item : ai->GetInventoryItems())
                if (item->GetEntry() == proto->ItemId && IsSpareMaterial(bot, item))
                    return ItemUsage::ITEM_USAGE_AH;
            return ItemUsage::ITEM_USAGE_KEEP;
        }

        if (wanted && count == wanted)
            return ItemUsage::ITEM_USAGE_KEEP;
    }

    // And for a tailor's or a miner's.
    if (!ai->HasActivePlayerMaster())
    {
        if (bot->GetItemCount(itemId) < TradeWork::Wanted(bot, itemId))
            return ItemUsage::ITEM_USAGE_SKILL;
        if (TradeWork::IsKept(bot, itemId))
            return ItemUsage::ITEM_USAGE_KEEP;
        // Made for the warlocks who need it, not for a disenchanter.
        if (itemId == TradeWork::ROBES_OF_ARCANA && bot->HasSkill(SKILL_TAILORING) && !IsNeededForQuest(bot, itemId, true))
            return ItemUsage::ITEM_USAGE_AH;
    }

    if (ai->HasActivePlayerMaster())
    {
        if (IsItemUsefulForSkill(proto))
            return ItemUsage::ITEM_USAGE_SKILL;

        if (IsItemNeededForSkill(proto))
        {
            float stacks = CurrentStacks(ai, proto);
            if (stacks < 1)
                return ItemUsage::ITEM_USAGE_SKILL; //Buy more.
            else if (stacks == 1)
                return ItemUsage::ITEM_USAGE_KEEP; //Keep in inventory.
        }
    }
    else
    {
        bool needItem = false;

        if (IsItemNeededForSkill(proto))
        {
            float stacks = CurrentStacks(ai, proto);
            if (stacks < 1)
                return ItemUsage::ITEM_USAGE_SKILL; //Buy more.
            else if (stacks == 1)
                return ItemUsage::ITEM_USAGE_KEEP; //Keep in inventory.
        }
        else
        {
            bool lowBagSpace = AI_VALUE(uint8, "bag space") > 50;

            if (proto->Class == ITEM_CLASS_TRADE_GOODS || proto->Class == ITEM_CLASS_MISC || proto->Class == ITEM_CLASS_REAGENT)
                needItem =!ai->HasCheat(BotCheatMask::item) && IsItemNeededForUsefullCraft(proto, lowBagSpace);
            else if (proto->Class == ITEM_CLASS_RECIPE)
            {
                if (IsPetBook(proto))
                    needItem = PetCanLearnFrom(proto, bot);
                else if (bot->HasSpell(GetRecipeSpell(proto)))
                    needItem = false;
                else
                    needItem = bot->CanUseItem(proto) == EQUIP_ERR_OK;
            }
        }

        if (needItem)
        {
            float stacks = CurrentStacks(ai, proto);

            if (proto->Class == ITEM_CLASS_RECIPE && stacks > 0) //Only buy one recipe.
                return ItemUsage::ITEM_USAGE_KEEP;

            if (stacks < 1)
                return ItemUsage::ITEM_USAGE_SKILL; //Buy more.
            else if (stacks == 1)
                return ItemUsage::ITEM_USAGE_KEEP; //Do not buy more.
        }
    }

    //USE
    if (proto->Class == ITEM_CLASS_KEY)
        return ItemUsage::ITEM_USAGE_USE;

    // Three stacks or so, the first out of its last money, and never more than a small part of what it has for the others.
    for (bool drink : { false, true })
        if (IsMeal(proto, drink) && bot->CanUseItem(proto) == EQUIP_ERR_OK)
        {
            if (proto->IsConjuredConsumable())
                return ItemUsage::ITEM_USAGE_KEEP;

            const uint32 wanted = MealsWanted(bot, drink);
            if (!wanted || !IsMealForLevel(proto, bot->GetLevel()))
                continue;

            const uint32 count = CountMeals(bot, drink);

            // Two kinds of water, half of each: the lesser for when little mana is missing. The better one is dear, so with little
            // money a bot has only some.
            const bool twoWaters = drink && HasTwoWaters(bot->GetLevel());
            const uint32 better = twoWaters ? CountMeals(bot, drink, true) : 0;
            const bool canAfford = bot->GetMoney() > proto->BuyPrice * 20;
            if (twoWaters && proto->ItemLevel > bot->GetLevel())
            {
                if (better < (canAfford ? wanted / 2 : 10))
                    return ItemUsage::ITEM_USAGE_USE;
            }
            else if (count - better < 20 || (count < wanted && canAfford))
                return ItemUsage::ITEM_USAGE_USE;

            if (count <= wanted + (twoWaters ? 40 : 20))
                return ItemUsage::ITEM_USAGE_KEEP;
        }

    // Two stacks of the best bandage. The lesser ones go once there are enough of those.
    if (IsBandage(proto) && bot->CanUseItem(proto) == EQUIP_ERR_OK)
    {
        Item const* best = FindBandage(bot);
        const bool isBest = !best || best->GetProto()->RequiredSkillRank <= proto->RequiredSkillRank;
        // Of the lesser as well: with six of the best, a paladin kept 309 of them, 16 places in its bags (2026-12-31).
        if (bot->GetItemCount(proto->ItemId) <= 40 && (isBest || bot->GetItemCount(best->GetEntry()) < 10))
            return ItemUsage::ITEM_USAGE_KEEP;
    }

    // The cloth for them: three stacks at most, also of the next kind (wool from the start: they sold it all until a skill of 40), and bought when there is nothing left.
    if (const uint32 firstAid = bot->GetSkillValue(SKILL_FIRST_AID))
        for (size_t i = 0; i < std::size(BANDAGE_CLOTHS); ++i)
            if (proto->ItemId == BANDAGE_CLOTHS[i].first && IsClothForSkill(i, firstAid, 80))
            {
                const uint32 count = bot->GetItemCount(proto->ItemId);
                Item const* best = FindBandage(bot);
                if (count < 10 && IsClothForSkill(i, firstAid, 0) && (!best || bot->GetItemCount(best->GetEntry()) < 5))
                    return ItemUsage::ITEM_USAGE_SKILL;
                if (count <= 60)
                    return ItemUsage::ITEM_USAGE_KEEP;
            }

    const bool isPotion = IsPotion(proto);
    if (proto->Class == ITEM_CLASS_CONSUMABLE && (isPotion || !ai->HasCheat(BotCheatMask::item)))
    {
        std::string foodType = "";

        if (IsHpFoodOrDrink(proto))
        {
            foodType = "food";
        }
        else if (IsManaFoodOrDrink(proto))
        {
            foodType = "drink";
        }
        else if (IsHealingPotion(proto))
        {
            foodType = "healing potion";
        }
        else if (IsManaPotion(proto))
        {
            foodType = "mana potion";
        }
        else if (IsBandage(proto))
        {
            foodType = "bandage";
        }

        bool botHasHealingSpells = bot->getClass() == CLASS_PALADIN || bot->getClass() == CLASS_PRIEST || bot->getClass() == CLASS_DRUID || bot->getClass() == CLASS_SHAMAN;

        //itemlevel 1 consumables are mostly level-independent
        bool isAppropriateConsumableLevel = proto->RequiredLevel <= bot->GetLevel()
            && (proto->ItemLevel == 1 || proto->ItemLevel >= bot->GetLevel());

        if (isPotion)
            isAppropriateConsumableLevel = IsPotionForLevel(proto, bot->GetLevel());

        bool isAppropriateConsumable = isAppropriateConsumableLevel
            && (IsHpFoodOrDrink(proto) || IsHealingPotion(proto) || (IsBandage(proto) && !botHasHealingSpells) || (bot->HasMana() && (IsManaFoodOrDrink(proto) || IsManaPotion(proto))));

        // Potions are bought by the dozen (AhBidAction::BuyPotions), so more than two stacks are no surplus.
        if (isPotion && isAppropriateConsumable && bot->CanUseItem(proto) == EQUIP_ERR_OK)
        {
            const bool mana = !IsHealingPotion(proto);
            const uint32 count = CountPotions(bot, mana);
            if (count >= 5 && count <= PotionsWanted(bot, mana) + 5)
                return ItemUsage::ITEM_USAGE_KEEP;
        }

        if (isAppropriateConsumable && bot->CanUseItem(proto) == EQUIP_ERR_OK)
        {
            float stacks = BetterStacks(proto, foodType);

            if (stacks < 1)
            {
                stacks += CurrentStacks(ai, proto);

                if (stacks < 1)
                    return ItemUsage::ITEM_USAGE_USE; //Buy some to get to 1 stack
                else if (stacks < 2)       
                    return ItemUsage::ITEM_USAGE_KEEP; //Keep the item if less than 2 stack
            }
        }
    }

    // Food for a hunter's pet: keep about a stack of what it eats, and buy some when there is less.
    bool isPetFood = false;
    if (Pet* pet = bot->GetPet())
    {
        if (pet->getPetType() == HUNTER_PET && pet->HaveInDiet(proto) && pet->GetCurrentFoodBenefitLevel(proto->ItemLevel))
        {
            isPetFood = true;
            uint32 count = 0;
            for (Item* item : PetFood(bot))
                count += item->GetCount();

            // Better food than it takes costs four times as much and does the pet no more good: that is kept, not bought.
            if (count < 20 && proto->ItemLevel <= pet->GetLevel() + 5)
                return ItemUsage::ITEM_USAGE_USE;
            if (count < 40)
                return ItemUsage::ITEM_USAGE_KEEP;
        }
    }

    if (proto->ItemId == FLASH_POWDER && WantsFlashPowder(bot))
    {
        const uint32 count = bot->GetItemCount(FLASH_POWDER);
        if (count < 10)
            return ItemUsage::ITEM_USAGE_AMMO;
        if (count <= 40)
            return ItemUsage::ITEM_USAGE_KEEP;
    }

    // What the rogue's poison is brewed from, and the poison itself. The sum of both is its stock.
    if (bot->getClass() == CLASS_ROGUE)
    {
        if (proto->ItemId == BLINDING_POWDER && bot->GetItemCount(BLINDING_POWDER) <= 20)
            return ItemUsage::ITEM_USAGE_KEEP;

        // Kept a while before they learn the recipe, at 34. One without powder buys the herb as well, at the auction house.
        if (proto->ItemId == FADELEAF && bot->GetLevel() >= 25 && bot->GetSkillValue(SKILL_POISONS))
        {
            const uint32 leaves = bot->GetItemCount(FADELEAF);
            if (!leaves && bot->HasSpell(BLINDING_POWDER_RECIPE) && bot->GetItemCount(BLINDING_POWDER) < 3)
                return ItemUsage::ITEM_USAGE_AMMO;
            if (leaves <= 20)
                return ItemUsage::ITEM_USAGE_KEEP;
        }

        if (SpellEntry const* recipe = BestPoisonRecipe(bot))
        {
            const uint32 poisons = bot->GetItemCount(recipe->EffectItemType[0]);
            if (poisons < 20 && WantsPoisonReagent(bot, proto->ItemId, 20 - poisons))
                return ItemUsage::ITEM_USAGE_AMMO;
            if (WantsPoisonReagent(bot, proto->ItemId, 41))
                return ItemUsage::ITEM_USAGE_KEEP;
        }

        // Older grades as well, as long as they last.
        static const std::set<uint32> poisons = { 6947, 6949, 6950, 8926, 8927, 8928, 3775, 3776, 5237, 6951, 9186, 2892, 2893, 8984, 8985, 20844, 10918, 10920, 10921, 10922 };
        if (poisons.count(proto->ItemId) && bot->GetItemCount(proto->ItemId) <= 60)
            return ItemUsage::ITEM_USAGE_KEEP;
    }

    // From the start, a while before they learn the spells: Water Breathing at 22, Water Walking at 28, Levitate at 34.
    if (((bot->getClass() == CLASS_SHAMAN && (proto->ItemId == FISH_SCALES || proto->ItemId == FISH_OIL)) ||
        (bot->getClass() == CLASS_PRIEST && proto->ItemId == LIGHT_FEATHER)) && bot->GetItemCount(proto->ItemId) <= 20)
        return ItemUsage::ITEM_USAGE_KEEP;

    if (proto->Class == ITEM_CLASS_REAGENT && SpellsUsingItem(proto->ItemId, bot).size())
    {
        float stacks = CurrentStacks(ai, proto);

        // For recipes alone, enough for two of them: enchanters bought 20 Star Wood for 9 gold, and a wand takes one (2026-12-27).
        bool onlyRecipes = true;
        uint32 forTwo = 0;
        for (uint32 spellId : SpellsUsingItem(proto->ItemId, bot))
        {
            SpellEntry const* spell = sServerFacade.LookupSpellInfo(spellId);
            // Not by SPELL_ATTR_IS_TRADESKILL, which the enchanters' recipes lack.
            const SkillLineAbilityMapBounds bounds = sSpellMgr.GetSkillLineAbilityMapBoundsBySpellId(spellId);
            onlyRecipes &= bounds.first != bounds.second && IsProfessionSkill(bounds.first->second->skillId);
            for (uint8 i = 0; i < MAX_SPELL_REAGENTS; ++i)
                if (spell->Reagent[i] == int32(proto->ItemId))
                    forTwo = std::max(forTwo, uint32(spell->ReagentCount[i]) * 2);
        }

        if (onlyRecipes && stacks < 1 && bot->GetItemCount(proto->ItemId) >= forTwo)
            return ItemUsage::ITEM_USAGE_KEEP;

        if (stacks < 1)
            return ItemUsage::ITEM_USAGE_USE;
        else if (stacks < 2)
            return ItemUsage::ITEM_USAGE_KEEP;
    }

    //EQUIP
    if (MountValue::GetMountSpell(itemId) && bot->CanUseItem(proto) == EQUIP_ERR_OK && MountValue::GetSpeed(MountValue::GetMountSpell(itemId)))
    {
        std::vector<MountValue> mounts = AI_VALUE(std::vector<MountValue>, "mount list");

        if (mounts.empty())
            return ItemUsage::ITEM_USAGE_EQUIP;

        uint32 newSpeed[2] = { MountValue::GetSpeed(MountValue::GetMountSpell(itemId), false), MountValue::GetSpeed(MountValue::GetMountSpell(itemId), true) };

        bool hasBetterMount = false, hasSameMount = false;

        for (auto& mount : mounts)
        {
            for (bool canFly : {true, false})
            {
                if (!newSpeed[canFly])
                    continue;

                uint32 currentSpeed = mount.GetSpeed(canFly);

                if (currentSpeed > newSpeed[canFly])
                    hasBetterMount = true;
                else if (currentSpeed == newSpeed[canFly])
                    hasSameMount = true;
            }

            if (hasBetterMount)
                break;
        }

        if (!hasBetterMount)
            return hasSameMount ? ItemUsage::ITEM_USAGE_KEEP : ItemUsage::ITEM_USAGE_EQUIP;
    }

    // What a quest asks for is neither put on nor disenchanted: the warlocks' Robes of Arcana, for Components for the Enchanted Gold
    // Bloodrobe, were an upgrade to wear, and something to disenchant for who knows how (2027-01-01).
    if ((proto->Class == ITEM_CLASS_ARMOR || proto->Class == ITEM_CLASS_WEAPON) && IsNeededForQuest(bot, itemId, true))
        return IsNeededForQuest(bot, itemId) ? ItemUsage::ITEM_USAGE_QUEST : ItemUsage::ITEM_USAGE_KEEP;

    ItemUsage equip = QueryItemUsageForEquip(itemQualifier, bot);
    if (equip != ItemUsage::ITEM_USAGE_NONE)
        return equip;

    // Better than what it wields, but for the skill: kept for the weapon master (the user's idea, 2026-12-24).
    if (proto->Class == ITEM_CLASS_WEAPON && WeaponLessonWanted(bot, &itemQualifier))
        return ItemUsage::ITEM_USAGE_KEEP;

#ifdef MANGOSBOT_TWO
    if (proto->Class == ITEM_CLASS_GLYPH)
        if (!ai->HasCheat(BotCheatMask::glyph) && AI_VALUE2(bool, "glyph is upgrade", itemId))
            return ItemUsage::ITEM_USAGE_EQUIP;
#endif

    if (forceUsage == ForceItemUsage::FORCE_USAGE_EQUIP)
        return ItemUsage::ITEM_USAGE_KEEP;

    //DISENCHANT
    if ((proto->Class == ITEM_CLASS_ARMOR || proto->Class == ITEM_CLASS_WEAPON) && proto->Bonding != BIND_WHEN_PICKED_UP &&
        ai->HasSkill(SKILL_ENCHANTING) && proto->Quality >= ITEM_QUALITY_UNCOMMON)
    {
        if (proto->DisenchantID)
        {

#ifndef MANGOSBOT_ZERO
            // 2.0.x addon: Check player enchanting level against the item disenchanting requirements
            int32 item_disenchantskilllevel = proto->RequiredDisenchantSkill;
            if (item_disenchantskilllevel <= int32(bot->GetSkillValue(SKILL_ENCHANTING)))
            {
#endif
                if (!sRandomPlayerbotMgr.IsRandomBot(bot) || ShouldDisenchant(proto, bot))
                    return ItemUsage::ITEM_USAGE_DISENCHANT;

#ifndef MANGOSBOT_ZERO
            }
#endif
        }
    }

    if (bot->getClass() == CLASS_SHAMAN && IsShamanTotem(itemId))
        return ItemUsage::ITEM_USAGE_KEEP;

    //QUEST
    if (!ai->GetMaster() || !sPlayerbotAIConfig.syncQuestWithPlayer || !IsNeededForQuest(ai->GetMaster(), itemId))
    {
        if (IsNeededForQuest(bot, itemId))
            return ItemUsage::ITEM_USAGE_QUEST;
        else if (IsNeededForQuest(bot, itemId, true) && CurrentStacks(ai, proto) < 2) //Do not sell quest items unless selling a full stack will stil keep enough in inventory.
            return ItemUsage::ITEM_USAGE_KEEP;
    }

    // AMMO
if ((proto->Class == ITEM_CLASS_PROJECTILE || 
     (proto->Class == ITEM_CLASS_WEAPON && proto->SubClass == ITEM_SUBCLASS_WEAPON_THROWN)) &&
    bot->CanUseItem(proto) == EQUIP_ERR_OK)
{
    if ((bot->getClass() == CLASS_HUNTER && proto->Class != ITEM_CLASS_WEAPON) ||
        bot->getClass() == CLASS_ROGUE ||
        bot->getClass() == CLASS_WARRIOR)
    {
        Item* const pItem = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
        if (pItem)
        {
            // Thrown weapons are worn, not set as ammo. Judged by the ammo slot, every stack was an upgrade: rogues bought one
            // at each vendor and never threw any out, 18 stacks each, and their bags had no room for loot (2026-12-22).
            // Rogues and warriors don't want any, not even of the kind they still wear.
            if (proto->Class == ITEM_CLASS_WEAPON && bot->getClass() != CLASS_HUNTER)
            {
                if (!proto->SellPrice)
                    return ItemUsage::ITEM_USAGE_NONE;
            }
            else if (proto->Class == ITEM_CLASS_WEAPON && pItem->GetProto()->SubClass == ITEM_SUBCLASS_WEAPON_THROWN)
            {
                if (proto->ItemLevel > pItem->GetProto()->ItemLevel)
                    return ItemUsage::ITEM_USAGE_EQUIP;

                // One spare stack of what it wears, unless its stack refills by itself.
                if (proto->ItemId == pItem->GetEntry() && !ai->HasCheat(BotCheatMask::item))
                {
                    const uint32 spare = bot->GetItemCount(proto->ItemId) - pItem->GetCount();
                    if (!spare)
                        return ItemUsage::ITEM_USAGE_AMMO;
                    if (spare <= proto->GetMaxStackSize())
                        return ItemUsage::ITEM_USAGE_KEEP;
                }

                // Vendors don't buy most of them, and no one else would either: not something to carry to the auction house.
                if (!proto->SellPrice)
                    return ItemUsage::ITEM_USAGE_NONE;
            }

            uint32 ammoClass = ITEM_CLASS_PROJECTILE;
            uint32 subClass = 0;

            switch (pItem->GetProto()->SubClass)
            {
                case ITEM_SUBCLASS_WEAPON_GUN:
                    subClass = ITEM_SUBCLASS_BULLET;
                    break;
                case ITEM_SUBCLASS_WEAPON_BOW:
                case ITEM_SUBCLASS_WEAPON_CROSSBOW:
                    subClass = ITEM_SUBCLASS_ARROW;
                    break;
            }

            if (proto->Class == ammoClass && proto->SubClass == subClass)
            {
                uint32 currentAmmoId = bot->GetUInt32Value(PLAYER_AMMO_ID);
                const ItemPrototype* currentAmmoProto = nullptr;
                if (currentAmmoId)
                    currentAmmoProto = sObjectMgr.GetItemPrototype(currentAmmoId);

                float betterAmmoStacks = BetterStacks(proto, "ammo"); // how much better ammo we have
                float needAmmo = AmmoStacksWanted(bot);

                                    // fallback: equip any ammo if no ammo equipped
                if (!currentAmmoId)
                {
                                    // check if this proto exists in bags
                if (ai->HasItemInInventory(proto->ItemId))
                return ItemUsage::ITEM_USAGE_EQUIP;
                }

                // If no better ammo exists
                if (betterAmmoStacks <= 0)
                {
                    // Equip this ammo if not already equipped. At a vendor's it is ammo to buy, from the money for ammo.
                    if (currentAmmoId != proto->ItemId && ai->HasItemInInventory(proto->ItemId))
                        return ItemUsage::ITEM_USAGE_EQUIP;
                }

                // If this ammo is already equipped or after equipping
                float totalStacks = betterAmmoStacks + CurrentStacks(ai, proto);

                if (totalStacks < needAmmo)            // Not enough ammo, buy more
                    return ItemUsage::ITEM_USAGE_AMMO;
                else if (totalStacks < needAmmo + 1)   // Enough ammo, but keep it
                    return ItemUsage::ITEM_USAGE_KEEP;
            }
        }
    }
}

    //KEEP
    if (proto->Quality >= ITEM_QUALITY_EPIC && sPlayerbotAIConfig.botsSaveEpics && !sRandomPlayerbotMgr.IsRandomBot(bot))
        return ItemUsage::ITEM_USAGE_KEEP;

    //BANK - items for future use
    if (!ai->HasActivePlayerMaster() && sRandomPlayerbotMgr.IsFreeBot(bot))
    {
        // What it fetched from the bank in the last day stays in the bags: whatever makes an item wanted there and too much here,
        // the bot is not to carry it to and fro. Dillara stood between two bankers most of a night (2026-12-25).
        const bool fetched = AI_VALUE2(time_t, "manual time", "from bank " + std::to_string(itemId)) + DAY > time(0);

        if (IsItemUsefulForFutureEquip(proto))
            return fetched ? ItemUsage::ITEM_USAGE_KEEP : ItemUsage::ITEM_USAGE_BANK;

        // Not the pet's food, too much as it may be: with it in the bank there is too little in the bags. Feladya took the same 19
        // pieces of meat to the bank and back for two and a half days (2026-12-25).
        // Two stacks at most, the bank's included: skinners who never learned to work leather had 600 pieces (2026-12-28).
        if (!isPetFood && bot->GetItemCount(itemId, true) <= 2 * proto->GetMaxStackSize() && IsItemUsefulForFutureCraft(proto))
            return fetched ? ItemUsage::ITEM_USAGE_KEEP : ItemUsage::ITEM_USAGE_BANK;
    }

    if (proto->Class == ItemClass::ITEM_CLASS_CONSUMABLE)
    {
        uint8 maxExpansionCharacterLevel = 60;
#ifdef MANGOSBOT_ONE
        maxExpansionCharacterLevel = 70;
#endif
#ifdef MANGOSBOT_TWO
        maxExpansionCharacterLevel = 80;
#endif

        //keep relevant class consumables (e.g. rogue poisons)
        if (proto->AllowableClass == bot->getClass() && proto->RequiredLevel + 6 >= bot->GetLevel())
        {
            if (bot->GetLevel() == maxExpansionCharacterLevel && proto->RequiredLevel + 6 >= bot->GetLevel())
            {
                return ItemUsage::ITEM_USAGE_USE;
            }

            if (bot->GetLevel() == maxExpansionCharacterLevel && proto->RequiredLevel + 10 >= bot->GetLevel())
            {
                return ItemUsage::ITEM_USAGE_USE;
            }
        }
    }

    uint32 ahPrice = 0;

    //VENDOR/AH
    if (proto->SellPrice > 0 || AI_VALUE2_EXISTS(int, "manual int", "expected ah sell price for " + std::to_string(itemId),-1) != 0)
    {
        ItemUsage sellUsage = ItemUsage::ITEM_USAGE_VENDOR;

        if (!ai->HasActivePlayerMaster())
        {
            uint32 maxSellPrice = proto->SellPrice;

            if (proto->Stackable)
                maxSellPrice *= proto->Stackable;

            uint32 minimumSellPrice = bot->GetMoney() / 1000;

            // What it has already is for sale: bots with 30 gold carried 600 Light Leather about (2026-12-28).
            if (maxSellPrice < minimumSellPrice && !bot->HasItemCount(itemId, 1) && !TradeWork::IsCloth(itemId)) //Do not loot items less than 0.1% of bot's gold per stack.
                sellUsage = ItemUsage::ITEM_USAGE_NONE;
        }

#ifdef MANGOSBOT_TWO
        if(bot->GetMapId() == 609)
            return sellUsage;
#endif

        // Common weapons and armor go to a vendor: hardly anybody bids on them (the user's rule, 2026-12-28).
        if ((proto->Class == ITEM_CLASS_WEAPON || proto->Class == ITEM_CLASS_ARMOR) && proto->Quality <= ITEM_QUALITY_NORMAL)
            return proto->SellPrice ? sellUsage : ItemUsage::ITEM_USAGE_NONE;

        //if item value is significantly higher than its vendor sell price and we actually have money to place the item on ah.
        uint32 ahMoney = AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::ah);

        if(!ahMoney && AI_VALUE(uint8, "bag space") > 80)
            return sellUsage;

        if (AI_VALUE(bool, "too poor to repair")) // The money is needed now.
            return sellUsage;

        if (!IsMoreProfitableToSellToAHThanToVendor(proto, bot))
            return sellUsage;

        Item* item = CurrentItem(proto, bot);
        uint32 count = item ? item->GetCount() : 1;

        uint32 sellPrice = proto->SellPrice * count;

        uint32 depositCost = GetAhDepositCost(proto, count);
        
        uint32 ahPrice = ItemUsageValue::GetBotSellPrice(proto, bot) * count;

        if(proto->SellPrice == 0)
            SET_AI_VALUE2(int, "manual int", "expected ah sell price for " + std::to_string(itemId), ahPrice);

        if (ahPrice < depositCost)
            return sellUsage; //The AH desposit is higher than the money gained.

        if (ahPrice - depositCost < sellPrice)
            return sellUsage; //It costs more to AH then sell.

        if (ahPrice - depositCost - sellPrice < bot->GetMoney() / 500 && !TradeWork::IsForAuction(itemId))
            return sellUsage; //Do not move to AH for items with less than 0.2% of bots gold markup.

        if(depositCost > ahMoney && AI_VALUE(uint8, "bag space") > 80) 
            return sellUsage; //We simply do not have the money to put this on AH.

        if(!item) 
            return ItemUsage::ITEM_USAGE_AH;   //We can't determine if this item is soulboud (yet) or broken so we assume we can AH this.      

        bool soulBound = (proto->Bonding == BIND_WHEN_EQUIPPED) && item->IsSoulBound();

        if (soulBound)
            return sellUsage; //Item is soulbound so can't AH.

        uint32 repairCost = RepairCostValue::RepairCost(item);

        if (ahPrice < proto->SellPrice + repairCost)
            return sellUsage;  //Repairing costs more than the AH profit.

        if (repairCost > 0)
            return ItemUsage::ITEM_USAGE_BROKEN_AH; //Keep until repaired so we can AH later.

        return ItemUsage::ITEM_USAGE_AH;
    }

    //NONE
    return ItemUsage::ITEM_USAGE_NONE;
}

namespace
{
    bool IsArm(Player* bot, ItemPrototype const* proto);
    ItemUsage UsageAsArm(Player* bot, ItemQualifier& qualifier);
}

ItemUsage ItemUsageValue::QueryItemUsageForEquip(ItemQualifier& itemQualifier, Player* bot)
{
    PlayerbotAI* ai = bot->GetPlayerbotAI();
    AiObjectContext* context = ai->GetAiObjectContext();
    ChatHelper* chat = ai->GetChatHelper();
    ItemPrototype const* itemProto = itemQualifier.GetProto();

    if (bot->CanUseItem(itemProto) != EQUIP_ERR_OK)
        return ItemUsage::ITEM_USAGE_NONE;

    if (itemProto->InventoryType == INVTYPE_NON_EQUIP)
        return ItemUsage::ITEM_USAGE_NONE;

    // Rogues and warriors shoot with a bow, gun or crossbow: throwing weapons are hardly ever worth the slot, let alone the bag space.
    const bool shootsOnly = bot->getClass() == CLASS_ROGUE || bot->getClass() == CLASS_WARRIOR;
    if (shootsOnly && itemProto->Class == ITEM_CLASS_WEAPON && itemProto->SubClass == ITEM_SUBCLASS_WEAPON_THROWN)
        return ItemUsage::ITEM_USAGE_NONE;

    // An orb went into every empty hand until something better came, also a warrior's.
    if (IsIdleOffhand(itemProto, bot))
        return ItemUsage::ITEM_USAGE_NONE;

    // Flesh Piercer and what Wistine held before it gave a mage nothing, and then it went by quality and level. One that is in the bags
    // anyway does for an empty hand.
    if (IsWastedOnRanged(itemProto, bot) && !MustEquipForQuest(itemProto, bot))
        return CurrentItem(itemProto, bot) && !bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND) ? ItemUsage::ITEM_USAGE_BAD_EQUIP : ItemUsage::ITEM_USAGE_NONE;

    // With empty hands EquipUpgradesAction makes the choice.
    Item* const heldMain = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    if (heldMain && HealsWithShield(bot) && !MustEquipForQuest(itemProto, bot) && !MustEquipForQuest(heldMain->GetProto(), bot))
    {
        Item* const heldOff = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
        const bool isPart = IsShieldOrItsWeapon(bot, itemProto);
        const uint32 score = sRandomItemMgr.ItemStatWeight(bot, itemQualifier);
        const auto weightOf = [&](Item* item) { return item ? sRandomItemMgr.ItemStatWeight(bot, item) : 0; };
        Item* const mine = CurrentItem(itemProto, bot);
        const ItemUsage wanted = mine && mine != heldMain && mine != heldOff && mine->IsBroken() ? ItemUsage::ITEM_USAGE_BROKEN_EQUIP : ItemUsage::ITEM_USAGE_EQUIP;

        if (heldMain->GetProto()->InventoryType == INVTYPE_2HWEAPON)
        {
            // The first of a weapon and a shield waits in the bags for the other: Dison gave up a rare axe for a green one and a common shield (2026-12-31).
            if (isPart && !IsPlain(heldMain->GetProto()) && !(heldMain->IsBroken() && IsPlain(itemProto)))
            {
                if (IsPlain(itemProto))
                    return ItemUsage::ITEM_USAGE_NONE;

                std::list<Item*> carried = ai->InventoryParseItems("all", IterateItemsMask::ITERATE_ITEMS_IN_BAGS);
                const bool isShield = itemProto->InventoryType == INVTYPE_SHIELD;
                Item* own = nullptr;
                uint32 other = 0;
                for (Item* item : carried)
                {
                    if (!own && item->GetEntry() == itemQualifier.GetId() && item->GetItemRandomPropertyId() == itemQualifier.GetRandomPropertyId())
                        own = item;
                    else if (!IsPlain(item->GetProto()) && IsShieldOrItsWeapon(bot, item->GetProto()))
                    {
                        if ((item->GetProto()->InventoryType == INVTYPE_SHIELD) != isShield)
                            other = std::max(other, weightOf(item));
                        else if (weightOf(item) >= score)
                            return ItemUsage::ITEM_USAGE_NONE;
                    }
                }

                if (!own) // At 60 the two together have to beat a rare or epic two-hander
                    return !CanReplaceShield(bot, heldMain->GetProto()) || score + (other ? other : score) > weightOf(heldMain) ? ItemUsage::ITEM_USAGE_EQUIP : ItemUsage::ITEM_USAGE_NONE;
                if (own->IsBroken())
                    return ItemUsage::ITEM_USAGE_BROKEN_EQUIP;

                carried.push_back(heldMain);
                const std::vector<Item*> arms = BestHealerArms(bot, carried, heldMain);
                return std::find(arms.begin(), arms.end(), own) != arms.end() ? ItemUsage::ITEM_USAGE_EQUIP : ItemUsage::ITEM_USAGE_KEEP;
            }
        }
        else if (itemProto->InventoryType == INVTYPE_2HWEAPON && itemProto->Class == ITEM_CLASS_WEAPON && IsShieldOrItsWeapon(bot, heldMain->GetProto()) &&
            !(IsPlain(heldMain->GetProto()) && !IsPlain(itemProto)))
        {
            return CanReplaceShield(bot, itemProto) && score > weightOf(heldMain) + weightOf(heldOff) ? wanted : ItemUsage::ITEM_USAGE_NONE;
        }
        else if (itemProto->InventoryType == INVTYPE_HOLDABLE && heldOff && heldOff->GetProto()->InventoryType == INVTYPE_SHIELD && !(IsPlain(heldOff->GetProto()) && !IsPlain(itemProto)))
            return CanReplaceShield(bot, itemProto) && score > weightOf(heldOff) ? wanted : ItemUsage::ITEM_USAGE_NONE;
        else if (itemProto->InventoryType == INVTYPE_SHIELD && heldOff && heldOff->GetProto()->InventoryType == INVTYPE_HOLDABLE && !(IsPlain(itemProto) && !IsPlain(heldOff->GetProto())))
            return !CanReplaceShield(bot, heldOff->GetProto()) || score > weightOf(heldOff) ? wanted : ItemUsage::ITEM_USAGE_NONE;
    }

    uint16 dest;

    std::list<Item*> items = AI_VALUE2(std::list<Item*>, "inventory items", chat->formatItem(itemQualifier));
    InventoryResult result;
    if (!items.empty())
    {
        result = bot->CanEquipItem(NULL_SLOT, dest, items.front(), true, false);
    }
    else
    {
        result = RandomPlayerbotMgr::CanEquipUnseenItem(bot, NULL_SLOT, dest, itemProto->ItemId);
    }

    if (result != EQUIP_ERR_OK)
        return ItemUsage::ITEM_USAGE_NONE;

    if (itemProto->Class == ITEM_CLASS_QUIVER)
    {
        Item* equippedRangedWeapon = bot->GetWeaponForAttack(WeaponAttackType::RANGED_ATTACK, false, false);

        if (bot->getClass() == CLASS_HUNTER && equippedRangedWeapon)
        {
            ItemPrototype const* rangedWeaponItemProto = equippedRangedWeapon->GetProto();
            if (!rangedWeaponItemProto)
                return ItemUsage::ITEM_USAGE_NONE;

            bool isCorrectQuiverTypeForCurrentWeapon = false;

            if (itemProto->SubClass == ITEM_SUBCLASS_AMMO_POUCH)
            {
                if (rangedWeaponItemProto->SubClass == ItemSubclassWeapon::ITEM_SUBCLASS_WEAPON_GUN)
                {
                    isCorrectQuiverTypeForCurrentWeapon = true;
                }
            }
            else {
                if (rangedWeaponItemProto->SubClass == ItemSubclassWeapon::ITEM_SUBCLASS_WEAPON_BOW
                    || rangedWeaponItemProto->SubClass == ItemSubclassWeapon::ITEM_SUBCLASS_WEAPON_CROSSBOW)
                {
                    isCorrectQuiverTypeForCurrentWeapon = true;
                }
            }

            if (!isCorrectQuiverTypeForCurrentWeapon)
                return ItemUsage::ITEM_USAGE_NONE;

            std::vector<Bag*> equippedQuivers = bot->GetPlayerbotAI()->GetEquippedQuivers();
            if (equippedQuivers.empty()) // It shoots faster with one, worth more than a bag's room.
                return ItemUsage::ITEM_USAGE_EQUIP;

            for (auto quiver : equippedQuivers)
            {
                if (quiver->GetProto()->ItemLevel < itemProto->ItemLevel)
                {
                    return ItemUsage::ITEM_USAGE_EQUIP;
                }

                if (quiver->GetProto()->ItemLevel == itemProto->ItemLevel && quiver->GetProto()->Quality < itemProto->Quality)
                {
                    return ItemUsage::ITEM_USAGE_EQUIP;
                }

                //no need to check for quiver container slots size, higher ilvl/quality checks is enough
            }
        }

        return ItemUsage::ITEM_USAGE_NONE;
    }

    if (itemProto->Class == ITEM_CLASS_CONTAINER)
    {
        if (itemProto->SubClass != ITEM_SUBCLASS_CONTAINER)
            return ItemUsage::ITEM_USAGE_NONE; //Todo add logic for non-bag containers. We want to look at professions/class and only replace if non-bag is larger than bag.

        if (GetSmallestBagSize(bot) >= itemProto->ContainerSlots)
            return ItemUsage::ITEM_USAGE_NONE;

        return ItemUsage::ITEM_USAGE_EQUIP;
    }

    bool shouldEquip = false;

    uint32 specId = sRandomItemMgr.GetPlayerSpecId(bot);

    uint32 statWeight = sRandomItemMgr.ItemStatWeight(bot, itemQualifier);
    if (statWeight)
        shouldEquip = true;

    if (itemProto->Class == ITEM_CLASS_WEAPON && !sRandomItemMgr.ShouldEquipWeaponForSpec(bot->getClass(), specId, itemProto))
        shouldEquip = false;
    if (itemProto->Class == ITEM_CLASS_ARMOR && !sRandomItemMgr.ShouldEquipArmorForSpec(bot->getClass(), specId, itemProto))
        shouldEquip = false;

    Item* oldItem = bot->GetItemByPos(dest);
    uint8 slot = dest & 255;

    ai->TellDebug(ai->GetMaster(), "Checking equip: " + chat->formatItem(itemProto) + " to " + chat->formatSlot(slot) + " vs " + (oldItem ? chat->formatItem(oldItem->GetProto()) : "empty"), "debug equip");

    if (itemProto->Class == ITEM_CLASS_WEAPON &&
        !sRandomItemMgr.ShouldEquipWeaponForSpec(bot->getClass(), specId, itemProto))
    {
        if (oldItem)
        {
            // Broken, it made way for whatever was at hand: it is kept for the repair, not sold.
            Item* own = CurrentItem(itemProto, bot);
            if (own && own != oldItem && own->GetUInt32Value(ITEM_FIELD_MAXDURABILITY) && !own->GetUInt32Value(ITEM_FIELD_DURABILITY) && statWeight > sRandomItemMgr.ItemStatWeight(bot, oldItem))
                return ItemUsage::ITEM_USAGE_BROKEN_EQUIP;

            return ItemUsage::ITEM_USAGE_NONE;
        }
    }


    // Those built to tank fight with a weapon for one hand and a shield. Against a two-hander by its score such a weapon lost, and the
    // shield could not go on: Caronato had both for sale (2026-12-28).
    if (slot == EQUIPMENT_SLOT_MAINHAND && oldItem && oldItem->GetProto()->InventoryType == INVTYPE_2HWEAPON && itemProto->Class == ITEM_CLASS_WEAPON &&
        shouldEquip && itemProto->InventoryType != INVTYPE_2HWEAPON && bot->HasSkill(SKILL_SHIELD) && sRandomItemMgr.GetPlayerSpecName(bot) == "prot" &&
        !MustEquipForQuest(oldItem->GetProto(), bot))
    {
        Item* own = CurrentItem(itemProto, bot);
        return own && own->GetUInt32Value(ITEM_FIELD_MAXDURABILITY) && !own->GetUInt32Value(ITEM_FIELD_DURABILITY) ? ItemUsage::ITEM_USAGE_BROKEN_EQUIP : ItemUsage::ITEM_USAGE_EQUIP;
    }

    // Protection warriors carry a shield, not a second weapon: by the scores alone a weapon's damage beat any shield.
    if (slot == EQUIPMENT_SLOT_OFFHAND && bot->getClass() == CLASS_WARRIOR && bot->HasSkill(SKILL_SHIELD) && sRandomItemMgr.GetPlayerSpecName(bot) == "prot")
    {
        if (itemProto->Class == ITEM_CLASS_WEAPON)
            return oldItem ? ItemUsage::ITEM_USAGE_NONE : ItemUsage::ITEM_USAGE_BAD_EQUIP;
        if (itemProto->InventoryType == INVTYPE_SHIELD && (!oldItem || oldItem->GetProto()->Class == ITEM_CLASS_WEAPON))
            return ItemUsage::ITEM_USAGE_EQUIP;
    }

    if (WantsTwoWeapons(bot))
    {
        const auto isForced = [&](ItemPrototype const* proto)
        {
            return MustEquipForQuest(proto, bot) || AI_VALUE2_EXISTS(ForceItemUsage, "force item usage", proto->ItemId, ForceItemUsage::FORCE_USAGE_NONE) == ForceItemUsage::FORCE_USAGE_EQUIP;
        };
        Item* mainHand = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
        Item* offHand = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
        if (!isForced(itemProto) && !(mainHand && isForced(mainHand->GetProto())) && !(offHand && isForced(offHand->GetProto())))
        {
            if (itemProto->InventoryType == INVTYPE_SHIELD)
                return ItemUsage::ITEM_USAGE_NONE;
            if (IsArm(bot, itemProto))
                return UsageAsArm(bot, itemQualifier);
        }
    }

    //No item equiped
    if (!oldItem)
    {
        // A plain bow, gun or crossbow has no stats a rogue or warrior cares for, but pulls as well as any (2026-12-22).
        if (shouldEquip || (shootsOnly && slot == EQUIPMENT_SLOT_RANGED) || (itemProto->InventoryType == INVTYPE_SHIELD && WantsShield(bot)))
            return ItemUsage::ITEM_USAGE_EQUIP;
        else
            return ItemUsage::ITEM_USAGE_BAD_EQUIP;
    }

    const ItemPrototype* oldItemProto = oldItem->GetProto();

    // What the slot takes besides is a bow, gun or crossbow, and any of those will do.
    if (shootsOnly && oldItemProto->Class == ITEM_CLASS_WEAPON && oldItemProto->SubClass == ITEM_SUBCLASS_WEAPON_THROWN)
        return ItemUsage::ITEM_USAGE_EQUIP;

    if (IsIdleOffhand(oldItemProto, bot) && !MustEquipForQuest(oldItemProto, bot))
        return ItemUsage::ITEM_USAGE_EQUIP;

    if(MustEquipForQuest(itemProto, bot) && !MustEquipForQuest(oldItemProto, bot))
        return ItemUsage::ITEM_USAGE_EQUIP;

    if (MustEquipForQuest(oldItemProto, bot))
        return ItemUsage::ITEM_USAGE_KEEP;

    if (itemProto->Class == ITEM_CLASS_ARMOR && itemProto->InventoryType == INVTYPE_TABARD)
    {
        uint32 currentStacks = CurrentStacks(ai, itemProto);

        if (currentStacks > 0)
        {
            if (itemProto->ItemId != oldItemProto->ItemId && urand(1, 100) <= 10) //Not equiped. Random 10% equip it.
                return ItemUsage::ITEM_USAGE_EQUIP;

            return ItemUsage::ITEM_USAGE_KEEP;
        }

        return ItemUsage::ITEM_USAGE_EQUIP; //Do not have it yet. Buy/get it.
    }

    if (AI_VALUE2_EXISTS(ForceItemUsage, "force item usage", oldItemProto->ItemId, ForceItemUsage::FORCE_USAGE_NONE) == ForceItemUsage::FORCE_USAGE_EQUIP) //Current equip is forced. Do not unequip.
    {
        if (AI_VALUE2_EXISTS(ForceItemUsage, "force item usage", itemProto->ItemId, ForceItemUsage::FORCE_USAGE_NONE) == ForceItemUsage::FORCE_USAGE_EQUIP)
            return ItemUsage::ITEM_USAGE_KEEP;
        else
            return ItemUsage::ITEM_USAGE_NONE;
    }

    uint32 oldStatWeight = sRandomItemMgr.ItemStatWeight(bot, oldItem);
    if (statWeight && oldStatWeight)
    {
        shouldEquip = statWeight >= oldStatWeight;
    }
    else
    {
        shouldEquip = itemProto->Quality >= oldItemProto->Quality && itemProto->ItemLevel > oldItemProto->ItemLevel;
    }

    if (AI_VALUE2_EXISTS(ForceItemUsage, "force item usage", itemProto->ItemId, ForceItemUsage::FORCE_USAGE_NONE) == ForceItemUsage::FORCE_USAGE_EQUIP) //New item is forced. Always equip it.
        return ItemUsage::ITEM_USAGE_EQUIP;

    // The user's rule: a poor club took the place of a green sword by its damage alone, and the sword was sold (Onjain, 2026-12-31).
    if (IsPlain(itemProto))
    {
        Item* offHand = itemProto->InventoryType == INVTYPE_2HWEAPON ? bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND) : nullptr;
        if (KeepsPlaceFromPlain(bot, oldItem, statWeight) || KeepsPlaceFromPlain(bot, offHand, statWeight))
            return ItemUsage::ITEM_USAGE_NONE;
    }

    bool existingShouldEquip = true;
    if (oldItemProto->Class == ITEM_CLASS_WEAPON && !oldStatWeight)
        existingShouldEquip = false;
    if (oldItemProto->Class == ITEM_CLASS_ARMOR && !oldStatWeight)
        existingShouldEquip = false;

    //Compare items based on item level, quality.
    bool isBetter = false;
    if (statWeight > oldStatWeight)
        isBetter = true;
    else if (statWeight == oldStatWeight && itemProto->Quality > oldItemProto->Quality)
        isBetter = true;
    else if (statWeight == oldStatWeight && itemProto->Quality == oldItemProto->Quality && IsFasterForTank(bot, itemProto, oldItemProto))
        isBetter = true;
    else if (statWeight == oldStatWeight && itemProto->Quality == oldItemProto->Quality && itemProto->ItemLevel > oldItemProto->ItemLevel)
        isBetter = !IsFasterForTank(bot, oldItemProto, itemProto);

    // While levelling the scores shift with what else it wears: a small gain is not worth the change, nor the money.
    if (sRandomItemMgr.IsLevelling(bot) && oldStatWeight && statWeight > oldStatWeight && statWeight * 10 < oldStatWeight * 11)
        isBetter = false;

    Item* item = CurrentItem(itemProto, bot);
    bool itemIsBroken = item && item->GetUInt32Value(ITEM_FIELD_DURABILITY) == 0 && item->GetUInt32Value(ITEM_FIELD_MAXDURABILITY) > 0;
    bool oldItemIsBroken = oldItem->GetUInt32Value(ITEM_FIELD_DURABILITY) == 0 && oldItem->GetUInt32Value(ITEM_FIELD_MAXDURABILITY) > 0;
    // The same item can be the better one by its suffix.
    if ((itemProto->ItemId != oldItemProto->ItemId || statWeight > oldStatWeight) && (shouldEquip || !existingShouldEquip) && isBetter)
    {
        switch (itemProto->Class)
        {
        case ITEM_CLASS_ARMOR:
            if (oldItemProto->SubClass <= itemProto->SubClass) {
                if (itemIsBroken && !oldItemIsBroken)
                    return ItemUsage::ITEM_USAGE_BROKEN_EQUIP;
                else
                    if (shouldEquip)
                        return ItemUsage::ITEM_USAGE_EQUIP;
                    else
                        return ItemUsage::ITEM_USAGE_BAD_EQUIP;
            }
            break;
        default:
            if (itemIsBroken && !oldItemIsBroken)
                return ItemUsage::ITEM_USAGE_BROKEN_EQUIP;
            else
                if (shouldEquip)
                    return ItemUsage::ITEM_USAGE_EQUIP;
                else
                    return ItemUsage::ITEM_USAGE_BAD_EQUIP;
        }
    }
    //Item is not better but current item is broken and new one is not.
    if (oldItemIsBroken && !itemIsBroken)
        return ItemUsage::ITEM_USAGE_EQUIP;

    return ItemUsage::ITEM_USAGE_NONE;
}

//Return smaltest bag size equipped
uint32 ItemUsageValue::GetSmallestBagSize(Player* bot)
{
    int8 curSlot = 0;
    uint32 curSlots = 0;
    for (uint8 bag = INVENTORY_SLOT_BAG_START; bag < INVENTORY_SLOT_BAG_END; ++bag)
    {
        const Bag* const pBag = (Bag*)bot->GetItemByPos(INVENTORY_SLOT_BAG_0, bag);
        // A hunter's quiver stays: 18 of 21 had put a bag in its place, eleven of them one for 10 gold (2026-12-28).
        if (pBag && pBag->GetProto()->Class == ITEM_CLASS_QUIVER && bot->getClass() == CLASS_HUNTER)
            continue;

        if (pBag)
        {
            if (curSlot > 0 && curSlots < pBag->GetBagSize())
                continue;

            curSlot = pBag->GetSlot();
            curSlots = pBag->GetBagSize();
        }
        else
            return 0;
    }

    return curSlots;
}

std::string ItemUsageValue::ReasonForNeed(ItemUsage usage, ItemQualifier qualifier, uint32 count, Player* bot)
{
    std::map<std::string, std::string> placeholders;
    placeholders["%item"] = ChatHelper::formatItem(qualifier);

    switch (usage)
    {
    case ItemUsage::ITEM_USAGE_EQUIP:
    {
        if (!qualifier || !bot)
            return BOT_TEXT2("for equiping as upgrade.", placeholders);

        Item* currentItem = ItemUsageValue::CurrentItemInSlot(qualifier.GetProto(), bot);
        if (!currentItem)
            return BOT_TEXT2("for equiping as upgrade because the slot is empty.", placeholders);

        placeholders["%current"] = ChatHelper::formatItem(currentItem);

        if (currentItem->GetUInt32Value(ITEM_FIELD_DURABILITY) == 0 && currentItem->GetUInt32Value(ITEM_FIELD_MAXDURABILITY) > 0)
            return BOT_TEXT2("for equiping as a replacement of %current because it is broken.", placeholders);

        uint32 currentStatWeight = sRandomItemMgr.ItemStatWeight(bot, currentItem);
        uint32 newStatWeight = sRandomItemMgr.ItemStatWeight(bot, qualifier);
        placeholders["%cPower"] = std::to_string(currentStatWeight);
        placeholders["%nPower"] = std::to_string(newStatWeight);
        if (newStatWeight && currentStatWeight)
            return BOT_TEXT2("for equiping as a replacement of %current (%cPower) because it is stronger (%nPower).", placeholders);

        return BOT_TEXT2("for equiping as a replacement of %current because it has a higher level or quality.", placeholders);     
    }
    case ItemUsage::ITEM_USAGE_BAD_EQUIP:
        return BOT_TEXT2("for equiping until I can find something better.", placeholders);
    case ItemUsage::ITEM_USAGE_USE:
        return BOT_TEXT2("to use it when I need it.", placeholders);
    case ItemUsage::ITEM_USAGE_SKILL:
    case ItemUsage::ITEM_USAGE_DISENCHANT:
        return BOT_TEXT2("to use it for my profession.", placeholders);
    case ItemUsage::ITEM_USAGE_AMMO:
        return BOT_TEXT2("to use as ammo.", placeholders);
    case ItemUsage::ITEM_USAGE_QUEST:
        return BOT_TEXT2("to complete an objective for a quest.", placeholders);
    case ItemUsage::ITEM_USAGE_AH:
        if (!qualifier)
            return BOT_TEXT2("to repost on AH.", placeholders);

        placeholders["%price_min"] = ChatHelper::formatMoney(ItemUsageValue::GetBotSellPrice(qualifier.GetProto(), bot) * 0.75 * count);
        placeholders["%price_max"] = ChatHelper::formatMoney(ItemUsageValue::GetBotSellPrice(qualifier.GetProto(), bot) * count);
        return BOT_TEXT2("to repost on AH for %price_min to %price_max.", placeholders);
    case ItemUsage::ITEM_USAGE_VENDOR:
        if (!qualifier)
            return BOT_TEXT2("to sell to a vendor.", placeholders);

        placeholders["%price"] = ChatHelper::formatMoney(qualifier.GetProto()->SellPrice * count);
        return BOT_TEXT2("to sell to a vendor for %price.", placeholders);
    case ItemUsage::ITEM_USAGE_FORCE_NEED:
    case ItemUsage::ITEM_USAGE_FORCE_GREED:
        return BOT_TEXT2("because I was told to get this item.", placeholders);
    case ItemUsage::ITEM_USAGE_BANK:
        return BOT_TEXT2("to bank for future use.", placeholders);
    }

    return "";
}

uint32 ItemUsageValue::GetAhDepositCost(ItemPrototype const* proto, uint32 count)
{
    uint32 time;
#ifdef MANGOSBOT_ZERO
    time = 8 * HOUR;
#else
    time = 12 * HOUR;
#endif

    float deposit = float(proto->SellPrice * count * (time / MIN_AUCTION_TIME));

    deposit = deposit * 15 * 3.0f / 100.0f;

    float min_deposit = float(sWorld.getConfig(CONFIG_UINT32_AUCTION_DEPOSIT_MIN));

    if (deposit < min_deposit)
        deposit = min_deposit;

    deposit *= sWorld.getConfig(CONFIG_FLOAT_RATE_AUCTION_DEPOSIT);

    return deposit;
}

uint32 ItemUsageValue::ItemCreatedFrom(uint32 wantItemId)
{
    switch (wantItemId) {
    case 38631: //Runebladed Sword 
        return 38607; //Battle-worn Sword
    default:
        return 0;
    }

    return 0;
}

bool ItemUsageValue::IsNeededForQuest(Player* player, uint32 itemId, bool ignoreInventory)
{
    if (!itemId)
        return false;

    for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 entry = player->GetQuestSlotQuestId(slot);
        Quest const* quest = sObjectMgr.GetQuestTemplate(entry);
        if (!quest)
            continue;

        QuestStatusData& qData = player->getQuestStatusMap()[quest->GetQuestId()];
        // Until it is handed in: the last item completes the quest, and Kittleblezz sold the tube it had just bought (2026-12-27).
        if (qData.m_status != QUEST_STATUS_INCOMPLETE && qData.m_status != QUEST_STATUS_COMPLETE)
            continue;

        if (qData.m_status == QUEST_STATUS_INCOMPLETE && NeedQuestObjectiveValue::IsFetchedItem(entry, itemId) &&
            (ignoreInventory || !player->HasItemCount(itemId, 1) || NeedQuestObjectiveValue::IsUsedUp(entry, itemId)))
            return true;

        // What came with a quest still to do, such as the flask to fill at Mirror Lake: that was for the auction house (2027-01-01).
        if (ignoreInventory && qData.m_status == QUEST_STATUS_INCOMPLETE && quest->GetSrcItemId() == itemId)
            return true;

        for (int i = 0; i < 4; i++)
        {
            if (!quest->ReqItemCount[i])
                continue;

            if (quest->ReqItemId[i] != itemId && ItemCreatedFrom(quest->ReqItemId[i]) != itemId)
                continue;

            // A complete one can lack them too, and then nobody takes it: 20 bots had them in the bank, where they were as good as any to
            // keep, and never went to fetch them (2026-12-28).
            const uint32 counted = qData.m_status == QUEST_STATUS_COMPLETE ? quest->ReqItemId[i] : itemId;
            if (!ignoreInventory && player->GetItemCount(counted, false) >= quest->ReqItemCount[i])
                continue;

            return true;
        }
    }

    // Charms are common goods with a price: a warrior on Cyclonian sold those it had, as long as the cauldron's own quest was not in
    // its log (2026-12-30).
    for (Quest const* helper : HelperQuests(player))
        for (int i = 0; i < QUEST_OBJECTIVES_COUNT; i++)
            if (helper->ReqItemId[i] == itemId && (ignoreInventory || player->GetItemCount(itemId, false) < helper->ReqItemCount[i]))
                return true;

    return false;
}

std::vector<Quest const*> ItemUsageValue::HelperQuests(Player* player)
{
    static const std::multimap<uint32, std::pair<Quest const*, int>> helpers = []
    {
        std::multimap<uint32, std::pair<Quest const*, int>> found; // the quest that wants the item -> the one that trades it, for which objective
        for (auto const& [questId, quest] : sObjectMgr.GetQuestTemplates())
        {
            if (!quest->IsActive() || !quest->IsAutoComplete() || quest->GetPrevQuestId() >= 0 || !quest->RewItemId[0])
                continue;

            const uint32 mainId = uint32(-quest->GetPrevQuestId());
            if (Quest const* main = sObjectMgr.GetQuestTemplate(mainId))
                for (int i = 0; i < QUEST_OBJECTIVES_COUNT; i++)
                    if (main->ReqItemId[i] == quest->RewItemId[0])
                        found.emplace(mainId, std::make_pair(&*quest, i));
        }
        return found;
    }();

    std::vector<Quest const*> wanted;
    for (auto const& [mainId, helper] : helpers)
        if (player->GetQuestStatus(mainId) == QUEST_STATUS_INCOMPLETE &&
            !player->HasItemCount(helper.first->RewItemId[0], sObjectMgr.GetQuestTemplate(mainId)->ReqItemCount[helper.second], true) &&
            player->SatisfyQuestClass(helper.first, false) && player->SatisfyQuestRace(helper.first, false))
            wanted.push_back(helper.first);
    return wanted;
}

bool ItemUsageValue::IsQuestLeftover(Player* player, ItemPrototype const* proto)
{
    if (!proto || proto->SellPrice || proto->StartQuest || proto->Class == ITEM_CLASS_KEY ||
        (proto->Class != ITEM_CLASS_QUEST && proto->Bonding != BIND_QUEST_ITEM))
        return false;

    // Which quests ask for it, are done with its help or hand it out. One that no quest names may have some other use.
    static std::unordered_map<uint32, std::set<uint32>> const questsOf = []()
    {
        std::unordered_map<uint32, std::set<uint32>> quests;
        for (auto const& [questId, quest] : sObjectMgr.GetQuestTemplates())
        {
            for (uint32 itemId : quest->ReqItemId)
                quests[itemId].insert(questId);
            for (uint32 itemId : quest->ReqSourceId)
                quests[itemId].insert(questId);
            quests[quest->GetSrcItemId()].insert(questId);
        }
        // And what is used for one without being named by it, as the Symbol of Life from the step before.
        for (auto const& [questId, objectives] : NeedQuestObjectiveValue::FetchQuests())
            for (auto const& [objective, items] : objectives)
                for (auto const& item : items)
                    quests[item.itemId].insert(questId);
        quests.erase(0);

        // What is put together into such an item, as the claws and the heart into the Silver Totem of Aquementas.
        for (uint32 spellId = 1; spellId < sSpellTemplate.GetMaxEntry(); ++spellId)
        {
            SpellEntry const* spell = sSpellTemplate.LookupEntry<SpellEntry>(spellId);
            if (!spell || spell->Effect[0] != SPELL_EFFECT_CREATE_ITEM)
                continue;
            auto const made = quests.find(spell->EffectItemType[0]);
            if (made == quests.end())
                continue;
            std::set<uint32> const madeFor = made->second;
            for (int32 reagent : spell->Reagent)
                if (reagent > 0)
                    quests[reagent].insert(madeFor.begin(), madeFor.end());
        }
        return quests;
    }();

    auto const found = questsOf.find(proto->ItemId);
    if (found == questsOf.end() || IsNeededForQuest(player, proto->ItemId, true))
        return false;

    const bool canBeFound = !GAI_VALUE2(std::list<int32>, "item drop list", proto->ItemId).empty();
    for (uint32 questId : found->second)
    {
        if (player->IsCurrentQuest(questId, 0) || player->IsCurrentQuest(questId, 1) || player->GetQuestStatus(questId) == QUEST_STATUS_FAILED)
            return false;

        // For a quest still to come it is kept if it cannot be had again: something an earlier quest gave.
        Quest const* quest = sObjectMgr.GetQuestTemplate(questId);
        if (canBeFound || quest->GetSrcItemId() == proto->ItemId || player->GetQuestRewardStatus(questId) ||
            !player->SatisfyQuestClass(quest, false) || !player->SatisfyQuestRace(quest, false))
            continue;

        // One that can only be taken along with another: without that one its items are of no use, and with it they come again.
        if (quest->GetPrevQuestId() < 0 && !player->IsCurrentQuest(uint32(-quest->GetPrevQuestId())))
            continue;

        return false;
    }

    return true;
}

bool ItemUsageValue::IsItemNeededForSkill(ItemPrototype const* proto)
{
    switch (proto->ItemId)
    {
    case THIEVES_TOOLS:
        return bot->HasSpell(1804); // Pick Lock
    case 2901: //Mining pick
        return ai->HasSkill(SKILL_MINING);
    case 5956: //Blacksmith Hammer
        return ai->HasSkill(SKILL_BLACKSMITHING) || ai->HasSkill(SKILL_ENGINEERING);
    case 6219: //Arclight Spanner
        return ai->HasSkill(SKILL_ENGINEERING);
    case 6218: //Runed copper rod
        return ai->HasSkill(SKILL_ENCHANTING);
    case 6339: //Runed silver rod
        return ai->HasSkill(SKILL_ENCHANTING);
    case 11130: //Runed golden rod
        return ai->HasSkill(SKILL_ENCHANTING);
    case 11145: //Runed truesilver rod
        return ai->HasSkill(SKILL_ENCHANTING);
    case 16207: //Runed Arcanite Rod
        return ai->HasSkill(SKILL_ENCHANTING);
    case 7005: //Skinning Knife
        return ai->HasSkill(SKILL_SKINNING);
    case 4471: //Flint and Tinder
        return ai->HasSkill(SKILL_COOKING);
    case 4470: //Simple Wood
        return ai->HasSkill(SKILL_COOKING);
    case 6256: //Fishing Rod
        return ai->HasSkill(SKILL_FISHING);
    }

    return false;
}


bool ItemUsageValue::IsItemUsefulForSkill(ItemPrototype const* proto)
{
    switch (proto->Class)
    {
    case ITEM_CLASS_TRADE_GOODS:
    case ITEM_CLASS_MISC:
    case ITEM_CLASS_REAGENT:
    {
        if (ai->HasSkill(SKILL_TAILORING) && IsItemUsedBySkill(proto, SKILL_TAILORING))
            return true;
        if (ai->HasSkill(SKILL_LEATHERWORKING) && IsItemUsedBySkill(proto, SKILL_LEATHERWORKING))
            return true;
        if (ai->HasSkill(SKILL_ENGINEERING) && IsItemUsedBySkill(proto, SKILL_ENGINEERING))
            return true;
        if (ai->HasSkill(SKILL_BLACKSMITHING) && IsItemUsedBySkill(proto, SKILL_BLACKSMITHING))
            return true;
        if (ai->HasSkill(SKILL_ALCHEMY) && IsItemUsedBySkill(proto, SKILL_ALCHEMY))
            return true;
        if (ai->HasSkill(SKILL_ENCHANTING) && IsItemUsedBySkill(proto, SKILL_ENCHANTING))
            return true;
        if (ai->HasSkill(SKILL_FISHING) && IsItemUsedBySkill(proto, SKILL_FISHING))
            return true;
        if (ai->HasSkill(SKILL_FIRST_AID) && IsItemUsedBySkill(proto, SKILL_FIRST_AID))
            return true;
        if (ai->HasSkill(SKILL_COOKING) && IsItemUsedBySkill(proto, SKILL_COOKING))
            return true;
#ifndef MANGOSBOT_ZERO
        if (ai->HasSkill(SKILL_JEWELCRAFTING) && IsItemUsedBySkill(proto, SKILL_JEWELCRAFTING))
            return true;
#endif
        if (ai->HasSkill(SKILL_MINING) &&
            (
                IsItemUsedBySkill(proto, SKILL_MINING)// ||
                //IsItemUsedBySkill(proto, SKILL_BLACKSMITHING) ||
#ifndef MANGOSBOT_ZERO
                //IsItemUsedBySkill(proto, SKILL_JEWELCRAFTING) ||
#endif
                //IsItemUsedBySkill(proto, SKILL_ENGINEERING)
                ))
            return true;
        if (ai->HasSkill(SKILL_SKINNING) &&
            (IsItemUsedBySkill(proto, SKILL_SKINNING)))// || IsItemUsedBySkill(proto, SKILL_LEATHERWORKING)))
            return true;
        if (ai->HasSkill(SKILL_HERBALISM) &&
            (IsItemUsedBySkill(proto, SKILL_HERBALISM)))// || IsItemUsedBySkill(proto, SKILL_ALCHEMY)))
            return true;
        break;
    }
    case ITEM_CLASS_RECIPE:
    {
        if (bot->HasSpell(GetRecipeSpell(proto)))
            break;

        switch (proto->SubClass)
        {
        case ITEM_SUBCLASS_LEATHERWORKING_PATTERN:
            return ai->HasSkill(SKILL_LEATHERWORKING);
        case ITEM_SUBCLASS_TAILORING_PATTERN:
            return ai->HasSkill(SKILL_TAILORING);
        case ITEM_SUBCLASS_ENGINEERING_SCHEMATIC:
            return ai->HasSkill(SKILL_ENGINEERING);
        case ITEM_SUBCLASS_BLACKSMITHING:
            return ai->HasSkill(SKILL_BLACKSMITHING);
        case ITEM_SUBCLASS_COOKING_RECIPE:
            return ai->HasSkill(SKILL_COOKING);
        case ITEM_SUBCLASS_ALCHEMY_RECIPE:
            return ai->HasSkill(SKILL_ALCHEMY);
        case ITEM_SUBCLASS_FIRST_AID_MANUAL:
            return ai->HasSkill(SKILL_FIRST_AID);
        case ITEM_SUBCLASS_ENCHANTING_FORMULA:
            return ai->HasSkill(SKILL_ENCHANTING);
        case ITEM_SUBCLASS_FISHING_MANUAL:
            return ai->HasSkill(SKILL_FISHING);
        }
    }
    }
    return false;
}

bool ItemUsageValue::IsItemNeededForUsefullCraft(ItemPrototype const* proto, bool checkAllReagents)
{
    std::vector<uint32> spellIds = AI_VALUE(std::vector<uint32>, "craft spells");

    for (uint32 spellId : spellIds)
    {
        const SpellEntry* pSpellInfo = sServerFacade.LookupSpellInfo(spellId);

        if (!pSpellInfo)
            continue;

        bool isReagentFor = false;
        bool hasOtherReagents = true;

        for (uint8 i = 0; i < MAX_SPELL_REAGENTS; i++)
        {
            if (!pSpellInfo->ReagentCount[i] || !pSpellInfo->Reagent[i])
                continue;

            if (pSpellInfo->Reagent[i] == proto->ItemId)
            {
                isReagentFor = true;
            }
            else if (checkAllReagents)
            {
                const ItemPrototype* reqProto = sObjectMgr.GetItemPrototype(pSpellInfo->Reagent[i]);

                uint32 count = AI_VALUE2(uint32, "item count", reqProto->Name1);

                if (count < pSpellInfo->ReagentCount[i])
                    hasOtherReagents = false;
            }
        }

        if (!isReagentFor || !hasOtherReagents)
            continue;

        if (!AI_VALUE2(bool, "should craft spell", spellId))
            continue;

        return true;
    }

    return false;
}

Item* ItemUsageValue::CurrentItem(ItemPrototype const* proto, Player* bot)
{
    PlayerbotAI* ai = bot->GetPlayerbotAI();
    AiObjectContext* context = ai->GetAiObjectContext();
    ChatHelper* chat = ai->GetChatHelper();
    Item* bestItem = nullptr;
    std::list<Item*> found = AI_VALUE2(std::list < Item*>, "inventory items", chat->formatItem(proto));

    for (auto item : found)
    {
        if (bestItem && item->GetUInt32Value(ITEM_FIELD_DURABILITY) < bestItem->GetUInt32Value(ITEM_FIELD_DURABILITY))
            continue;

        if (bestItem && item->GetCount() < bestItem->GetCount())
            continue;

        bestItem = item;
    }

    return bestItem;
}

Item* ItemUsageValue::CurrentItemInSlot(ItemPrototype const* proto, Player* bot)
{
    uint16 dest;

    InventoryResult result;
    result = RandomPlayerbotMgr::CanEquipUnseenItem(bot, NULL_SLOT, dest, proto->ItemId);

    if (result != EQUIP_ERR_OK)
        return nullptr;

    return bot->GetItemByPos(dest);    
}

std::vector<Item*> ItemUsageValue::PetFood(Player* bot)
{
    std::vector<Item*> food;

    Pet* pet = bot->GetPet();
    if (!pet || pet->getPetType() != HUNTER_PET)
        return food;

    auto consider = [&](Item* item)
    {
        if (item && pet->HaveInDiet(item->GetProto()) && pet->GetCurrentFoodBenefitLevel(item->GetProto()->ItemLevel))
            food.push_back(item);
    };

    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
        consider(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));

    for (uint8 bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
        if (Bag* bag = dynamic_cast<Bag*>(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, bagSlot)))
            for (uint32 slot = 0; slot < bag->GetBagSize(); ++slot)
                consider(bag->GetItemByPos(slot));

    std::sort(food.begin(), food.end(), [pet](Item* a, Item* b)
    {
        return pet->GetCurrentFoodBenefitLevel(a->GetProto()->ItemLevel) > pet->GetCurrentFoodBenefitLevel(b->GetProto()->ItemLevel);
    });

    return food;
}

uint32 ItemUsageValue::AmmoStacksWanted(Player const* bot)
{
    const bool hunter = bot->getClass() == CLASS_HUNTER;
    if (!sRandomPlayerbotMgr.IsRandomBot(const_cast<Player*>(bot)))
        return hunter ? 8 : 2;

    // Rogues and warriors only shoot to pull. Four stacks leave a hunter room in its first quiver.
    return hunter ? 4 : 1;
}

float ItemUsageValue::CurrentStacks(PlayerbotAI* ai, ItemPrototype const* proto)
{
    uint32 maxStack = proto->GetMaxStackSize();

    AiObjectContext* context = ai->GetAiObjectContext();
    ChatHelper* chat = ai->GetChatHelper();

    std::list<Item*> found = AI_VALUE2(std::list<Item*>, "inventory items", chat->formatItem(proto));

    float itemCount = 0;

    for (auto stack : found)
    {
        itemCount += stack->GetCount();
    }

    return itemCount / maxStack;
}

float ItemUsageValue::BetterStacks(ItemPrototype const* proto, std::string itemType)
{
    std::list<Item*> items = AI_VALUE2(std::list<Item*>, "inventory items", itemType);

    float stacks = 0;

    for (auto& otherItem : items)
    {
        const ItemPrototype* otherProto = otherItem->GetProto();

        if (otherProto->Class != proto->Class || otherProto->SubClass != proto->SubClass)
            continue;

        if (otherProto->ItemLevel < proto->ItemLevel)
            continue;

        if (otherProto->ItemId == proto->ItemId)
            continue;

        stacks += CurrentStacks(ai, otherProto);
    }

    return stacks;
}


std::vector<uint32> ItemUsageValue::SpellsUsingItem(uint32 itemId, Player* bot)
{
    std::vector<uint32> retSpells;

    PlayerSpellMap const& spellMap = bot->GetSpellMap();

    for (auto& spell : spellMap)
    {
        uint32 spellId = spell.first;

        if (spell.second.state == PLAYERSPELL_REMOVED || spell.second.disabled || IsPassiveSpell(spellId))
            continue;

        const SpellEntry* pSpellInfo = sServerFacade.LookupSpellInfo(spellId);
        if (!pSpellInfo)
            continue;

        for (uint8 i = 0; i < MAX_SPELL_REAGENTS; i++)
            if (pSpellInfo->ReagentCount[i] > 0 && pSpellInfo->Reagent[i] == itemId)
                retSpells.push_back(spellId);
    }

    return retSpells;
}

bool ItemUsageValue::IsHpFoodOrDrink(ItemPrototype const* proto)
{
    if (proto->Class == ItemClass::ITEM_CLASS_CONSUMABLE
        && (proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_CONSUMABLE
            || proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_FOOD
            || proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_CONSUMABLE_OTHER))
    {
        for (auto spell : proto->Spells)
        {
            if (spell.SpellCategory == 11)
            {
                return true;
            }
        }
    }

    return false;
}

bool ItemUsageValue::IsManaFoodOrDrink(ItemPrototype const* proto)
{
    if (proto->Class == ItemClass::ITEM_CLASS_CONSUMABLE
        && (proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_CONSUMABLE
            || proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_FOOD
            || proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_CONSUMABLE_OTHER))
    {
        for (auto spell : proto->Spells)
        {
            if (spell.SpellCategory == 59)
            {
                return true;
            }
        }
    }

    return false;
}

bool ItemUsageValue::IsHealingPotion(ItemPrototype const* proto)
{
    if (proto->Class == ItemClass::ITEM_CLASS_CONSUMABLE &&
        (proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_CONSUMABLE
            || proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_POTION
            || proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_FLASK
            || proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_CONSUMABLE_OTHER))
    {
        for (int j = 0; j < MAX_ITEM_PROTO_SPELLS; j++)
        {
            const SpellEntry* const spellInfo = sServerFacade.LookupSpellInfo(proto->Spells[j].SpellId);
            if (spellInfo)
                for (int i = 0; i < 3; i++)
                {
                    if (spellInfo->Effect[i] == SPELL_EFFECT_HEAL)
                        return true;
                }
        }
    }

    return false;
}

bool ItemUsageValue::IsPotionToOwn(ItemPrototype const* proto)
{
    if (proto->Class != ITEM_CLASS_CONSUMABLE)
        return false;

    for (auto const& itemSpell : proto->Spells)
        if (SpellEntry const* spell = itemSpell.SpellId ? sServerFacade.LookupSpellInfo(itemSpell.SpellId) : nullptr)
            for (int i = 0; i < MAX_EFFECT_INDEX; ++i)
                if (spell->Effect[i] == SPELL_EFFECT_HEAL || (spell->Effect[i] == SPELL_EFFECT_ENERGIZE && spell->EffectMiscValue[i] == POWER_MANA))
                    return true;

    return false;
}

bool ItemUsageValue::IsMeal(ItemPrototype const* proto, bool drink)
{
    if (proto->Class != ITEM_CLASS_CONSUMABLE)
        return false;

    for (auto const& itemSpell : proto->Spells)
        if (SpellEntry const* spell = itemSpell.SpellId ? sServerFacade.LookupSpellInfo(itemSpell.SpellId) : nullptr)
            if (spell->AuraInterruptFlags & AURA_INTERRUPT_FLAG_STANDING_CANCELS)
                for (int i = 0; i < MAX_EFFECT_INDEX; ++i)
                    if (drink ? spell->EffectApplyAuraName[i] == SPELL_AURA_MOD_POWER_REGEN && spell->EffectMiscValue[i] == POWER_MANA
                              : spell->EffectApplyAuraName[i] == SPELL_AURA_MOD_REGEN)
                        return true;

    return false;
}

uint32 ItemUsageValue::ManaFromDrink(ItemPrototype const* proto)
{
    int32 mana = 0;
    for (auto const& itemSpell : proto->Spells)
        if (SpellEntry const* spell = itemSpell.SpellId ? sServerFacade.LookupSpellInfo(itemSpell.SpellId) : nullptr)
            for (int i = 0; i < MAX_EFFECT_INDEX; ++i)
                if (spell->EffectApplyAuraName[i] == SPELL_AURA_MOD_POWER_REGEN && spell->EffectMiscValue[i] == POWER_MANA)
                    mana = std::max(mana, spell->CalculateSimpleValue(SpellEffectIndex(i)) * (GetSpellDuration(spell) / IN_MILLISECONDS) / 5);

    return std::max(0, mana);
}

Item* ItemUsageValue::FindDrink(Player* bot)
{
    // The mana with which it stops drinking (ShouldDrinkValue).
    const uint32 enough = bot->GetMaxPower(POWER_MANA) * 85 / 100;
    const uint32 mana = bot->GetPower(POWER_MANA);
    const uint32 missing = enough > mana ? enough - mana : 0;

    Item* best = nullptr;
    uint32 bestMana = 0;
    for (Item* item : bot->GetPlayerbotAI()->GetInventoryItems())
    {
        if (!IsMeal(item->GetProto(), true) || bot->CanUseItem(item->GetProto()) != EQUIP_ERR_OK || item->IsInTrade())
            continue;

        const uint32 gives = ManaFromDrink(item->GetProto());
        if (!best || (bestMana < missing ? gives > bestMana : gives >= missing && gives < bestMana))
        {
            best = item;
            bestMana = gives;
        }
    }

    return best;
}

Item* ItemUsageValue::FindMeal(Player* bot, bool drink)
{
    Item* best = nullptr;
    auto rank = [](Item* item) { return std::make_pair(item->GetProto()->IsConjuredConsumable(), item->GetProto()->ItemLevel); };
    for (Item* item : bot->GetPlayerbotAI()->GetInventoryItems())
        if (IsMeal(item->GetProto(), drink) && bot->CanUseItem(item->GetProto()) == EQUIP_ERR_OK && !item->IsInTrade() && (!best || rank(item) > rank(best)))
            best = item;

    // Water that it paid for: the least that will do (the user's wish, 2026-12-28). Priests spent all they earned on the best.
    if (drink && best && !best->GetProto()->IsConjuredConsumable())
        return FindDrink(bot);

    return best;
}

uint32 ItemUsageValue::CountMeals(Player* bot, bool drink, bool onlyBetter)
{
    uint32 count = 0;
    for (Item* item : bot->GetPlayerbotAI()->GetInventoryItems())
        if (IsMeal(item->GetProto(), drink) && IsMealForLevel(item->GetProto(), bot->GetLevel()) && (!onlyBetter || item->GetProto()->ItemLevel > bot->GetLevel()))
            count += item->GetCount();

    return count;
}

uint32 ItemUsageValue::MealsWanted(Player* bot, bool drink)
{
    if (ConjuresMeals(bot, drink) || (drink && !bot->GetMaxPower(POWER_MANA)))
        return 0;
    if (bot->GetLevel() < 5)
        return 20;

    return drink || !bot->GetMaxPower(POWER_MANA) ? 60 : 40;
}

uint32 ItemUsageValue::CountPotions(Player* bot, bool mana)
{
    const uint32 level = bot->GetLevel();
    auto wanted = [&](ItemPrototype const* proto)
    {
        return proto && IsPotion(proto) && (mana ? IsManaPotion(proto) : IsHealingPotion(proto)) && IsPotionForLevel(proto, level);
    };

    uint32 count = 0;
    AiObjectContext* context = bot->GetPlayerbotAI()->GetAiObjectContext();
    for (Item* item : AI_VALUE2(std::list<Item*>, "inventory items", mana ? "mana potion" : "healing potion"))
        if (wanted(item->GetProto()))
            count += item->GetCount();

    for (PlayerMails::iterator mail = bot->GetMailBegin(); mail != bot->GetMailEnd(); ++mail)
        if ((*mail)->state != MAIL_STATE_DELETED)
            for (auto& item : (*mail)->items)
                if (wanted(sObjectMgr.GetItemPrototype(item.item_template)))
                {
                    Item const* mailed = bot->GetMItem(item.item_guid);
                    count += mailed ? mailed->GetCount() : 1;
                }

    return count;
}

AuctionEntry* ItemUsageValue::FindPotionAuction(Player* bot, AuctionHouseObject* auctionHouse, bool mana, uint32 maxPrice, uint32 maxCount, std::set<uint32> const& except)
{
    AuctionEntry* best = nullptr;
    ItemPrototype const* bestProto = nullptr;
    for (auto& [id, auction] : auctionHouse->GetAuctions())
    {
        if (!auction || !auction->buyout || auction->buyout > maxPrice || !auction->itemCount || auction->itemCount > maxCount || auction->owner == bot->GetGUIDLow() || except.count(id))
            continue;

        ItemPrototype const* proto = sObjectMgr.GetItemPrototype(auction->itemTemplate);
        if (!proto || !IsPotion(proto) || !IsPotionForLevel(proto, bot->GetLevel()) ||
            !(mana ? IsManaPotion(proto) : IsHealingPotion(proto)) || bot->CanUseItem(proto) != EQUIP_ERR_OK)
            continue;

        // Not from sellers who ask far more than the potion is worth.
        if (auction->buyout / auction->itemCount > proto->BuyPrice * 2)
            continue;

        const bool cheaper = best && uint64(auction->buyout) * best->itemCount < uint64(best->buyout) * auction->itemCount;
        if (!best || proto->RequiredLevel > bestProto->RequiredLevel || (proto->RequiredLevel == bestProto->RequiredLevel && cheaper))
        {
            best = auction;
            bestProto = proto;
        }
    }

    return best;
}

void ItemUsageValue::LogPotions(Player* bot, char const* what, ItemPrototype const* proto, uint32 count, uint32 copper)
{
    if (!sPlayerbotAIConfig.hasLog("potions.csv"))
        return;

    std::ostringstream out;
    out << sPlayerbotAIConfig.GetTimestampStr() << "+00," << bot->GetName() << "," << uint32(bot->GetLevel()) << "," << what << ","
        << proto->ItemId << ",\"" << proto->Name1 << "\"," << count << "," << copper << "," << bot->GetMoney();
    sPlayerbotAIConfig.logRaw("potions.csv", out.str());
}

bool ItemUsageValue::IsManaPotion(ItemPrototype const* proto)
{
    if (proto->Class == ItemClass::ITEM_CLASS_CONSUMABLE &&
        (proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_CONSUMABLE
            || proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_POTION
            || proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_FLASK
            || proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_CONSUMABLE_OTHER))
    {
        for (int j = 0; j < MAX_ITEM_PROTO_SPELLS; j++)
        {
            const SpellEntry* const spellInfo = sServerFacade.LookupSpellInfo(proto->Spells[j].SpellId);
            if (spellInfo)
                for (int i = 0; i < 3; i++)
                {
                    if (spellInfo->Effect[i] == SPELL_EFFECT_ENERGIZE && spellInfo->EffectMiscValue[i] == POWER_MANA)
                        return true;
                }
        }
    }

    return false;
}

bool ItemUsageValue::IsBandage(ItemPrototype const* proto)
{
    // By what it does: the 1.12 data puts bandages in the subclass of food.
    if (proto->Class != ItemClass::ITEM_CLASS_CONSUMABLE)
        return false;

    SpellEntry const* spell = proto->Spells[0].SpellId ? sServerFacade.LookupSpellInfo(proto->Spells[0].SpellId) : nullptr;
    return spell && spell->Mechanic == MECHANIC_BANDAGE;
}

Item* ItemUsageValue::FindBandage(Player* bot)
{
    Item* best = nullptr;
    for (Item* item : bot->GetPlayerbotAI()->GetInventoryItems())
        if (IsBandage(item->GetProto()) && bot->CanUseItem(item->GetProto()) == EQUIP_ERR_OK && !item->IsInTrade() &&
            (!best || item->GetProto()->RequiredSkillRank > best->GetProto()->RequiredSkillRank))
            best = item;

    return best;
}

bool ItemUsageValue::MakesBandage(SpellEntry const* spell)
{
    ItemPrototype const* made = spell->Effect[0] == SPELL_EFFECT_CREATE_ITEM && spell->Reagent[0] > 0 ? sObjectMgr.GetItemPrototype(spell->EffectItemType[0]) : nullptr;
    return made && IsBandage(made);
}

uint32 ItemUsageValue::BandageToMake(Player* bot)
{
    if (!bot->GetSkillValue(SKILL_FIRST_AID))
        return 0;

    uint32 forSkill = 0, forUse = 0, skillRank = 0, useRank = 0;
    for (auto const& [spellId, known] : bot->GetSpellMap())
    {
        SpellEntry const* spell = known.state != PLAYERSPELL_REMOVED && !known.disabled ? sServerFacade.LookupSpellInfo(spellId) : nullptr;
        if (!spell || !MakesBandage(spell) || !bot->HasItemCount(spell->Reagent[0], spell->ReagentCount[0]))
            continue;

        // Not from cloth that a quest asks for: four paladins killed 14,000 creatures in a day and a half for the ten Linen Cloth of
        // The Tome of Divinity, and made hundreds of bandages (2026-12-31).
        if (IsNeededForQuest(bot, spell->Reagent[0], true))
            continue;

        // A tailor has another use for it, as long as it has bandages.
        if (TradeWork::Wanted(bot, spell->Reagent[0]))
            if (Item const* bandage = FindBandage(bot); bandage && bot->GetItemCount(bandage->GetEntry()) >= 5)
                continue;

        ItemPrototype const* made = sObjectMgr.GetItemPrototype(spell->EffectItemType[0]);
        const uint32 rank = made->RequiredSkillRank;
        if (rank >= skillRank && ShouldCraftSpellValue::SpellGivesSkillUp(spellId, bot))
        {
            forSkill = spellId;
            skillRank = rank;
        }
        if (rank >= useRank && bot->CanUseItem(made) == EQUIP_ERR_OK)
        {
            forUse = spellId;
            useRank = rank;
        }
    }

    // Only as long as there is room for more.
    auto fits = [&](uint32 spellId)
    {
        ItemPosCountVec dest;
        return spellId && bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, sServerFacade.LookupSpellInfo(spellId)->EffectItemType[0], 1) == EQUIP_ERR_OK;
    };
    if (fits(forSkill))
        return forSkill;

    Item const* best = FindBandage(bot);
    const uint32 enough = best && best->GetProto()->RequiredSkillRank >= useRank ? bot->GetItemCount(best->GetEntry()) : 0;
    return enough < 20 && fits(forUse) ? forUse : 0;
}

bool ItemUsageValue::MakesPoison(SpellEntry const* spell)
{
    if (spell->Effect[0] != SPELL_EFFECT_CREATE_ITEM || spell->Reagent[0] <= 0)
        return false;

    SkillLineAbilityMapBounds bounds = sSpellMgr.GetSkillLineAbilityMapBoundsBySpellId(spell->Id);
    for (auto ability = bounds.first; ability != bounds.second; ++ability)
        if (ability->second->skillId == SKILL_POISONS)
            return true;

    return false;
}

bool ItemUsageValue::IsEnchantingRecipe(SpellEntry const* spell)
{
    if (spell->Reagent[0] <= 0)
        return false;

    SkillLineAbilityMapBounds bounds = sSpellMgr.GetSkillLineAbilityMapBoundsBySpellId(spell->Id);
    for (auto ability = bounds.first; ability != bounds.second; ++ability)
        if (ability->second->skillId == SKILL_ENCHANTING)
            return true;

    return false;
}

bool ItemUsageValue::HasRunedRod(Player const* bot)
{
    for (uint32 rod : { 6218, 6339, 11130, 11145, 16207 })
        if (bot->HasItemCount(rod, 1))
            return true;

    return false;
}

uint32 ItemUsageValue::RodToMake(Player* bot)
{
    SpellEntry const* recipe = bot->HasSpell(RUNED_COPPER_ROD_RECIPE) && !HasRunedRod(bot) ? sServerFacade.LookupSpellInfo(RUNED_COPPER_ROD_RECIPE) : nullptr;
    if (!recipe)
        return 0;

    for (uint32 i = 0; i < MAX_SPELL_REAGENTS; ++i)
        if (recipe->Reagent[i] > 0 && !bot->HasItemCount(recipe->Reagent[i], recipe->ReagentCount[i]))
            return 0;

    ItemPosCountVec dest;
    return bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, recipe->EffectItemType[0], 1) == EQUIP_ERR_OK ? recipe->Id : 0;
}

uint32 ItemUsageValue::EnchantingWanted(Player* bot, uint32 itemId)
{
    PlayerbotAI* ai = bot->GetPlayerbotAI();
    AiObjectContext* context = ai->GetAiObjectContext();
    if (!ai->HasSkill(SKILL_ENCHANTING))
        return 0;

    std::map<uint32, uint32> wanted = AI_VALUE(ItemCounts, "enchanting wanted");
    auto found = wanted.find(itemId);
    return found == wanted.end() ? 0 : found->second;
}

bool ItemUsageValue::IsSpareMaterial(Player* bot, Item const* stack, uint32 gone)
{
    // Not for a few coppers' worth.
    const uint32 count = bot->GetItemCount(stack->GetEntry());
    return count >= gone + stack->GetCount() + EnchantingWanted(bot, stack->GetEntry()) && GetItemBaseValue(stack->GetProto()) * stack->GetCount() >= 1000;
}

uint32 ItemUsageValue::DisenchantValue(ItemPrototype const* proto)
{
    auto results = m_disenchantResults.find(proto->DisenchantID);
    if (results == m_disenchantResults.end())
        return 0;

    float value = 0;
    for (DisenchantResult const& result : results->second)
        if (ItemPrototype const* material = sObjectMgr.GetItemPrototype(result.item))
            value += result.chance * result.count * GetItemBaseValue(material);

    return uint32(value);
}

bool ItemUsageValue::ShouldDisenchant(ItemPrototype const* proto, Player* bot)
{
    auto results = m_disenchantResults.find(proto->DisenchantID);
    if (results == m_disenchantResults.end() || proto->SellPrice > DisenchantValue(proto))
        return false;

    for (DisenchantResult const& result : results->second)
        if (result.chance >= 0.15f && bot->GetItemCount(result.item) < EnchantingWanted(bot, result.item))
            return true;

    return false;
}

SpellEntry const* ItemUsageValue::BestPoisonRecipe(Player* bot)
{
    if (bot->getClass() != CLASS_ROGUE || !bot->GetSkillValue(SKILL_POISONS))
        return nullptr;

    // Instant Poison for both weapons: that is what they put on (RoguePoisonsPveStrategy).
    static const uint32 recipes[] = { 11343, 11342, 11341, 8691, 8687, 8681 };
    for (uint32 recipe : recipes)
        if (bot->HasSpell(recipe))
        {
            SpellEntry const* spell = sServerFacade.LookupSpellInfo(recipe);
            ItemPrototype const* made = spell ? sObjectMgr.GetItemPrototype(spell->EffectItemType[0]) : nullptr;
            if (made && made->RequiredLevel <= bot->GetLevel())
                return spell;
        }

    return nullptr;
}

uint32 ItemUsageValue::PoisonToBrew(Player* bot)
{
    if (bot->HasSpell(BLINDING_POWDER_RECIPE) && bot->GetItemCount(BLINDING_POWDER) < 6 && bot->HasItemCount(FADELEAF, 1))
        return BLINDING_POWDER_RECIPE;

    SpellEntry const* recipe = BestPoisonRecipe(bot);
    if (!recipe)
        return 0;

    // Some more while it teaches: the next grade asks for skill.
    if (bot->GetItemCount(recipe->EffectItemType[0]) >= (ShouldCraftSpellValue::SpellGivesSkillUp(recipe->Id, bot) ? 40u : 20u))
        return 0;

    for (uint32 i = 0; i < MAX_SPELL_REAGENTS; ++i)
        if (recipe->Reagent[i] > 0 && !bot->HasItemCount(recipe->Reagent[i], recipe->ReagentCount[i]))
            return 0;

    ItemPosCountVec dest;
    return bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, recipe->EffectItemType[0], 1) == EQUIP_ERR_OK ? recipe->Id : 0;
}

bool ItemUsageValue::WantsPoisonReagent(Player* bot, uint32 itemId, uint32 forPoisons)
{
    SpellEntry const* recipe = BestPoisonRecipe(bot);
    if (!recipe)
        return false;

    for (uint32 i = 0; i < MAX_SPELL_REAGENTS; ++i)
        if (recipe->Reagent[i] == int32(itemId))
            return bot->GetItemCount(itemId) < forPoisons * recipe->ReagentCount[i];

    return false;
}

bool ItemUsageValue::IsAntiVenom(ItemPrototype const* proto)
{
    if (proto->Class == ItemClass::ITEM_CLASS_CONSUMABLE)
    {
        for (int j = 0; j < MAX_ITEM_PROTO_SPELLS; j++)
        {
            const SpellEntry* const spellInfo = sServerFacade.LookupSpellInfo(proto->Spells[j].SpellId);
            if (spellInfo)
            {
                for (int i = 0; i < 3; i++)
                {
                    if (spellInfo->Effect[i] == SPELL_EFFECT_DISPEL && spellInfo->EffectMiscValue[i] == DISPEL_POISON)
                        return true;
                }
            }
        }
    }

    return false;
}

bool ItemUsageValue::IsPetBook(ItemPrototype const* proto)
{
    if (proto->Class != ITEM_CLASS_RECIPE)
        return false;

    SpellEntry const* lesson = sServerFacade.LookupSpellInfo(proto->Spells[0].SpellId);
    return lesson && (lesson->Effect[0] == SPELL_EFFECT_LEARN_PET_SPELL ||
        (lesson->Effect[0] == SPELL_EFFECT_LEARN_SPELL && lesson->EffectImplicitTargetA[0] == TARGET_UNIT_CASTER_PET));
}

// Asked whether the warlock itself knew the spell, the answer was always no: each had bought every grimoire there was for its
// level and kept them all, and a voidwalker had learned an imp's Fire Shield (2026-12-23).
bool ItemUsageValue::PetCanLearnFrom(ItemPrototype const* proto, Player* bot)
{
    Pet* pet = bot->GetPet();
    if (!pet || !pet->IsAlive() || bot->CanUseItem(proto) != EQUIP_ERR_OK)
        return false;

    const uint32 spellId = sServerFacade.LookupSpellInfo(proto->Spells[0].SpellId)->EffectTriggerSpell[0];
    SpellEntry const* spell = sServerFacade.LookupSpellInfo(spellId);
    if (!spell || spell->spellLevel > pet->GetLevel() || !pet->CanTakeMoreActiveSpells(spellId) || !pet->HasTPForSpell(spellId))
        return false;

    for (auto const& [known, state] : pet->m_spells)
        if (state.state != PETSPELL_REMOVED && (known == spellId || sSpellMgr.IsSpellHigherRankOfSpell(known, spellId)))
            return false;

    CreatureFamilyEntry const* family = sCreatureFamilyStore.LookupEntry(pet->GetCreatureInfo()->Family);
    if (!family)
        return false;

    SkillLineAbilityMapBounds bounds = sSpellMgr.GetSkillLineAbilityMapBoundsBySpellId(spellId);
    for (auto itr = bounds.first; itr != bounds.second; ++itr)
        if (itr->second->skillId == family->skillLine[0] || itr->second->skillId == family->skillLine[1])
            return true;

    return false;
}

bool ItemUsageValue::IsIdleOffhand(ItemPrototype const* proto, Player* bot)
{
    // A druid has no better use for that hand.
    return proto->InventoryType == INVTYPE_HOLDABLE && bot->getClass() != CLASS_DRUID &&
        !sRandomItemMgr.ShouldEquipArmorForSpec(bot->getClass(), sRandomItemMgr.GetPlayerSpecId(bot), proto);
}

bool ItemUsageValue::WantsShield(Player* bot)
{
    if (!bot->HasSkill(SKILL_SHIELD) || bot->CanDualWield())
        return false;

    Item const* weapon = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    if (!weapon || weapon->GetProto()->InventoryType == INVTYPE_2HWEAPON)
        return false;

    Item const* other = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
    return !other || IsIdleOffhand(other->GetProto(), bot);
}

bool ItemUsageValue::WantsOffhandWeapon(Player* bot)
{
    if (!bot->CanDualWield() || bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND) ||
        (bot->getClass() == CLASS_WARRIOR && sRandomItemMgr.GetPlayerSpecName(bot) == "prot"))
        return false;

    Item const* weapon = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    return weapon && weapon->GetProto()->InventoryType != INVTYPE_2HWEAPON;
}

bool ItemUsageValue::IsFasterForTank(Player* bot, ItemPrototype const* proto, ItemPrototype const* other)
{
    return proto->Class == ITEM_CLASS_WEAPON && other->Class == ITEM_CLASS_WEAPON && !proto->IsRangedWeapon() && !other->IsRangedWeapon() &&
        proto->Delay < other->Delay && bot->HasSkill(SKILL_SHIELD) && sRandomItemMgr.GetPlayerSpecName(bot) == "prot";
}

bool ItemUsageValue::IsWastedOnRanged(ItemPrototype const* proto, Player* bot)
{
    if (proto->Class != ITEM_CLASS_WEAPON || proto->IsRangedWeapon() || std::none_of(std::begin(proto->Spells), std::end(proto->Spells),
        [](_Spell const& spell) { return spell.SpellId && spell.SpellTrigger == ITEM_SPELLTRIGGER_CHANCE_ON_HIT; }))
        return false;

    const auto isSpec = [&](std::initializer_list<const char*> names)
    {
        const std::string spec = sRandomItemMgr.GetPlayerSpecName(bot);
        return std::any_of(names.begin(), names.end(), [&](const char* name) { return spec == name; });
    };
    switch (bot->getClass())
    {
        case CLASS_HUNTER:
        case CLASS_MAGE:
        case CLASS_PRIEST:
        case CLASS_WARLOCK: return true;
        case CLASS_PALADIN: return isSpec({ "holy" });
        case CLASS_SHAMAN: return isSpec({ "elem", "resto" });
        case CLASS_DRUID: return isSpec({ "balance", "resto" });
        default: return false;
    }
}

bool ItemUsageValue::HealsWithShield(Player* bot)
{
    if (!bot->HasSkill(SKILL_SHIELD))
        return false;

    const std::string spec = sRandomItemMgr.GetPlayerSpecName(bot);
    return (bot->getClass() == CLASS_PALADIN && spec == "holy") || (bot->getClass() == CLASS_SHAMAN && spec == "resto");
}

bool ItemUsageValue::IsShieldOrItsWeapon(Player* bot, ItemPrototype const* proto)
{
    if (bot->CanUseItem(proto) != EQUIP_ERR_OK || IsWastedOnRanged(proto, bot))
        return false;

    return proto->InventoryType == INVTYPE_SHIELD || (proto->Class == ITEM_CLASS_WEAPON && (proto->InventoryType == INVTYPE_WEAPON || proto->InventoryType == INVTYPE_WEAPONMAINHAND) &&
        sRandomItemMgr.ShouldEquipWeaponForSpec(bot->getClass(), sRandomItemMgr.GetPlayerSpecId(bot), proto));
}

bool ItemUsageValue::CanReplaceShield(Player* bot, ItemPrototype const* proto)
{
    return bot->GetLevel() >= 60 && proto->Quality >= ITEM_QUALITY_RARE && (proto->InventoryType == INVTYPE_2HWEAPON || proto->InventoryType == INVTYPE_HOLDABLE);
}

std::vector<Item*> ItemUsageValue::BestHealerArms(Player* bot, std::list<Item*> const& items, Item* held)
{
    Item* weapon = nullptr;
    Item* shield = nullptr;
    Item* offhand = nullptr;
    Item* twoHander = nullptr;
    const auto weightOf = [&](Item* item) { return item ? sRandomItemMgr.ItemStatWeight(bot, item) : 0; };
    const auto isBetterKind = [](Item* item) { return item && !IsPlain(item->GetProto()); };
    const auto take = [&](Item*& best, Item* item)
    {
        if (!best || isBetterKind(item) > isBetterKind(best) || (isBetterKind(item) == isBetterKind(best) && weightOf(item) > weightOf(best)))
            best = item;
    };
    for (Item* item : items)
    {
        ItemPrototype const* proto = item->GetProto();
        if (item->IsBroken() || bot->CanUseItem(proto) != EQUIP_ERR_OK)
            continue;

        if (proto->InventoryType == INVTYPE_SHIELD)
            take(shield, item);
        else if (proto->InventoryType == INVTYPE_HOLDABLE)
            take(offhand, item);
        else if (proto->InventoryType == INVTYPE_2HWEAPON && proto->SubClass != ITEM_SUBCLASS_WEAPON_FISHING_POLE)
            take(twoHander, item);
        else if (IsShieldOrItsWeapon(bot, proto))
            take(weapon, item);
    }

    Item* other = shield;
    if (offhand && (!shield || (isBetterKind(offhand) && !isBetterKind(shield)) || (CanReplaceShield(bot, offhand->GetProto()) && weightOf(offhand) > weightOf(shield))))
        other = offhand;

    bool both = !weapon;
    if (twoHander && weapon)
    {
        if (CanReplaceShield(bot, twoHander->GetProto()))
            both = weightOf(twoHander) > weightOf(weapon) + weightOf(other);
        else
            both = isBetterKind(twoHander) && !isBetterKind(weapon);

        if (held && !held->IsBroken() && isBetterKind(twoHander) && !(isBetterKind(weapon) && isBetterKind(other) && (other == shield || CanReplaceShield(bot, other->GetProto()))))
            both = true;
    }

    std::vector<Item*> arms;
    for (Item* item : both ? std::vector<Item*>{ twoHander } : std::vector<Item*>{ weapon, other })
        if (item)
            arms.push_back(item);
    if (both && !twoHander && other)
        arms.push_back(other);
    return arms;
}

bool ItemUsageValue::KeepsPlaceFromPlain(Player* bot, Item* worn, uint32 plainScore)
{
    if (!worn || IsPlain(worn->GetProto()))
        return false;

    return !worn->IsBroken() || uint64(plainScore) * 11 >= uint64(sRandomItemMgr.ItemStatWeight(bot, worn)) * 10;
}

bool ItemUsageValue::MayBuyFromVendor(Player* bot, ItemPrototype const* proto)
{
    if (proto->Class != ITEM_CLASS_WEAPON || proto->Quality > ITEM_QUALITY_NORMAL)
        return true;

    const auto isEmpty = [&](uint8 slot) { return !bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot); };
    switch (proto->InventoryType)
    {
        case INVTYPE_2HWEAPON:
        case INVTYPE_WEAPONMAINHAND: return isEmpty(EQUIPMENT_SLOT_MAINHAND);
        case INVTYPE_WEAPON: return isEmpty(EQUIPMENT_SLOT_MAINHAND) || WantsOffhandWeapon(bot);
        case INVTYPE_WEAPONOFFHAND: return WantsOffhandWeapon(bot);
        default: return isEmpty(EQUIPMENT_SLOT_RANGED);
    }
}

bool ItemUsageValue::WantsTwoWeapons(Player* bot)
{
    return bot->getClass() == CLASS_WARRIOR && bot->CanDualWield() && sRandomItemMgr.GetPlayerSpecName(bot) == "fury";
}

namespace
{
    struct Arm
    {
        ItemPrototype const* proto;
        uint32 score;
        Item* item;
    };

    bool IsBroken(Item const* item)
    {
        return item->GetUInt32Value(ITEM_FIELD_MAXDURABILITY) && !item->GetUInt32Value(ITEM_FIELD_DURABILITY);
    }

    bool IsArm(Player* bot, ItemPrototype const* proto)
    {
        if (proto->Class != ITEM_CLASS_WEAPON || proto->SubClass == ITEM_SUBCLASS_WEAPON_FISHING_POLE || bot->CanUseItem(proto) != EQUIP_ERR_OK)
            return false;

        switch (proto->InventoryType)
        {
            case INVTYPE_2HWEAPON: return true;
            case INVTYPE_WEAPON:
            case INVTYPE_WEAPONMAINHAND:
            case INVTYPE_WEAPONOFFHAND: return sRandomItemMgr.ShouldEquipWeaponForSpec(bot->getClass(), sRandomItemMgr.GetPlayerSpecId(bot), proto);
            default: return false;
        }
    }

    // A broken one is better than none, but no more than that.
    Arm ToArm(Player* bot, Item* item)
    {
        return { item->GetProto(), IsBroken(item) ? 1 : sRandomItemMgr.ItemStatWeight(bot, item), item };
    }

    // The best score of a two-hander, of one weapon or of two together, and which they are. With "with" only what that one is part of.
    // A set with a poor or common one in it has to have as many better ones as were worn.
    uint32 BestSet(std::vector<Arm> const& arms, uint32 worn, std::vector<size_t>* chosen = nullptr, int32 with = -1)
    {
        uint32 best = 0;
        const auto look = [&](uint32 score, std::vector<size_t> const& set)
        {
            if (score <= best || (with >= 0 && std::find(set.begin(), set.end(), size_t(with)) == set.end()))
                return;

            const size_t plain = std::count_if(set.begin(), set.end(), [&](size_t i) { return ItemUsageValue::IsPlain(arms[i].proto); });
            if (plain && set.size() - plain < worn)
                return;

            best = score;
            if (chosen)
                *chosen = set;
        };

        for (size_t i = 0; i < arms.size(); ++i)
        {
            if (arms[i].proto->InventoryType == INVTYPE_WEAPONOFFHAND)
                continue;

            look(arms[i].score, { i });
            if (arms[i].proto->InventoryType == INVTYPE_2HWEAPON)
                continue;

            for (size_t j = 0; j < arms.size(); ++j)
                if (i != j && (arms[j].proto->InventoryType == INVTYPE_WEAPON || arms[j].proto->InventoryType == INVTYPE_WEAPONOFFHAND))
                    look((arms[i].score + arms[j].score) * 3 / 2, { i, j }); // Two before a two-hander, unless they are much worse
        }

        return best;
    }

    // What a weapon is to a bot that weighs two together against a two-hander.
    ItemUsage UsageAsArm(Player* bot, ItemQualifier& qualifier)
    {
        std::vector<Arm> wielded, arms;
        for (uint8 slot : { EQUIPMENT_SLOT_MAINHAND, EQUIPMENT_SLOT_OFFHAND })
            if (Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
                if (IsArm(bot, item->GetProto()))
                    wielded.push_back(ToArm(bot, item));

        Item* own = nullptr;
        arms = wielded;
        for (Item* item : bot->GetPlayerbotAI()->InventoryParseItems("all", IterateItemsMask::ITERATE_ITEMS_IN_BAGS))
        {
            if (!own && item->GetEntry() == qualifier.GetId() && item->GetItemRandomPropertyId() == qualifier.GetRandomPropertyId())
                own = item;
            else if (IsArm(bot, item->GetProto()))
                arms.push_back(ToArm(bot, item));
        }

        const uint32 score = own ? sRandomItemMgr.ItemStatWeight(bot, own) : sRandomItemMgr.ItemStatWeight(bot, qualifier);
        if (!score)
            return ItemUsage::ITEM_USAGE_NONE;

        // The hands are empty for EquipUpgradesAction, which makes the choice.
        const uint32 worn = std::count_if(wielded.begin(), wielded.end(), [&](Arm const& arm) { return ItemUsageValue::KeepsPlaceFromPlain(bot, arm.item, score); });
        const uint32 now = BestSet(wielded, worn);
        if (own && !now)
            return ItemUsage::ITEM_USAGE_EQUIP;

        const uint32 without = BestSet(arms, worn);
        bool better = true; // than any other weapon for one hand
        for (Arm const& arm : arms)
            if (arm.proto->InventoryType != INVTYPE_2HWEAPON && arm.score >= score)
                better = false;

        arms.push_back({ qualifier.GetProto(), score, own });
        const uint32 with = BestSet(arms, worn, nullptr, int32(arms.size()) - 1);
        if (!with)
            return ItemUsage::ITEM_USAGE_NONE;

        if (own && IsBroken(own))
            return with > without ? ItemUsage::ITEM_USAGE_BROKEN_EQUIP : ItemUsage::ITEM_USAGE_NONE;

        // As with the rest of the gear a small gain is not worth the change.
        if (own ? with >= without && with * 10 > now * 11 : with * 10 > without * 11)
            return ItemUsage::ITEM_USAGE_EQUIP;

        // The first of two that would beat the two-hander waits in the bags for the second. One it doesn't have is worth getting for
        // that: Qumollo and Hojitoh never bought a first one, and so went on with two-handers (2026-12-28).
        if (better && qualifier.GetProto()->InventoryType != INVTYPE_2HWEAPON && score * 30 > without * 11)
            return own ? ItemUsage::ITEM_USAGE_KEEP : ItemUsage::ITEM_USAGE_EQUIP;

        return ItemUsage::ITEM_USAGE_NONE;
    }
}

std::vector<Item*> ItemUsageValue::BestArms(Player* bot, std::list<Item*> const& items, uint32 worn)
{
    std::vector<Arm> arms;
    for (Item* item : items)
        if (IsArm(bot, item->GetProto()))
            arms.push_back(ToArm(bot, item));

    std::vector<size_t> chosen;
    BestSet(arms, worn, &chosen);

    std::vector<Item*> best;
    for (size_t i : chosen)
        best.push_back(arms[i].item);
    return best;
}

uint32 ItemUsageValue::WeaponLessonWanted(Player* bot, ItemQualifier* only)
{
    struct Lesson { uint32 skill, spell; };
    static const std::map<uint32, Lesson> lessons = // by the kind of weapon
    {
        { ITEM_SUBCLASS_WEAPON_AXE, { SKILL_AXES, 15984 } }, { ITEM_SUBCLASS_WEAPON_AXE2, { SKILL_2H_AXES, 15985 } },
        { ITEM_SUBCLASS_WEAPON_MACE, { SKILL_MACES, 15986 } }, { ITEM_SUBCLASS_WEAPON_MACE2, { SKILL_2H_MACES, 15987 } },
        { ITEM_SUBCLASS_WEAPON_SWORD, { SKILL_SWORDS, 1847 } }, { ITEM_SUBCLASS_WEAPON_SWORD2, { SKILL_2H_SWORDS, 15983 } },
        { ITEM_SUBCLASS_WEAPON_DAGGER, { SKILL_DAGGERS, 15988 } }, { ITEM_SUBCLASS_WEAPON_STAFF, { SKILL_STAVES, 15989 } },
        { ITEM_SUBCLASS_WEAPON_POLEARM, { SKILL_POLEARMS, 15991 } }, { ITEM_SUBCLASS_WEAPON_FIST, { SKILL_FIST_WEAPONS, 15992 } },
        { ITEM_SUBCLASS_WEAPON_BOW, { SKILL_BOWS, 15994 } }, { ITEM_SUBCLASS_WEAPON_CROSSBOW, { SKILL_CROSSBOWS, 15995 } },
        { ITEM_SUBCLASS_WEAPON_GUN, { SKILL_GUNS, 15996 } }
    };

    const uint32 spec = sRandomItemMgr.GetPlayerSpecId(bot);
    const auto worn = [bot](uint8 slot) -> uint32
    {
        Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
        return item ? sRandomItemMgr.ItemStatWeight(bot, item) : 0;
    };

    uint32 best = 0, wanted = 0;
    const auto look = [&](Item* item)
    {
        ItemPrototype const* proto = item ? item->GetProto() : nullptr;
        if (!proto || proto->Class != ITEM_CLASS_WEAPON || proto->InventoryType == INVTYPE_WEAPONOFFHAND)
            return;
        if (only && (item->GetEntry() != only->GetId() || item->GetItemRandomPropertyId() != only->GetRandomPropertyId()))
            return;

        auto lesson = lessons.find(proto->SubClass);
        if (lesson == lessons.end() || bot->HasSkill(lesson->second.skill) || bot->CanUseItem(proto) != EQUIP_ERR_OK ||
            !sRandomItemMgr.ShouldEquipWeaponForSpec(bot->getClass(), spec, proto))
            return;

        bool canLearn = false;
        SkillRaceClassInfoMapBounds bounds = sSpellMgr.GetSkillRaceClassInfoMapBounds(lesson->second.skill);
        for (auto itr = bounds.first; itr != bounds.second; ++itr)
            if ((itr->second->raceMask & bot->getRaceMask()) && (itr->second->classMask & bot->getClassMask()))
                canLearn = true;
        if (!canLearn)
            return;

        const uint32 score = sRandomItemMgr.ItemStatWeight(bot, item);
        const bool ranged = proto->InventoryType == INVTYPE_RANGED || proto->InventoryType == INVTYPE_RANGEDRIGHT;
        const uint32 now = ranged ? worn(EQUIPMENT_SLOT_RANGED) :
            worn(EQUIPMENT_SLOT_MAINHAND) + (proto->InventoryType == INVTYPE_2HWEAPON ? worn(EQUIPMENT_SLOT_OFFHAND) : 0);
        if (score > best && score * 10 >= now * 11)
        {
            best = score;
            wanted = lesson->second.spell;
        }
    };

    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
        look(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));
    for (uint8 bag = INVENTORY_SLOT_BAG_START; bag < INVENTORY_SLOT_BAG_END; ++bag)
        if (Bag* held = dynamic_cast<Bag*>(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, bag)))
            for (uint32 slot = 0; slot < held->GetBagSize(); ++slot)
                look(held->GetItemByPos(slot));

    return wanted;
}

uint32 ItemUsageValue::GetRecipeSpell(ItemPrototype const* proto)
{
#ifndef MANGOSBOT_ZERO
    if (proto->Spells[0].SpellId == SPELL_ID_GENERIC_LEARN && proto->Spells[1].SpellTrigger == ITEM_SPELLTRIGGER_LEARN_SPELL_ID)
        return proto->Spells[1].SpellId;
#endif

    if (proto->Spells[2].SpellId)
        return proto->Spells[2].SpellId;

    for (uint8 i = 0; i < 4; i++)
    {
        if (proto->Spells[i].SpellId)
        {
            const SpellEntry* pSpellInfo = sServerFacade.LookupSpellInfo(proto->Spells[i].SpellId);

            if (!pSpellInfo)
                return 0;

            for (int j = 0; j < 3; ++j)
            {
                if (pSpellInfo->Effect[j] == SPELL_EFFECT_LEARN_SPELL)
                {
                    if (pSpellInfo->EffectTriggerSpell[j])
                        return pSpellInfo->EffectTriggerSpell[j];
                }
            }
        }
    }
    return 0;
}

void ItemUsageValue::PopulateProfessionReagentIds()
{
    m_allReagentItemIdsForCraftingSkillsVector.clear();

    for (uint32 i = 0; i < sSkillLineStore.GetNumRows(); ++i)
    {
        SkillLineEntry const* skillInfo = sSkillLineStore.LookupEntry(i);
        if (!skillInfo)
            continue;

        if (skillInfo->categoryId == SKILL_CATEGORY_PROFESSION || skillInfo->categoryId == SKILL_CATEGORY_SECONDARY)
        {
            for (uint32 j = 0; j < sSkillLineAbilityStore.GetNumRows(); ++j)
            {
                SkillLineAbilityEntry const* skillLine = sSkillLineAbilityStore.LookupEntry(j);
                if (!skillLine)
                    continue;

                // wrong skill
                if (skillLine->skillId != skillInfo->id)
                    continue;

                SpellEntry const* spellInfo = sSpellTemplate.LookupEntry<SpellEntry>(skillLine->spellId);
                if (spellInfo)
                {
                    bool isReagentFor = false;

                    for (uint8 i = 0; i < MAX_SPELL_REAGENTS; i++)
                    {
                        if (!spellInfo->ReagentCount[i] || !spellInfo->Reagent[i])
                            continue;

                        m_reagentItemIdsForCraftingSkills[skillLine->skillId].insert(spellInfo->Reagent[i]);
                        m_allReagentItemIdsForCraftingSkills.insert(spellInfo->Reagent[i]);
                        m_allReagentItemIdsForCraftingSkillsVector.push_back(spellInfo->Reagent[i]);
                    }
                }
            }
        }
    }
}

void ItemUsageValue::PopulateReagentItemIdsForCraftableItemIds()
{
    m_craftingReagentItemIdsForCraftableItem.clear();
    for (uint32 j = 0; j < sSkillLineAbilityStore.GetNumRows(); ++j)
    {
        SkillLineAbilityEntry const* skillLine = sSkillLineAbilityStore.LookupEntry(j);
        if (!skillLine)
            continue;

        SpellEntry const* spellInfo = sSpellTemplate.LookupEntry<SpellEntry>(skillLine->spellId);
        if (spellInfo)
        {
            for (int i = 0; i < 3; ++i)
            {
                if (spellInfo->Effect[i] == SPELL_EFFECT_CREATE_ITEM)
                {
                    uint32 craftedItemId = spellInfo->EffectItemType[i];

                    if (craftedItemId)
                    {
                        for (uint32 x = 0; x < MAX_SPELL_REAGENTS; ++x)
                        {
                            if (spellInfo->Reagent[x] <= 0)
                            {
                                continue;
                            }

                            uint32 reagentItemId = spellInfo->Reagent[x];
                            uint32 reagentsRequiredCount = spellInfo->ReagentCount[x];
                            if (reagentItemId && ObjectMgr::GetItemPrototype(reagentItemId))
                            {
                                m_craftingReagentItemIdsForCraftableItem[craftedItemId].push_back({ reagentItemId , reagentsRequiredCount });
                            }
                        }
                    }
                }
            }
        }
    }
}

void ItemUsageValue::PopulateSoldByVendorItemIds()
{
    if (auto result = WorldDatabase.PQuery("%s", "SELECT distinct item FROM npc_vendor"))
    {
        BarGoLink bar(result->GetRowCount());
        do
        {
            bar.step();
            Field* fields = result->Fetch();
            uint32 entry = fields[0].GetUInt32();
            if (!entry)
                continue;

            if (!ObjectMgr::GetItemPrototype(entry))
                continue;

            m_allItemIdsSoldByAnyVendors.insert(fields[0].GetUInt32());
        } while (result->NextRow());
    }

    if (auto result = WorldDatabase.PQuery("%s", "SELECT distinct item FROM npc_vendor WHERE maxcount > 0"))
    {
        BarGoLink bar(result->GetRowCount());
        do
        {
            bar.step();
            Field* fields = result->Fetch();
            uint32 entry = fields[0].GetUInt32();
            if (!entry)
                continue;

            if (!ObjectMgr::GetItemPrototype(entry))
                continue;

            m_itemIdsSoldByAnyVendorsWithLimitedMaxCount.insert(fields[0].GetUInt32());
        } while (result->NextRow());
    }
}

void ItemUsageValue::PopulateDisenchantResults()
{
    m_disenchantResults.clear();
    m_enchantingMaterials.clear();

    std::unordered_map<uint32, float> named, unnamed;
    if (auto result = WorldDatabase.PQuery("%s", "SELECT entry, item, ChanceOrQuestChance, mincountOrRef, maxcount FROM disenchant_loot_template WHERE mincountOrRef > 0"))
    {
        do
        {
            Field* fields = result->Fetch();
            const uint32 entry = fields[0].GetUInt32(), item = fields[1].GetUInt32();
            const float chance = fields[2].GetFloat() / 100.0f;
            if (!ObjectMgr::GetItemPrototype(item))
                continue;

            m_disenchantResults[entry].push_back({ item, chance, (fields[3].GetInt32() + fields[4].GetUInt32()) / 2.0f });
            m_enchantingMaterials.insert(item);
            named[entry] += chance;
            unnamed[entry] += chance > 0 ? 0 : 1;
        } while (result->NextRow());
    }

    // Those without a chance of their own share what the others leave.
    for (auto& [entry, results] : m_disenchantResults)
        for (DisenchantResult& result : results)
            if (result.chance <= 0)
                result.chance = std::max(0.0f, 1.0f - named[entry]) / unnamed[entry];
}

std::vector<uint32> ItemUsageValue::GetAllReagentItemIdsForCraftingSkillsVector()
{
    return m_allReagentItemIdsForCraftingSkillsVector;
}

std::vector<std::pair<uint32, uint32>> ItemUsageValue::GetAllReagentItemIdsForCraftingItem(ItemPrototype const* proto)
{
    auto items = m_craftingReagentItemIdsForCraftableItem.find(proto->ItemId);

    if (items == m_craftingReagentItemIdsForCraftableItem.end())
        return {};

    return items->second;
}

bool ItemUsageValue::IsItemSoldByAnyVendor(ItemPrototype const* proto)
{
    return m_allItemIdsSoldByAnyVendors.count(proto->ItemId) > 0;
}

bool ItemUsageValue::MustEquipForQuest(ItemPrototype const* proto, Player* bot)
{
    PlayerbotAI* ai = bot->GetPlayerbotAI();
    AiObjectContext* context = ai->GetAiObjectContext();

    switch (proto->ItemId)
    {
    case 39371:
        return AI_VALUE2(bool, "need quest objective", 12720);
    }

    return false;
}

bool ItemUsageValue::IsItemSoldByAnyVendorButHasLimitedMaxCount(ItemPrototype const* proto)
{
    return m_itemIdsSoldByAnyVendorsWithLimitedMaxCount.count(proto->ItemId) > 0;
}

bool ItemUsageValue::IsItemUsedBySkill(ItemPrototype const* proto, SkillType skillType)
{
    return m_reagentItemIdsForCraftingSkills[skillType].count(proto->ItemId) > 0;
}

bool ItemUsageValue::IsItemUsedToCraftAnything(ItemPrototype const* proto)
{
    return m_allReagentItemIdsForCraftingSkills.count(proto->ItemId) > 0;
}

uint32 ItemUsageValue::GetAHMedianBuyoutPricePerItem(ItemPrototype const* proto)
{
    if (sPlayerbotAIConfig.shouldQueryAHListingsOutsideOfAH)
    {
        std::vector<float> prices;

        for (auto& auction : sRandomPlayerbotMgr.GetAhPrices(proto->ItemId))
        {
            prices.push_back((float)auction.buyout / (float)auction.itemCount);
        }

        if (prices.empty())
            return 0;

        size_t n = prices.size() / 2;
        std::nth_element(prices.begin(), prices.begin() + n, prices.end());
        return prices[n];
    }

    return 0;
}

uint32 ItemUsageValue::GetAHListingLowestBuyoutPricePerItem(ItemPrototype const* proto)
{
    if (sPlayerbotAIConfig.shouldQueryAHListingsOutsideOfAH)
    {
        float minPrice = 0;
        uint32 minBuyout = 0;

        for (auto& auction : sRandomPlayerbotMgr.GetAhPrices(proto->ItemId))
        {            
            if (!minBuyout || minBuyout > auction.buyout)
            {
                minBuyout = auction.buyout;
                minPrice = (float)auction.buyout / (float)auction.itemCount;
            }
        }
       
        return minBuyout;
        /*
        auto query = CharacterDatabase.PQuery(
            "SELECT buyoutprice / item_count"
            " FROM auction"
            " WHERE item_template = '%u'"
            " ORDER BY buyoutprice ASC"
            " LIMIT 1",
            proto->ItemId
        );
        if (query)
        {
            do
            {
                Field* fields = query->Fetch();

                uint32 lowestBuyoutPrice = (fields[0].GetUInt32());

                return lowestBuyoutPrice;
            } while (query->NextRow());
        }
        */
    }

    return 0;
}

bool ItemUsageValue::AreCurrentAHListingsTooCheap(ItemPrototype const* proto)
{
    uint32 lowestAhItemListingBuyoutPrice = GetAHListingLowestBuyoutPricePerItem(proto);
    uint32 lowestAcceptapleAhBuyoutPrice = GetBotAHSellMinPrice(proto);

    //check if AH listings are already at the bottom price (with a 1% margin for possible calculation errors and is generally better)
    if (lowestAhItemListingBuyoutPrice > 0 && lowestAhItemListingBuyoutPrice <= lowestAcceptapleAhBuyoutPrice + (lowestAcceptapleAhBuyoutPrice * 0.01f))
    {
        return true;
    }

    return false;
}

bool ItemUsageValue::IsMoreProfitableToSellToAHThanToVendor(ItemPrototype const* proto, Player* bot)
{
    if (proto->Bonding == ItemBondingType::BIND_WHEN_PICKED_UP)
    {
        return false;
    }

    if (AreCurrentAHListingsTooCheap(proto))
    {
        return false;
    }

    for (auto itemId : sPlayerbotAIConfig.ahOverVendorItemIds)
    {
        if (itemId == proto->ItemId)
        {
            return true;
        }
    }

    for (auto itemId : sPlayerbotAIConfig.vendorOverAHItemIds)
    {
        if (itemId == proto->ItemId)
        {
            return false;
        }
    }

    //exceptions
    //cool consumeables?
    if (proto->ItemId == 2662) //noggerfogger
        return true;

    if (proto->Class == ItemClass::ITEM_CLASS_QUEST)
    {
        return true;
    }

    if (IsItemUsedToCraftAnything(proto) && !IsItemSoldByAnyVendor(proto))
    {
        return true;
    }

    if (IsItemSoldByAnyVendorButHasLimitedMaxCount(proto) && !(proto->Class == ItemClass::ITEM_CLASS_CONSUMABLE && proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_SCROLL))
    {
        return true;
    }

    switch (proto->Quality)
    {
    case ItemQualities::ITEM_QUALITY_POOR:
    {
        //gray items usually are only worth as much as their vendor sell price
        return false;
    }
    case ItemQualities::ITEM_QUALITY_NORMAL:
    {
        if (proto->Class == ItemClass::ITEM_CLASS_WEAPON)
        {
            //white weapons is trash
            return false;
        }

        if (proto->Class == ItemClass::ITEM_CLASS_ARMOR)
        {
            //shirts are nice to AH (or other cosmetics something?), also avoid something super cheap like starter boots
            if (proto->SubClass == ItemSubclassArmor::ITEM_SUBCLASS_ARMOR_MISC && GetItemBaseValue(proto) > 10)
            {
                return true;
            }

            //white armor is trash
            return false;
        }

        if (proto->Class == ItemClass::ITEM_CLASS_PROJECTILE)
        {
            //white projectile class is trash
            return false;
        }

        if (proto->Class == ItemClass::ITEM_CLASS_REAGENT)
        {
            //most reagents are sold by vendors
            return !IsItemSoldByAnyVendor(proto);
        }

        if (proto->Class == ItemClass::ITEM_CLASS_CONSUMABLE)
        {
            if (proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_SCROLL)
            {
                //scrolls are trash
                return false;
            }

            //food & drinks
            if ((proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_CONSUMABLE || proto->SubClass == ItemSubclassConsumable::ITEM_SUBCLASS_FOOD))
            {

                return !IsItemSoldByAnyVendor(proto);
            }
        }

        return true;
    }
    //UNCOMMON+ are usually all worth at least the "buy from vendor" price
    case ItemQualities::ITEM_QUALITY_UNCOMMON:
    case ItemQualities::ITEM_QUALITY_RARE:
    case ItemQualities::ITEM_QUALITY_EPIC:
    case ItemQualities::ITEM_QUALITY_LEGENDARY:
    case ItemQualities::ITEM_QUALITY_ARTIFACT:
    {
        return true;
    }
    default:
        break;
    }

    return false;
}

double ItemUsageValue::GetRarityPriceMultiplier(ItemPrototype const* proto)
{
    float x = sRandomItemMgr.GetItemRarity(proto->ItemId);
    if (x < 0.001) return 1.0f;
    return 0.75 + exp((140 - x) / 50) / 6;
}

double ItemUsageValue::GetLevelPriceMultiplier(ItemPrototype const* proto)
{
    float x = 0.1f + proto->ItemLevel;
    return 0.5 + exp(x / 60) / 2;
}

uint32 ItemUsageValue::GetItemBaseValue(ItemPrototype const* proto, uint8 maxReagentLevel)
{
    if (proto->Quality == ItemQualities::ITEM_QUALITY_POOR)
    {
        return proto->SellPrice;
    }

    if (IsItemSoldByAnyVendor(proto))
    {
        //if item is sold by a vendor - price can never be lower than BuyPrice
        return proto->BuyPrice;
    }

    // No shop gives anything for these, and bots asked one copper. Usually a shop buys such goods for a quarter of what it would ask.
    if (IsEnchantingMaterial(proto->ItemId))
    {
        return proto->BuyPrice / 4;
    }

    //calculate total value of reagents if the item is craftable
    if (maxReagentLevel > 0 && GetAllReagentItemIdsForCraftingItem(proto).size() > 0)
    {
        maxReagentLevel--;
        uint32 totalReagentsValue = 0;

        for (auto idCountPair : GetAllReagentItemIdsForCraftingItem(proto))
        {
            ItemPrototype const* reagentProto = ObjectMgr::GetItemPrototype(idCountPair.first);
            totalReagentsValue += GetItemBaseValue(reagentProto, maxReagentLevel) * idCountPair.second;
        }

        if (totalReagentsValue > 0)
        {
            return totalReagentsValue;
        }
    }

    //some items, which are not sold by vendors, have very low or very high vendor buy price, can't rely on it, need to adjust SellPrice
    return static_cast<uint32>(proto->SellPrice * GetRarityPriceMultiplier(proto) * GetLevelPriceMultiplier(proto) * 1.5f);
}

uint32 ItemUsageValue::GetBotBuyPrice(ItemPrototype const* proto, Player* bot)
{
    return static_cast<uint32>(GetItemBaseValue(proto) * sRandomPlayerbotMgr.GetBuyMultiplier(bot));
}

uint32 ItemUsageValue::GetBotSellPrice(ItemPrototype const* proto, Player* bot)
{
    //should never sell for less than sell to vendor price
    return std::max(
        static_cast<uint32>((GetItemBaseValue(proto) + 1) * sRandomPlayerbotMgr.GetSellMultiplier(bot)),
        static_cast<uint32>(proto->SellPrice * 1.1f)
    );
}

uint32 ItemUsageValue::GetBotAHSellMinPrice(ItemPrototype const* proto)
{
    return static_cast<uint32>(GetItemBaseValue(proto) * 2.00f);
}

uint32 ItemUsageValue::GetBotAHSellMaxPrice(ItemPrototype const* proto)
{
    return static_cast<uint32>(GetItemBaseValue(proto) * 2.5f);
}

uint32 ItemUsageValue::GetCraftingFee(ItemPrototype const* proto)
{
    uint32 fixedMinCraftingFee = 100;
    uint32 level = std::max(proto->ItemLevel, proto->RequiredLevel);
    return fixedMinCraftingFee * level * level / 40;
}

uint32 ItemUsageValue::DesiredPricePerItem(Player* bot, const ItemPrototype* proto, uint32 count, uint32 priceModifier)
{
    AuctionEntry lowestPrice;

    lowestPrice.Id = 0;

    std::vector<AuctionEntry> auctions;

    for (auto& auction : sRandomPlayerbotMgr.GetAhPrices(proto->ItemId))
    {
        float pricePerItem = float(auction.buyout) / float(auction.itemCount);

        if (auction.itemCount != count)
            continue;

        if (lowestPrice.Id == 0 || pricePerItem < float(lowestPrice.buyout) / float(lowestPrice.itemCount))
            lowestPrice = auction;
    }

    uint32 lowestBuyoutItemPricePerItem = float(lowestPrice.buyout) / float(lowestPrice.itemCount);

    uint32 maxAhPrice = GetBotAHSellMaxPrice(proto);
    uint32 minAhPrice = GetBotAHSellMinPrice(proto);

    if (!maxAhPrice)
    {
        minAhPrice = lowestBuyoutItemPricePerItem;
        maxAhPrice = GetAHMedianBuyoutPricePerItem(proto) * 1.5f;
        if (!maxAhPrice)
            maxAhPrice = minAhPrice * 1.5f;
    }

    uint32 desiredPricePerItem = minAhPrice + static_cast<uint32>((maxAhPrice - minAhPrice) * priceModifier / 100);

    if (lowestBuyoutItemPricePerItem > 0 && lowestPrice.owner != bot->GetDbGuid())
    {
        uint32 undercutByMoney = std::max(static_cast<uint32>(1), static_cast<uint32>(lowestBuyoutItemPricePerItem * frand(0.0f, 0.1f)));

        if (undercutByMoney < lowestBuyoutItemPricePerItem)
        {
            desiredPricePerItem = lowestBuyoutItemPricePerItem - undercutByMoney;
        }
        else
        {
            desiredPricePerItem = lowestBuyoutItemPricePerItem - 1;
        }
    }

    desiredPricePerItem = std::max(minAhPrice, desiredPricePerItem);

    return desiredPricePerItem;
}

bool ItemUsageValue::IsItemUsefulForFutureEquip(ItemPrototype const* proto)
{
    if (proto->InventoryType == INVTYPE_NON_EQUIP)
        return false;

    if (proto->Quality < ITEM_QUALITY_UNCOMMON)
        return false;

    if (proto->Bonding == BIND_WHEN_PICKED_UP)
        return false;

    if (proto->RequiredLevel <= bot->GetLevel())
        return false;

    if (proto->RequiredLevel > bot->GetLevel() + 10)
        return false;

    if (bot->CanUseItem(proto) == EQUIP_ERR_OK)
        return false; // can already use, should be handled by equip logic

    // Check class restriction
    if (proto->AllowableClass && !(proto->AllowableClass & bot->getClassMask()))
        return false;

    // Check race restriction
    if (proto->AllowableRace && !(proto->AllowableRace & bot->getRaceMask()))
        return false;

    return true;
}

bool ItemUsageValue::IsItemUsefulForFutureCraft(ItemPrototype const* proto)
{
    if (proto->Class != ITEM_CLASS_TRADE_GOODS && proto->Class != ITEM_CLASS_MISC && proto->Class != ITEM_CLASS_REAGENT)
        return false;

    if (proto->Quality < ITEM_QUALITY_NORMAL)
        return false;

    if (IsItemNeededForUsefullCraft(proto, false))
        return false; // already needed now, handled by SKILL usage

    // Check if this is a crafting reagent for any recipe the bot's professions use
    if (!m_allReagentItemIdsForCraftingSkills.count(proto->ItemId))
        return false;

    // Check bot has a profession that uses this reagent
    for (auto& [skillId, reagentSet] : m_reagentItemIdsForCraftingSkills)
    {
        if (!reagentSet.count(proto->ItemId))
            continue;

        if (bot->HasSkill(skillId))
            return true;
    }

    return false;
}
