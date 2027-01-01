#pragma once
#include "playerbot/strategy/Value.h"
#include "playerbot/strategy/NamedObjectContext.h"

namespace ai
{
    class ItemQualifier
    {
    public:
        ItemQualifier() { itemId = 0; enchantId = 0; randomPropertyId = 0; gem1 = 0; gem2 = 0; gem3 = 0; gem4 = 0; proto = nullptr; };
        ItemQualifier(uint32 itemId, int32 randomPropertyId = 0, uint32 enchantId = 0, uint32 gem1 = 0, uint32 gem2 = 0, uint32 gem3 = 0, uint32 gem4 = 0) : itemId(itemId), randomPropertyId(randomPropertyId), enchantId(enchantId), gem1(gem1), gem2(gem2), gem3(gem3), gem4(gem4) { proto = nullptr; };
        ItemQualifier(Item* item) { itemId = item->GetProto()->ItemId; enchantId = item->GetEnchantmentId(PERM_ENCHANTMENT_SLOT); randomPropertyId = item->GetItemRandomPropertyId(); gem1 = GemId(item, 0); gem2 = GemId(item, 1); gem3 = GemId(item, 2); gem4 = GemId(item, 3); proto = item->GetProto(); };
        ItemQualifier(LootItem* item) { itemId = item->itemId; enchantId = 0; randomPropertyId = item->randomPropertyId; gem1 = 0; gem2 = 0; gem3 = 0; gem4 = 0; proto = nullptr; };
        ItemQualifier(AuctionEntry* auction) { itemId = auction->itemTemplate; enchantId = 0; randomPropertyId = auction->itemRandomPropertyId; gem1 = 0; gem2 = 0; gem3 = 0; gem4 = 0; proto = nullptr; };
        ItemQualifier(std::string qualifier, bool linkQualifier = true);

        uint32 GetId() { return itemId; }
        uint32 GetEnchantId() { return enchantId; }
        int32 GetRandomPropertyId() { return randomPropertyId; }
        uint32 GetGem1() { return gem1; }
        uint32 GetGem2() { return gem2; }
        uint32 GetGem3() { return gem3; }
        uint32 GetGem4() { return gem4; }

        operator bool() const { return itemId != 0; }

        bool operator==(const ItemQualifier& qualifier) const { return itemId == qualifier.itemId && enchantId == qualifier.enchantId && randomPropertyId == qualifier.randomPropertyId && gem1 == qualifier.gem1 && gem2 == qualifier.gem2 && gem3 == qualifier.gem3 && gem4 == qualifier.gem4; }

#ifdef MANGOSBOT_ZERO
        std::string GetLinkQualifier() { return std::to_string(itemId) + ":" + std::to_string(enchantId) + ":" + std::to_string(randomPropertyId) + ":0"; }
#else
        std::string GetLinkQualifier() { return std::to_string(itemId) + ":" + std::to_string(enchantId) + ":" + std::to_string(gem1) + ":" + std::to_string(gem2) + ":" + std::to_string(gem3) + ":" + std::to_string(gem4) + ":" + std::to_string(randomPropertyId) + ":0"; }
#endif
        std::string GetQualifier() { return std::to_string(itemId) + ((enchantId || gem1 || gem2 || gem3 || gem4 || randomPropertyId) ? ":" + std::to_string(enchantId) + ":" + std::to_string(gem1) + ":" + std::to_string(gem2) + ":" + std::to_string(gem3) + ":" + std::to_string(gem4) + ":" + std::to_string(randomPropertyId) : ""); }

        ItemPrototype const* GetProto() { if (!proto) proto = sItemStorage.LookupEntry<ItemPrototype>(itemId); return proto; };
        static uint32 GemId(Item* item, uint8 gemSlot = 0);
    private:
        uint32 itemId;
        uint32 enchantId;
        int32 randomPropertyId;
        uint32 gem1;
        uint32 gem2;
        uint32 gem3;
        uint32 gem4;
        ItemPrototype const* proto;
    };

