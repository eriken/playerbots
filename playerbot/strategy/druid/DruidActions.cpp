
#include "playerbot/playerbot.h"
#include "DruidActions.h"
#include "playerbot/ServerFacade.h"

using namespace ai;

bool CastEntanglingRootsOpenerAction::Execute(Event& event)
{
    if (sServerFacade.isMoving(bot))
    {
        ai->StopMoving();
        SetDuration(sPlayerbotAIConfig.reactDelay);
        return true;
    }

    return CastEntanglingRootsAction::Execute(event);
}

bool CastCasterFormAction::Execute(Event& event)
{
    ai->RemoveShapeshift();
    return true;
}