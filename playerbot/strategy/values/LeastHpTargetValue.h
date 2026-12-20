#pragma once
#include "playerbot/strategy/Value.h"
#include "TargetValue.h"
#include "PossibleAttackTargetsValue.h"

namespace ai
{
    class FindLeastHpTargetStrategy : public FindNonCcTargetStrategy
    {
    public:
        FindLeastHpTargetStrategy(PlayerbotAI* ai) : FindNonCcTargetStrategy(ai)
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

            if (!result || result->GetHealth() > attacker->GetHealth())
            {
                result = attacker;
                resultHeld = held;
            }
        }
    protected:
        float minHealth;
        bool resultHeld = false;
    };

    class LeastHpTargetValue : public TargetValue
	{
	public:
        LeastHpTargetValue(PlayerbotAI* ai, std::string name = "least hp target") : TargetValue(ai, name) {}

    public:
        ObjectGuid Calculate() override;
    };
}
