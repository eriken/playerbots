
#include "playerbot/playerbot.h"
#include "EquipAction.h"

#include "playerbot/RandomItemMgr.h"
#include "playerbot/strategy/values/ItemCountValue.h"
#include "playerbot/strategy/values/ItemUsageValue.h"
#include "UnequipAction.h"

using namespace ai;

bool EquipAction::Execute(Event& event)
{
    Player* requester = event.getOwner() ? event.getOwner() : GetMaster();
    std::string text = event.getParam();
    if (text == "?")
    {
        ListItems(requester);
        return true;
    }

    uint8 targetSlot = NULL_SLOT;
    if (text.find("mh ") == 0)
    {
        targetSlot = EQUIPMENT_SLOT_MAINHAND;
        text = text.substr(3);
    }
    else if (text.find("oh ") == 0)
    {
        targetSlot = EQUIPMENT_SLOT_OFFHAND;
        text = text.substr(3);
    }

    ItemIds ids = chat->parseItems(text);
    if (ids.empty())
    {
        //Get items based on text.
        std::list<Item*> found = ai->InventoryParseItems(text, IterateItemsMask::ITERATE_ITEMS_IN_BAGS);

        //Sort items on itemLevel descending.
        found.sort([](Item* i, Item* j) {return i->GetProto()->ItemLevel > j->GetProto()->ItemLevel; });

        std::vector< uint16> dests;
        for (auto& item : found)
        {
            uint32 itemId = item->GetProto()->ItemId;
            if (std::find(ids.begin(), ids.end(), itemId) != ids.end())
            {
                continue;
            }

            uint16 dest;
            InventoryResult msg = bot->CanEquipItem(targetSlot, dest, item, true);

            if (msg != EQUIP_ERR_OK)
            {
                continue;
            }

            if (std::find(dests.begin(), dests.end(), dest) != dests.end())
            {
                continue;
            }

            dests.push_back(dest);
            ids.insert(itemId);
        }
    }

    if (targetSlot != NULL_SLOT)
    {
        EquipItemsToSlot(requester, ids, targetSlot);
    }
    else
    {
        EquipItems(requester, ids);
    }
    return true;
}

void EquipAction::ListItems(Player* requester)
{
    ai->TellPlayer(requester, "=== Equip ===");

    std::map<uint32, int> items;
    std::map<uint32, bool> soulbound;
    for (int i = EQUIPMENT_SLOT_START; i < EQUIPMENT_SLOT_END; ++i)
    {
        if (Item* pItem = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, i))
        {
            if (pItem)
            {
                items[pItem->GetProto()->ItemId] += pItem->GetCount();
            }
        }
    }

    ai->InventoryTellItems(requester, items, soulbound);
}

bool EquipAction::IsEnchantable(Item* item, uint32 spellid)
{

#ifdef MANGOS
   SpellEntry const* spellInfo = sSpellStore.LookupEntry(spellid);
#else
   SpellEntry const* spellInfo = sSpellTemplate.LookupEntry<SpellEntry>(spellid);
#endif
   if (!spellInfo)
      return false;

    return ((1 << item->GetProto()->SubClass) & spellInfo->EquippedItemSubClassMask) &&
      ((1 << item->GetProto()->InventoryType) & spellInfo->EquippedItemInventoryTypeMask);

}

void EquipAction::EnchantItem(Item* item)
{
    if (item)
    {
        int tab = AiFactory::GetPlayerSpecTab(bot);
        uint32 tempId = uint32((uint32)bot->getClass() * (uint32)10);
        uint8 spec = tempId += (uint32)tab;

        if (enchants.empty())
        {
            auto result = WorldDatabase.PQuery("SELECT class, spec, spellid, slotid FROM ai_playerbot_enchants");
            if (result)
            {
                do
                {
                    Field* fields = result->Fetch();

                    EnchantTemplate pEnchant;
                    pEnchant.ClassId = fields[0].GetUInt8();
                    pEnchant.SpecId = fields[1].GetUInt8();
                    pEnchant.SpellId = fields[2].GetUInt32();
                    pEnchant.SlotId = fields[3].GetUInt8();
                    enchants.push_back(pEnchant);
                } while (result->NextRow());
            }
        }

        for (const auto& enchant : enchants)
        {
            if (enchant.ClassId == bot->getClass() && enchant.SpecId == spec)
            {
                if (IsEnchantable(item, enchant.SpellId))
                    ai->EnchantItemT(enchant.SpellId, enchant.SlotId, item);
            }
        }
    }
}