    enum class ItemUsage : uint8
    {
        ITEM_USAGE_NONE = 0,
        ITEM_USAGE_EQUIP = 1,
        ITEM_USAGE_BAD_EQUIP = 2,
        ITEM_USAGE_BROKEN_EQUIP = 3,
        ITEM_USAGE_QUEST = 4,
        ITEM_USAGE_SKILL = 5,
        ITEM_USAGE_USE = 6,
        ITEM_USAGE_GUILD_TASK = 7,
        ITEM_USAGE_DISENCHANT = 8,
        ITEM_USAGE_AH = 9,
        ITEM_USAGE_BROKEN_AH = 10,
        ITEM_USAGE_KEEP = 11,
        ITEM_USAGE_VENDOR = 12,
        ITEM_USAGE_AMMO = 13,
        ITEM_USAGE_FORCE_NEED = 14,
        ITEM_USAGE_FORCE_GREED = 15,
        ITEM_USAGE_BANK = 16
    };

    enum class ForceItemUsage : uint8
    {
        FORCE_USAGE_NONE = 0,  //Normal usage.
        FORCE_USAGE_KEEP = 1,  //Do not sell item.
        FORCE_USAGE_EQUIP = 2, //Equip item if no other forced equipped.
        FORCE_USAGE_GREED = 3,  //Get more and greed for rolls.
        FORCE_USAGE_NEED = 4,   //Get more and need for rolls.
        FORCE_USAGE_BAG = 5     //Keep in bags, never equip.
    };

    class ItemUsageValue : public CalculatedValue<ItemUsage>, public Qualified
    {
    public:
        ItemUsageValue(PlayerbotAI* ai, std::string name = "item usage") : CalculatedValue<ItemUsage>(ai, name), Qualified() {}
        virtual ItemUsage Calculate() override;

        static ItemUsage QueryItemUsageForEquip(ItemQualifier& itemQualifier, Player* bot);
        static uint32 GetSmallestBagSize(Player* bot);
        static std::string ReasonForNeed(ItemUsage usage, ItemQualifier qualifier = ItemQualifier(), uint32 count = 1, Player* bot = nullptr);
        static uint32 GetAhDepositCost(ItemPrototype const* proto, uint32 count = 1);
        static Item* CurrentItem(ItemPrototype const* proto, Player* bot);
        static Item* CurrentItemInSlot(ItemPrototype const* proto, Player* bot);
        static uint32 ItemCreatedFrom(uint32 wantItemId);
        static bool IsNeededForQuest(Player* player, uint32 itemId, bool ignoreInventory = false);
        // The quests that trade other things for what one in the player's log still wants: a cauldron in Alterac gives a warrior the
        // Essence of the Exile for 24 charms. A player never has one in the log, and the server does not save them.
        static std::vector<Quest const*> HelperQuests(Player* player);
        // A quest item that is of no more use to the player and that no vendor pays for.
        static bool IsQuestLeftover(Player* player, ItemPrototype const* proto);
    private:        
        bool IsItemNeededForSkill(ItemPrototype const* proto);
        bool IsItemUsefulForSkill(ItemPrototype const* proto);
        bool IsItemNeededForUsefullCraft(ItemPrototype const* proto, bool checkAllReagents);
        bool IsItemUsefulForFutureEquip(ItemPrototype const* proto);
        bool IsItemUsefulForFutureCraft(ItemPrototype const* proto);
        float BetterStacks(ItemPrototype const* proto, std::string usageType = "");

#ifdef GenerateBotHelp
        virtual std::string GetHelpName() { return "item usage"; } //Must equal iternal name
        virtual std::string GetHelpTypeName() { return "item"; }
        virtual std::string GetHelpDescription()
        {
            return "This value gives the reason why a bot finds an item useful.\n"
                "Based on this value bots will equip/unequip/need/greed/loot/destroy/sell/ah/craft items.";
        }
        virtual std::vector<std::string> GetUsedValues() { return { "bag space", "force item usage", "inventory items", "item count" }; }
#endif
    private:
        //crafting/gathering/secondary profession material (reagent) ids
        //<professtion skill id, set of reagent item ids>
        static std::unordered_map<uint32, std::unordered_set<uint32>> m_reagentItemIdsForCraftingSkills;
        //flat for quick checks
        static std::unordered_set<uint32> m_allReagentItemIdsForCraftingSkills;
        static std::vector<uint32> m_allReagentItemIdsForCraftingSkillsVector;

