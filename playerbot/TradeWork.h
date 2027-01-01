#pragma once

#include "Common.h"
#include <map>
#include <set>
#include <vector>

class Player;
class Item;
struct SpellEntry;

namespace ai
{
    class WorldPosition;

    // Tailors and miners raise their skill with cloth, thread and ore of their own (the user's wish, 2027-01-01). Until then no bot made
    // anything but bandages, poisons and enchantments, and all tailors stood at a skill of 1. One hour in three goes to the trade: to
    // the trainer, for thread, to where cloth drops, to veins they can mine, and to a forge. Since 2027-01-02 smiths, leatherworkers,
    // alchemists and engineers too: what teaches most for the least, and back from there to the ore, the herb or the hide it takes.
    class TradeWork
    {
    public:
        enum class Errand : uint8 { None, Lesson, Vendor, Forge, Mine, Hunt, Herb };

        struct Plan
        {
            Errand errand = Errand::None;
            std::vector<int32> entries; // Where to go for it: creatures, or veins (negative)
            uint32 recipe = 0; // What it works towards
        };

        static constexpr uint32 ROBES_OF_ARCANA = 5770;

        // A recipe of one of the crafts, or for smelting: it takes its materials, also from bots that cheat with items.
        static bool IsRecipe(SpellEntry const* spell);
        // Linen, wool, silk and mageweave; any ore that is smelted.
        static bool IsCloth(uint32 itemId);
        static bool IsOre(uint32 itemId);
        // What others look for in the auction house: cloth, and bars. Sold there however little it is worth.
        static bool IsForAuction(uint32 itemId);

        // What a bot is to have of each material for what it makes next.
        static std::map<uint32, uint32> MaterialsWanted(Player* bot);
        // All that goes into the recipes that still teach it something.
        static std::set<uint32> MaterialsUsed(Player* bot);
        static uint32 Wanted(Player* bot, uint32 itemId);
        // What it has a use for, now or later.
        static bool IsKept(Player* bot, uint32 itemId);

        // What it can make right now, with what is in its bags: anywhere, or at the forge or anvil close by.
        static uint32 SpellToMake(Player* bot);
        static uint32 SpellAtFocus(Player* bot, WorldPosition* place = nullptr);
        static WorldPosition FocusNear(Player* bot, uint32 focus);

        // Unlearns a profession with all its recipes.
        static void Forget(Player* bot, uint32 skill);

        static Plan PlanOf(Player* bot);
        static std::vector<WorldPosition> VeinsNear(Player* bot, std::vector<int32> const& entries, float range);
        // What it came to this trainer or vendor for, as the name of the action, if anything.
        static std::string ActionAt(Player* bot, uint32 entry);
        // A creature it kills for cloth or the pattern, whether that gives experience or not.
        static bool IsHunted(Player* bot, uint32 entry);
        static bool HuntedInSight(Player* bot);
        // A vein or an herb it came for, whether that teaches it anything or not.
        static bool IsGathered(Player* bot, int32 entry);
    };
}
