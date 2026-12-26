#pragma once
#include "MovementActions.h"

namespace ai
{
    // For a quest: unseen, from behind.
    class PickPocketAction : public MovementAction
    {
    public:
        PickPocketAction(PlayerbotAI* ai) : MovementAction(ai, "pick pocket") {}
        virtual bool Execute(Event& event) override;
    };

    // Deep Cover: two flares and a salute, and Taskmaster Fizzule is a friend for two minutes. Then the quest is handed in, and the
    // next one taken.
    class WinOverQuestTakerAction : public MovementAction
    {
    public:
        WinOverQuestTakerAction(PlayerbotAI* ai) : MovementAction(ai, "win over quest taker") {}
        virtual bool Execute(Event& event) override;
    };
}
