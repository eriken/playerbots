#pragma once
#include "playerbot/strategy/Value.h"
#include "TargetValue.h"
#include "PossibleAttackTargetsValue.h"
#include "ThreatValues.h"

namespace ai
{
    class FindLeastHpTargetStrategy : public FindNonCcTargetStrategy
    {
    public:
        // tankFirst: what the group's tank has a firm hold of comes before the rest.
        FindLeastHpTargetStrategy(PlayerbotAI* ai, bool tankFirst = false) : FindNonCcTargetStrategy(ai), tankFirst(tankFirst)
        {
            minHealth = 0;
        }
    public:
        virtual void CheckAttacker(Unit* attacker, ThreatManager* threatManager) override
        {
            // do not use this logic for pvp
            if (attacker->IsPlayer())
                return;

            if (IsCcTarget(attacker))
                return;

            // Somebody holds it with crowd control: it comes last.
            const bool held = PossibleAttackTargetsValue::IsHeldByCC(attacker, ai->GetBot());
            if (result && held != resultHeld)
            {
                if (held)
                    return;

                result = nullptr;
            }

            const bool tanked = tankFirst && ThreatValue::HasTankLead(ai, attacker);
            if (result && tanked != resultTanked)
            {
                if (!tanked)
                    return;

                result = nullptr;
            }

            if (!result || result->GetHealth() > attacker->GetHealth())
            {
                result = attacker;
                resultTanked = tanked;
                resultHeld = held;
            }
        }
    protected:
        float minHealth;
        bool resultHeld = false;
        bool tankFirst;
        bool resultTanked = false;
    };

    class LeastHpTargetValue : public TargetValue
	{
	public:
        LeastHpTargetValue(PlayerbotAI* ai, std::string name = "least hp target") : TargetValue(ai, name) {}

    public:
        ObjectGuid Calculate() override;
    };
}
