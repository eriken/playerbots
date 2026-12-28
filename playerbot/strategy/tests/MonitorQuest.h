#pragma once

#include "TestComponent.h"

namespace ai
{
    // =====================================================
    // MonitorQuest - quest-related monitors
    // =====================================================

    // "quest <id> complete" => checks QUEST_STATUS_COMPLETE or QUEST_STATUS_REWARDED
    class MonitorQuestComplete : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "quest complete"; }
    };

    // "quest <id> rewarded" => checks QUEST_STATUS_REWARDED only
    class MonitorQuestRewarded : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "quest rewarded"; }
    };

    class MonitorQuestTurnedIn : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "quest turnedin"; }
    };

    // "quest <id> active" => checks bot has the quest in log (any non-NONE status)
    class MonitorQuestActive : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "quest active"; }
    };

    // "quest <id> objective <n> done" => checks a specific quest objective is satisfied
    class MonitorQuestObjective : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "quest objective"; }
    };

    // "npc dead <location>" => true when the named creature location has no live unit on the bot's map.
    // Used to abort (not fail) quest tests whose giver/taker died mid-run.
    class MonitorNpcDead : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "npc dead"; }
    };

    // "wears <id>" => the item is worn, bags and quivers included
    class MonitorWears : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "wears"; }
    };

    // "has item <id>" => checks bot has at least one of item, or "has item <id> > <n>", "has item <id> < <n>"
    class MonitorHasItem : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "has item"; }
    };

    // "on map <id>" => checks bot is on specific map
    class MonitorOnMap : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "on map"; }
    };

    // "has pet" => the bot has a living hunter pet out
    class MonitorHasPet : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "has pet"; }
    };

    // "pet fights" => the bot's pet has a victim
    class MonitorPetFights : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "pet fights"; }
    };

    // "demon out <entry>" => that demon is out: 416 imp, 1860 voidwalker
    class MonitorDemonOut : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "demon out"; }
    };

    // "has aura <spellId>" => the bot has that aura, such as a druid's form
    class MonitorHasAura : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "has aura"; }
    };

    class MonitorLacksAura : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "lacks aura"; }
    };

    // "gave npc <entry> a buff", "gave player a buff" => one near the bot has an aura from it
    class MonitorGaveBuff : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "gave"; }
    };

    // "pet fed" => the bot's hunter pet is eating (Feed Pet Effect)
    class MonitorPetFed : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "pet fed"; }
    };

    // "stopped ahead of <x> <y> from <x> <y>" => standing within reach of the first point, on the side of the second.
    // "stopped past <x> <y> from <x> <y>" => the same on the far side.
    class MonitorStopped : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "stopped"; }
    };

    // "knows <spellId>" => the bot has learned the spell
    class MonitorKnows : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "knows"; }
    };

    // "has mount" => checks bot has a usable mount
    class MonitorHasMount : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "has mount"; }
    };
}