void EquipAction::EquipItems(Player* requester, ItemIds ids)
{
    for (ItemIds::iterator i = ids.begin(); i != ids.end(); i++)
    {
        FindItemByIdVisitor visitor(*i);
        EquipItem(requester, &visitor);        
    }
}

void EquipAction::EquipItemsToSlot(Player* requester, ItemIds ids, uint8 targetSlot)
{
    for (ItemIds::iterator i = ids.begin(); i != ids.end(); i++)
    {
        FindItemByIdVisitor visitor(*i);
        ai->InventoryIterateItems(&visitor, IterateItemsMask::ITERATE_ITEMS_IN_BAGS);
        std::list<Item*> items = visitor.GetResult();
        if (!items.empty())
        {
            Item* item = *items.begin();
            
            EquipItemToSlot(requester, *items.begin(), targetSlot);
        }
    }
}

void EquipAction::EquipItem(Player* requester, FindItemVisitor* visitor)
{
    ai->InventoryIterateItems(visitor, IterateItemsMask::ITERATE_ITEMS_IN_BAGS);
    std::list<Item*> items = visitor->GetResult();
	if (!items.empty()) 
    {
        Item* item = *items.begin();

        EquipItem(ai, requester, item);
    }
}

void EquipAction::EmptyBag(Player* bot, Bag* bag)
{
    const uint8 bagSlot = bag->GetSlot();
    for (uint32 i = 0; i < bag->GetBagSize(); ++i)
    {
        Item* moved = bag->GetItemByPos(i);
        if (!moved)
            continue;

        uint16 to = 0;
        for (uint8 pack = INVENTORY_SLOT_ITEM_START; pack < INVENTORY_SLOT_ITEM_END && !to; ++pack)
            if (!bot->GetItemByPos(INVENTORY_SLOT_BAG_0, pack))
                to = (INVENTORY_SLOT_BAG_0 << 8) | pack;
        for (uint8 other = INVENTORY_SLOT_BAG_START; other < INVENTORY_SLOT_BAG_END && !to; ++other)
        {
            Bag* pBag = other == bagSlot ? nullptr : (Bag*)bot->GetItemByPos(INVENTORY_SLOT_BAG_0, other);
            if (pBag && pBag->GetProto()->Class == ITEM_CLASS_CONTAINER && pBag->GetProto()->SubClass == ITEM_SUBCLASS_CONTAINER)
                for (uint32 j = 0; j < pBag->GetBagSize() && !to; ++j)
                    if (!pBag->GetItemByPos(j))
                        to = (other << 8) | j;
        }

        if (!to)
            return;
        bot->SwapItem((bagSlot << 8) | i, to);
    }
}

//Return the bag slot with smallest bag
uint8 EquipAction::GetSmallestBagSlot(Player* bot)
{
    int8 curBag = 0;
    uint32 curSlots = 0;
    for (uint8 bag = INVENTORY_SLOT_BAG_START; bag < INVENTORY_SLOT_BAG_END; ++bag)
    {
        const Bag* const pBag = (Bag*)bot->GetItemByPos(INVENTORY_SLOT_BAG_0, bag);
        if (pBag && pBag->GetProto()->Class == ITEM_CLASS_QUIVER && bot->getClass() == CLASS_HUNTER)
            continue;

        if (pBag)
        {
            if (curBag > 0 && curSlots < pBag->GetBagSize())
            {
                continue;
            }
            
            curBag = bag;
            curSlots = pBag->GetBagSize();
        }
        else
        {
            return bag;
        }
    }

    return curBag;
}

