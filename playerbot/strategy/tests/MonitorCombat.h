#pragma once

#include "TestComponent.h"

namespace ai
{
    // =====================================================
    // MonitorCombat - combat-related monitors
    // =====================================================
    class MonitorCombatHp : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "hp"; }
    };

    class MonitorNotInCombat : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "not in combat"; }
    };

    // "attacks focus" | "attacks other": the bot has gone at the creature spawned last, or at another one.
    class MonitorAttacks : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "attacks"; }
    };

    // The bot has picked a neighbour's fight to join.
    class MonitorWantsToHelp : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "wants to help"; }
    };

    class MonitorCombatMob : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "mob"; }
    };

    class MonitorCombatMobHome : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "mob"; }
    };

    class MonitorCombatPartyWiped : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "party wiped"; }
    };

    // "bosses cleared <location>:<entry>,<location>:<entry>,...": leads the party from boss to boss in
    // that order and is met when all are dead. It sends the host to the next living boss and leaves the
    // rest to the bots. Each kill is logged as [TestBoss].
    class MonitorBossesCleared : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "bosses cleared"; }
    };

    // "nobody alive in <location>": no member of the party is alive on that location's map. Unlike
    // "party wiped" it also sees a wipe when somebody has already released and revived outside.
    class MonitorNobodyAliveIn : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "nobody alive in"; }
    };

    class MonitorCombatDeadMobs : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "dead mobs"; }
    };

    // "fights close > <seconds>": in reach of its victim with auto attack on, that long on end.
    class MonitorCombatFightsClose : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "fights close"; }
    };

    // "bolts close", "bolts far": the bot casts a spell with a cast time, begun at an enemy it could hit with its weapon, or at one more than
    // 8 yards away.
    class MonitorCombatBolts : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "bolts"; }
    };

    // "frost shock with flame shock", "frost shock without flame shock": the bot's Frost Shock is on its victim.
    class MonitorCombatFrostShock : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "frost shock"; }
    };

    // "weapon imbued": the weapon in its main hand has a temporary enchantment.
    class MonitorCombatWeaponImbued : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "weapon imbued"; }
    };

    // "second pulled": the first creature the test spawned is in the fight while the one of "ambush" still lives.
    class MonitorSecondPulled : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "second pulled"; }
    };

    // "wasted dot": the bot has just put Insect Swarm or Moonfire on a creature the test spawned that is nearly dead.
    class MonitorWastedDot : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "wasted dot"; }
    };

    // "ambusher dead"
    class MonitorAmbusherDead : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "ambusher dead"; }
    };

    // "interrupts > <count>": the bot, a shaman, has stopped more casts than that.
    class MonitorInterrupts : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "interrupts"; }
    };

    // "casts <spell>": the bot has cast it.
    class MonitorCasts : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "casts"; }
    };

    // "mob hindered": a mob the test spawned, down to 30% health, is slowed, stunned, rooted or kept from running away.
    class MonitorMobHindered : public TestMonitor
    {
    public:
        static bool IsHindered(Unit* mob);
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "mob hindered"; }
    };

    // "mob runs free": such a mob has run away for three seconds without any of that.
    class MonitorMobRunsFree : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "mob runs free"; }
    };

    // "loots weak <percent>": it last looted with less than that much health or mana.
    class MonitorLootsWeak : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "loots weak"; }
    };

    // "loot given up": the bot has written off some loot as out of its reach.
    class MonitorLootGivenUp : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "loot given up"; }
    };

    // "spawned mob looted": nothing is left on a creature the test spawned, or only things the bot did not want: the coins are gone.
    class MonitorSpawnedMobLooted : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "spawned mob looted"; }
    };

    // "skill <id> > <value>"
    class MonitorSkill : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "skill"; }
    };

    // "help party done <quest>": the quest is complete and the party has parted, see HelpParty.
    class MonitorHelpPartyDone : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "help party done"; }
    };

    // "spawned mob dead": the bot has killed one of the creatures the test spawned.
    class MonitorSpawnedMobDead : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "spawned mob dead"; }
    };

    // "target switches > <n>": how often the bot left a creature that was still fighting it for another one.
    class MonitorCombatTargetSwitches : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "target switches"; }
    };

    // "let go > <n>": how often the bot stopped attacking a spawned creature that was still alive.
    class MonitorCombatLetGo : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "let go"; }
    };

    // "tank holds > <percent> for <seconds>": over that long a fight with the spawned creature, which part of the time it was
    // on the test's own bot, the tank. "tank holds < ..." is true when it was less.
    class MonitorTankHolds : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "tank holds"; }
    };

    // "tank gathers < <seconds> for <seconds>": none of the creatures spawned after the first one has spent that long on
    // somebody other than the bot, and nobody in the group died, that long after they came. "> <seconds>": one of them has.
    class MonitorTankGathers : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "tank gathers"; }
    };

    // "all spawned dead": every creature the test spawned is dead.
    class MonitorAllSpawnedDead : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "all spawned dead"; }
    };

    class MonitorCombatTankTargetLoose : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "tank target loose"; }
    };

    class MonitorCombatPartyXp : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "party xp"; }
    };

    class MonitorCombatMobDistance : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "mob distance"; }
    };

    class MonitorCombatGroupDistance : public TestMonitor
    {
    private:
        bool IsConditionMet(const std::string& monitorStr, Player* bot, TestContext& ctx) const override;
        std::string GetName() const override { return "group distance"; }
    };
}