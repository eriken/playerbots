#pragma once

#include "TestComponent.h"

namespace ai
{
    // =====================================================
    // CommandSetup - setup commands (teleport, gm, item, etc.)
    // =====================================================
    class CommandSetupTeleport : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "teleport"; }
    };

    // safe spot <creature entry>: if the host stands where there is no floor within 3 yards below it,
    // or in lava or slime, move it toward that creature a yard at a time to the first point that is
    // solid and dry. Runs after teleporting to a computed approach point, before "teleport group".
    class CommandSetupSafeSpot : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "safe spot"; }
    };

    // walk toward lava <map;x;y;z;o>: send the host in a straight line, without pathfinding, to a point in
    // lava on its map. Passes when it has moved and ends up dry: the core ends a bot's path before lava.
    class CommandSetupWalkTowardLava : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "walk toward lava"; }
    private:
        uint32 startedAt = 0;
        WorldPosition start;
    };

    class CommandSetupGM : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "gm"; }
    };

    // "money <copper>": the bot has exactly this much money.
    class CommandSetupMoney : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "money"; }
    };

    // "reach level <n>": the bot gains the levels up to this one, as from experience.
    class CommandSetupReachLevel : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "reach level"; }
    };

    // "auction <item> <copper>": someone else has it up for sale at this buyout, for ten minutes, in the bot's auction house.
    class CommandSetupAuction : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "auction"; }
    };

    class CommandSetupGiveItem : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "give"; }
    };

    class CommandSetupEquipItem : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "equip"; }
    };

    class CommandSetupClearMobs : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "clear"; }
    };

    class CommandSetupSetDestination : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "set destination"; }
    };

    class CommandSetupTravelCopy : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "copy travel target"; }
    };

    // BL-47(a) follow-up (five_signets): verify that the creature behind a named location is actually
    // ALIVE in the world near the bot. A dead/despawned giver turned into a 900 s accept-timeout FAIL;
    // this turns the same condition into an honest ABORT at setup. Usage:
    //   "require creature alive <location> [yd]"  (yd defaults to 300)
    class CommandRequireCreatureAlive : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "require creature alive"; }
    };

    // BL-46: aim the bot's rpg machinery at a specific world object (e.g. quest_<id>_giver).
    // The rest of the chain (arrival -> rpg trigger -> accept) runs normally afterwards.
    class CommandSetupRpgTarget : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "set rpg target"; }
    };

    class CommandSetupTeleportGroup : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "teleport group"; }
    };

    class CommandSetupPull : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "pull"; }
    };

    class CommandSpawnMob : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "spawn mob"; }
    };

    // "premade talents <name of a spec>": the bot takes that premade spec, as it would on gaining a level.
    class CommandPremadeTalents : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "premade talents"; }
    };

    // "set skill <id> <value>", as after much practice
    class CommandSetSkill : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "set skill"; }
    };

    // spawn object <entry> [dist=<yards>]: a vein, herb or chest beside the bot, for a minute and a half
    class CommandSpawnObject : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "spawn object"; }
    };

    // trade hour: time for a tailor or a miner to see to its trade
    class CommandTradeHour : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "trade hour"; }
    };

    // break weapon: wears the main hand weapon down to nothing, as many fights would.
    class CommandBreakWeapon : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "break weapon"; }
    };

    // summon pet <entry> [passive]: a warlock's demon out at once, left passive as after a pull that was cut short
    class CommandSummonPet : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai,
            TestContext& ctx, std::string& message) override;
        std::string GetName() const override { return "summon pet"; }
    };

    // take item <id>: all of them, out of the bags
    class CommandTakeItem : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai,
            TestContext& ctx, std::string& message) override;
        std::string GetName() const override { return "take item"; }
    };

    // set mana <percent>
    class CommandSetMana : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai,
            TestContext& ctx, std::string& message) override;
        std::string GetName() const override { return "set mana"; }
    };

    // wake after <seconds>: ends what the bot waits for then, as some brief action in between does. The test itself waits with it.
    class CommandWakeAfter : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai,
            TestContext& ctx, std::string& message) override;
        std::string GetName() const override { return "wake after"; }
    };

    // release pet: a hunter as a world bot is before the taming quests: no pet, saved or out, and
    // none of the pet spells those quests teach.
    class CommandReleasePet : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "release pet"; }
    };

    // learn <spellId>: teaches the bot a spell.
    class CommandLearn : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "learn"; }
    };

    // sickness [<seconds>]: resurrection sickness, as from a spirit healer. Ten minutes of it unless told otherwise.
    class CommandSickness : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "sickness"; }
    };

    // aura <spell id>: the spell has been cast on the bot, by itself.
    class CommandAura : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "aura"; }
    };

    // wound <percent>: leaves the bot that much of its health.
    class CommandWound : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "wound"; }
    };

    // neighbour in trouble <creature> [dist=<yards>] [level=<level>] [wound=<percent>] [hurt=<percent>] [hp=<times>]: the spawned
    // bot, no party member, stands that far off with "wound" health left, and the creature, with "hurt" health left, is at it.
    class CommandNeighbourInTrouble : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "neighbour in trouble"; }
    };

    // ghost <location>: the bot dies and leaves its corpse where it stands; its ghost starts at the location.
    class CommandGhost : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "ghost"; }
    };

    // fall <yards>: drops the bot from that high above where it stands.
    class CommandFall : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot,
                          PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
        std::string GetName() const override { return "fall"; }
    };

    // unlearn <spell>: test bots come with weapon skills that others have to learn.
    class CommandForgetFlights : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "forget flights"; }
    };

    class CommandUnlearn : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "unlearn"; }
    };

    // take ranged: whatever is in the ranged slot goes.
    class CommandTakeRanged : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "take ranged"; }
    };

    // take ammo: every arrow and bullet goes.
    class CommandTakeAmmo : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "take ammo"; }
    };

    // take potions: every potion, healthstone and the like in the bags; new test bots come with some.
    class CommandTakePotions : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "take potions"; }
    };

    // take food: all food and drink.
    class CommandTakeFood : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "take food"; }
    };

    // take offhand: whatever is in the off-hand goes.
    class CommandTakeHearthstone : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "take hearthstone"; }
    };

    class CommandTakeOffhand : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "take offhand"; }
    };

    // talents <tab>: puts the talent points into the first row of that tab (0-2), and picks the strategies again.
    class CommandTalents : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "talents"; }
    };

    // mail <itemId>: puts a letter with one such item in the bot's mailbox, as an auction that didn't sell would.
    class CommandSetupMail : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "mail"; }
    };

    class CommandSetupStealth : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "stealth"; }
    };

    class CommandFollowFocus : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "follow focus"; }
    };

    class CommandKillFocus : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "kill focus"; }
    };

    class CommandAwaitFocusCorpse : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "await focus corpse"; }
    };

    class CommandSetValue : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "set value"; }
    };

    class CommandSetupTransportMode : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "set transport mode"; }
    };

    class CommandSetupBoardTransport : public TestCommand
    {
    public:
        TestResult Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message) override;
    protected:
        std::string GetName() const override { return "board transport"; }
    };
}