void EquipAction::EquipItemToSlot(Player* requester, Item* item, uint8 targetSlot)
{
    uint8 bagIndex = item->GetBagSlot();
    uint8 slot = item->GetSlot();
    uint32 itemId = item->GetProto()->ItemId;

    uint16 dest;
    InventoryResult msg = bot->CanEquipItem(targetSlot, dest, item, true);
    if (msg != EQUIP_ERR_OK)
    {
        bot->SendEquipError(msg, item, nullptr);
        return;
    }

    uint8 destSlot = dest & 0xFF;
    if (destSlot != targetSlot)
    {
        ai->TellPlayer(requester, "Cannot equip this item to the specified slot.");
        return;
    }

    Item* oldItem = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, targetSlot);
    Item* oldOffhand = nullptr;
    if (destSlot == EQUIPMENT_SLOT_MAINHAND && item->GetProto()->InventoryType == INVTYPE_2HWEAPON)
        oldOffhand = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);

    uint16 src = ((bagIndex << 8) | slot);
    uint16 dstPos = ((INVENTORY_SLOT_BAG_0 << 8) | targetSlot);

    bot->SwapItem(src, dstPos);

    RESET_AI_VALUE2(ItemUsage, "item usage", ItemQualifier(item).GetQualifier());

    if (oldItem)
        RESET_AI_VALUE2(ItemUsage, "item usage", ItemQualifier(oldItem).GetQualifier());
    if (oldOffhand)
        RESET_AI_VALUE2(ItemUsage, "item usage", ItemQualifier(oldOffhand).GetQualifier());

    sPlayerbotAIConfig.logEvent(ai, "EquipAction", item->GetProto()->Name1, std::to_string(item->GetProto()->ItemId));

    std::map<std::string, std::string> args;
    args["%item"] = chat->formatItem(item);
    ai->TellPlayer(requester, BOT_TEXT2("equip_command", args), PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
}

void EquipAction::EquipItem(PlayerbotAI* ai, Player* requester, Item* item, bool silent)
{
    Player* bot = ai->GetBot();
    AiObjectContext* context = ai->GetAiObjectContext();

    uint8 bagIndex = item->GetBagSlot();
    uint8 slot = item->GetSlot();
    uint32 itemId = item->GetProto()->ItemId;

    uint16 dest;
    InventoryResult result = bot->CanEquipItem(NULL_SLOT, dest, item, !item->IsBag());

    Item* oldItem = nullptr;
    Item* oldOffhand = nullptr;
    if (result == EQUIP_ERR_OK)
    {
        oldItem = bot->GetItemByPos(dest);

        if (oldItem && oldItem->GetSlot() == EQUIPMENT_SLOT_MAINHAND && item->GetProto()->InventoryType == INVTYPE_2HWEAPON)
            oldOffhand = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
    }

    if (item->GetProto()->InventoryType == INVTYPE_AMMO)
    {
        bot->SetAmmo(itemId);
    }
    else
    {
        bool equipedBag = false;
        if (item->GetProto()->Class == ITEM_CLASS_CONTAINER || item->GetProto()->Class == ITEM_CLASS_QUIVER)
        {
            Bag* pBag = (Bag*)&item;
            uint8 newBagSlot = GetSmallestBagSlot(bot);

            // Only one quiver can be worn, so a better one takes its place.
            if (item->GetProto()->Class == ITEM_CLASS_QUIVER)
                for (uint8 bag = INVENTORY_SLOT_BAG_START; bag < INVENTORY_SLOT_BAG_END; ++bag)
                    if (Item* worn = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, bag))
                        if (worn->GetProto()->Class == ITEM_CLASS_QUIVER)
                            newBagSlot = bag;

            // Only ammunition goes into a quiver: the bag that makes way for it has to be empty.
            if (item->GetProto()->Class == ITEM_CLASS_QUIVER && newBagSlot > 0)
                if (Bag* old = (Bag*)bot->GetItemByPos(INVENTORY_SLOT_BAG_0, newBagSlot))
                    if (old->GetProto()->Class != ITEM_CLASS_QUIVER)
                    {
                        EmptyBag(bot, old);
                        bagIndex = item->GetBagSlot();
                        slot = item->GetSlot();
                    }

            if (newBagSlot > 0)
            {
                uint16 src = ((bagIndex << 8) | slot);

                if (newBagSlot == item->GetBagSlot()) //The new bag is in the slots of the old bag. Move it to the pack first.
                {
                    uint16 dst = ((INVENTORY_SLOT_BAG_0 << 8) | INVENTORY_SLOT_ITEM_START);
                    bot->SwapItem(src, dst);
                    src = dst;
                }

                uint16 dst = ((INVENTORY_SLOT_BAG_0 << 8) | newBagSlot);
                bot->SwapItem(src, dst);
                equipedBag = true;
            }
        }

        if (!equipedBag) 
        {
            WorldPacket packet(CMSG_AUTOEQUIP_ITEM, 2);
            packet << bagIndex << slot;
            bot->GetSession()->HandleAutoEquipItemOpcode(packet);
        }
    }

    RESET_AI_VALUE2(ItemUsage, "item usage", ItemQualifier(item).GetQualifier());

    if (oldItem)
        RESET_AI_VALUE2(ItemUsage, "item usage", ItemQualifier(oldItem).GetQualifier());
    if (oldOffhand)
        RESET_AI_VALUE2(ItemUsage, "item usage", ItemQualifier(oldOffhand).GetQualifier());

    sPlayerbotAIConfig.logEvent(ai, "EquipAction", item->GetProto()->Name1, std::to_string(item->GetProto()->ItemId));

    if (!silent)
    {
        std::map<std::string, std::string> args;
        args["%item"] = ChatHelper::formatItem(item);
        ai->TellPlayer(requester, BOT_TEXT2("equip_command", args), PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
    }
}

