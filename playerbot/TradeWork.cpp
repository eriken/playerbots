#include "playerbot/playerbot.h"
#include "TradeWork.h"
#include "TravelMgr.h"
#include "TripDanger.h"
#include "RandomPlayerbotMgr.h"
#include "ServerFacade.h"
#include "strategy/values/ItemUsageValue.h"
#include "strategy/values/SharedValueContext.h"
#include "strategy/values/TrainerValues.h"
#include "strategy/values/BudgetValues.h"
#include "strategy/values/CraftValues.h"
#include "strategy/values/LootValues.h"

#include "AI/ScriptDevAI/include/sc_grid_searchers.h"

#include <functional>

using namespace ai;

namespace
{
    constexpr uint32 ROBES_RECIPE = 6692, ROBES_PATTERN = 5773, ROBES_SKILL = 150;
    constexpr uint32 FORGE_FOCUS = 3, MINING_PICK = 2901, SKINNING_KNIFE = 7005;
    constexpr uint32 GATHERING_ENOUGH = 175; // By then it can take what grows where it quests
    // In this order: a bot with two of them works at the first. Enchanting has its own ways, see ItemUsageValue.
    constexpr uint32 CRAFTS[] = { SKILL_TAILORING, SKILL_BLACKSMITHING, SKILL_LEATHERWORKING, SKILL_ALCHEMY, SKILL_ENGINEERING };
    constexpr uint32 MOST_STEPS = 4; // From ore to bar to bronze to tube
    constexpr uint32 HOURS = 3; // One of these for the trade

    SkillLineAbilityEntry const* AbilityOf(uint32 spellId, uint32 skill)
    {
        SkillLineAbilityMapBounds bounds = sSpellMgr.GetSkillLineAbilityMapBoundsBySpellId(spellId);
        for (auto ability = bounds.first; ability != bounds.second; ++ability)
            if (ability->second->skillId == skill)
                return ability->second;
        return nullptr;
    }

    bool MakesItem(SpellEntry const* spell)
    {
        return spell && spell->Effect[0] == SPELL_EFFECT_CREATE_ITEM && spell->EffectItemType[0] && spell->Reagent[0] > 0;
    }

    // Ore -> the recipe that smelts it alone into bars
    std::map<uint32, uint32> const& SmeltedOres()
    {
        static const std::map<uint32, uint32> ores = []()
        {
            std::map<uint32, uint32> found;
            SkillLineAbilityMapBounds bounds = sSpellMgr.GetSkillLineAbilityMapBoundsBySkillId(SKILL_MINING);
            for (auto ability = bounds.first; ability != bounds.second; ++ability)
            {
                SpellEntry const* spell = sSpellTemplate.LookupEntry<SpellEntry>(ability->second->spellId);
                if (MakesItem(spell) && spell->RequiresSpellFocus == FORGE_FOCUS && spell->Reagent[1] <= 0 && spell->ReagentCount[0] == 1)
                    found[spell->Reagent[0]] = spell->Id;
            }
            return found;
        }();
        return ores;
    }

    // How likely one more raises the skill: orange, yellow, green, gray.
    float ChanceToLearn(Player* bot, uint32 spellId, uint32 skill)
    {
        SkillLineAbilityEntry const* ability = AbilityOf(spellId, skill);
        const uint32 value = bot->GetSkillValuePure(skill);
        if (!ability || value >= bot->GetSkillMaxPure(skill) || value >= ability->max_value)
            return 0.0f;
        return value < ability->min_value ? 1.0f : value < (ability->min_value + ability->max_value) / 2 ? 0.75f : 0.25f;
    }

    uint32 Skill(Player* bot, uint32 skill) { return bot->HasSkill(skill) ? bot->GetSkillValuePure(skill) : 0; }

    // Its own master, and no guest in a group: the others don't wait for it.
    bool IsFree(Player* bot)
    {
        PlayerbotAI* ai = bot->GetPlayerbotAI();
        return ai && !bot->GetGroup() && !ai->HasActivePlayerMaster();
    }

    uint32 CraftOf(Player* bot)
    {
        for (uint32 craft : CRAFTS)
            if (Skill(bot, craft))
                return craft;
        return 0;
    }

    // Item -> the recipes that make it: bolts, bars, bronze, cured hides, blasting powder. None that takes days to be ready again.
    std::map<uint32, std::vector<SpellEntry const*>> const& Makers()
    {
        static const std::map<uint32, std::vector<SpellEntry const*>> makers = []()
        {
            std::map<uint32, std::vector<SpellEntry const*>> found;
            for (uint32 id = 0; id < sSpellTemplate.GetMaxEntry(); ++id)
            {
                SpellEntry const* spell = sSpellTemplate.LookupEntry<SpellEntry>(id);
                if (MakesItem(spell) && TradeWork::IsRecipe(spell) && !spell->RecoveryTime && !spell->CategoryRecoveryTime)
                    found[spell->EffectItemType[0]].push_back(spell);
            }
            return found;
        }();
        return makers;
    }

