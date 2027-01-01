#include "VendorValues.h"
#include "ItemUsageValue.h"
#include "playerbot/TradeWork.h"
#include "BudgetValues.h"
#include "TrainerValues.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/RandomItemMgr.h"
#include "playerbot/RandomPlayerbotMgr.h"
#include "SharedValueContext.h"
#include "Entities/Pet.h"
#include "playerbot/FlightPoints.h"
#include "MountValues.h"

using namespace ai;

VendorMap* VendorMapValue::Calculate()
{
    VendorMap* vendorpMap = new VendorMap;


    for (uint32 entry = 0; entry < sCreatureStorage.GetMaxEntry(); entry++)
    {
        CreatureInfo const* cInfo = sObjectMgr.GetCreatureTemplate(entry);

        if (!cInfo)
            continue;

        VendorItemList vendorItems;
        VendorItemData const* vItems = sObjectMgr.GetNpcVendorItemList(entry);

        if (vItems)
            for (auto vItem : vItems->m_items)
                if (!vItem->maxcount) //Ignore limited amount items.
                    vendorpMap->insert(std::make_pair(vItem->item, entry));

        uint32 vendorId = cInfo->VendorTemplateId;
        if (vendorId)
        {
            vItems = sObjectMgr.GetNpcVendorTemplateItemList(vendorId);
            if (vItems)
                for (auto vItem : vItems->m_items)
                    if (!vItem->maxcount) //Ignore limited amount items.
                        vendorpMap->insert(std::make_pair(vItem->item, entry));
        }
    }

    return vendorpMap;
}

//What items does this entry have in its loot list?
std::list<int32> ItemVendorListValue::Calculate()
{
    uint32 itemId = stoi(getQualifier());

    VendorMap* vendorMap = GAI_VALUE(VendorMap*, "vendor map");

    std::list<int32> entries;

    auto range = vendorMap->equal_range(itemId);

    for (auto itr = range.first; itr != range.second; ++itr)
        entries.push_back(itr->second);

    return entries;
}

// Minme, who only knew axes and staves, went to the Warsong quartermaster, who sells swords and daggers, and those only to
// friends of the clan (2026-12-24).
static bool MayBuy(Player* bot, int32 vendor, ItemPrototype const* proto)
{
    if (bot->CanUseItem(proto) != EQUIP_ERR_OK)
        return false;

    CreatureInfo const* info = vendor > 0 ? sObjectMgr.GetCreatureTemplate(vendor) : nullptr;
    if (!info)
        return false;

    bool sells = false;
    for (VendorItemData const* items : { sObjectMgr.GetNpcVendorItemList(vendor), info->VendorTemplateId ? sObjectMgr.GetNpcVendorTemplateItemList(info->VendorTemplateId) : nullptr })
        if (items)
            for (VendorItem const* item : items->m_items)
                if (item->item == proto->ItemId && (!item->conditionId ||
                    sObjectMgr.IsConditionSatisfied(item->conditionId, bot, bot->GetMap(), nullptr, CONDITION_FROM_VENDOR)))
                    sells = true;

    uint16 dest;
    return sells && RandomPlayerbotMgr::CanEquipUnseenItem(bot, NULL_SLOT, dest, proto->ItemId) == EQUIP_ERR_OK;
}

std::vector<int32> RangedVendorsValue::Calculate()
{
    std::vector<int32> entries = ForOffhand();
    if (!IsMeleeShooter(bot))
        return entries;

    Item const* worn = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    if (worn && worn->GetProto()->SubClass != ITEM_SUBCLASS_WEAPON_THROWN)
        return entries;

    std::set<uint32> kinds;
    if (bot->HasSpell(264))
        kinds.insert(ITEM_SUBCLASS_WEAPON_BOW);
    if (bot->HasSpell(266))
        kinds.insert(ITEM_SUBCLASS_WEAPON_GUN);
    if (bot->HasSpell(5011))
        kinds.insert(ITEM_SUBCLASS_WEAPON_CROSSBOW);
    if (kinds.empty())
        return entries;

    const uint32 money = AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::gear);
    for (auto& [itemId, vendor] : *GAI_VALUE(VendorMap*, "vendor map"))
    {
        ItemPrototype const* proto = sObjectMgr.GetItemPrototype(itemId);
        if (proto && proto->Class == ITEM_CLASS_WEAPON && kinds.count(proto->SubClass) && proto->BuyPrice <= money &&
            MayBuy(bot, vendor, proto) && std::find(entries.begin(), entries.end(), vendor) == entries.end())
            entries.push_back(vendor);
    }

    return entries;
}