bool EquipUpgradesAction::Execute(Event& event)
{
    if (!sPlayerbotAIConfig.autoEquipUpgradeLoot && !sRandomPlayerbotMgr.IsRandomBot(bot))
        return false;

    const std::string resistOrder = AI_VALUE(std::string, "resist order");
    const size_t resistSeparator = resistOrder.find(':');
    if (resistSeparator != std::string::npos)
    {
        const ItemIds resistOutfit = ai->InventoryFindOutfitItems(resistOrder.substr(resistSeparator + 1));
        for (uint8 slot = EQUIPMENT_SLOT_START; slot < EQUIPMENT_SLOT_END; slot++)
        {
            Item* equipped = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
            if (equipped && resistOutfit.find(equipped->GetProto()->ItemId) != resistOutfit.end())
                return false;
        }
    }

    if (event.getSource() == "trade status")
    {
        WorldPacket p(event.getPacket());
        p.rpos(0);
        uint32 status;
        p >> status;

        if (status != TRADE_STATUS_TRADE_ACCEPT)
        {
            return false;
        }
    }
    else if (event.getSource() == "mail result")
    {
        WorldPacket p(event.getPacket());
        if (p.size() < 12)
            return false;

        p.rpos(0);
        uint32 mailId, action, error;
        p >> mailId >> action >> error;
        if (action == MAIL_SEND || error != MAIL_OK) // Of several at once, such as the mail deleted after its item, only one gets here.
            return false;
    }
    else if (event.getSource() == "item push result")
    {
        bool valid = false;
        WorldPacket& data = event.getPacket();
        if (!data.empty())
        {
            data.rpos(0);

            ObjectGuid guid;
            data >> guid;
            if (guid != bot->GetObjectGuid())
            {
                return false;
            }

            uint32 received, created, isShowChatMessage, slotId, itemId, suffixFactor, count;
            uint32 itemRandomPropertyId;
            //uint32 invCount;
            uint8 bagSlot;

            data >> received;                               // 0=looted, 1=from npc
            data >> created;                                // 0=received, 1=created
            data >> isShowChatMessage;                                      // IsShowChatMessage
            data >> bagSlot;
            // item slot, but when added to stack: 0xFFFFFFFF
            data >> slotId;
            data >> itemId;
            data >> suffixFactor;
            data >> itemRandomPropertyId;
            data >> count;
            // data >> invCount; // [-ZERO] count of items in inventory

            ItemQualifier itemQualifier(itemId, (int32)itemRandomPropertyId);
            const ItemPrototype* itemProto = itemQualifier.GetProto();
            if (itemProto && (itemProto->Class == ItemClass::ITEM_CLASS_WEAPON || 
                              itemProto->Class == ItemClass::ITEM_CLASS_ARMOR ||
                              itemProto->Class == ItemClass::ITEM_CLASS_CONTAINER ||
                              itemProto->Class == ItemClass::ITEM_CLASS_QUIVER))
            {
                valid = true;
            }
        }

        if (!valid)
        {
            return false;
        }
    }

    // During a cast or a stun weapons come off but nothing goes on: two hunters shot on with their two-handers in the bags (2026-12-27).
    if (bot->IsNonMeleeSpellCasted(false) || bot->IsStunned())
        return false;

    Item* oldMainhand = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
    Item* oldOffhand = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
        
    if (oldMainhand)
        UnequipAction::UnequipItem(ai, bot, oldMainhand, true);
    if (oldOffhand)
        UnequipAction::UnequipItem(ai, bot, oldOffhand, true);

    context->ClearExpiredValues("item usage"); // All of them, also the one made a moment ago for the loot: it was against what the hands held.

    std::list<Item*> items;

    FindItemUsageVisitor visitor(bot, ItemUsage::ITEM_USAGE_EQUIP);
    ai->InventoryIterateItems(&visitor, IterateItemsMask::ITERATE_ITEMS_IN_BAGS);
    visitor.SetUsage(ItemUsage::ITEM_USAGE_BAD_EQUIP);
    ai->InventoryIterateItems(&visitor, IterateItemsMask::ITERATE_ITEMS_IN_BAGS);
    items = visitor.GetResult();

    bool didEquip = false;

    // Both hands are empty now, and what a spec has no use for only goes into an empty one: a grey mace that came first kept a far better axe
    // out, which was then sold (Qumollo, 2026-12-27). So a main hand weapon only comes first if none of those, and no two-hander, is better.
    // A protection warrior's off hand is for the shield, so there the best weapon comes first: after a Flail for the main hand a better mace
    // went into the off hand, and back into the bags for the shield (Doriott and Usayau, 2026-12-28).
    const uint32 specId = sRandomItemMgr.GetPlayerSpecId(bot);
    const bool shieldOnly = bot->getClass() == CLASS_WARRIOR && sRandomItemMgr.GetPlayerSpecName(bot) == "prot";

    // Poor and common weapons don't take the place of what it held of a better quality (the user's rule, 2026-12-31).
    const auto isBetterKind = [](Item* item) { return item && !ItemUsageValue::IsPlain(item->GetProto()); };
    uint32 bestPlain = 0;
    for (Item* item : items)
        if (item->GetProto()->Class == ITEM_CLASS_WEAPON && !item->GetProto()->IsRangedWeapon() && !isBetterKind(item))
            bestPlain = std::max(bestPlain, sRandomItemMgr.ItemStatWeight(bot, item));
    const bool mainKept = ItemUsageValue::KeepsPlaceFromPlain(bot, oldMainhand, bestPlain);
    const bool offKept = ItemUsageValue::KeepsPlaceFromPlain(bot, oldOffhand, bestPlain);
    const uint32 worn = mainKept + offKept;
    const bool heldTwoHander = oldMainhand && oldMainhand->GetProto()->InventoryType == INVTYPE_2HWEAPON;
    const auto isPlainRival = [&](Item* item)
    {
        ItemPrototype const* proto = item->GetProto();
        if (!worn || !ItemUsageValue::IsPlain(proto) || ItemUsageValue::MustEquipForQuest(proto, bot))
            return false;

        switch (proto->InventoryType)
        {
            // Without these one built to tank could not carry a shield.
            case INVTYPE_SHIELD: return !shieldOnly || (offKept && oldOffhand->GetProto()->InventoryType == INVTYPE_SHIELD);
            case INVTYPE_WEAPON:
            case INVTYPE_WEAPONMAINHAND: return !shieldOnly || !heldTwoHander;
            case INVTYPE_WEAPONOFFHAND:
            case INVTYPE_HOLDABLE:
            case INVTYPE_2HWEAPON: return true;
            default: return false;
        }
    };
    items.remove_if([&](Item* item) { return isPlainRival(item) && (worn == 2 || heldTwoHander || item->GetProto()->InventoryType == INVTYPE_2HWEAPON); });

    // With both a weapon and a shield to take its place a healer puts the two-hander away, with one of them it does not.
    if (heldTwoHander && mainKept && ItemUsageValue::HealsWithShield(bot) && !ItemUsageValue::MustEquipForQuest(oldMainhand->GetProto(), bot))
    {
        const std::vector<Item*> pair = ItemUsageValue::BestWeaponAndShield(bot, items, oldMainhand);
        items.remove_if([&](Item* item)
        {
            if (ItemUsageValue::MustEquipForQuest(item->GetProto(), bot) || std::find(pair.begin(), pair.end(), item) != pair.end())
                return false;

            switch (item->GetProto()->InventoryType)
            {
                case INVTYPE_2HWEAPON: return !pair.empty();
                case INVTYPE_WEAPON:
                case INVTYPE_WEAPONMAINHAND:
                case INVTYPE_WEAPONOFFHAND:
                case INVTYPE_HOLDABLE:
                case INVTYPE_SHIELD: return true;
                default: return false;
            }
        });
    }
    // By the scores a holy paladin's two-hander won for a point of stamina, and the shield came off (Catherly, 2026-12-31). A weapon for one
    // hand comes first, unless that one is common and the two-hander is not.
    else if (bot->getClass() == CLASS_PALADIN && ItemUsageValue::HealsWithShield(bot))
    {
        const auto isTwoHander = [&](Item* item) { return item->GetProto()->InventoryType == INVTYPE_2HWEAPON && !ItemUsageValue::MustEquipForQuest(item->GetProto(), bot); };
        const bool betterTwoHander = std::any_of(items.begin(), items.end(), [&](Item* item) { return isTwoHander(item) && isBetterKind(item) && !item->IsBroken(); });
        const bool hasOneHander = std::any_of(items.begin(), items.end(), [&](Item* item)
        {
            return item->GetProto()->InventoryType != INVTYPE_SHIELD && !item->IsBroken() && ItemUsageValue::IsShieldOrItsWeapon(bot, item->GetProto()) && (isBetterKind(item) || !betterTwoHander);
        });
        if (hasOneHander)
            items.remove_if(isTwoHander);
    }

    // What is left of them goes after the one worn, and into the main hand first only where that one still has the other hand.
    const uint32 wornWeight = worn == 1 ? sRandomItemMgr.ItemStatWeight(bot, mainKept ? oldMainhand : oldOffhand) : 0;
    const uint32 betterOneHanders = std::count_if(items.begin(), items.end(), [&](Item* item) { return isBetterKind(item) && item->GetProto()->InventoryType == INVTYPE_WEAPON; });
    const bool plainFirst = !mainKept || (bot->CanDualWield() && betterOneHanders < 2);
    const auto weightOf = [&](Item* item)
    {
        const uint32 weight = sRandomItemMgr.ItemStatWeight(bot, item);
        return isPlainRival(item) ? std::min(weight, wornWeight ? wornWeight - 1 : 0) : weight;
    };

    uint32 bestRival = 0;
    for (Item* item : items)
        if (item->GetProto()->Class == ITEM_CLASS_WEAPON && !item->GetProto()->IsRangedWeapon() &&
            (item->GetProto()->InventoryType == INVTYPE_2HWEAPON || !sRandomItemMgr.ShouldEquipWeaponForSpec(bot->getClass(), specId, item->GetProto())))
            bestRival = std::max(bestRival, weightOf(item));

    items.sort([&, plr = bot](Item* i, Item* j) {
        const auto goesFirst = [&](Item* item) { return !shieldOnly && item->GetProto()->InventoryType == INVTYPE_WEAPONMAINHAND && weightOf(item) >= bestRival && (plainFirst || !isPlainRival(item)); };
        const bool iMain = goesFirst(i);
        const bool jMain = goesFirst(j);

        if (iMain != jMain)
            return iMain; // mainhand comes first

        const uint32 iWeight = weightOf(i), jWeight = weightOf(j);
        if (iWeight != jWeight)
            return iWeight > jWeight;

        const uint32 iOwn = sRandomItemMgr.ItemStatWeight(plr, i), jOwn = sRandomItemMgr.ItemStatWeight(plr, j);
        if (iOwn != jOwn)
            return iOwn > jOwn;

        if (i->GetProto()->Quality != j->GetProto()->Quality)
            return i->GetProto()->Quality > j->GetProto()->Quality;

        return ItemUsageValue::IsFasterForTank(plr, i->GetProto(), j->GetProto()); });

    if (ItemUsageValue::WantsTwoWeapons(bot))
    {
        const std::vector<Item*> arms = ItemUsageValue::BestArms(bot, items, worn);
        const bool forQuest = std::any_of(items.begin(), items.end(), [&](Item* item) { return ItemUsageValue::MustEquipForQuest(item->GetProto(), bot); });
        if (!arms.empty() && !forQuest)
        {
            items.remove_if([](Item* item)
            {
                switch (item->GetProto()->InventoryType)
                {
                    case INVTYPE_WEAPON:
                    case INVTYPE_WEAPONMAINHAND:
                    case INVTYPE_WEAPONOFFHAND:
                    case INVTYPE_2HWEAPON:
                    case INVTYPE_SHIELD:
                    case INVTYPE_HOLDABLE: return true;
                    default: return false;
                }
            });
            items.insert(items.begin(), arms.begin(), arms.end());
        }
    }

    for (auto& item : items)
    {
#ifdef MANGOSBOT_TWO
        if (item->GetProto()->Class == ITEM_CLASS_GLYPH)
            continue;
#endif

        ItemUsage usage = AI_VALUE2(ItemUsage, "item usage", ItemQualifier(item).GetQualifier());
        if (usage == ItemUsage::ITEM_USAGE_EQUIP || usage == ItemUsage::ITEM_USAGE_BAD_EQUIP)
        {
            sLog.outDetail("Bot #%d <%s> auto equips item %d (%s)", bot->GetGUIDLow(), bot->GetName(), item->GetProto()->ItemId, usage == ItemUsage::ITEM_USAGE_EQUIP ? "better than current" : usage == ItemUsage::ITEM_USAGE_BAD_EQUIP ? "wrong item but empty slot" : "");
            ai->TellDebug(ai->GetMaster(), "Equipping: " + chat->formatItem(item) + " - " + ItemUsageValue::ReasonForNeed(usage, item, 1, bot), "debug equip");

            EquipItem(ai, GetMaster(), item, item == oldMainhand || item == oldOffhand);  
            didEquip = true;

            // auto enchant if cheat is turned on
            if (sPlayerbotAIConfig.autoEnchantUpgradeLoot && !item->GetEnchantmentId(EnchantmentSlot(0)))
                EnchantItem(item); 
        }
    }

    // Check if main-hand has higher top-end damage than off-hand
    // Not for one built to tank and without a shield as yet: its main hand is the better or faster one, see IsFasterForTank.
    if (didEquip && bot->CanDualWield() && !(bot->getClass() == CLASS_WARRIOR && sRandomItemMgr.GetPlayerSpecName(bot) == "prot"))
    {
        Item* mh = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
        Item* oh = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);

        if (mh && oh
            && mh->GetProto()->Class == ITEM_CLASS_WEAPON
            && oh->GetProto()->Class == ITEM_CLASS_WEAPON
            && mh->GetProto()->InventoryType != INVTYPE_2HWEAPON)
        {
            float mhMaxDmg = mh->GetProto()->Damage[0].DamageMax;
            float ohMaxDmg = oh->GetProto()->Damage[0].DamageMax;

            if (ohMaxDmg > mhMaxDmg)
            {
                uint16 srcPos = ((INVENTORY_SLOT_BAG_0 << 8) | EQUIPMENT_SLOT_MAINHAND);
                uint16 dstPos = ((INVENTORY_SLOT_BAG_0 << 8) | EQUIPMENT_SLOT_OFFHAND);
                bot->SwapItem(srcPos, dstPos);

                sLog.outDetail("Bot #%d <%s> swapped MH/OH weapons to put higher top-end damage (%.1f) in main hand",
                    bot->GetGUIDLow(), bot->GetName(), ohMaxDmg);
            }
        }
    }

    return didEquip;
}