    std::set<uint32> const& CreaturesOutside()
    {
        static const std::set<uint32> outside = []()
        {
            std::set<uint32> found;
            for (CreatureDataPair const* pair : WorldPosition().getCreaturesNear())
                if (pair->second.mapid <= 1)
                    for (CreatureInfo const* info : TripDanger::SpawnsOf(*pair))
                        found.insert(info->Entry);
            return found;
        }();
        return outside;
    }

    // Where a material comes from: a vein or an herb (negative), or a creature to skin, and the skill that takes.
    struct Place { int32 entry; uint32 skill, required, level; };

    std::map<uint32, std::vector<Place>> const& PlacesToGather()
    {
        static const std::map<uint32, std::vector<Place>> places = []()
        {
            std::map<uint32, std::vector<Place>> found;
            auto add = [&found](LootTemplateAccess const* loot, Place place, float least)
            {
                if (!loot)
                    return;
                auto look = [&](LootStoreItemList const& items)
                {
                    for (LootStoreItem const& item : items)
                        if (!item.needs_quest && item.mincountOrRef > 0 && item.chance >= least)
                            found[item.itemid].push_back(place);
                };
                look(loot->Entries);
                for (auto const& group : loot->Groups) // Leather and hides
                    look(group.ExplicitlyChanced);
            };

            for (uint32 id = 0; id < sGOStorage.GetMaxEntry(); ++id)
            {
                GameObjectInfo const* info = sGOStorage.LookupEntry<GameObjectInfo>(id);
                LockEntry const* lock = info && info->type == GAMEOBJECT_TYPE_CHEST ? sLockStore.LookupEntry(info->GetLockId()) : nullptr;
                for (int i = 0; lock && i < 8; ++i)
                    if (lock->Type[i] == LOCK_KEY_SKILL)
                        if (const uint32 skill = SkillByLockType(LockType(lock->Index[i])); skill == SKILL_MINING || skill == SKILL_HERBALISM)
                            add(DropMapValue::GetLootTemplate(ObjectGuid(HIGHGUID_GAMEOBJECT, id, uint32(1)), LOOT_CORPSE), { -int32(id), skill, std::max(1u, lock->Skill[i]), 0 }, 20.0f);
            }

            for (uint32 id : CreaturesOutside())
                if (CreatureInfo const* info = ObjectMgr::GetCreatureTemplate(id); info && info->SkinningLootId && info->Rank == CREATURE_ELITE_NORMAL && info->GetRequiredLootSkill() == SKILL_SKINNING)
                {
                    const uint32 level = info->MaxLevel;
                    add(DropMapValue::GetLootTemplate(ObjectGuid(HIGHGUID_UNIT, id, uint32(1)), LOOT_SKINNING), { int32(id), SKILL_SKINNING, level < 10 ? 1 : level < 20 ? (level - 10) * 10 : level * 5, level }, 20.0f);
                }
            return found;
        }();
        return places;
    }

    // Those of them it has the skill, the tool and the level for.
    std::vector<int32> ToGather(Player* bot, uint32 itemId, uint32 ofSkill = 0)
    {
        std::vector<int32> entries;
        auto found = PlacesToGather().find(itemId);
        if (found == PlacesToGather().end())
            return entries;
        for (Place const& place : found->second)
            if ((!ofSkill || place.skill == ofSkill) && bot->HasSkill(place.skill) && bot->GetSkillValue(place.skill) >= place.required && place.level <= bot->GetLevel() &&
                (place.skill == SKILL_HERBALISM || bot->HasItemCount(place.skill == SKILL_MINING ? MINING_PICK : SKINNING_KNIFE, 1)))
                entries.push_back(place.entry);
        return entries;
    }

    bool CanGather(Player* bot, uint32 itemId)
    {
        return !ToGather(bot, itemId).empty();
    }

    enum class Source : uint8 { None, Cloth, Gathered, Made, Vendor };
    float PriceOf(Player* bot, uint32 itemId, uint32 count, uint32 steps);

    // What one of it costs, tools not counted, or less than nothing if it has no way to all of it.
    float PriceToMake(Player* bot, SpellEntry const* spell, uint32 steps)
    {
        float price = 0.0f;
        for (uint32 i = 0; i < MAX_SPELL_REAGENTS; ++i)
            if (spell->Reagent[i] > 0)
            {
                const float part = PriceOf(bot, spell->Reagent[i], spell->ReagentCount[i], steps);
                if (part < 0.0f)
                    return -1.0f;
                price += part;
            }
        return price / std::max(1, spell->EffectBasePoints[0] + 1);
    }