        static std::unordered_map<uint32, std::vector<std::pair<uint32, uint32>>> m_craftingReagentItemIdsForCraftableItem;

        // What an item with this disenchant id falls apart into, on average, and how likely
        struct DisenchantResult { uint32 item; float chance; float count; };
        static std::unordered_map<uint32, std::vector<DisenchantResult>> m_disenchantResults;
        static std::unordered_set<uint32> m_enchantingMaterials;

        static std::unordered_set<uint32> m_allItemIdsSoldByAnyVendors;
        static std::unordered_set<uint32> m_itemIdsSoldByAnyVendorsWithLimitedMaxCount;

        static double GetRarityPriceMultiplier(ItemPrototype const* proto);
        static double GetLevelPriceMultiplier(ItemPrototype const* proto);

    public:
        static float CurrentStacks(PlayerbotAI* ai, ItemPrototype const* proto);
        // Food in the bags the bot's hunter pet eats and still gains happiness from, the best first.
        static std::vector<Item*> PetFood(Player* bot);
        static std::vector<uint32> SpellsUsingItem(uint32 itemId, Player* bot);

        static bool IsHpFoodOrDrink(ItemPrototype const* proto);
        static bool IsManaFoodOrDrink(ItemPrototype const* proto);
        static bool IsHealingPotion(ItemPrototype const* proto);
        static bool IsManaPotion(ItemPrototype const* proto);

        // Potions, healthstones, runes: bots use only what they have, item cheat or not (2026-12-22).
        static bool IsPotionToOwn(ItemPrototype const* proto);

        // Food and drink, taken sitting down: bots buy or loot theirs, and only mages conjure it (2026-12-23).
        static bool IsMeal(ItemPrototype const* proto, bool drink);
        // The best in the bags, conjured first; what there is that suits the bot's level; and how much it likes to have.
        static Item* FindMeal(Player* bot, bool drink);
        static uint32 CountMeals(Player* bot, bool drink, bool onlyBetter = false);
        // Of its water the least that fills it up, or else the most.
        static Item* FindDrink(Player* bot);
        static uint32 ManaFromDrink(ItemPrototype const* proto);
        // Vendors sell a better water every ten levels from 5 to 45, and the one before suits it until the next.
        static bool HasTwoWaters(uint32 level) { return level >= 5 && level < 55; }
        static uint32 MealsWanted(Player* bot, bool drink);
        static bool IsMealForLevel(ItemPrototype const* proto, uint32 level) { return proto->RequiredLevel <= level && proto->ItemLevel + 10 >= level; }
        static bool ConjuresMeals(Player* bot, bool drink) { return bot->HasSpell(drink ? 5504 : 587); }
        // Hardly any left of what it needs.
        static bool IsOutOfMeals(Player* bot, bool drink) { return MealsWanted(bot, drink) && CountMeals(bot, drink) < 5; }

        // Bandages: bots use only what they made (or looted), from cloth, as their First Aid allows (2026-12-23).
        // The best in the bags, and the recipe to make one with now: for the skill, or to have some; 0 for none.
        static Item* FindBandage(Player* bot);
        static uint32 BandageToMake(Player* bot);
        static bool MakesBandage(SpellEntry const* spell);

