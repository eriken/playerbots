
#include "MaintenanceValues.h"
#include "Mails/Mail.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/strategy/values/GuildValues.h"

using namespace ai;

bool ShouldSellValue::IsWorthATrip()
{
    const uint32 money = bot->GetMoney();
    if (money >= 5 * GOLD || ai->HasActivePlayerMaster())
        return false;

    uint32 worth = 0;
    for (ItemUsage usage : { ItemUsage::ITEM_USAGE_VENDOR, ItemUsage::ITEM_USAGE_AH })
        for (Item* item : AI_VALUE2(std::list<Item*>, "inventory items", "usage " + std::to_string((uint8)usage)))
            worth += item->GetProto()->SellPrice * item->GetCount();

    return worth > std::max<uint32>(50 * SILVER, money / 4);
}

bool ShouldAHSellValue::Calculate() 
{
    if (ShouldSellValue::Calculate()) //We need space so we want to try to AH items anyway.
        return true;

    std::list<Item*> items = AI_VALUE2(std::list<Item*>, "inventory items", "inventory");

    for (auto& item : items)
    {
        if (!item->GetUInt32Value(ITEM_FIELD_DURABILITY)) //Does the item need to be repaired?
            continue;

        uint32 maxDurability = item->GetUInt32Value(ITEM_FIELD_MAXDURABILITY);

        ItemPrototype const* ditemProto = item->GetProto();

        DurabilityCostsEntry const* dcost = sDurabilityCostsStore.LookupEntry(ditemProto->ItemLevel);
        if (!dcost)
            continue;

        uint32 dQualitymodEntryId = (ditemProto->Quality + 1) * 2;
        DurabilityQualityEntry const* dQualitymodEntry = sDurabilityQualityStore.LookupEntry(dQualitymodEntryId);
        if (!dQualitymodEntry)
            continue;

        uint32 dmultiplier = dcost->multiplier[ItemSubClassToDurabilityMultiplierId(ditemProto->Class, ditemProto->SubClass)];
        uint32 costs = uint32(maxDurability * dmultiplier * double(dQualitymodEntry->quality_mod));

        if (bot->GetMoney() && (costs * 100) / bot->GetMoney() <= 1) //Would repairing this item use more than 1% of our current gold?
            continue;

        if (!WorldPosition(bot).HasAreaFlag(AREA_FLAG_CAPITAL)) //We are not in a city so not easy to repair now.

        if (bot->GetMoney() && (costs * 100) / bot->GetMoney() <= 10) //Would repairing this item use more than 10% of our current gold?
                continue;

        ItemUsage usage = AI_VALUE2(ItemUsage, "item usage", ItemQualifier(item).GetQualifier());

        if (usage != ItemUsage::ITEM_USAGE_AH && usage != ItemUsage::ITEM_USAGE_BROKEN_AH) //Do we want to AH this item?
            continue;

        return true; //We have an item that can be damaged (and gives significant repair cost) that we want to auction. We should auction it now!
    }

    return false;
}


bool ShouldBuyPotionsValue::Calculate()
{
    // Not below level 10: at 5 to 9 the way to a capital cost more lives than the potions could save (2026-12-24).
    if (bot->GetLevel() < 10 || !ai->HasStrategy("rpg vendor", BotState::BOT_STATE_NON_COMBAT) || AI_VALUE(bool, "should repair") ||
        ItemUsageValue::CountPotions(bot, false))
        return false;

    AuctionHouseEntry const* house = sAuctionHouseStore.LookupEntry(bot->GetTeam() == ALLIANCE ? 1 : 6);
    AuctionHouseObject* auctionHouse = house ? sAuctionMgr.GetAuctionsMap(house) : nullptr;
    return auctionHouse && ItemUsageValue::FindPotionAuction(bot, auctionHouse, false, AI_VALUE(uint32, "potion money"), 5);
}

bool CanTopUpPotionsValue::Calculate()
{
    if (bot->GetLevel() < 5 || !ai->HasStrategy("rpg vendor", BotState::BOT_STATE_NON_COMBAT) || AI_VALUE(bool, "should repair") ||
        AI_VALUE(bool, "potions in mail") || PotionsInMailValue::FreeSlots(bot) < PotionsInMailValue::SPARE_SLOTS)
        return false;

    AuctionHouseEntry const* house = sAuctionHouseStore.LookupEntry(bot->GetTeam() == ALLIANCE ? 1 : 6);
    AuctionHouseObject* auctionHouse = house ? sAuctionMgr.GetAuctionsMap(house) : nullptr;
    if (!auctionHouse)
        return false;

    for (bool mana : { false, true })
    {
        const uint32 count = ItemUsageValue::CountPotions(bot, mana);
        if (count + 5 > ItemUsageValue::PotionsWanted(bot, mana))
            continue;

        const uint32 money = count < 5 ? AI_VALUE(uint32, "potion money") : AI_VALUE(uint32, "spare potion money");

        AuctionEntry const* auction = ItemUsageValue::FindPotionAuction(bot, auctionHouse, mana, money, 5);
        if (auction && uint64(auction->buyout) * 5 <= uint64(money) * auction->itemCount)
            return true;
    }

    return false;
}

bool CanGetMailValue::Calculate() {
    if (!ai->HasStrategy("rpg vendor", BotState::BOT_STATE_NON_COMBAT))
        return false;

    // Even with full bags: it takes just the potions then. With this left out bots stood at the mailbox for hours.
    if (AI_VALUE(bool, "potions in mail"))
        return true;

    if (AI_VALUE(bool, "should sell"))
        return false;

    time_t cur_time = time(0);

    for (PlayerMails::iterator itr = bot->GetMailBegin(); itr != bot->GetMailEnd(); ++itr)
    {
        if ((*itr)->state == MAIL_STATE_DELETED || cur_time < (*itr)->deliver_time)
            continue;

        if ((*itr)->has_items || (*itr)->money)
        {
            return true;
        }
    }

    return false;
}

