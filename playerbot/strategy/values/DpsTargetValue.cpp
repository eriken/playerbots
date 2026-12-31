
#include "playerbot/playerbot.h"
#include "DpsTargetValue.h"
#include "LeastHpTargetValue.h"
#include "RtiValue.h"

using namespace ai;


ObjectGuid DpsTargetValue::Calculate()
{
    ObjectGuid ordered = CombatOrderTargetValue::FindTarget(ai, false);
    if (ordered) return ordered;

    ObjectGuid rti = RtiTargetValue::Calculate();
    if (rti) return rti;

    // In a group with a tank, creatures that just joined the fight have the least health: all three damage dealers went for
    // them, and the tank could not get them off the group (2026-12-27).
    FindLeastHpTargetStrategy strategy(ai, bot->GetGroup() && !ai->IsTank(bot));
    Unit* target = TargetValue::FindTarget(&strategy);

    // Alone it stays on one instead of following every blow: Sildane (2026-12-27) went back and forth between two bears six
    // times. Only one with far less health is worth the change, such as a totem or a creature about to die.
    if (target && !bot->GetGroup() && !ai->HasActivePlayerMaster())
        for (std::string const& name : { "current target", "old target" })
            if (Unit* kept = ai->GetUnit(AI_VALUE(ObjectGuid, name)); kept != target && PossibleAttackTargetsValue::ShouldKeepAlone(ai, kept))
                return target->GetHealth() < kept->GetHealth() * 0.4f ? target->GetObjectGuid() : kept->GetObjectGuid();

    // What the bot set out for is among the choices before it is in the fight. Intoseh went on with it while another creature that
    // he had come too close to was hitting him, and then had two (2026-12-31).
    if (Unit* ambusher = PossibleAttackTargetsValue::AmbusherBefore(ai, target))
        return ambusher->GetObjectGuid();

    return target ? target->GetObjectGuid() : ObjectGuid();
}

class FindMaxHpTargetStrategy : public FindTargetStrategy
{
public:
    FindMaxHpTargetStrategy(PlayerbotAI* ai) : FindTargetStrategy(ai)
    {
        maxHealth = 0;
    }

public:
    virtual void CheckAttacker(Unit* attacker, ThreatManager* threatManager) override
    {
        if (!result || result->GetHealth() < attacker->GetHealth())
            result = attacker;
    }

protected:
    float maxHealth;
};

ObjectGuid DpsAoeTargetValue::Calculate()
{
    ObjectGuid rti = RtiTargetValue::Calculate();
    if (rti) return rti;

    FindMaxHpTargetStrategy strategy(ai);
    Unit* target = TargetValue::FindTarget(&strategy);
    return target ? target->GetObjectGuid() : ObjectGuid();
}
