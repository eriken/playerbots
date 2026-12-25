#include "playerbot/playerbot.h"
#include "SoloPullValue.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/generic/PullStrategy.h"
#include "Entities/Pet.h"
#include "AI/BaseAI/UnitAI.h"

using namespace ai;

namespace
{
    // What the bot opens with, and from how far. Without anything it has to get into the mob's sight.
    std::string Opener(PlayerbotAI* ai, Unit* target, float& range)
    {
        Player* bot = ai->GetBot();
        std::vector<std::string> spells;
        switch (bot->getClass())
        {
            case CLASS_WARRIOR:
            case CLASS_ROGUE:
            {
                Item const* weapon = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
                AiObjectContext* context = ai->GetAiObjectContext();
                if (!weapon || !AI_VALUE2(uint32, "item count", "ammo"))
                    break;
                if (weapon->GetProto()->SubClass == ITEM_SUBCLASS_WEAPON_BOW)
                    spells = { "shoot bow" };
                else if (weapon->GetProto()->SubClass == ITEM_SUBCLASS_WEAPON_GUN)
                    spells = { "shoot gun" };
                else if (weapon->GetProto()->SubClass == ITEM_SUBCLASS_WEAPON_CROSSBOW)
                    spells = { "shoot crossbow" };
                break;
            }
            case CLASS_HUNTER: spells = { "serpent sting", "arcane shot" }; break;
            case CLASS_MAGE: spells = { "frostbolt", "fireball" }; break;
            case CLASS_WARLOCK: spells = { "corruption", "shadow bolt" }; break;
            case CLASS_PRIEST: spells = { "shadow word: pain", "smite" }; break;
            case CLASS_SHAMAN: spells = { "lightning bolt" }; break;
            case CLASS_DRUID: spells = { "faerie fire (feral)", "faerie fire", "wrath" }; break;
            default: break;
        }

        for (std::string const& spell : spells)
            if (ai->HasSpell(spell) && ai->CanCastSpell(spell, target, 0, nullptr, true) && ai->GetSpellRange(spell, &range) && range > 15.0f)
            {
                range -= 2.0f;
                return spell;
            }

        range = 0.0f;
        return "";
    }
}

bool SoloPull::Allowed(PlayerbotAI* ai)
{
    Player* bot = ai->GetBot();
    // Not whether it is in combat: a warrior is from Bloodrage alone.
    return !bot->GetGroup() && !ai->HasActivePlayerMaster() && !bot->InBattleGround() && !bot->GetMap()->IsDungeon() && bot->getAttackers().empty() &&
        !bot->IsInWater() && ai->HasStrategy("solo pull", BotState::BOT_STATE_COMBAT) && ai->HasStrategy("solo pull", BotState::BOT_STATE_NON_COMBAT);
}