    Source SourceOf(Player* bot, uint32 itemId, SpellEntry const*& maker, uint32 steps = MOST_STEPS)
    {
        maker = nullptr;
        if (TradeWork::IsCloth(itemId))
            return Source::Cloth;
        if (CanGather(bot, itemId))
            return Source::Gathered;
        if (auto makers = Makers().find(itemId); steps && makers != Makers().end())
        {
            float least = 0.0f;
            for (SpellEntry const* spell : makers->second)
                if (bot->HasSpell(spell->Id))
                    if (const float price = PriceToMake(bot, spell, steps - 1); price >= 0.0f && (!maker || price < least))
                    {
                        maker = spell;
                        least = price;
                    }
            if (maker)
                return Source::Made;
        }
        ItemPrototype const* proto = sObjectMgr.GetItemPrototype(itemId);
        return proto && ItemUsageValue::IsItemSoldByAnyVendor(proto) ? Source::Vendor : Source::None;
    }

    float PriceOf(Player* bot, uint32 itemId, uint32 count, uint32 steps)
    {
        ItemPrototype const* proto = sObjectMgr.GetItemPrototype(itemId);
        if (!proto)
            return -1.0f;
        SpellEntry const* maker = nullptr;
        switch (SourceOf(bot, itemId, maker, steps))
        {
            case Source::Made: return PriceToMake(bot, maker, steps - 1) * count;
            case Source::Vendor: return float(proto->BuyPrice * count) / std::max<uint32>(1, proto->BuyCount);
            case Source::None: if (bot->GetItemCount(itemId) < count) return -1.0f; // Bought, or found
            default: return float(proto->SellPrice * count);
        }
    }

    // The hammer and the spanner. An engineer makes the spanner itself.
    bool HasTool(Player* bot, uint32 itemId) { return !itemId || bot->HasItemCount(itemId, 1); }
    bool CanGetTools(Player* bot, SpellEntry const* spell)
    {
        for (uint32 tool : spell->Totem)
            if (SpellEntry const* maker = nullptr; !HasTool(bot, tool) && SourceOf(bot, tool, maker) == Source::None)
                return false;
        return true;
    }

    struct Goal { SpellEntry const* recipe = nullptr; float chance = 0.0f; uint32 times = 0; };

    // What it works towards: a tailor's robes once it can make them, until then what raises its skill for the least money.
    Goal GoalOf(Player* bot)
    {
        Goal best;
        const uint32 craft = CraftOf(bot);
        if (!craft)
            return best;

        if (bot->HasSpell(ROBES_RECIPE) && bot->GetItemCount(TradeWork::ROBES_OF_ARCANA) < 2)
            return { sSpellTemplate.LookupEntry<SpellEntry>(ROBES_RECIPE), ChanceToLearn(bot, ROBES_RECIPE, SKILL_TAILORING), 1 };

        float least = 0.0f;
        for (auto const& [spellId, known] : bot->GetSpellMap())
        {
            SpellEntry const* spell = known.state != PLAYERSPELL_REMOVED && !known.disabled ? sSpellTemplate.LookupEntry<SpellEntry>(spellId) : nullptr;
            const float chance = MakesItem(spell) && !spell->RecoveryTime && !spell->CategoryRecoveryTime ? ChanceToLearn(bot, spellId, craft) : 0.0f;
            if (chance <= 0.0f || !CanGetTools(bot, spell))
                continue;

            // One of a kind, and it has that one.
            ItemPrototype const* product = sObjectMgr.GetItemPrototype(spell->EffectItemType[0]);
            if (!product || (product->MaxCount && bot->GetItemCount(product->ItemId, true) >= product->MaxCount))
                continue;

            const float price = PriceToMake(bot, spell, MOST_STEPS);
            if (price >= 0.0f && (!best.recipe || price / chance < least))
            {
                best = { spell, chance, craft == SKILL_TAILORING ? 10u : 5u };
                least = price / chance;
            }
        }

        // First the tool it lacks for that, if it makes it itself.
        if (best.recipe)
            for (uint32 tool : best.recipe->Totem)
                if (SpellEntry const* maker = nullptr; !HasTool(bot, tool) && SourceOf(bot, tool, maker) == Source::Made && std::none_of(std::begin(maker->Totem), std::end(maker->Totem), [&](uint32 other) { return !HasTool(bot, other); }))
                    return { maker, best.chance, 1 };
        return best;
    }

