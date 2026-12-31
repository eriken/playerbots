#pragma once
#include "MovementActions.h"
#include "playerbot/HelpParty.h"

namespace ai
{
    class TravelTarget;

    // Asks a tank and a healer to come along, see HelpParty.
    class AskForHelpAction : public Action
    {
    public:
        AskForHelpAction(PlayerbotAI* ai) : Action(ai, "ask for help") {}
        virtual bool Execute(Event& event) override;
    };

    // To the meeting place, there until all have come, and then off with the leader.
    class HelpPartyAction : public MovementAction
    {
    public:
        HelpPartyAction(PlayerbotAI* ai) : MovementAction(ai, "help party") {}
        virtual bool Execute(Event& event) override;

    private:
        // The elite comes when the leader takes the quest, see HelpParty::Need::giver. False: go on as usual.
        bool BringElite(HelpParty::Party const& party);
        time_t taken = 0;
    };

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

    private:
        bool WaitOutOfReach(TravelTarget* goal);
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
