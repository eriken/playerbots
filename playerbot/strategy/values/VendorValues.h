#pragma once

#include "playerbot/strategy/Value.h"
#include "playerbot/strategy/NamedObjectContext.h"

class PlayerbotAI;

namespace ai
{      
    //                              itemId, entry
    typedef std::unordered_multimap<uint32, int32> VendorMap;

    //Returns the vendor map of all entries
    class VendorMapValue : public SingleCalculatedValue<VendorMap*>
    {
    public:
        VendorMapValue(PlayerbotAI* ai) : SingleCalculatedValue(ai, "vendor map") {}

        virtual VendorMap* Calculate() override;
#ifdef GenerateBotHelp
        virtual std::string GetHelpName() { return "vendor map"; } //Must equal iternal name
        virtual std::string GetHelpTypeName() { return "item"; }
        virtual std::string GetHelpDescription()
        {
            return "This value returns all creatures and game objects and the items they sell.";
        }
        virtual std::vector<std::string> GetUsedValues() { return {  }; }
#endif 
    };

    //Returns the entries that sell a specific item
    class ItemVendorListValue : public SingleCalculatedValue<std::list<int32>>, public Qualified
    {
    public:
        ItemVendorListValue(PlayerbotAI* ai) : SingleCalculatedValue(ai, "item vendor list"), Qualified() {}

        virtual std::list<int32> Calculate() override;

#ifdef GenerateBotHelp
        virtual std::string GetHelpName() { return "item vendor list"; } //Must equal iternal name
        virtual std::string GetHelpTypeName() { return "item"; }
        virtual std::string GetHelpDescription()
        {
            return "This value returns all vendors that sell a specific item.";
        }
        virtual std::vector<std::string> GetUsedValues() { return { "vendor map" }; }
#endif 
    };

    // The vendors who sell a bow, gun or crossbow that a rogue or warrior without one can use and pay for.
    class RangedVendorsValue : public CalculatedValue<std::vector<int32>>
    {
    public:
        RangedVendorsValue(PlayerbotAI* ai) : CalculatedValue<std::vector<int32>>(ai, "ranged vendors", 30) {}
        virtual std::vector<int32> Calculate() override;

    private:
        // And, for one that fights one-handed with nothing of use in the other hand, a shield or a second weapon.
        std::vector<int32> ForOffhand();
    };

    // The flight masters around who can teach the bot a flight point.
    class NewFlightMastersValue : public CalculatedValue<std::vector<int32>>
    {
    public:
        NewFlightMastersValue(PlayerbotAI* ai) : CalculatedValue<std::vector<int32>>(ai, "new flight masters", 30) {}
        virtual std::vector<int32> Calculate() override;
    };

    // The vendors who sell the best arrows or bullets a bot can use and pay for, once it runs low, and the powder for Vanish.
    class AmmoVendorsValue : public CalculatedValue<std::vector<int32>>
    {
    public:
        AmmoVendorsValue(PlayerbotAI* ai) : CalculatedValue<std::vector<int32>>(ai, "ammo vendors", 30) {}
        virtual std::vector<int32> Calculate() override;

    private:
        // Food and drink come first, when there are none left.
        std::vector<int32> ForMeals();
        std::vector<int32> ForPoison();
        std::vector<int32> ForRod();
        std::vector<int32> ForLocks();
        std::vector<int32> ForWeapon();
    };

    class VendorHasUsefulItemValue : public BoolCalculatedValue, public Qualified
    {
    public:
        VendorHasUsefulItemValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "vendor has useful item",2), Qualified() {}
        virtual bool Calculate() override;

#ifdef GenerateBotHelp
        virtual std::string GetHelpName() { return "vendor has useful item"; } //Must equal iternal name
        virtual std::string GetHelpTypeName() { return "item"; }
        virtual std::string GetHelpDescription()
        {
            return "This value returns true if the specified vendor sells a usefull item.";
        }
        virtual std::vector<std::string> GetUsedValues() { return { "item usage" }; }
#endif 
    };
}

