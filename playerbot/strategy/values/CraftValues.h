#pragma once
#include "playerbot/strategy/Value.h"
#include "playerbot/strategy/NamedObjectContext.h"
#include "playerbot/TradeWork.h"

namespace ai
{
    class CraftData
    {
    public:
        CraftData() : itemId(0) {}

        CraftData(const CraftData& other) : itemId(other.itemId)
        {
            required.insert(other.required.begin(), other.required.end());
            obtained.insert(other.obtained.begin(), other.obtained.end());
        }

        bool IsEmpty() { return itemId == 0; }
        void Reset() { itemId = 0; }
        bool IsRequired(uint32 item) { return required.find(item) != required.end(); }

        bool IsFulfilled()
        {
            for (std::map<uint32, int>::iterator i = required.begin(); i != required.end(); ++i)
            {
                uint32 item = i->first;
                if (obtained[item] < i->second)
                    return false;
            }

            return true;
        }

        void AddObtained(uint32 itemId, uint32 count)
        {
            if (IsRequired(itemId))
            {
                obtained[itemId] += count;
            }
        }

        void Crafted(uint32 count)
        {
            for (std::map<uint32, int>::iterator i = required.begin(); i != required.end(); ++i)
            {
                uint32 item = i->first;
                if (obtained[item] >= required[item] * (int)count)
                {
                    obtained[item] -= required[item] * (int)count;
                }
            }
        }

    public:
        uint32 itemId;
        std::map<uint32, int> required, obtained;
    };

    class CraftValue : public ManualSetValue<CraftData&>
    {
    public:
        CraftValue(PlayerbotAI* ai, std::string name = "craft") : ManualSetValue<CraftData&>(ai, data, name) {}

    private:
        CraftData data;
    };

    class CraftSpellsValue : public CalculatedValue<std::vector<uint32>> //All crafting spells
    {
    public:
        CraftSpellsValue(PlayerbotAI* ai, std::string name = "craft spells", int checkInterval = 10) : CalculatedValue<std::vector<uint32>>(ai, name, checkInterval) {}
        virtual std::vector<uint32> Calculate() override;
    };

    class EnchantSpellsValue : public CalculatedValue<std::vector<uint32>> //All enchanting spells
    {
    public:
        EnchantSpellsValue(PlayerbotAI* ai, std::string name = "enchant spells", int checkInterval = 10) : CalculatedValue<std::vector<uint32>>(ai, name, checkInterval) {}
        virtual std::vector<uint32> Calculate() override;
    };

    typedef std::map<uint32, uint32> ItemCounts;

    // What an enchanter could use now, and how many: for a rod, for better enchants on what it wears, and to raise its skill
    class EnchantingWantedValue : public CalculatedValue<ItemCounts>
    {
    public:
        EnchantingWantedValue(PlayerbotAI* ai) : CalculatedValue<ItemCounts>(ai, "enchanting wanted", 10) {}
        virtual ItemCounts Calculate() override;
    };

    // The same for a tailor, see TradeWork
    class TradeMaterialsValue : public CalculatedValue<ItemCounts>
    {
    public:
        TradeMaterialsValue(PlayerbotAI* ai) : CalculatedValue<ItemCounts>(ai, "trade materials", 10) {}
        virtual ItemCounts Calculate() override { return TradeWork::MaterialsWanted(bot); }
        virtual std::string Format() override
        {
            std::ostringstream out;
            for (auto const& [item, count] : value)
                out << item << "x" << count << " ";
            return out.str();
        }
    };

    class TradeUsesValue : public CalculatedValue<std::set<uint32>>
    {
    public:
        TradeUsesValue(PlayerbotAI* ai) : CalculatedValue<std::set<uint32>>(ai, "trade uses", 60) {}
        virtual std::set<uint32> Calculate() override { return TradeWork::MaterialsUsed(bot); }
    };

    // Where a tailor or a miner goes for its trade now, if anywhere
    class TradePlanValue : public CalculatedValue<TradeWork::Plan>
    {
    public:
        TradePlanValue(PlayerbotAI* ai) : CalculatedValue<TradeWork::Plan>(ai, "trade plan", 30) {}
        virtual TradeWork::Plan Calculate() override { return TradeWork::PlanOf(bot); }
        virtual std::string Format() override
        {
            static char const* const names[] = { "none", "lesson", "vendor", "forge", "mine", "hunt", "herb" };
            std::ostringstream out;
            out << names[uint8(value.errand)] << " for recipe " << value.recipe << ":";
            for (int32 entry : value.entries)
                out << " " << entry;
            return out.str();
        }
    };

    class HasReagentsForValue : public Uint32CalculatedValue, public Qualified //Does the bot have reagents to cast this craft spell?
    {
    public:
        HasReagentsForValue(PlayerbotAI* ai, std::string name = "has reagents for", int checkInterval = 1) : Uint32CalculatedValue(ai, name, checkInterval), Qualified() {}
        virtual uint32 Calculate() override;
    };

    class CanCraftSpellValue : public BoolCalculatedValue, public Qualified
    {
    public:
        CanCraftSpellValue(PlayerbotAI* ai, std::string name = "can craft spell", int checkInterval = 10) : BoolCalculatedValue(ai, name, checkInterval), Qualified() {}
        virtual bool Calculate() override;
    };

    class ShouldCraftSpellValue : public BoolCalculatedValue, public Qualified
    {
    public:
        ShouldCraftSpellValue(PlayerbotAI* ai, std::string name = "should craft spell", int checkInterval = 10) : BoolCalculatedValue(ai, name, checkInterval), Qualified() {}
        virtual bool Calculate() override;
        static bool SpellGivesSkillUp(uint32 spellId, Player* bot);
    };
}