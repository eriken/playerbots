#pragma once
#include "MovementActions.h"

namespace ai
{
	class ReviveFromCorpseAction : public MovementAction 
    {
	public:
		ReviveFromCorpseAction(PlayerbotAI* ai) : MovementAction(ai, "revive from corpse") {}
        virtual bool Execute(Event& event) override;
    };

    class FindCorpseAction : public MovementAction 
    {
    public:
        FindCorpseAction(PlayerbotAI* ai) : MovementAction(ai, "find corpse") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    private:
        // The yards between a place and the nearest creature that would attack a bot there
        float Room(const WorldPosition& place);
        void LookAround();
        std::vector<std::pair<WorldPosition, float>> attackers; // Where they stand, and from how far they attack
        // Where to get up, within reach of the body
        WorldPosition SafestSpot(const WorldPosition& body, float reach);
    };

	class SpiritHealerAction : public MovementAction 
    {
	public:
	    SpiritHealerAction(PlayerbotAI* ai, std::string name = "spirit healer") : MovementAction(ai,name) {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    };
}