    // What it needs for so many of them, half-products and what goes into those included. Vendors' goods apart.
    void Need(Player* bot, uint32 itemId, uint32 count, std::map<uint32, uint32>& wanted, std::map<uint32, uint32>& goods, uint32 steps = MOST_STEPS)
    {
        SpellEntry const* maker = nullptr;
        const Source source = SourceOf(bot, itemId, maker, steps);
        if (source == Source::Vendor)
        {
            goods[itemId] += count;
            return;
        }

        const uint32 have = bot->GetItemCount(itemId), before = wanted[itemId];
        wanted[itemId] = source == Source::Made ? before + count : std::min(60u, before + count);
        if (source != Source::Made || before + count <= have)
            return;

        const uint32 made = std::max(1, maker->EffectBasePoints[0] + 1), times = (before + count - std::max(have, before) + made - 1) / made;
        for (uint32 i = 0; i < MAX_SPELL_REAGENTS; ++i)
            if (maker->Reagent[i] > 0)
                Need(bot, maker->Reagent[i], maker->ReagentCount[i] * times, wanted, goods, steps - 1);
    }

    // How much of it there is, from 0 to 1, counting what it can be made of. Vendors' goods are always there.
    float Cover(Player* bot, uint32 itemId, uint32 count, uint32 steps = MOST_STEPS)
    {
        SpellEntry const* maker = nullptr;
        const Source source = SourceOf(bot, itemId, maker, steps);
        const uint32 have = bot->GetItemCount(itemId);
        if (source == Source::Vendor || have >= count)
            return 1.0f;
        float cover = 0.0f;
        if (source == Source::Made)
        {
            cover = 1.0f;
            const uint32 made = std::max(1, maker->EffectBasePoints[0] + 1), times = (count - have + made - 1) / made;
            for (uint32 i = 0; i < MAX_SPELL_REAGENTS; ++i)
                if (maker->Reagent[i] > 0)
                    cover = std::min(cover, Cover(bot, maker->Reagent[i], maker->ReagentCount[i] * times, steps - 1));
        }
        return (have + cover * (count - have)) / count;
    }

    float Cover(Player* bot, Goal const& goal)
    {
        float cover = 1.0f;
        for (uint32 i = 0; i < MAX_SPELL_REAGENTS; ++i)
            if (goal.recipe->Reagent[i] > 0)
                cover = std::min(cover, Cover(bot, goal.recipe->Reagent[i], goal.recipe->ReagentCount[i] * goal.times));
        return cover;
    }