        // What Vanish uses up. Rogues who know it stock some, from the ammo budget.
        static constexpr int32 FLASH_POWDER = 5140;
        // What Blind uses up, and the herb and the recipe rogues make it with, three at a time. Nobody sells the herb (2026-12-29).
        static constexpr int32 BLINDING_POWDER = 5530;
        static constexpr int32 FADELEAF = 3818;
        static constexpr uint32 BLINDING_POWDER_RECIPE = 6510;
        // What a shaman's Water Breathing uses up. Nobody sells them: murlocs, naga, frenzies and the like drop them.
        static constexpr int32 FISH_SCALES = 17057;
        // And its Water Walking, and a priest's Levitate. These too are only looted.
        static constexpr int32 FISH_OIL = 17058;
        static constexpr int32 LIGHT_FEATHER = 17056;
        // Warlocks get them with Drain Soul, and pay with them for their demons and stones (2026-12-26).
        static constexpr int32 SOUL_SHARD = 6265;
        // Poisons: rogues use only what they brewed, from what poison vendors sell (2026-12-26). The recipe to brew now, 0 for none;
        // the best one they know; and how many of a reagent they lack for a stock.
        static bool MakesPoison(SpellEntry const* spell);
        static uint32 PoisonToBrew(Player* bot);
        static SpellEntry const* BestPoisonRecipe(Player* bot);
        static bool WantsPoisonReagent(Player* bot, uint32 itemId, uint32 forPoisons);
        // Enchanting takes real materials and a runed rod since 2026-12-28. Of the rods only copper can be bought; nobody sells, drops or
        // smiths the better ones, so any runed rod serves a bot for every enchant. The recipe for one, when it lacks a rod and has all it takes.
        static constexpr uint32 COPPER_ROD = 6217;
        static constexpr uint32 THIEVES_TOOLS = 5060;
        // Bought out of the money for ammo and food: without it there is no using a skill at all.
        static bool IsToolToBuy(uint32 itemId) { return itemId == COPPER_ROD || itemId == THIEVES_TOOLS; }
        static constexpr uint32 RUNED_COPPER_ROD_RECIPE = 7421;
        static bool IsEnchantingRecipe(SpellEntry const* spell);
        // Earth, Fire, Water and Air Totem: every totem spell takes its own in the bags.
        static bool IsShamanTotem(uint32 itemId) { return itemId >= 5175 && itemId <= 5178; }
        static bool IsRunedRod(uint32 itemId) { return itemId == 6218 || itemId == 6339 || itemId == 11130 || itemId == 11145 || itemId == 16207; }
        static bool HasRunedRod(Player const* bot);
        static uint32 RodToMake(Player* bot);
        // Dust, essences and shards; how many of one, or of a recipe's other reagents, an enchanter has a use for now; and whether it has
        // some to sell, with this many gone already.
        static bool IsEnchantingMaterial(uint32 itemId) { return m_enchantingMaterials.count(itemId) > 0; }
        static uint32 EnchantingWanted(Player* bot, uint32 itemId);
        static bool IsSpareMaterial(Player* bot, Item const* stack, uint32 gone = 0);
        // Only for a material it has a use for, and only gear a shop pays no more for than its materials are worth.
        static bool ShouldDisenchant(ItemPrototype const* proto, Player* bot);
        static uint32 DisenchantValue(ItemPrototype const* proto);
        // A book that teaches the bot's demon, and whether the one it has out can learn from it.
        static bool IsPetBook(ItemPrototype const* proto);
        static bool PetCanLearnFrom(ItemPrototype const* proto, Player* bot);
        // Something to hold in the off-hand that gives this class nothing, where a shield or weapon could be.
        static bool IsIdleOffhand(ItemPrototype const* proto, Player* bot);
        // A weapon with a chance on hit, for one that shoots, casts or heals and so hardly ever hits (the user's rule, 2027-01-01).
        static bool IsWastedOnRanged(ItemPrototype const* proto, Player* bot);
        // Fights one-handed with nothing of use in the other hand, and can carry a shield.
        static bool WantsShield(Player* bot);
        // Can dual wield and fights one-handed, but holds nothing in the other hand
        static bool WantsOffhandWeapon(Player* bot);
        // Fury: two weapons count together against a two-hander, and never a shield (the user's idea, 2026-12-27)
        static bool WantsTwoWeapons(Player* bot);
        // For a warrior or paladin built to tank: of two one-handers that are otherwise alike the faster one (the user's rule, 2026-12-28)
        static bool IsFasterForTank(Player* bot, ItemPrototype const* proto, ItemPrototype const* other);
        // Common weapons come from a vendor only for an empty hand or ranged slot (the user's rule, 2026-12-28)
        static bool MayBuyFromVendor(Player* bot, ItemPrototype const* proto);
        static bool MustEquipForQuest(ItemPrototype const* proto, Player* bot);
        // What such a warrior should wield of these: the two-hander, or main hand and off hand in that order. Empty if there is no weapon.
        // "worn" is how many of the weapons it held before were uncommon or better: common ones don't take their place.
        static std::vector<Item*> BestArms(Player* bot, std::list<Item*> const& items, uint32 worn);
        // Holy paladins and restoration shamans carry a shield. At 60 a rare or epic two-hander or off-hand item can do instead, by its score.
        static bool HealsWithShield(Player* bot);
        static bool IsShieldOrItsWeapon(Player* bot, ItemPrototype const* proto);
        static bool CanReplaceShield(Player* bot, ItemPrototype const* proto);
        // What such a healer should hold of these. "held" is the two-hander of a better quality it holds, if any: that one makes way only
        // for a weapon and a shield that are uncommon or better as well.
        static std::vector<Item*> BestHealerArms(Player* bot, std::list<Item*> const& items, Item* held);
        // A broken one makes way for one that scores lower, and so comes back once it is repaired.
        static bool KeepsPlaceFromPlain(Player* bot, Item* worn, uint32 plainScore);
        // A poor or common weapon or piece of armor. It goes into an empty slot only, not in the place of an uncommon or better one.
        static bool IsPlain(ItemPrototype const* proto) { return proto->Quality <= ITEM_QUALITY_NORMAL && (proto->Class == ITEM_CLASS_WEAPON || proto->Class == ITEM_CLASS_ARMOR); }
        // The weapon master's lesson for the best weapon in the bags that beats what the bot wields, if only it had the skill.
        // With an item, only for that one. 0 when there is none.
        static uint32 WeaponLessonWanted(Player* bot, ItemQualifier* only = nullptr);
        static bool WantsFlashPowder(Player const* bot) { return bot->getClass() == CLASS_ROGUE && (bot->HasSpell(1856) || bot->HasSpell(1857)); }
        // Stacks of 200 arrows or bullets a bot likes to have with it.
        static uint32 AmmoStacksWanted(Player const* bot);
        // Of these the potions, which share a cooldown. The subclass is no help: it is 3 for potions in the 1.12 data, and
        // ITEM_SUBCLASS_POTION is 1, as in later versions of the game.
        static bool IsPotion(ItemPrototype const* proto) { return proto->Spells[0].SpellCategory == 4 && IsPotionToOwn(proto); }
        // Whether a potion the bot can drink still does something for its level. Each grade lasts until the next.
        static bool IsPotionForLevel(ItemPrototype const* proto, uint32 level) { return proto->RequiredLevel <= level && proto->ItemLevel + 5 >= level; }
        // The bot's potions for its level, those in its mail included.
        static uint32 CountPotions(Player* bot, bool mana);
        // How many of them it takes along from an auction house: four stacks for health, and two for mana.
        static uint32 PotionsWanted(Player* bot, bool mana) { return !mana ? 20 : bot->HasMana() ? 10 : 0; }
        // The auction with the best potions for the bot's level it has the money for, the cheapest of these; null without one.
        static AuctionEntry* FindPotionAuction(Player* bot, AuctionHouseObject* auctionHouse, bool mana, uint32 maxPrice, uint32 maxCount, std::set<uint32> const& except = {});
        // A line in potions.csv: "bought" for so much copper, or "drunk".
        static void LogPotions(Player* bot, char const* what, ItemPrototype const* proto, uint32 count, uint32 copper);
        static bool IsBandage(ItemPrototype const* proto);
        static bool IsAntiVenom(ItemPrototype const* proto);
        // What rogues get against the Touch of Zanzil, once: Hinott's Oil and Eau de Mixilpixil
        static bool IsZanzilCure(uint32 itemId) { return itemId == 8095 || itemId == 8432; }

