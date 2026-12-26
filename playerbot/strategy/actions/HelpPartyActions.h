#pragma once
#include "MovementActions.h"

namespace ai
{
    // Deep Cover: two flares and a salute, and Taskmaster Fizzule is a friend for two minutes. Then the quest is handed in, and the
    // next one taken.
    class WinOverQuestTakerAction : public MovementAction
    {
    public:
        WinOverQuestTakerAction(PlayerbotAI* ai) : MovementAction(ai, "win over quest taker") {}
        virtual bool Execute(Event& event) override;
    };
}