    bool CanMake(Player* bot, SpellEntry const* spell)
    {
        for (uint32 i = 0; i < MAX_SPELL_REAGENTS; ++i)
            if (spell->Reagent[i] > 0 && (!bot->HasItemCount(spell->Reagent[i], spell->ReagentCount[i]) || ItemUsageValue::IsNeededForQuest(bot, spell->Reagent[i], true)))
                return false;
        for (uint32 tool : spell->Totem)
            if (!HasTool(bot, tool))
                return false;
        ItemPosCountVec dest;
        return bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, spell->EffectItemType[0], 1) == EQUIP_ERR_OK;
    }

    // The thing itself, or else what it lacks for it and can make. Ruined Leather Scraps too, though it can also skin for the leather.
    SpellEntry const* NextStep(Player* bot, SpellEntry const* spell, uint32 times, uint32 steps = MOST_STEPS)
    {
        if (CanMake(bot, spell))
            return spell;
        for (uint32 i = 0; steps && i < MAX_SPELL_REAGENTS; ++i)
        {
            if (spell->Reagent[i] <= 0 || bot->GetItemCount(spell->Reagent[i]) >= spell->ReagentCount[i] * times)
                continue;
            if (auto makers = Makers().find(spell->Reagent[i]); makers != Makers().end())
                for (SpellEntry const* maker : makers->second)
                    if (bot->HasSpell(maker->Id))
                        if (SpellEntry const* step = NextStep(bot, maker, 1, steps - 1))
                            return step;
        }
        return nullptr;
    }

    SpellEntry const* NextStep(Player* bot)
    {
        const Goal goal = GoalOf(bot);
        return goal.recipe ? NextStep(bot, goal.recipe, goal.times) : nullptr;
    }

    // Creatures that are no match for it and drop the item often enough. In the open world only.
    std::vector<int32> DroppedBy(uint32 itemId, float leastChance)
    {
        static std::mutex lock;
        static std::map<uint32, std::vector<int32>> known;
        std::lock_guard<std::mutex> guard(lock);
        auto found = known.find(itemId);
        if (found != known.end())
            return found->second;

        std::set<uint32> const& outside = CreaturesOutside();
        std::vector<int32> entries;
        for (int32 entry : GAI_VALUE2(std::list<int32>, "item drop list", itemId))
        {
            CreatureInfo const* info = entry > 0 ? ObjectMgr::GetCreatureTemplate(entry) : nullptr;
            if (info && info->Rank == CREATURE_ELITE_NORMAL && outside.count(entry) &&
                GAI_VALUE2(float, "loot chance", std::to_string(entry) + " " + std::to_string(itemId)) >= leastChance)
                entries.push_back(entry);
        }
        return known[itemId] = entries;
    }

    std::vector<int32> ToHunt(Player* bot, uint32 itemId, float leastChance)
    {
        std::vector<int32> entries;
        for (int32 entry : DroppedBy(itemId, leastChance))
            if (ObjectMgr::GetCreatureTemplate(entry)->MaxLevel <= bot->GetLevel())
                entries.push_back(entry);
        return entries;
    }

    // Who stands at a forge, or an anvil, to travel to.
    std::vector<int32> PeopleAt(uint32 focus)
    {
        static const std::map<uint32, std::set<int32>> people = []()
        {
            std::map<uint32, std::set<int32>> found;
            for (GameObjectDataPair const* pair : WorldPosition().getGameObjectsNear())
            {
                GameObjectInfo const* info = ObjectMgr::GetGameObjectInfo(pair->second.id);
                if (pair->second.mapid > 1 || !info || info->type != GAMEOBJECT_TYPE_SPELL_FOCUS)
                    continue;
                for (CreatureDataPair const* near : WorldPosition(pair->second.mapid, pair->second.posX, pair->second.posY, pair->second.posZ).getCreaturesNear(20.0f))
                    for (CreatureInfo const* creature : TripDanger::SpawnsOf(*near))
                        if (creature->NpcFlags & (UNIT_NPC_FLAG_VENDOR | UNIT_NPC_FLAG_TRAINER | UNIT_NPC_FLAG_REPAIR))
                            found[info->spellFocus.focusId].insert(creature->Entry);
            }
            return found;
        }();
        auto at = people.find(focus);
        return at == people.end() ? std::vector<int32>() : std::vector<int32>(at->second.begin(), at->second.end());
    }

    // The veins it can mine and learns well from, or else those it still learns something from. Not only the best ones: at 75 that was
    // silver, which is rare, and the tin beside it was left out.
    std::vector<int32> Veins(Player* bot, uint32 ofSkill)
    {
        const uint32 skill = bot->GetSkillValue(ofSkill);
        std::vector<int32> good, entries;
        for (TravelDestination* destination : sTravelMgr.GetDestinations(PlayerTravelInfo(bot), (uint32)(ofSkill == SKILL_MINING ? TravelDestinationPurpose::GatherMining : TravelDestinationPurpose::GatherHerbalism), {}, true, 0))
        {
            GameObjectInfo const* info = destination->GetEntry() < 0 ? ObjectMgr::GetGameObjectInfo(-destination->GetEntry()) : nullptr;
            LockEntry const* lock = info ? sLockStore.LookupEntry(info->GetLockId()) : nullptr;
            if (!lock)
                continue;
            uint32 required = 0;
            for (int i = 0; i < 8; ++i)
                if (lock->Type[i] == LOCK_KEY_SKILL)
                    required = std::max(required, lock->Skill[i]);
            required = std::max(1u, required);
            if (required > skill || skill >= required + 100)
                continue;
            entries.push_back(destination->GetEntry());
            if (skill < required + 50)
                good.push_back(destination->GetEntry());
        }
        return good.empty() ? entries : good;
    }

    std::vector<int32> TeachersFor(Player* bot, float chance)
    {
        PlayerbotAI* ai = bot->GetPlayerbotAI();
        AiObjectContext* context = ai->GetAiObjectContext();
        const uint32 money = AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::ammo);
        std::vector<int32> entries;
        for (uint32 skill : { CraftOf(bot), uint32(SKILL_MINING), uint32(SKILL_HERBALISM), uint32(SKILL_SKINNING) })
        {
            if (!skill || !Skill(bot, skill))
                continue;
            const bool full = bot->GetSkillValuePure(skill) + 10 >= bot->GetSkillMaxPure(skill);
            for (auto const& [lesson, teachers] : (*GAI_VALUE(trainableSpellMap*, "trainable spell map"))[TRAINER_TYPE_TRADESKILLS][skill])
            {
                if (lesson->reqSkill != skill || lesson->spellCost > money || bot->GetTrainerSpellState(lesson, lesson->reqLevel) != TRAINER_SPELL_GREEN)
                    continue;
                // The next rank in time, every kind of smelting, and for a craft new recipes once the known ones teach little.
                const bool rank = sSpellMgr.IsProfessionSpell(lesson->learnedSpell);
                if (rank ? full : (skill == SKILL_MINING || chance < 0.5f))
                    entries.insert(entries.end(), teachers.begin(), teachers.end());
            }
        }
        return entries;
    }

    bool IsTradeHour(Player* bot)
    {
        PlayerbotAI* ai = bot->GetPlayerbotAI();
        AiObjectContext* context = ai->GetAiObjectContext();
        if (AI_VALUE2(bool, "manual bool", "is running test"))
            return AI_VALUE2(bool, "manual bool", "trade hour");
        return sRandomPlayerbotMgr.IsRandomBot(bot) && (time(nullptr) / MINUTE + bot->GetGUIDLow() * 37) % (HOURS * 60) < 60;
    }
}