        static uint32 GetRecipeSpell(ItemPrototype const* proto);

        static void PopulateProfessionReagentIds();
        static void PopulateReagentItemIdsForCraftableItemIds();
        static void PopulateSoldByVendorItemIds();
        static void PopulateDisenchantResults();

        static std::vector<uint32> GetAllReagentItemIdsForCraftingSkillsVector();
        static std::vector<std::pair<uint32, uint32>> GetAllReagentItemIdsForCraftingItem(ItemPrototype const* proto);

        static bool IsItemSoldByAnyVendor(ItemPrototype const* proto);
        static bool IsItemSoldByAnyVendorButHasLimitedMaxCount(ItemPrototype const* proto);

        static bool IsItemUsedBySkill(ItemPrototype const* proto, SkillType skillType);
        static bool IsItemUsedToCraftAnything(ItemPrototype const* proto);

        /*
        * Median buyout price for current listings of the item on AH
        */
        static uint32 GetAHMedianBuyoutPricePerItem(ItemPrototype const* proto);
        static uint32 GetAHListingLowestBuyoutPricePerItem(ItemPrototype const* proto);
        static bool AreCurrentAHListingsTooCheap(ItemPrototype const* proto);
        static bool IsMoreProfitableToSellToAHThanToVendor(ItemPrototype const* proto, Player* bot);