SoloPull::Plan SoloPull::Make(PlayerbotAI* ai, Unit* target, std::list<Creature*> const& around, PullRisk const& direct)
{
    Plan none;
    auto no = [&](char const* why) { none.why = why; return none; };
    Player* bot = ai->GetBot();
    if (direct.one < 0.3f || !target->IsCreature())
        return none;
    if (target->IsInCombat())
        return no("in combat");

    SoloPull const& last = ai->GetSoloPull();
    if (last.failed == target->GetObjectGuid() && last.failedAt + 60 > time(nullptr))
        return no("failed before");

    Plan plan;
    plan.spell = Opener(ai, target, plan.range);
    if (plan.spell.empty())
    {
        Creature* creature = (Creature*)target;
        if (!creature->AI() || !creature->AI()->HasReactState(REACT_AGGRESSIVE) || !creature->CanAttackOnSight(bot))
            return no("nothing to shoot with"); // It minds nobody who only comes near.
        plan.range = std::max(3.0f, creature->GetAttackDistance(bot) - 1.0f);
    }

    const WorldPosition from(bot), prey(target);
    const float away = from.distance(prey);
    if (away < 5.0f)
        return no("too close");

    // It opens on the straight way there, and falls back more or less the way it came.
    WorldPosition open = from;
    if (away > plan.range)
    {
        const float part = (away - plan.range) / away;
        open = WorldPosition(from.getMapId(), from.getX() + (prey.getX() - from.getX()) * part, from.getY() + (prey.getY() - from.getY()) * part,
            from.getZ() + (prey.getZ() - from.getZ()) * part);
        open.setZ(open.getHeight());
    }

    const float back = std::atan2(from.getY() - prey.getY(), from.getX() - prey.getX());
    std::vector<std::pair<float, Plan>> choices;
    for (float distance : { 20.0f, 28.0f })
        for (float turn : { 0.0f, 0.6f, -0.6f, 1.2f, -1.2f })
        {
            Plan choice = plan;
            const float x = open.getX() + distance * std::cos(back + turn), y = open.getY() + distance * std::sin(back + turn);
            choice.fight = WorldPosition(from.getMapId(), x, y, open.getZ());
            choice.risk = PullRisk::Assess(ai, target, around, open, choice.fight);
            if (choice.risk.TooMany() || choice.risk.expected > direct.expected * 0.6f)
                continue;
            choices.emplace_back(choice.risk.weight + std::abs(turn) * 0.05f + (distance > 20.0f ? 0.05f : 0.0f), choice);
        }
    std::stable_sort(choices.begin(), choices.end(), [](auto& a, auto& b) { return a.first < b.first; });

    uint32 looked = 0;
    for (auto& [weight, choice] : choices)
    {
        if (++looked > 3)
            break;

        WorldPosition& spot = choice.fight;
        spot.setZ(spot.getZ() + 3.0f);
        spot.setZ(spot.getHeight());
        if (std::abs(spot.getZ() - open.getZ()) > 8.0f || spot.isInWater())
            continue;

        std::vector<WorldPosition> path = open.getPathTo(spot, bot);
        if (!spot.isPathTo(path, 3.0f, 4.0f))
            continue;
        float length = 0.0f;
        for (size_t i = 1; i < path.size(); ++i)
            length += path[i - 1].distance(path[i]);
        if (length > open.distance(spot) * 1.4f)
            continue;

        return choice;
    }

    return no(choices.empty() ? "would not help" : "no way back");
}

void SoloPull::Begin(PlayerbotAI* ai, Unit* prey, Plan const& chosen)
{
    target = prey->GetObjectGuid();
    plan = chosen;
    started = WorldTimer::getMSTime();
    tries = 0;
    Enter(Phase::approach);

    // The mob has to notice it, and the stealth mode lets hardly anything else through.
    for (char const* hidden : { "stealth", "prowl" })
        if (ai->HasAura(hidden, ai->GetBot()))
            ai->RemoveAura(hidden);
    for (BotState state : { BotState::BOT_STATE_COMBAT, BotState::BOT_STATE_NON_COMBAT })
        if (ai->HasStrategy("stealthed", state))
            ai->ChangeStrategy("-stealthed", state);

    // It would go for the mob right where that stands.
    petState = -1;
    if (Pet* pet = ai->GetBot()->GetPet())
        if (pet->AI())
        {
            // Passive is what an earlier pull left behind when it was cut short: a bot on its own never wants that.
            petState = pet->AI()->GetReactState() == REACT_PASSIVE ? REACT_DEFENSIVE : pet->AI()->GetReactState();
            pet->AI()->SetReactState(REACT_PASSIVE);
        }
}

void SoloPull::Enter(Phase next)
{
    phase = next;
    since = WorldTimer::getMSTime();
    closest = 1000.0f;
    closestAt = since;
}

void SoloPull::End(PlayerbotAI* ai, std::string const& why, bool success)
{
    Player* bot = ai->GetBot();
    Unit* prey = ai->GetUnit(target);
    sPlayerbotAIConfig.logEvent(ai, "SoloPull", why, prey ? prey->GetName() : "");
    ai->GetFightWatch().pull = why;

    if (!success)
    {
        failed = target;
        failedAt = time(nullptr);
    }

    Pet* pet = bot->GetPet();
    if (pet && pet->AI() && petState >= 0)
    {
        pet->AI()->SetReactState(ReactStates(petState));
        if (petState != REACT_PASSIVE && prey && prey->IsAlive() && prey->GetVictim() == bot)
            pet->AI()->AttackStart(prey);
    }

    petState = -1;
    target = ObjectGuid();
}