bool TradeWork::IsRecipe(SpellEntry const* spell)
{
    return MakesItem(spell) && (AbilityOf(spell->Id, SKILL_MINING) ||
        std::any_of(std::begin(CRAFTS), std::end(CRAFTS), [spell](uint32 craft) { return AbilityOf(spell->Id, craft); }));
}

bool TradeWork::IsCloth(uint32 itemId)
{
    return itemId == 2589 || itemId == 2592 || itemId == 4306 || itemId == 4338;
}

bool TradeWork::IsOre(uint32 itemId)
{
    return SmeltedOres().count(itemId);
}

bool TradeWork::IsForAuction(uint32 itemId)
{
    static const std::set<uint32> bars = []()
    {
        std::set<uint32> found;
        for (auto const& [ore, recipe] : SmeltedOres())
            found.insert(sSpellTemplate.LookupEntry<SpellEntry>(recipe)->EffectItemType[0]);
        return found;
    }();
    return IsCloth(itemId) || bars.count(itemId);
}

std::map<uint32, uint32> TradeWork::MaterialsWanted(Player* bot)
{
    std::map<uint32, uint32> wanted, goods;
    const Goal goal = GoalOf(bot);
    if (!goal.recipe)
        return wanted;

    for (uint32 i = 0; i < MAX_SPELL_REAGENTS; ++i)
        if (goal.recipe->Reagent[i] > 0)
            Need(bot, goal.recipe->Reagent[i], goal.recipe->ReagentCount[i] * goal.times * (IsCloth(goal.recipe->Reagent[i]) ? 2 : 1), wanted, goods);
    for (uint32 tool : goal.recipe->Totem)
        if (!HasTool(bot, tool))
            goods[tool] = 1;

    // With half of the rest at least it is worth going for the thread.
    if (Cover(bot, goal) >= 0.5f)
        wanted.insert(goods.begin(), goods.end());
    return wanted;
}

std::set<uint32> TradeWork::MaterialsUsed(Player* bot)
{
    std::set<uint32> used;
    const uint32 craft = CraftOf(bot);
    if (!craft)
        return used;

    std::function<void(SpellEntry const*, uint32)> add = [&](SpellEntry const* spell, uint32 steps)
    {
        for (int32 item : spell->Reagent)
            if (item > 0 && used.insert(item).second && steps)
                if (auto makers = Makers().find(item); makers != Makers().end())
                    for (SpellEntry const* maker : makers->second)
                        if (bot->HasSpell(maker->Id))
                            add(maker, steps - 1);
    };
    for (auto const& [spellId, known] : bot->GetSpellMap())
        if (known.state != PLAYERSPELL_REMOVED && !known.disabled && ChanceToLearn(bot, spellId, craft) > 0.0f)
            if (SpellEntry const* spell = sSpellTemplate.LookupEntry<SpellEntry>(spellId); MakesItem(spell))
                add(spell, MOST_STEPS);
    return used;
}

uint32 TradeWork::Wanted(Player* bot, uint32 itemId)
{
    if (!CraftOf(bot))
        return 0;
    AiObjectContext* context = bot->GetPlayerbotAI()->GetAiObjectContext();
    std::map<uint32, uint32> wanted = AI_VALUE(ItemCounts, "trade materials");
    auto found = wanted.find(itemId);
    return found == wanted.end() ? 0 : found->second;
}

bool TradeWork::IsKept(Player* bot, uint32 itemId)
{
    if (auto ore = SmeltedOres().find(itemId); ore != SmeltedOres().end() && bot->HasSpell(ore->second))
        return bot->GetItemCount(itemId) <= 40;
    if (!CraftOf(bot))
        return false;
    AiObjectContext* context = bot->GetPlayerbotAI()->GetAiObjectContext();
    if (bot->GetItemCount(itemId) <= 40 && AI_VALUE(std::set<uint32>, "trade uses").count(itemId))
        return true;
    const uint32 wanted = Wanted(bot, itemId);
    return wanted && bot->GetItemCount(itemId) <= wanted + 20;
}