        static uint32 GetItemBaseValue(ItemPrototype const* proto, uint8 maxReagentLevel = 5);

        /*
        * bots buy at this price
        */
        static uint32 GetBotBuyPrice(ItemPrototype const* proto, Player* bot);
        /*
        * bots sell at this price
        */
        static uint32 GetBotSellPrice(ItemPrototype const* proto, Player* bot);
        static uint32 GetBotAHSellMinPrice(ItemPrototype const* proto);
        static uint32 GetBotAHSellMaxPrice(ItemPrototype const* proto);
        static uint32 GetCraftingFee(ItemPrototype const* proto);

        static uint32 DesiredPricePerItem(Player* bot, const ItemPrototype* proto, uint32 count, uint32 priceModifier);
    };

    class ForceItemUsageValue : public ManualSetValue<ForceItemUsage>, public Qualified
    {
    public:
        ForceItemUsageValue(PlayerbotAI* ai, std::string name = "force item usage") : ManualSetValue<ForceItemUsage>(ai, ForceItemUsage::FORCE_USAGE_NONE, name), Qualified() {}

#ifdef GenerateBotHelp
        virtual std::string GetHelpName() { return "force item usage"; } //Must equal iternal name
        virtual std::string GetHelpTypeName() { return "item"; }
        virtual std::string GetHelpDescription()
        {
            return "This value overrides some reasons why a bot finds an item useful\n"
                "Based on this value bots will no longer sell/ah/destroy/unequip items.";
        }
        virtual std::vector<std::string> GetUsedValues() { return {}; }
#endif

        virtual std::string Save() override { return (uint8)value ? std::to_string((uint8)value) : "?"; }
        virtual bool Load(std::string force) override { if (!force.empty()) value = ForceItemUsage(stoi(force)); return !force.empty(); }
    };
}