std::vector<int32> RangedVendorsValue::ForOffhand()
{
    std::vector<int32> entries;
    // Four hunters who could dual wield went without a second weapon: only a shield was worth a trip (2026-12-24).
    const bool secondWeapon = ItemUsageValue::WantsOffhandWeapon(bot);
    if (!secondWeapon && !ItemUsageValue::WantsShield(bot))
        return entries;

    const uint32 spec = secondWeapon ? sRandomItemMgr.GetPlayerSpecId(bot) : 0;
    auto fits = [&](ItemPrototype const* proto)
    {
        if (!secondWeapon)
            return proto->InventoryType == INVTYPE_SHIELD;
        return proto->Class == ITEM_CLASS_WEAPON && (proto->InventoryType == INVTYPE_WEAPON || proto->InventoryType == INVTYPE_WEAPONOFFHAND) &&
            sRandomItemMgr.ShouldEquipWeaponForSpec(bot->getClass(), spec, proto);
    };

    // The best it can pay for, or nearly: they come at about one for every three levels. With only the very best, hunters left
    // Stormwind and its weapon shop for Ironforge, where one is a single item level higher (2026-12-24).
    const uint32 money = AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::gear);
    std::vector<std::pair<int32, uint32>> offers;
    uint32 best = 0;
    for (auto& [itemId, vendor] : *GAI_VALUE(VendorMap*, "vendor map"))
    {
        ItemPrototype const* proto = sObjectMgr.GetItemPrototype(itemId);
        if (!proto || !fits(proto) || proto->BuyPrice > money || proto->ItemLevel + 5 < best || !MayBuy(bot, vendor, proto))
            continue;

        best = std::max(best, proto->ItemLevel);
        offers.push_back({ vendor, proto->ItemLevel });
    }

    for (auto const& [vendor, itemLevel] : offers)
        if (itemLevel + 5 >= best && std::find(entries.begin(), entries.end(), vendor) == entries.end())
            entries.push_back(vendor);

    return entries;
}

std::vector<int32> NewFlightMastersValue::Calculate()
{
    if (bot->GetGroup() || !bot->IsInWorld() || !bot->IsAlive() || bot->IsTaxiFlying() || !WorldPosition(bot).isOverworld())
        return {};

    return FlightPoints::ToDiscover(bot, 800.0f);
}

std::vector<int32> AmmoVendorsValue::Calculate()
{
    std::vector<int32> entries = ForMeals();
    if (!entries.empty())
        return entries;

    entries = ForWeapon();

    ItemPrototype const* powder = sObjectMgr.GetItemPrototype(ItemUsageValue::FLASH_POWDER);
    if (powder && ItemUsageValue::WantsFlashPowder(bot) && bot->GetItemCount(powder->ItemId) < 5 &&
        AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::ammo) >= powder->BuyPrice * 10)
        for (int32 vendor : GAI_VALUE2(std::list<int32>, "item vendor list", powder->ItemId))
            if (std::find(entries.begin(), entries.end(), vendor) == entries.end())
                entries.push_back(vendor);

    for (int32 vendor : ForPoison())
        if (std::find(entries.begin(), entries.end(), vendor) == entries.end())
            entries.push_back(vendor);

    for (int32 vendor : ForLocks())
        if (std::find(entries.begin(), entries.end(), vendor) == entries.end())
            entries.push_back(vendor);

    for (int32 vendor : ForRod())
        if (std::find(entries.begin(), entries.end(), vendor) == entries.end())
            entries.push_back(vendor);

    return entries;
}

