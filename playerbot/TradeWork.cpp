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

#include "AI/ScriptDevAI/include/sc_grid_searchers.h"

using namespace ai;

namespace
{
    constexpr uint32 ROBES_RECIPE = 6692, ROBES_PATTERN = 5773, ROBES_SKILL = 150;
    constexpr uint32 FORGE_FOCUS = 3, MINING_PICK = 2901;
    constexpr uint32 MINING_ENOUGH = 175; // By then it can mine what grows where it quests
    constexpr uint32 BOLT_RECIPES[] = { 2963, 2964, 3839, 3865 };
    constexpr uint32 HOURS = 3; // One of these for the trade

    struct Bolt { uint32 recipe, cloth, count; };

    // Bolt -> what it is woven from
    std::map<uint32, Bolt> const& Bolts()
    {
        static const std::map<uint32, Bolt> bolts = []()
        {
            std::map<uint32, Bolt> found;
            for (uint32 recipe : BOLT_RECIPES)
                if (SpellEntry const* spell = sSpellTemplate.LookupEntry<SpellEntry>(recipe))
                    found[spell->EffectItemType[0]] = { recipe, uint32(spell->Reagent[0]), spell->ReagentCount[0] };
            return found;
        }();
        return bolts;
    }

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

    struct Goal { SpellEntry const* recipe = nullptr; float chance = 0.0f; uint32 times = 0; };

