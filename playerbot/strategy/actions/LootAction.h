#pragma once
#include "playerbot/LootObjectStack.h"
#include "MovementActions.h"

namespace ai
{
    class LootAction : public MovementAction
    {
    public:
        LootAction(PlayerbotAI* ai) : MovementAction(ai, "loot") {}
        virtual bool Execute(Event& event) override;
    };

    class OpenLootAction : public MovementAction
    {
    public:
        OpenLootAction(PlayerbotAI* ai) : MovementAction(ai, "open loot") {}
        virtual bool Execute(Event& event) override;

    private:
        bool DoLoot(LootObject& lootObject);
        ObjectGuid failing; // What it can't get open
        time_t failingSince = 0;
        time_t failedAt = 0;
        ObjectGuid gathering; // The vein or herb it works at, and how many times it has tried
        uint32 gatherings = 0;
        uint32 GetOpeningSpell(LootObject& lootObject);
        uint32 GetOpeningSpell(LootObject& lootObject, GameObject* go);
        bool CanOpenLock(LootObject& lootObject, const SpellEntry* pSpellInfo, GameObject* go);
        bool CanOpenLock(uint32 skillId, uint32 reqSkillValue);
    };

    class FetchObjectAction : public MovementAction
    {
    public:
        FetchObjectAction(PlayerbotAI* ai) : MovementAction(ai, "fetch object") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
        virtual bool isPossible() override { return true; }

    private:
        void UpdateClock();
        bool IsTimedOut();
        bool IsMultiUseNode(GameObject* go);
        Player* GetRequester();
        void Finish(bool restoreMode);
    };

    class StoreLootAction : public Action
    {
    public:
        StoreLootAction(PlayerbotAI* ai) : Action(ai, "store loot") {}
        virtual bool Execute(Event& event) override;
        static bool IsLootAllowed(ItemQualifier& itemQualifier, PlayerbotAI *ai);
    };

    class ReleaseLootAction : public MovementAction
    {
    public:
        ReleaseLootAction(PlayerbotAI* ai) : MovementAction(ai, "release loot") {}
        virtual bool Execute(Event& event) override;
    };
}
