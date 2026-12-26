#pragma once
#include "playerbot/strategy/Value.h"

namespace ai
{
    class SnareTargetValue : public UnitCalculatedValue, public Qualified
	{
	public:
        SnareTargetValue(PlayerbotAI* ai) :
            UnitCalculatedValue(ai, "snare target"), Qualified() {}

        // The percent of health at which a creature runs for help, 0 if it never does.
        static uint32 RunsAt(Unit* unit);

        // A creature that is within so many percent of that health, or has begun to run, and can still go at full speed.
        static bool IsAboutToRun(Unit* unit, float ahead = 12.0f);

        // From here a bot keeps the rage, or the shock, that will slow it.
        static constexpr float SAVE_AHEAD = 35.0f;

    protected:
        virtual ObjectGuid Calculate() override;
	};
}
