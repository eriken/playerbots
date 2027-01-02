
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
static const uint32 HELP_MAX_ATTACKERS = 3; // more than that would only cost the helper's life too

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

    for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "nearest friendly players"))
    {
        Player* neighbour = sObjectMgr.GetPlayer(guid);
        // Only bots: a player may well want to fight alone.
        if (!neighbour || neighbour == bot || !neighbour->GetPlayerbotAI() || neighbour->isRealPlayer() || !neighbour->IsAlive() || !neighbour->IsInCombat() ||
            neighbour->GetTeam() != bot->GetTeam() || !bot->IsWithinDistInMap(neighbour, HELP_RANGE))
            continue;

        std::list<Creature*> attackers;
        bool hopeless = false;
        for (Unit* attacker : neighbour->getAttackers())
        {
            if (!attacker->IsCreature() || !attacker->IsAlive() || attacker->GetVictim() != neighbour)
                continue;

            Creature* creature = static_cast<Creature*>(attacker);
            hopeless |= creature->IsElite() || int32(creature->GetLevel()) > int32(bot->GetLevel()) + 3;
            attackers.push_back(creature);
        }

        if (attackers.empty() || hopeless || attackers.size() > HELP_MAX_ATTACKERS || !IsLosing(neighbour, attackers))
            continue;

        for (Creature* creature : attackers)
        {
            if (creature->GetHealthPercent() >= bestHealth || HelpersOn(creature, neighbour) >= HELP_MAX_HELPERS)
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
        }
    }

    helpingAgainst = best ? best->GetObjectGuid() : bot->IsInCombat() ? before : ObjectGuid();
    return best ? best->GetObjectGuid() : ObjectGuid();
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
        theirs += creature->GetHealthPercent();

    return health < 80.0f && health + 15.0f < theirs;
}

uint32 HelpTargetValue::HelpersOn(Unit* target, Player* neighbour)
{
    uint32 count = 0;
    for (Unit* attacker : target->getAttackers())
        if (attacker != neighbour && attacker->IsPlayer())
            ++count;
    return count;
}
