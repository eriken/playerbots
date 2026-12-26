#pragma once
#include "MovementActions.h"

namespace ai
{
    // To the boxes where rogues practise picking locks.
    class PractiseLocksAction : public Action
    {
    public:
        PractiseLocksAction(PlayerbotAI* ai) : Action(ai, "practise locks") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    };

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
