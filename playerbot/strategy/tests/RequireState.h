#pragma once

#include "TestComponent.h"

namespace ai
{
    class RequireBotIs : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require bot is"; }
    };

    class RequireEquip : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require equip"; }
    };

    // "require threat <low>-<high> spell=<id> [school=holy]": puts the spell (a stance, a form) on the bot, and then what
    // 100 threat comes to for it has to be in between.
    class RequireThreat : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require threat"; }
    };

    // "require bot knows <spellId>": FAIL when the bot does not know the spell
    class RequireBotKnows : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require bot knows"; }
    };

    // "require class quest wanted <questId>", "require class quest unwanted <questId>": whether the bot would go and pick it up
    class RequireClassQuestWanted : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require class quest wanted"; }
    };

    class RequireClassQuestUnwanted : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require class quest unwanted"; }
    };

    // "require trip too dangerous <map;x;y;z>", "require trip safe enough <map;x;y;z>": what the bot thinks of the way there
    class RequireTripTooDangerous : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require trip too dangerous"; }
    };

    class RequireTripSafeEnough : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require trip safe enough"; }
    };

    // "require visit too high <npc>", "require visit fine <npc>": whether the bot leaves somebody alone for the creatures around
    class RequireVisitTooHigh : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require visit too high"; }
    };

    class RequireVisitFine : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require visit fine"; }
    };

    // "require area level <map;x;y;z> <from>-<to>": how high the creatures there count for the bot's side
    class RequireAreaLevel : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require area level"; }
    };

    // "require hand-in trip for quest <questId>": the search for trips offers the bot one to who takes it
    class RequireHandInTrip : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require hand-in trip for quest"; }
    };

    // "require no buff for npc <entry>: <spell>": the bot would not choose it to buff while it has business with it
    class RequireNoBuffForNpc : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require no buff for npc"; }
    };

    // "require wants to wear <itemId>": an item it doesn't have, which it would buy, roll need for or choose as a reward
    class RequireWantsToWear : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require wants to wear"; }
    };

    // "require goal put off <questId>": two deaths at the quest's first objective, and only then, make the bot look elsewhere
    class RequireGoalPutOff : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require goal put off"; }
    };

    // "require starts in own valley": at level 1 the trainers where new characters begin are in bounds and those of the next town are not
    class RequireStartsInOwnValley : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require starts in own valley"; }
    };

    // "require graveyard near body": a dead bot gets up at the graveyard nearest its body, wherever it was going
    class RequireGraveyardNearBody : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require graveyard near body"; }
    };

    // "require leaves stealth for loot 1784": standing still in that stealth with the focus mob's body to loot
    class RequireLeavesStealthForLoot : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require leaves stealth for loot"; }
    };

    class RequireTravelCopy : public TestRequire
    {
    public:
        virtual TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require travel copy"; }
    };
}