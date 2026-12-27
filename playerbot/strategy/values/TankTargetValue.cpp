
#include "playerbot/playerbot.h"
#include "TankTargetValue.h"
#include "PossibleAttackTargetsValue.h"
#include "RtiValue.h"

using namespace ai;

class FindTargetForTankStrategy : public FindNonCcTargetStrategy
{
public:
    FindTargetForTankStrategy(PlayerbotAI* ai) : FindNonCcTargetStrategy(ai)
    {
        minThreat = 0;
    }

public:
    virtual void CheckAttacker(Unit* creature, ThreatManager* threatManager) override
    {
        Player* bot = ai->GetBot();
        AiObjectContext* context = ai->GetAiObjectContext();

        if (IsCcTarget(creature)) return;

        if (!PossibleAttackTargetsValue::IsValid(creature, bot))
        {
            std::list<ObjectGuid> attackers = AI_VALUE(std::list<ObjectGuid>, "possible attack targets");
            if (std::find(attackers.begin(), attackers.end(), creature->GetObjectGuid()) == attackers.end())
                return;
        }

        // One that is on somebody who is no tank comes first. By threat alone it stayed on one it already had, with a second
        // elite on the healer for 7 seconds (2026-12-27).
        Unit* victim = creature->GetVictim();
        const bool loose = victim && victim != bot && victim->IsPlayer() && !ai->IsTank((Player*)victim) && bot->IsInGroup((Player*)victim);
        if (result && loose != resultLoose)
        {
            if (!loose)
                return;

            result = nullptr;
        }

        float threat = threatManager->getThreat(bot);
        if (!result || (minThreat - threat) > 0.1f)
        {
            minThreat = threat;
            result = creature;
            resultLoose = loose;
        }
    }

protected:
    float minThreat;
    bool resultLoose = false;
};


ObjectGuid TankTargetValue::Calculate()
{
    ObjectGuid ordered = CombatOrderTargetValue::FindTarget(ai, true);
    if (ordered) return ordered;

    ObjectGuid rti = RtiTargetValue::Calculate();
    if (rti)
    {
        // In a five-player dungeon the marked enemy is for the others to kill: once it is on the tank, the
        // tank gathers the rest.
        Unit* marked = ai->GetUnit(rti);
        if (!marked || marked->GetVictim() != bot || !bot->GetMap()->IsDungeon() || bot->GetMap()->IsRaid())
            return rti;
    }

    FindTargetForTankStrategy strategy(ai);
    Unit* target = FindTarget(&strategy);
    return target ? target->GetObjectGuid() : rti;
}
