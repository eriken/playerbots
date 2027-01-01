#pragma once

#include "Common.h"
#include <map>
#include <vector>

class Player;
class Item;
struct SpellEntry;

namespace ai
{
    class WorldPosition;

    // Tailors and miners raise their skill with cloth, thread and ore of their own (the user's wish, 2027-01-01). Until then no bot made
    // anything but bandages, poisons and enchantments, and all tailors stood at a skill of 1. One hour in three goes to the trade: to
    // the trainer, for thread, to where cloth drops, to veins they can mine, and to a forge.
    class TradeWork
    {
    public:
        enum class Errand : uint8 { None, Lesson, Vendor, Forge, Mine, Hunt };

        struct Plan
        {
            Errand errand = Errand::None;
            std::vector<int32> entries; // Where to go for it: creatures, or veins (negative)
        };

        static constexpr uint32 ROBES_OF_ARCANA = 5770;

        // A tailor's or a miner's recipe: it takes its materials, also from bots that cheat with items.
        static bool IsRecipe(SpellEntry const* spell);
        // Linen, wool, silk and mageweave; any ore that is smelted.
        static bool IsCloth(uint32 itemId);
        static bool IsOre(uint32 itemId);
        // What others look for in the auction house: cloth, and bars. Sold there however little it is worth.
        static bool IsForAuction(uint32 itemId);

        // What a bot is to have of each material for what it makes next.
        static std::map<uint32, uint32> MaterialsWanted(Player* bot);
        static uint32 Wanted(Player* bot, uint32 itemId);
        // Cloth, bolts and ore it has a use for, now or later.
        static bool IsKept(Player* bot, uint32 itemId);

        // What it can make right now, with what is in its bags.
        static uint32 SpellToMake(Player* bot);
        static uint32 SpellToSmelt(Player* bot);
        static WorldPosition ForgeNear(Player* bot);

        static Plan PlanOf(Player* bot);
        static std::vector<WorldPosition> VeinsNear(Player* bot, std::vector<int32> const& entries, float range);
        // What it came to this trainer or vendor for, as the name of the action, if anything.
        static std::string ActionAt(Player* bot, uint32 entry);
        // A creature it kills for cloth or the pattern, whether that gives experience or not.
        static bool IsHunted(Player* bot, uint32 entry);
        static bool HuntedInSight(Player* bot);
    };
}