// A rogue nearly out of poison goes for what it is brewed from, best to somebody who sells all it lacks.
std::vector<int32> AmmoVendorsValue::ForPoison()
{
    SpellEntry const* recipe = ItemUsageValue::BestPoisonRecipe(bot);
    if (!recipe || bot->GetItemCount(recipe->EffectItemType[0]) >= 5)
        return {};

    uint32 lacks = 0, price = 0;
    std::map<int32, uint32> sold;
    for (uint32 i = 0; i < MAX_SPELL_REAGENTS; ++i)
    {
        ItemPrototype const* reagent = recipe->Reagent[i] > 0 ? sObjectMgr.GetItemPrototype(recipe->Reagent[i]) : nullptr;
        if (!reagent || !ItemUsageValue::WantsPoisonReagent(bot, reagent->ItemId, 5))
            continue;

        ++lacks;
        price += reagent->BuyPrice * recipe->ReagentCount[i] * 10;
        for (int32 vendor : GAI_VALUE2(std::list<int32>, "item vendor list", reagent->ItemId))
            ++sold[vendor];
    }

    std::vector<int32> entries;
    if (!lacks || AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::ammo) < price)
        return entries;

    for (auto const& [vendor, count] : sold)
        if (count == lacks)
            entries.push_back(vendor);

    return entries;
}

// A rogue who can pick locks gets the tools for it.
std::vector<int32> AmmoVendorsValue::ForLocks()
{
    ItemPrototype const* tools = bot->HasSpell(1804) ? sObjectMgr.GetItemPrototype(ItemUsageValue::THIEVES_TOOLS) : nullptr;
    if (!tools || bot->HasItemCount(tools->ItemId, 1) || AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::ammo) < tools->BuyPrice)
        return {};

    std::vector<int32> entries;
    for (int32 vendor : GAI_VALUE2(std::list<int32>, "item vendor list", tools->ItemId))
        entries.push_back(vendor);
    return entries;
}

// An enchanter without a runed rod gets the plain one to make it from.
std::vector<int32> AmmoVendorsValue::ForRod()
{
    ItemPrototype const* rod = ai->HasSkill(SKILL_ENCHANTING) ? sObjectMgr.GetItemPrototype(ItemUsageValue::COPPER_ROD) : nullptr;
    if (!rod || ItemUsageValue::HasRunedRod(bot) || bot->HasItemCount(rod->ItemId, 1) ||
        AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::ammo) < rod->BuyPrice)
        return {};

    std::vector<int32> entries;
    for (int32 vendor : GAI_VALUE2(std::list<int32>, "item vendor list", rod->ItemId))
        entries.push_back(vendor);
    return entries;
}

std::vector<int32> AmmoVendorsValue::ForMeals()
{
    std::vector<int32> entries;
    const bool out[] = { ItemUsageValue::IsOutOfMeals(bot, false), ItemUsageValue::IsOutOfMeals(bot, true) };
    if (!out[0] && !out[1])
        return entries;

    const uint32 money = AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::ammo);
    std::set<int32> vendors;
    for (auto& [itemId, vendor] : *GAI_VALUE(VendorMap*, "vendor map"))
    {
        ItemPrototype const* proto = sObjectMgr.GetItemPrototype(itemId);
        if (proto && proto->Class == ITEM_CLASS_CONSUMABLE && proto->BuyPrice && proto->BuyPrice <= money && ItemUsageValue::IsMealForLevel(proto, bot->GetLevel()) &&
            ((out[0] && ItemUsageValue::IsMeal(proto, false)) || (out[1] && ItemUsageValue::IsMeal(proto, true))) && bot->CanUseItem(proto) == EQUIP_ERR_OK)
            vendors.insert(vendor);
    }

    entries.assign(vendors.begin(), vendors.end());
    return entries;
}

std::vector<int32> AmmoVendorsValue::ForWeapon()
{
    std::vector<int32> entries;
    const bool hunter = bot->getClass() == CLASS_HUNTER;
    if (!hunter && bot->getClass() != CLASS_ROGUE && bot->getClass() != CLASS_WARRIOR)
        return entries;

    Item const* worn = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    if (!worn)
        return entries;

    uint32 kind;
    switch (worn->GetProto()->SubClass)
    {
        case ITEM_SUBCLASS_WEAPON_GUN: kind = ITEM_SUBCLASS_BULLET; break;
        case ITEM_SUBCLASS_WEAPON_BOW:
        case ITEM_SUBCLASS_WEAPON_CROSSBOW: kind = ITEM_SUBCLASS_ARROW; break;
        default: return entries;
    }

    if (AI_VALUE2(uint32, "item count", "ammo") >= (hunter ? 200u : 50u))
        return entries;

    const uint32 money = AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::ammo);
    uint32 best = 0;
    for (auto& [itemId, vendor] : *GAI_VALUE(VendorMap*, "vendor map"))
    {
        ItemPrototype const* proto = sObjectMgr.GetItemPrototype(itemId);
        if (!proto || proto->Class != ITEM_CLASS_PROJECTILE || proto->SubClass != kind || proto->ItemLevel < best ||
            proto->BuyPrice > money || bot->CanUseItem(proto) != EQUIP_ERR_OK)
            continue;

        if (proto->ItemLevel > best)
        {
            best = proto->ItemLevel;
            entries.clear();
        }

        if (std::find(entries.begin(), entries.end(), vendor) == entries.end())
            entries.push_back(vendor);
    }

    return entries;
}

