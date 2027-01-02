#pragma once

#include "playerbot/strategy/Action.h"
#include "RpgAction.h"
#include "playerbot/strategy/values/LastMovementValue.h"

namespace ai
{
    class ChooseRpgTargetAction : public Action {
    public:
        ChooseRpgTargetAction(PlayerbotAI* ai, std::string name = "choose rpg target") : Action(ai, name) {}

        virtual bool Execute(Event& event);
        virtual bool isUseful();

        std::unordered_map<ObjectGuid, float> GetTargets(Player* requester, bool debug = false);

        std::string GetRpgActionReason(ObjectGuid target) { auto reason = rgpActionReason.find(target); if (reason != rgpActionReason.end())  return reason->second; return ""; }
    private:        
        float getMaxRelevance(GuidPosition guidP);
        bool HasSameTarget(ObjectGuid guid, uint32 max, std::list<ObjectGuid>& nearGuids);

        std::unordered_map <ObjectGuid, std::string> rgpActionReason;
    };

    // The spirit of Lunaclaw stays for two minutes. Whom to go to is a draw, and bots with a target draw no new one: a druid
    // stood by the Moonkin Stone for 40 seconds and left for another quest (2026-12-30).
    class GoToSummonedGossipCreatureAction : public Action {
    public:
        GoToSummonedGossipCreatureAction(PlayerbotAI* ai) : Action(ai, "go to summoned gossip creature") {}

        virtual bool Execute(Event& event) override;
    };

    // Buys an ale for the guard of the barrel in Kharanos, and hands in Bitter Rivals while he is away.
    class DistractBarrelGuardAction : public MovementAction {
    public:
        DistractBarrelGuardAction(PlayerbotAI* ai) : MovementAction(ai, "distract barrel guard") {}

        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    private:
        time_t since = 0, restUntil = 0;
    };

    class ClearRpgTargetAction : public ChooseRpgTargetAction {
    public:
        ClearRpgTargetAction(PlayerbotAI* ai) : ChooseRpgTargetAction(ai, "clear rpg target") {}
    };

}