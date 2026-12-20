#pragma once

#include "TestComponent.h"

namespace ai
{
    // =====================================================
    // CommandParty - party management commands
    // =====================================================
    class CommandPartySpawnBot : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "spawn"; }
    };

    class CommandPartyDespawnBot : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "despawn"; }
    };

    class CommandPartyForm : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "form"; }
    };

    class CommandPartySpawnGroup : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "mgroup"; }
    };

    // party strategy <co|nc> <changes>: applies a strategy change ("-travel,-rpg") to every member of
    // the host's group, the host included. Boss scenarios use it to turn off the random-bot travel and
    // roaming AI, which otherwise walks a member off toward a city errand before the pull.
    class CommandPartyStrategy : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "party strategy"; }
    };

    // "party mana set healer=80 dps=70/100" sets the mana percentages of the host's group; the dps list is in
    // the order the bots were spawned, the last one counts for the rest. "party mana expect waiting|ready"
    // checks whether the host waits for mana. "party mana recover <seconds>" waits until it no longer does
    // and everybody is full. "party mana expect engaged <seconds>" waits until nobody is
    // drinking and all but the healers fight.
    class CommandPartyMana : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "party mana"; }
    };

    // "party wait for resurrect" keeps members of the host's group, the host included, where they die
    // until someone resurrects them. Otherwise a dead bot releases at once and revives outside the
    // instance: a host there loses sight of the boss, and a wiped party never counts as all dead.
    class CommandPartyWaitForResurrect : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "party wait for resurrect"; }
    };

    class CommandPartyRaid : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "raid"; }
    };
}