    // What a tailor works towards: the robes once it can, until then what raises its skill for the least money.
    Goal GoalOf(Player* bot)
    {
        Goal best;
        if (!Skill(bot, SKILL_TAILORING))
            return best;

        if (bot->HasSpell(ROBES_RECIPE) && bot->GetItemCount(TradeWork::ROBES_OF_ARCANA) < 2)
            return { sSpellTemplate.LookupEntry<SpellEntry>(ROBES_RECIPE), ChanceToLearn(bot, ROBES_RECIPE, SKILL_TAILORING), 1 };

        float least = 0.0f;
        for (auto const& [spellId, known] : bot->GetSpellMap())
        {
            SpellEntry const* spell = known.state != PLAYERSPELL_REMOVED && !known.disabled ? sSpellTemplate.LookupEntry<SpellEntry>(spellId) : nullptr;
            const float chance = MakesItem(spell) ? ChanceToLearn(bot, spellId, SKILL_TAILORING) : 0.0f;
            if (chance <= 0.0f)
                continue;

            float cost = 0.0f;
            bool possible = true;
            for (uint32 i = 0; i < MAX_SPELL_REAGENTS && possible; ++i)
            {
                if (spell->Reagent[i] <= 0)
                    continue;
                uint32 item = spell->Reagent[i], count = spell->ReagentCount[i];
                auto bolt = Bolts().find(item);
                if (bolt != Bolts().end())
                {
                    possible = bot->HasSpell(bolt->second.recipe);
                    item = bolt->second.cloth;
                    count *= bolt->second.count;
                }
                ItemPrototype const* proto = sObjectMgr.GetItemPrototype(item);
                if (proto && TradeWork::IsCloth(item))
                    cost += float(proto->SellPrice * count);
                else if (proto && ItemUsageValue::IsItemSoldByAnyVendor(proto))
                    cost += float(proto->BuyPrice * count) / std::max<uint32>(1, proto->BuyCount);
                else
                    possible = false;
            }

            if (possible && (!best.recipe || cost / chance < least))
            {
                best = { spell, chance, 10 };
                least = cost / chance;
            }
        }
        return best;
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

        std::set<uint32> outside;
        for (CreatureDataPair const* pair : WorldPosition().getCreaturesNear())
            if (pair->second.mapid <= 1)
                for (CreatureInfo const* info : TripDanger::SpawnsOf(*pair))
                    outside.insert(info->Entry);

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

    // Who stands at a forge, to travel to.
    std::vector<int32> const& PeopleAtForges()
    {
        static const std::vector<int32> people = []()
        {
            std::set<int32> found;
            for (GameObjectDataPair const* pair : WorldPosition().getGameObjectsNear())
            {
                GameObjectInfo const* info = ObjectMgr::GetGameObjectInfo(pair->second.id);
                if (pair->second.mapid > 1 || !info || info->type != GAMEOBJECT_TYPE_SPELL_FOCUS || info->spellFocus.focusId != FORGE_FOCUS)
                    continue;
                for (CreatureDataPair const* near : WorldPosition(pair->second.mapid, pair->second.posX, pair->second.posY, pair->second.posZ).getCreaturesNear(20.0f))
                    for (CreatureInfo const* creature : TripDanger::SpawnsOf(*near))
                        if (creature->NpcFlags & (UNIT_NPC_FLAG_VENDOR | UNIT_NPC_FLAG_TRAINER | UNIT_NPC_FLAG_REPAIR))
                            found.insert(creature->Entry);
            }
            return std::vector<int32>(found.begin(), found.end());
        }();
        return people;
    }

    // The veins it can mine and learns well from, or else those it still learns something from. Not only the best ones: at 75 that was
    // silver, which is rare, and the tin beside it was left out.
    std::vector<int32> Veins(Player* bot)
    {
        const uint32 skill = bot->GetSkillValue(SKILL_MINING);
        std::vector<int32> good, entries;
        for (TravelDestination* destination : sTravelMgr.GetDestinations(PlayerTravelInfo(bot), (uint32)TravelDestinationPurpose::GatherMining, {}, true, 0))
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
        for (uint32 skill : { uint32(SKILL_TAILORING), uint32(SKILL_MINING) })
        {
            if (!Skill(bot, skill))
                continue;
            const bool full = bot->GetSkillValuePure(skill) + 10 >= bot->GetSkillMaxPure(skill);
            for (auto const& [lesson, teachers] : (*GAI_VALUE(trainableSpellMap*, "trainable spell map"))[TRAINER_TYPE_TRADESKILLS][skill])
            {
                if (lesson->reqSkill != skill || lesson->spellCost > money || bot->GetTrainerSpellState(lesson, lesson->reqLevel) != TRAINER_SPELL_GREEN)
                    continue;
                // The next rank in time, every kind of smelting, and for a tailor new recipes once the known ones teach little.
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
    return MakesItem(spell) && (AbilityOf(spell->Id, SKILL_TAILORING) || AbilityOf(spell->Id, SKILL_MINING));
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
    std::map<uint32, uint32> wanted;
    const Goal goal = GoalOf(bot);
    if (!goal.recipe)
        return wanted;

    bool ready = true; // For half of them at least: then it is worth going for the thread
    for (uint32 i = 0; i < MAX_SPELL_REAGENTS; ++i)
    {
        if (goal.recipe->Reagent[i] <= 0)
            continue;
        const uint32 item = goal.recipe->Reagent[i], count = goal.recipe->ReagentCount[i] * goal.times, have = bot->GetItemCount(item);
        auto bolt = Bolts().find(item);
        if (bolt != Bolts().end())
        {
            const uint32 cloth = have < count ? (count - have) * bolt->second.count : 0;
            wanted[item] = count;
            wanted[bolt->second.cloth] = std::min(60u, cloth);
            ready &= have * bolt->second.count + bot->GetItemCount(bolt->second.cloth) >= (count + 1) / 2 * bolt->second.count;
        }
        else if (IsCloth(item))
            wanted[item] = std::min(60u, count * 2);
        else if (ItemPrototype const* proto = sObjectMgr.GetItemPrototype(item); proto && !ItemUsageValue::IsItemSoldByAnyVendor(proto))
            wanted[item] = count;
    }

    if (ready)
        for (uint32 i = 0; i < MAX_SPELL_REAGENTS; ++i)
            if (goal.recipe->Reagent[i] > 0 && !wanted.count(goal.recipe->Reagent[i]))
                wanted[goal.recipe->Reagent[i]] = goal.recipe->ReagentCount[i] * goal.times;
    return wanted;
}

uint32 TradeWork::Wanted(Player* bot, uint32 itemId)
{
    if (!bot->HasSkill(SKILL_TAILORING))
        return 0;
    AiObjectContext* context = bot->GetPlayerbotAI()->GetAiObjectContext();
    std::map<uint32, uint32> wanted = AI_VALUE(ItemCounts, "trade materials");
    auto found = wanted.find(itemId);
    return found == wanted.end() ? 0 : found->second;
}

bool TradeWork::IsKept(Player* bot, uint32 itemId)
{
    if (auto ore = SmeltedOres().find(itemId); ore != SmeltedOres().end())
        return bot->HasSpell(ore->second) && bot->GetItemCount(itemId) <= 40;
    if (bot->HasSkill(SKILL_TAILORING) && Bolts().count(itemId))
        return bot->GetItemCount(itemId) <= 40;
    const uint32 wanted = Wanted(bot, itemId);
    return wanted && bot->GetItemCount(itemId) <= wanted + 20;
}

uint32 TradeWork::SpellToMake(Player* bot)
{
    const Goal goal = GoalOf(bot);
    if (!goal.recipe)
        return 0;

    auto canMake = [&](SpellEntry const* spell)
    {
        for (uint32 i = 0; i < MAX_SPELL_REAGENTS; ++i)
            if (spell->Reagent[i] > 0 && (!bot->HasItemCount(spell->Reagent[i], spell->ReagentCount[i]) || ItemUsageValue::IsNeededForQuest(bot, spell->Reagent[i], true)))
                return false;
        ItemPosCountVec dest;
        return bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, spell->EffectItemType[0], 1) == EQUIP_ERR_OK;
    };

    if (canMake(goal.recipe))
        return goal.recipe->Id;

    for (uint32 i = 0; i < MAX_SPELL_REAGENTS; ++i)
    {
        auto bolt = goal.recipe->Reagent[i] > 0 ? Bolts().find(goal.recipe->Reagent[i]) : Bolts().end();
        if (bolt != Bolts().end() && bot->HasSpell(bolt->second.recipe) && bot->GetItemCount(bolt->first) < goal.recipe->ReagentCount[i] * goal.times &&
            canMake(sSpellTemplate.LookupEntry<SpellEntry>(bolt->second.recipe)))
            return bolt->second.recipe;
    }
    return 0;
}

uint32 TradeWork::SpellToSmelt(Player* bot)
{
    if (!bot->HasSkill(SKILL_MINING))
        return 0;
    for (auto const& [ore, recipe] : SmeltedOres())
    {
        ItemPosCountVec dest;
        if (bot->HasSpell(recipe) && bot->HasItemCount(ore, 1) && !ItemUsageValue::IsNeededForQuest(bot, ore, true) &&
            bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, sSpellTemplate.LookupEntry<SpellEntry>(recipe)->EffectItemType[0], 1) == EQUIP_ERR_OK)
            return recipe;
    }
    return 0;
}

WorldPosition TradeWork::ForgeNear(Player* bot)
{
    WorldPosition nearest;
    float least = 30.0f;
    for (GameObjectDataPair const* pair : WorldPosition(bot).getGameObjectsNear(least))
    {
        GameObjectInfo const* info = ObjectMgr::GetGameObjectInfo(pair->second.id);
        if (!info || info->type != GAMEOBJECT_TYPE_SPELL_FOCUS || info->spellFocus.focusId != FORGE_FOCUS)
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

TradeWork::Plan TradeWork::PlanOf(Player* bot)
{
    Plan plan;
    const bool tailor = Skill(bot, SKILL_TAILORING), miner = Skill(bot, SKILL_MINING) && bot->HasItemCount(MINING_PICK, 1);
    if ((!tailor && !miner) || !IsFree(bot) || !IsTradeHour(bot))
        return plan;

    const Goal goal = GoalOf(bot);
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
        ItemPrototype const* proto = sObjectMgr.GetItemPrototype(item);
        if (Bolts().count(item) || IsCloth(item) || !proto || !ItemUsageValue::IsItemSoldByAnyVendor(proto) || bot->GetItemCount(item) * 2 >= count)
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
    if (ores >= 10)
    {
        plan.errand = Errand::Forge;
        plan.entries = PeopleAtForges();
        return plan;
    }

    // Who does both takes turns, one hour each.
    const uint32 skill = bot->GetSkillValuePure(SKILL_MINING);
    if (miner && skill < std::min<uint32>(MINING_ENOUGH, bot->GetSkillMaxPure(SKILL_MINING)) && (!tailor || (time(nullptr) / HOUR / HOURS) % 2))
    {
        plan.errand = Errand::Mine;
        plan.entries = Veins(bot);
        if (!plan.entries.empty())
            return plan;
    }

    plan.errand = Errand::Hunt;
    if (tailor && Skill(bot, SKILL_TAILORING) >= ROBES_SKILL && !bot->HasSpell(ROBES_RECIPE) && !bot->HasItemCount(ROBES_PATTERN, 1))
        plan.entries = ToHunt(bot, ROBES_PATTERN, 1.0f);
    else
        for (auto const& [item, count] : lacking)
            if (!Bolts().count(item))
                for (int32 entry : ToHunt(bot, item, IsCloth(item) ? 20.0f : 8.0f)) // Spider's Silk is rarer
                    plan.entries.push_back(entry);

    if (plan.entries.empty())
        plan.errand = Errand::None;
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
    if (!bot->HasSkill(SKILL_TAILORING) && !bot->HasSkill(SKILL_MINING))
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
    if (!bot->HasSkill(SKILL_TAILORING))
        return false;
    AiObjectContext* context = bot->GetPlayerbotAI()->GetAiObjectContext();
    const Plan plan = AI_VALUE(Plan, "trade plan");
    return plan.errand == Errand::Hunt && std::find(plan.entries.begin(), plan.entries.end(), int32(entry)) != plan.entries.end();
}
