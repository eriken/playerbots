#pragma once

#include "TestComponent.h"

namespace ai
{
    // =====================================================
    // MonitorMovement - movement-related monitors
    // =====================================================
    class MonitorMovementDistance : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "distance to"; }
    protected:
        bool DistanceMet(const std::string& monitorStr, Player* bot, bool straight = false) const;
    };

    // As "distance to", but never the length of the path, which is a detour over the travel nodes when the
    // path search falls short: a bot can stand at the goal and still count as far away.
    class MonitorMovementStraightDistance : public MonitorMovementDistance
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "straight distance to"; }
    };

    class MonitorMovementArrived : public MonitorMovementDistance
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "arrived"; }
    };

    class MonitorMovementRodeTransport : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "rode transport"; }
    };

    // "monitor put across": the bot was put on or off a transport instead of walking
    class MonitorMovementPutAcross : public TestMonitor
    {
    public:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
    protected:
        std::string GetName() const override { return "put across"; }
    };

    // "monitor at the rail": the bot stands on a ship or zeppelin with less than 1.5 yards of deck on some side
    class MonitorMovementAtTheRail : public TestMonitor
    {
    public:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
    protected:
        std::string GetName() const override { return "at the rail"; }
    };

    // "monitor boarded again": the bot is aboard for the second time, so it got off a ship it should have stayed on
    class MonitorMovementBoardedAgain : public TestMonitor
    {
    public:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
    protected:
        std::string GetName() const override { return "boarded again"; }
    };

    class MonitorMovementLeftTransport : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "left transport"; }
    };

    class MonitorNotOnMap : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "not on map"; }
    };

    // In deep water for ten seconds while walking on it, or on the bottom, or without the clients knowing that it swims.
    class MonitorMovementNotSwimming : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "not swimming"; }
    };

    // "landed near <location> <yards>": it is within that distance of the place and not in flight.
    class MonitorMovementLandedNear : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "landed near"; }
    };

    // "knows flight <node>": it has learned that flight point. "in flight": it sits on a flight master's beast.
    class MonitorMovementKnowsFlight : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "knows flight"; }
    };

    class MonitorMovementInFlight : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "in flight"; }
    };

    // "totem in combat", "totem out of combat": a totem of its own stands while the bot is in combat, or hasn't been for 10 s.
    class MonitorMovementTotem : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "totem"; }
    };

    // "npc hostile <entry>": the bot expects creatures of that kind to be hostile, without seeing one.
    class MonitorMovementNpcHostile : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "npc hostile"; }
    };

    // "under water > <n>": without air for n seconds on end; "under water < <n>": it has had air within n seconds.
    class MonitorMovementUnderWater : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "under water"; }
    };

    // "fatigue left < <n>": in deep sea, with fewer than n seconds left before exhaustion hurts it.
    class MonitorMovementFatigueLeft : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "fatigue left"; }
    };

    class MonitorMovementUnderground : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "underground"; }
    };

    class MonitorMovementCanNotReachNodes : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "can not reach nodes"; }
    };

    class MonitorMovementSpeed : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "speed"; }
    };

    // "height < 18": the z of where the bot is
    class MonitorMovementHeight : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "height"; }
    };

    // "alive 25 from <place>": the bot is alive, and further off than that
    class MonitorMovementAliveFrom : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "alive"; }
    };

    class MonitorMovementSpawnDistance : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "spawn distance"; }
    };
}