uint32 TradeWork::SpellToMake(Player* bot)
{
    SpellEntry const* step = NextStep(bot);
    return step && !step->RequiresSpellFocus ? step->Id : 0;
}

uint32 TradeWork::SpellAtFocus(Player* bot, WorldPosition* place)
{
    std::vector<SpellEntry const*> spells;
    if (SpellEntry const* step = NextStep(bot); step && step->RequiresSpellFocus)
        spells.push_back(step);
    if (bot->HasSkill(SKILL_MINING))
        for (auto const& [ore, recipe] : SmeltedOres())
            if (bot->HasSpell(recipe) && bot->HasItemCount(ore, 1) && CanMake(bot, sSpellTemplate.LookupEntry<SpellEntry>(recipe)))
                spells.push_back(sSpellTemplate.LookupEntry<SpellEntry>(recipe));

    for (SpellEntry const* spell : spells)
        if (const WorldPosition near = FocusNear(bot, spell->RequiresSpellFocus))
        {
            if (place)
                *place = near;
            return spell->Id;
        }
    return 0;
}

WorldPosition TradeWork::FocusNear(Player* bot, uint32 focus)
{
    WorldPosition nearest;
    float least = 30.0f;
    for (GameObjectDataPair const* pair : WorldPosition(bot).getGameObjectsNear(least))
    {
        GameObjectInfo const* info = ObjectMgr::GetGameObjectInfo(pair->second.id);
        if (!info || info->type != GAMEOBJECT_TYPE_SPELL_FOCUS || info->spellFocus.focusId != focus)
            continue;
        const WorldPosition place(pair->second.mapid, pair->second.posX, pair->second.posY, pair->second.posZ);
        const float distance = place.distance(WorldPosition(bot));
        if (distance < least && std::abs(place.getZ() - bot->GetPositionZ()) < 8.0f)
        {
            least = distance;
            nearest = place;
        }
    }
    return nearest;
}

void TradeWork::Forget(Player* bot, uint32 skill)
{
    std::vector<uint32> spells;
    for (auto const& [id, known] : bot->GetSpellMap())
    {
        SpellEntry const* spell = known.state != PLAYERSPELL_REMOVED ? sSpellTemplate.LookupEntry<SpellEntry>(id) : nullptr;
        if (spell && (AbilityOf(id, skill) || (spell->Effect[1] == SPELL_EFFECT_SKILL && uint32(spell->EffectMiscValue[1]) == skill)))
            spells.push_back(id);
    }
    for (uint32 id : spells)
        bot->removeSpell(id);
    bot->SetSkill(skill, 0, 0);
}