bool LeaveForPotionsValue::Calculate()
{
    if (!AI_VALUE(bool, "potions in mail"))
        return false;

    TravelTarget* target = AI_VALUE(TravelTarget*, "travel target");
    if (!target->IsActive() || target->GetDestination()->GetPurpose() == TravelDestinationPurpose::Mail)
        return false;

    time_t const now = time(nullptr);
    for (PlayerMails::iterator itr = bot->GetMailBegin(); itr != bot->GetMailEnd(); ++itr)
        if ((*itr)->has_items && (*itr)->state != MAIL_STATE_DELETED && now >= (*itr)->deliver_time && now < (*itr)->deliver_time + 10 * MINUTE)
            return true;

    return false;
}

bool PotionsInMailValue::IsWonGear(Mail const* mail)
{
    // The subject is "item:suffix:outcome".
    static const std::string won = ":" + std::to_string(uint32(AUCTION_WON));
    if (mail->stationery != MAIL_STATIONERY_AUCTION || mail->subject.size() < won.size() || mail->subject.compare(mail->subject.size() - won.size(), won.size(), won))
        return false;

    for (auto& item : mail->items)
        if (ItemPrototype const* proto = sObjectMgr.GetItemPrototype(item.item_template))
            if (proto->InventoryType != INVTYPE_NON_EQUIP)
                return true;

    return false;
}

bool PotionsInMailValue::IsWantedMail(Mail const* mail, Player const* bot)
{
    if (IsWonGear(mail))
        return true;

    for (auto& item : mail->items)
    {
        ItemPrototype const* proto = sObjectMgr.GetItemPrototype(item.item_template);
        if (proto && ItemUsageValue::IsPotion(proto) && ItemUsageValue::IsPotionForLevel(proto, bot->GetLevel()))
            return true;
    }

    return false;
}

uint32 PotionsInMailValue::FreeSlots(Player const* bot)
{
    uint32 free = 0;
    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
        if (!bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            ++free;

    for (uint8 slot = INVENTORY_SLOT_BAG_START; slot < INVENTORY_SLOT_BAG_END; ++slot)
        if (Bag const* bag = (Bag const*)bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            if (bag->GetProto()->Class == ITEM_CLASS_CONTAINER && bag->GetProto()->SubClass == ITEM_SUBCLASS_CONTAINER)
                free += bag->GetFreeSlots();

    return free;
}

bool PotionsInMailValue::Calculate()
{
    // Without room for them the bot has to sell first. TakeMailProcessor wants two slots.
    if (FreeSlots(bot) < 2)
        return false;

    time_t const now = time(nullptr);
    for (PlayerMails::iterator itr = bot->GetMailBegin(); itr != bot->GetMailEnd(); ++itr)
    {
        if ((*itr)->state == MAIL_STATE_DELETED || now < (*itr)->deliver_time)
            continue;

        if (IsWantedMail(*itr, bot))
            return true;
    }

    return false;
}

bool ShouldGetMailValue::Calculate() {
    // Potions the bot has just bought are no use in the mailbox.
    if (AI_VALUE(bool, "potions in mail"))
        return true;

    time_t cur_time = time(0);

    bool hasGuildShareList = !AI_VALUE(std::vector<GuildShareItemEntry>, "guild share list").empty();

    for (PlayerMails::iterator itr = bot->GetMailBegin(); itr != bot->GetMailEnd(); ++itr)
    {
        if ((*itr)->state == MAIL_STATE_DELETED || cur_time < (*itr)->deliver_time)
            continue;

        int32 waitingInBoxTime = cur_time - (*itr)->deliver_time;

        if (!hasGuildShareList && waitingInBoxTime < HOUR) //Let mail sit in the inbox for atleast 1 hour
            continue; //Older mail is still worth the trip

        if ((*itr)->has_items && waitingInBoxTime > HOUR * 4) //Items are allowed to sit in the mail for max 4 hours.
        {
            return true;
        }

        if (hasGuildShareList && (*itr)->has_items && (*itr)->stationery == MAIL_STATIONERY_AUCTION && waitingInBoxTime > MINUTE) //If bot has guild share list and mail is from AH, take mail immediately.
        {
            return true;
        }

        if ((*itr)->money && AI_VALUE(bool, "should get money")) //We need money so we should get it.
        {
            return true;
        }
    }

    return false;
}
bool ShouldWaitOutSicknessValue::Calculate()
{
    return bot->IsAlive() && !bot->IsInCombat() && !bot->InBattleGround() && !ai->HasActivePlayerMaster()
        && ai->HasAura(SPELL_ID_PASSIVE_RESURRECTION_SICKNESS, bot);
}

bool ShouldHearthToRepairValue::Calculate()
{
    if (bot->IsInCombat() || !bot->IsAlive() || !AI_VALUE(bool, "unfit to fight"))
        return false;

    if (!AI_VALUE2(bool, "action useful", "hearthstone"))
        return false;

    WorldPosition const home = AI_VALUE(WorldPosition, "home bind");
    return home.getMapId() != bot->GetMapId() || home.distance(WorldPosition(bot)) > 500.0f;
}

bool UnfitToFightValue::Calculate()
{
    if (bot->GetGroup() || !AI_VALUE(bool, "should repair") || !AI_VALUE(bool, "can repair"))
        return false;

    Item* weapon = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    return (weapon && weapon->IsBroken() && !ai->IsRanged(bot)) || AI_VALUE(uint8, "durability") == 0;
}