bool VendorHasUsefulItemValue::Calculate()
{
    uint32 entry = stoi(this->getQualifier());
    CreatureInfo const* cInfo = sObjectMgr.GetCreatureTemplate(entry);

    if (!cInfo)
        return false;

    VendorItemList vendorItems;
    VendorItemData const* vItems = sObjectMgr.GetNpcVendorItemList(entry);

    if (vItems)
        for (auto vItem : vItems->m_items)
                vendorItems.push_back(vItem);

    uint32 vendorId = cInfo->VendorTemplateId;

    if (vendorId)
    {
        vItems = sObjectMgr.GetNpcVendorTemplateItemList(vendorId);

        if (vItems)
            for (auto vItem : vItems->m_items)
                vendorItems.push_back(vItem);
    }

    std::unordered_map <ItemUsage, uint32> freeMoney;

    freeMoney[ItemUsage::ITEM_USAGE_EQUIP] = AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::gear);
    freeMoney[ItemUsage::ITEM_USAGE_USE] = AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::consumables);
    freeMoney[ItemUsage::ITEM_USAGE_SKILL] = freeMoney[ItemUsage::ITEM_USAGE_DISENCHANT] = AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::tradeskill);
    freeMoney[ItemUsage::ITEM_USAGE_AMMO] = AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::ammo);
    freeMoney[ItemUsage::ITEM_USAGE_QUEST] = AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::anything);

    for (auto vendorItem : vendorItems)
    {
        ItemPrototype const* proto = sObjectMgr.GetItemPrototype(vendorItem->item);
#ifndef MANGOSBOT_ZERO
        if (vendorItem->ExtendedCost) //Needs to be replaced with check if bot has (free) currency for this item.
            continue;
#endif

        // A mount is of use from the moment the bot can ride, which the lazy value would miss.
        ItemUsage usage = MountValue::GetMountSpell(vendorItem->item) ? AI_VALUE2(ItemUsage, "item usage", vendorItem->item) : AI_VALUE2_LAZY(ItemUsage, "item usage", vendorItem->item);

        if (usage == ItemUsage::ITEM_USAGE_EQUIP && !ItemUsageValue::MayBuyFromVendor(bot, proto))
            continue;

        // So are the bot's own food and drink. A bite or two short is no reason to come.
        if (usage == ItemUsage::ITEM_USAGE_USE)
        {
            bool useful = false, meal = false;
            for (bool drink : { false, true })
                if (ItemUsageValue::IsMeal(proto, drink))
                {
                    meal = true;
                    useful |= ItemUsageValue::CountMeals(bot, drink) * 2 < ItemUsageValue::MealsWanted(bot, drink) && proto->BuyPrice <= freeMoney[ItemUsage::ITEM_USAGE_AMMO];
                }
            if (useful)
                return true;
            if (meal && !bot->GetPet())
                continue;
        }

        // Pet food is bought from the ammo budget (BuyAction), so the hunter's visit to a food vendor is not wasted.
        if (usage == ItemUsage::ITEM_USAGE_USE)
            if (Pet* pet = bot->GetPet())
                if (pet->getPetType() == HUNTER_PET && pet->HaveInDiet(proto) && pet->GetCurrentFoodBenefitLevel(proto->ItemLevel))
                {
                    if (proto->BuyPrice <= freeMoney[ItemUsage::ITEM_USAGE_AMMO])
                        return true;
                    continue;
                }

        // Such a tool is paid for like ammo (BuyAction).
        if ((ItemUsageValue::IsToolToBuy(proto->ItemId) || TradeWork::Wanted(bot, proto->ItemId)) && usage == ItemUsage::ITEM_USAGE_SKILL && proto->BuyPrice <= freeMoney[ItemUsage::ITEM_USAGE_AMMO])
            return true;

        if (freeMoney.find(usage) == freeMoney.end() || proto->BuyPrice > freeMoney[usage])
            continue;

        return true;
    }

    return false;
}