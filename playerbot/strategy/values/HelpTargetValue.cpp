
#include "playerbot/playerbot.h"
#include "HelpTargetValue.h"
#include "AttackersValue.h"
#include "FreeMoveValues.h"
#include "PossibleAttackTargetsValue.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "MotionGenerators/PathFinder.h"

using namespace ai;

static const float HELP_RANGE = 40.0f;      // about as far as one sees that somebody is in trouble, and gets there in time
static const uint32 HELP_MAX_HELPERS = 2;   // on one creature
static const time_t HELP_AGAIN_AFTER = 5 * MINUTE; // the same one, unless it is losing: two that hunt side by side would share every kill
static const float HELP_WORTH_IT = 30.0f;   // health of the creature in percent. Below that it is dead before the helper is there
static const uint32 HELP_MAX_ATTACKERS = 3; // more than that would only cost the helper's life too
static const int32 HELP_MAX_LEVELS_ABOVE = 3;
static const int32 HELP_ELITE_BELOW = 5;      // an elite this many levels below the helper is like any other creature
static const float HELP_ELITE_BEATEN = 50.0f; // health in percent below which one of up to the helper's level can be finished by two

ObjectGuid HelpTargetValue::Calculate()
{
    const ObjectGuid before = helpingAgainst;
    helpingAgainst.Clear();

    if (!CanSpareTheTime())
    {
        if (bot->IsInCombat())
            helpingAgainst = before;
        return ObjectGuid();
    }

    Unit* best = nullptr;
    float bestHealth = 101.0f;
    bool bestLosing = false;

    for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "nearest friendly players"))
    {
        Player* neighbour = sObjectMgr.GetPlayer(guid);
        // Only bots: a player may well want to fight alone.
        if (!neighbour || neighbour == bot || !neighbour->GetPlayerbotAI() || neighbour->isRealPlayer() || !neighbour->IsAlive() || !neighbour->IsInCombat() ||
            neighbour->GetTeam() != bot->GetTeam() || !bot->IsWithinDistInMap(neighbour, HELP_RANGE))
            continue;

        std::list<Creature*> attackers;
        bool hopeless = false;
        uint32 toughElites = 0;
        for (Unit* attacker : neighbour->getAttackers())
        {
            if (!attacker->IsCreature() || !attacker->IsAlive() || attacker->GetVictim() != neighbour)
                continue;

            Creature* creature = static_cast<Creature*>(attacker);
            const int32 levelsAbove = int32(creature->GetLevel()) - int32(bot->GetLevel());
            if (creature->IsElite() && levelsAbove > -HELP_ELITE_BELOW)
            {
                ++toughElites;
                hopeless |= levelsAbove > 0 || creature->GetHealthPercent() >= HELP_ELITE_BEATEN;
            }
            hopeless |= creature->IsWorldBoss() || levelsAbove > HELP_MAX_LEVELS_ABOVE;
            attackers.push_back(creature);
        }

        if (attackers.empty() || hopeless || toughElites > 1 || attackers.size() > HELP_MAX_ATTACKERS)
            continue;

        const bool losing = IsLosing(neighbour, attackers);
        if (!losing && (bestLosing || toughElites))
            continue;

        for (Creature* creature : attackers)
        {
            if ((creature->GetHealthPercent() >= bestHealth && losing == bestLosing) || HelpersOn(creature, neighbour) >= (losing ? HELP_MAX_HELPERS : 1))
                continue;

            if (!losing && ((creature->GetHealthPercent() < HELP_WORTH_IT && bot->GetVictim() != creature) || HelpedLately(neighbour, creature)))
                continue;

            // Who is losing has hit it, so it was always somebody else's: three in four bots walked past (2027-01-02).
            helpingAgainst = creature->GetObjectGuid();

            if (ai->IsAvoidedDroppedTarget(creature) || !CanFreeMoveValue::CanFreeTarget(ai, GuidPosition(creature)) ||
                !AttackersValue::IsValid(creature, bot, nullptr, false, false) ||
                !PossibleAttackTargetsValue::IsPossibleTarget(creature, bot, HELP_RANGE + 10.0f, false))
                continue;

            PathFinder path(bot);
            path.calculate(creature->GetPositionX(), creature->GetPositionY(), creature->GetPositionZ());
            if (path.getPathType() & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE))
                continue;

            best = creature;
            bestHealth = creature->GetHealthPercent();
            bestLosing = losing;
        }
    }

    helpingAgainst = best ? best->GetObjectGuid() : bot->IsInCombat() ? before : ObjectGuid();
    return best ? best->GetObjectGuid() : ObjectGuid();
}

void HelpTargetValue::Began(Player* bot, Unit* target)
{
    auto* value = dynamic_cast<HelpTargetValue*>(bot->GetPlayerbotAI()->GetAiObjectContext()->GetValue<ObjectGuid>("help target"));
    Unit* neighbour = target ? target->GetVictim() : nullptr;
    if (!value || !neighbour || neighbour == bot || !neighbour->IsPlayer())
        return;

    const time_t now = time(nullptr);
    for (auto it = value->helped.begin(); it != value->helped.end();)
        it = now - it->second.when > HELP_AGAIN_AFTER ? value->helped.erase(it) : std::next(it);

    Help& help = value->helped[neighbour->GetObjectGuid()];
    if (help.creature != target->GetObjectGuid())
        help = { target->GetObjectGuid(), now };
}

bool HelpTargetValue::HelpedLately(Player* neighbour, Creature* creature) const
{
    auto const it = helped.find(neighbour->GetObjectGuid());
    return it != helped.end() && it->second.creature != creature->GetObjectGuid() && time(nullptr) - it->second.when < HELP_AGAIN_AFTER;
}

bool HelpTargetValue::IsHelpingAgainst(Player* bot, Unit* target)
{
    PlayerbotAI* ai = bot->GetPlayerbotAI();
    if (!ai || !target)
        return false;

    auto* value = dynamic_cast<HelpTargetValue*>(ai->GetAiObjectContext()->GetValue<ObjectGuid>("help target"));
    return value && value->helpingAgainst == target->GetObjectGuid();
}

bool HelpTargetValue::CanSpareTheTime()
{
    if (bot->GetGroup() || ai->HasActivePlayerMaster() || !bot->IsAlive() || bot->InBattleGround() || bot->GetMap()->IsDungeon() || bot->IsTaxiFlying() ||
        bot->GetTransport() || bot->IsInWater())
        return false;

    // Two dead are no help.
    if (bot->GetHealthPercent() < 60.0f || (bot->GetPowerType() == POWER_MANA && bot->GetPowerPercent() < 40.0f))
        return false;

    return !AI_VALUE(bool, "unfit to fight");
}

// Behind in the fight, or facing more than one.
bool HelpTargetValue::IsLosing(Player* neighbour, std::list<Creature*> const& attackers)
{
    const float health = neighbour->GetHealthPercent();
    float theirs = 0.0f;
    for (Creature const* creature : attackers)
        theirs += creature->GetHealthPercent() * (creature->IsElite() ? 2.0f : 1.0f); // It has more of it, and hits harder

    return health < 80.0f && health + 15.0f < theirs;
}

uint32 HelpTargetValue::HelpersOn(Unit* target, Player* neighbour)
{
    uint32 count = 0;
    for (Unit* attacker : target->getAttackers())
        if (attacker != neighbour && attacker != bot && attacker->IsPlayer())
            ++count;
    return count;
}
