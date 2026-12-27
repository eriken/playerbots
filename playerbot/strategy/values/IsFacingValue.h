#pragma once
#include "playerbot/strategy/Value.h"

namespace ai
{
    class IsFacingValue : public BoolCalculatedValue, public Qualified
	{
	public:
        IsFacingValue(PlayerbotAI* ai, std::string name = "is facing") : BoolCalculatedValue(ai, name), Qualified() {}

        virtual bool Calculate() override
        {
            Unit* target = ai->GetUnit(AI_VALUE(ObjectGuid, qualifier));
            if (!target)
                return false;

            // Half of what a swing or a spell asks for: 60 degrees off, a bot hits all the same but looks turned away.
            return sServerFacade.IsInFront(bot, target, sPlayerbotAIConfig.sightDistance, CAST_ANGLE_IN_FRONT / 2);
        }
    };
}