TradeWork::Plan TradeWork::PlanOf(Player* bot)
{
    Plan plan;
    const uint32 craft = CraftOf(bot);
    const bool miner = Skill(bot, SKILL_MINING) && bot->HasItemCount(MINING_PICK, 1);
    if ((!craft && !miner) || !IsFree(bot) || !IsTradeHour(bot))
        return plan;

    const Goal goal = GoalOf(bot);
    plan.recipe = goal.recipe ? goal.recipe->Id : 0;
    plan.entries = TeachersFor(bot, goal.chance);
    if (!plan.entries.empty())
    {
        plan.errand = Errand::Lesson;
        return plan;
    }

    std::map<uint32, uint32> lacking;
    for (auto const& [item, count] : MaterialsWanted(bot))
        if (bot->GetItemCount(item) < count)
            lacking[item] = count;

    for (auto const& [item, count] : lacking)
    {
        SpellEntry const* maker = nullptr;
        if (SourceOf(bot, item, maker) != Source::Vendor || bot->GetItemCount(item) * 2 >= count)
            continue;
        for (int32 vendor : GAI_VALUE2(std::list<int32>, "item vendor list", item))
            plan.entries.push_back(vendor);
    }
    if (!plan.entries.empty())
    {
        plan.errand = Errand::Vendor;
        return plan;
    }

    uint32 ores = 0;
    if (miner)
        for (auto const& [ore, recipe] : SmeltedOres())
            if (bot->HasSpell(recipe))
                ores += bot->GetItemCount(ore);
    SpellEntry const* step = goal.recipe ? NextStep(bot, goal.recipe, goal.times) : nullptr;
    const bool atFocus = step && step->RequiresSpellFocus && Cover(bot, goal) >= 0.5f;
    if (ores >= 10 || atFocus)
    {
        plan.errand = Errand::Forge;
        plan.entries = PeopleAt(atFocus ? step->RequiresSpellFocus : FORGE_FOCUS);
        if (!plan.entries.empty())
            return plan;
    }

    // What it lacks: from veins and herbs, and from what it kills.
    std::vector<int32> mine, herbs, hunt;
    auto append = [](std::vector<int32>& to, std::vector<int32> const& from) { to.insert(to.end(), from.begin(), from.end()); };
    if (craft == SKILL_TAILORING && Skill(bot, SKILL_TAILORING) >= ROBES_SKILL && !bot->HasSpell(ROBES_RECIPE) && !bot->HasItemCount(ROBES_PATTERN, 1))
        hunt = ToHunt(bot, ROBES_PATTERN, 1.0f);
    else
        for (auto const& [item, count] : lacking)
        {
            SpellEntry const* maker = nullptr;
            const Source source = SourceOf(bot, item, maker);
            if (source == Source::Gathered)
            {
                append(mine, ToGather(bot, item, SKILL_MINING));
                append(herbs, ToGather(bot, item, SKILL_HERBALISM));
                append(hunt, ToGather(bot, item, SKILL_SKINNING));
            }
            else if (source == Source::Cloth || source == Source::None)
                append(hunt, ToHunt(bot, item, IsCloth(item) ? 20.0f : 8.0f)); // Spider's Silk is rarer
        }

    // And to get better at it.
    auto learns = [bot](uint32 skill) { return Skill(bot, skill) && bot->GetSkillValuePure(skill) < std::min<uint32>(GATHERING_ENOUGH, bot->GetSkillMaxPure(skill)); };
    if (mine.empty() && herbs.empty() && miner && learns(SKILL_MINING))
        mine = Veins(bot, SKILL_MINING);
    else if (mine.empty() && herbs.empty() && craft == SKILL_ALCHEMY && learns(SKILL_HERBALISM))
        herbs = Veins(bot, SKILL_HERBALISM);

    // Who has more than one to do takes turns, one hour each.
    std::vector<std::pair<Errand, std::vector<int32>>> errands;
    for (auto const& errand : { std::make_pair(Errand::Hunt, hunt), std::make_pair(Errand::Mine, mine), std::make_pair(Errand::Herb, herbs) })
        if (!errand.second.empty())
            errands.push_back(errand);

    plan.errand = Errand::None;
    if (!errands.empty())
        std::tie(plan.errand, plan.entries) = errands[(time(nullptr) / HOUR / HOURS) % errands.size()];
    return plan;
}

std::vector<WorldPosition> TradeWork::VeinsNear(Player* bot, std::vector<int32> const& entries, float range)
{
    std::vector<WorldPosition> veins;
    for (int32 entry : entries)
    {
        GameObjectList found;
        if (entry < 0)
            GetGameObjectListWithEntryInGrid(found, bot, -entry, range);
        for (GameObject* vein : found)
            if (vein->IsSpawned() && !vein->IsInUse())
                veins.push_back(WorldPosition(vein));
    }
    return veins;
}

std::string TradeWork::ActionAt(Player* bot, uint32 entry)
{
    if (!CraftOf(bot) && !bot->HasSkill(SKILL_MINING))
        return "";
    AiObjectContext* context = bot->GetPlayerbotAI()->GetAiObjectContext();
    const Plan plan = AI_VALUE(Plan, "trade plan");
    if ((plan.errand != Errand::Lesson && plan.errand != Errand::Vendor) || std::find(plan.entries.begin(), plan.entries.end(), int32(entry)) == plan.entries.end())
        return "";
    return plan.errand == Errand::Lesson ? "rpg train" : "rpg buy";
}

bool TradeWork::HuntedInSight(Player* bot)
{
    PlayerbotAI* ai = bot->GetPlayerbotAI();
    AiObjectContext* context = ai->GetAiObjectContext();
    for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "possible targets"))
        if (Unit* unit = guid.IsCreature() && IsHunted(bot, guid.GetEntry()) ? ai->GetUnit(guid) : nullptr; unit && unit->IsAlive())
            return true;
    return false;
}

bool TradeWork::IsHunted(Player* bot, uint32 entry)
{
    if (!CraftOf(bot))
        return false;
    AiObjectContext* context = bot->GetPlayerbotAI()->GetAiObjectContext();
    const Plan plan = AI_VALUE(Plan, "trade plan");
    return plan.errand == Errand::Hunt && std::find(plan.entries.begin(), plan.entries.end(), int32(entry)) != plan.entries.end();
}

bool TradeWork::IsGathered(Player* bot, int32 entry)
{
    if (!CraftOf(bot) && !bot->HasSkill(SKILL_MINING))
        return false;
    AiObjectContext* context = bot->GetPlayerbotAI()->GetAiObjectContext();
    const Plan plan = AI_VALUE(Plan, "trade plan");
    return (plan.errand == Errand::Mine || plan.errand == Errand::Herb) && std::find(plan.entries.begin(), plan.entries.end(), entry) != plan.entries.end();
}
