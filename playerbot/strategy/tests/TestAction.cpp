#include "playerbot/playerbot.h"
#include "Entities/TemporarySpawn.h"
#include "TestAction.h"
#include "TestRegistry.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ChatHelper.h"
#include "playerbot/BotState.h"
#include "playerbot/strategy/values/PositionValue.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/strategy/actions/MovementActions.h"
#include "Grids/GridNotifiers.h"
#include "Grids/GridNotifiersImpl.h"
#include "Grids/CellImpl.h"
#include "Entities/Unit.h"
#include "Spells/Spell.h"
#include "MonitorCombat.h"
#include "MonitorState.h"
#include "MonitorQuest.h"
#include "CommandSetup.h"
#include "CommandParty.h"
#include "CommandFlow.h"
#include "CommandDebug.h"
#include "CommandQuest.h"
#include "CleanupParty.h"
#include "RequireState.h"
#include "TeleportTests.h"

#include <sstream>
#include <fstream>
#include <ctime>
#include <iomanip>
#include <algorithm>
#include <cctype>
#include "MonitorMovement.h"
#include "BossFocusManager.h"
#include "Entities/Transports.h"
#include "playerbot/strategy/values/LastMovementValue.h"

using namespace ai;

TestAction::TestAction(PlayerbotAI* ai, std::string name)
    : Action(ai, name, 1), ctx(), bossFocusMgr(std::make_unique<BossFocusManager>(bot, ai, ctx))
{
    RegisterCommands();
    RegisterMonitors();
    commands.push_back(std::make_unique<RequireEquip>());
    commands.push_back(std::make_unique<RequireTravelCopy>());
    commands.push_back(std::make_unique<RequireBotKnows>());
    commands.push_back(std::make_unique<RequireThreat>());
    commands.push_back(std::make_unique<RequireTripTooDangerous>());
    commands.push_back(std::make_unique<RequireTripSafeEnough>());
    commands.push_back(std::make_unique<RequireVisitTooHigh>());
    commands.push_back(std::make_unique<RequireVisitFine>());
    commands.push_back(std::make_unique<RequireAreaLevel>());
    commands.push_back(std::make_unique<RequireGoalPutOff>());
    commands.push_back(std::make_unique<RequireWantsToWear>());
    commands.push_back(std::make_unique<RequireNoBuffForNpc>());
    commands.push_back(std::make_unique<RequireHandInTrip>());
    commands.push_back(std::make_unique<RequireStartsInOwnValley>());
    commands.push_back(std::make_unique<RequireClassQuestWanted>());
    commands.push_back(std::make_unique<RequireClassQuestUnwanted>());
    commands.push_back(std::make_unique<RequireGraveyardNearBody>());
    commands.push_back(std::make_unique<RequireLeavesStealthForLoot>());
    commands.push_back(std::make_unique<CleanupParty>());
    TestRegistry::GetAvailableTests();
}

void TestAction::RegisterCommands()
{
    commands.push_back(std::make_unique<RequireBotIs>());
    commands.push_back(std::make_unique<CommandSetupTeleportGroup>());
    commands.push_back(std::make_unique<CommandSetupTeleport>());
    commands.push_back(std::make_unique<CommandSetupSafeSpot>());
    commands.push_back(std::make_unique<CommandSetupWalkTowardLava>());
    commands.push_back(std::make_unique<CommandSetupGM>());
    commands.push_back(std::make_unique<CommandSetupMoney>());
    commands.push_back(std::make_unique<CommandSetupReachLevel>());
    commands.push_back(std::make_unique<CommandSetupAuction>());
    commands.push_back(std::make_unique<CommandSetupSetDestination>());
    commands.push_back(std::make_unique<CommandSetupTravelCopy>());
    commands.push_back(std::make_unique<CommandRequireCreatureAlive>());
    commands.push_back(std::make_unique<CommandSetupRpgTarget>());
    commands.push_back(std::make_unique<CommandSetupPull>());
    commands.push_back(std::make_unique<CommandSetupGiveItem>());
    commands.push_back(std::make_unique<CommandSetupEquipItem>());
    commands.push_back(std::make_unique<CommandSpawnMob>());
    commands.push_back(std::make_unique<CommandSetupStealth>());
    commands.push_back(std::make_unique<CommandPremadeTalents>());
    commands.push_back(std::make_unique<CommandSetSkill>());
    commands.push_back(std::make_unique<CommandTradeHour>());
    commands.push_back(std::make_unique<CommandSpawnObject>());
    commands.push_back(std::make_unique<CommandBreakWeapon>());
    commands.push_back(std::make_unique<CommandReleasePet>());
    commands.push_back(std::make_unique<CommandSummonPet>());
    commands.push_back(std::make_unique<CommandSetMana>());
    commands.push_back(std::make_unique<CommandWakeAfter>());
    commands.push_back(std::make_unique<CommandTakeItem>());
    commands.push_back(std::make_unique<CommandLearn>());
    commands.push_back(std::make_unique<CommandTalents>());
    commands.push_back(std::make_unique<CommandSickness>());
    commands.push_back(std::make_unique<CommandAura>());
    commands.push_back(std::make_unique<CommandWound>());
    commands.push_back(std::make_unique<CommandNeighbourInTrouble>());
    commands.push_back(std::make_unique<CommandGhost>());
    commands.push_back(std::make_unique<CommandFall>());
    commands.push_back(std::make_unique<CommandTakePotions>());
    commands.push_back(std::make_unique<CommandTakeFood>());
    commands.push_back(std::make_unique<CommandTakeOffhand>());
    commands.push_back(std::make_unique<CommandTakeHearthstone>());
    commands.push_back(std::make_unique<CommandTakeRanged>());
    commands.push_back(std::make_unique<CommandTakeAmmo>());
    commands.push_back(std::make_unique<CommandForgetFlights>());
    commands.push_back(std::make_unique<CommandUnlearn>());
    commands.push_back(std::make_unique<CommandSetupMail>());
    commands.push_back(std::make_unique<CommandFollowFocus>());
    commands.push_back(std::make_unique<CommandKillFocus>());
    commands.push_back(std::make_unique<CommandAwaitFocusCorpse>());
    commands.push_back(std::make_unique<CommandSetupClearMobs>());
    commands.push_back(std::make_unique<CommandPartySpawnBot>());
    commands.push_back(std::make_unique<CommandPartyDespawnBot>());
    commands.push_back(std::make_unique<CommandPartyForm>());
    commands.push_back(std::make_unique<CommandPartySpawnGroup>());
    commands.push_back(std::make_unique<CommandPartyStrategy>());
    commands.push_back(std::make_unique<CommandPartyWaitForResurrect>());
    commands.push_back(std::make_unique<CommandPartyMana>());
    commands.push_back(std::make_unique<CommandPartyRaid>());
    commands.push_back(std::make_unique<CommandFlowObserve>());
    commands.push_back(std::make_unique<CommandFlowMonitor>());
    commands.push_back(std::make_unique<CommandFlowWaitGroup>());
    commands.push_back(std::make_unique<CommandFlowWaitDestination>());
    commands.push_back(std::make_unique<CommandFlowAmbush>());
    commands.push_back(std::make_unique<CommandFlowWait>());
    commands.push_back(std::make_unique<CommandFlowRepeat>());
    commands.push_back(std::make_unique<CommandSetValue>());
    commands.push_back(std::make_unique<CommandSetupTransportMode>());
    commands.push_back(std::make_unique<CommandSetupBoardTransport>());
    commands.push_back(std::make_unique<CommandDebug>());
    commands.push_back(std::make_unique<CommandRecord>());
    commands.push_back(std::make_unique<CommandRead>());
    commands.push_back(std::make_unique<CommandSetupAcceptQuest>());
    commands.push_back(std::make_unique<CommandSetupForceCompleteQuest>());
    commands.push_back(std::make_unique<CommandSetupDropQuest>());
    commands.push_back(std::make_unique<CommandRequireQuest>());
    commands.push_back(std::make_unique<CommandSetupRewardQuest>());
    commands.push_back(std::make_unique<CommandSetupForceObjectives>());
    commands.push_back(std::make_unique<CommandSetupDo>());
    commands.push_back(std::make_unique<CommandSummonRequest>());
    commands.push_back(std::make_unique<CommandResurrectRequest>());
    commands.push_back(std::make_unique<CommandKillSpawn>());
    commands.push_back(std::make_unique<CommandMoveSpawn>());
    commands.push_back(std::make_unique<CommandEngageSpawn>());
    commands.push_back(std::make_unique<CommandHideSpawn>());
}

void TestAction::RegisterMonitors()
{
    monitors.push_back(std::make_unique<MonitorStateDead>());
    monitors.push_back(std::make_unique<MonitorStateDeadFor>());
    monitors.push_back(std::make_unique<MonitorCombatFightsClose>());
    monitors.push_back(std::make_unique<MonitorCombatBolts>());
    monitors.push_back(std::make_unique<MonitorMobHindered>());
    monitors.push_back(std::make_unique<MonitorCasts>());
    monitors.push_back(std::make_unique<MonitorInterrupts>());
    monitors.push_back(std::make_unique<MonitorWastedDot>());
    monitors.push_back(std::make_unique<MonitorSecondPulled>());
    monitors.push_back(std::make_unique<MonitorAmbusherDead>());
    monitors.push_back(std::make_unique<MonitorMobRunsFree>());
    monitors.push_back(std::make_unique<MonitorCombatWeaponImbued>());
    monitors.push_back(std::make_unique<MonitorCombatFrostShock>());
    monitors.push_back(std::make_unique<MonitorStateTime>());
    monitors.push_back(std::make_unique<MonitorCombatHp>());
    monitors.push_back(std::make_unique<MonitorNotInCombat>());
    monitors.push_back(std::make_unique<MonitorAttacks>());
    monitors.push_back(std::make_unique<MonitorWantsToHelp>());
    monitors.push_back(std::make_unique<MonitorMovementDistance>());
    monitors.push_back(std::make_unique<MonitorMovementStraightDistance>());
    monitors.push_back(std::make_unique<MonitorMovementArrived>());
    monitors.push_back(std::make_unique<MonitorMovementRodeTransport>());
    monitors.push_back(std::make_unique<MonitorMovementPutAcross>());
    monitors.push_back(std::make_unique<MonitorMovementAtTheRail>());
    monitors.push_back(std::make_unique<MonitorMovementBoardedAgain>());
    monitors.push_back(std::make_unique<MonitorMovementLeftTransport>());
    monitors.push_back(std::make_unique<MonitorNotOnMap>());
    monitors.push_back(std::make_unique<MonitorMovementUnderground>());
    monitors.push_back(std::make_unique<MonitorMovementNotSwimming>());
    monitors.push_back(std::make_unique<MonitorMovementLandedNear>());
    monitors.push_back(std::make_unique<MonitorMovementNpcHostile>());
    monitors.push_back(std::make_unique<MonitorMovementKnowsFlight>());
    monitors.push_back(std::make_unique<MonitorMovementInFlight>());
    monitors.push_back(std::make_unique<MonitorMovementTotem>());
    monitors.push_back(std::make_unique<MonitorMovementUnderWater>());
    monitors.push_back(std::make_unique<MonitorMovementFatigueLeft>());
    monitors.push_back(std::make_unique<MonitorMovementCanNotReachNodes>());
    monitors.push_back(std::make_unique<MonitorMovementSpeed>());
    monitors.push_back(std::make_unique<MonitorMovementHeight>());
    monitors.push_back(std::make_unique<MonitorMovementAliveFrom>());
    monitors.push_back(std::make_unique<MonitorMovementSpawnDistance>());
    monitors.push_back(std::make_unique<MonitorCombatMob>());
    monitors.push_back(std::make_unique<MonitorCombatMobHome>());
    monitors.push_back(std::make_unique<MonitorCombatTankTargetLoose>());
    monitors.push_back(std::make_unique<MonitorCombatTargetSwitches>());
    monitors.push_back(std::make_unique<MonitorCombatLetGo>());
    monitors.push_back(std::make_unique<MonitorAllSpawnedDead>());
    monitors.push_back(std::make_unique<MonitorTankHolds>());
    monitors.push_back(std::make_unique<MonitorTankGathers>());
    monitors.push_back(std::make_unique<MonitorCombatDeadMobs>());
    monitors.push_back(std::make_unique<MonitorSpawnedMobDead>());
    monitors.push_back(std::make_unique<MonitorLootGivenUp>());
    monitors.push_back(std::make_unique<MonitorSpawnedMobLooted>());
    monitors.push_back(std::make_unique<MonitorSkill>());
    monitors.push_back(std::make_unique<MonitorHelpPartyDone>());
    monitors.push_back(std::make_unique<MonitorLootsWeak>());
    monitors.push_back(std::make_unique<MonitorCombatPartyXp>());
    monitors.push_back(std::make_unique<MonitorCombatMobDistance>());
    monitors.push_back(std::make_unique<MonitorCombatGroupDistance>());
    monitors.push_back(std::make_unique<MonitorCombatPartyWiped>());
    monitors.push_back(std::make_unique<MonitorBossesCleared>());
    monitors.push_back(std::make_unique<MonitorNobodyAliveIn>());
    monitors.push_back(std::make_unique<MonitorStateFaction>());
    monitors.push_back(std::make_unique<MonitorStateGroupSize>());
    monitors.push_back(std::make_unique<MonitorStateGroupOnMap>());
    monitors.push_back(std::make_unique<MonitorStateLootGuid>());
    monitors.push_back(std::make_unique<MonitorStateStarterGearCount>());
    monitors.push_back(std::make_unique<MonitorStateEquippedCount>());
    monitors.push_back(std::make_unique<MonitorStateEquipQuality>());
    monitors.push_back(std::make_unique<MonitorStateAreaLevelDiff>());
    monitors.push_back(std::make_unique<MonitorAiValue>());
    monitors.push_back(std::make_unique<MonitorStateLootStackNever>());
    monitors.push_back(std::make_unique<MonitorStateActionSpam>());
    monitors.push_back(std::make_unique<MonitorOutgoingMessage>());
    monitors.push_back(std::make_unique<MonitorQuestComplete>());
    monitors.push_back(std::make_unique<MonitorQuestRewarded>());
    monitors.push_back(std::make_unique<MonitorQuestTurnedIn>());
    monitors.push_back(std::make_unique<MonitorNpcDead>());
    monitors.push_back(std::make_unique<MonitorQuestActive>());
    monitors.push_back(std::make_unique<MonitorQuestObjective>());
    monitors.push_back(std::make_unique<MonitorHasItem>());
    monitors.push_back(std::make_unique<MonitorWears>());
    monitors.push_back(std::make_unique<MonitorOnMap>());
    monitors.push_back(std::make_unique<MonitorHasMount>());
    monitors.push_back(std::make_unique<MonitorHasPet>());
    monitors.push_back(std::make_unique<MonitorPetFights>());
    monitors.push_back(std::make_unique<MonitorDemonOut>());
    monitors.push_back(std::make_unique<MonitorHasAura>());
    monitors.push_back(std::make_unique<MonitorLacksAura>());
    monitors.push_back(std::make_unique<MonitorGaveBuff>());
    monitors.push_back(std::make_unique<MonitorPetFed>());
    monitors.push_back(std::make_unique<MonitorKnows>());
    monitors.push_back(std::make_unique<MonitorStopped>());
    monitors.push_back(std::make_unique<MonitorSpawnOnMap>());
    monitors.push_back(std::make_unique<MonitorSpawnAlive>());
    monitors.push_back(std::make_unique<MonitorSpawnResurrected>());
    monitors.push_back(std::make_unique<MonitorSpawnDead>());
    monitors.push_back(std::make_unique<MonitorStateTargetHeld>());
    monitors.push_back(std::make_unique<MonitorStateTargetLost>());
    monitors.push_back(std::make_unique<MonitorStateFocusDropped>());
}

bool TestAction::Execute(Event& event)
{
    Player* requester = event.getOwner();
    if (!requester)
        requester = GetMaster();
    if (!requester)
        requester = bot;

    std::string param = event.getParam();

    //LogToConsole("[TestAction] Execute called with param: " + param + " step" + std::to_string(pc));

    std::string testParam = param;

    if (ctx.result == TestResult::PENDING && !ctx.observing && ctx.pc == 0)
    {
        if (testParam.empty())
        {
            auto strategies = ai->GetStrategies(BotState::BOT_STATE_NON_COMBAT);
            for (const auto& strat : strategies)
            {
                std::string stratStr(strat);
                if (stratStr.find("test::") == 0)
                {
                    testParam = stratStr.substr(6);
                    break;
                }
            }
        }

        if (testParam.empty())
        {
            LogToConsole("[TestAction] No test name specified");
            TellMaster("No test name specified. Available tests:");
            auto tests = TestRegistry::GetAvailableTests();
            for (const auto& t : tests)
                TellMaster("  - " + t);

            ctx.result = TestResult::IMPOSSIBLE;
            ReportResult();
            return true;
        }

        if (!TestRegistry::HasTest(testParam))
        {
            LogToConsole(std::string("[TestAction] Unknown test: ") + testParam);
            TellMaster(std::string("Unknown test: ") + testParam + ". Available tests:");
            auto tests = TestRegistry::GetAvailableTests();
            for (const auto& t : tests)
                TellMaster("  - " + t);

            ctx.result = TestResult::IMPOSSIBLE;
            ReportResult();
            return true;
        }

        ctx.testName = testParam;
        ctx.script = TestRegistry::GetTestScript(ctx.testName);
        ctx.testStartTime = WorldTimer::getMSTime();
        if (bot->IsInWorld())
            ctx.testStartPosition = WorldPosition(bot);

        LastMovement& startMove = AI_VALUE(LastMovement&, "last movement");

        ctx.transportRideCredited = startMove.rideTotalMs + (startMove.ride.active() ? startMove.ride.riddenMs : 0);

        if (TravelTarget* travelTarget = AI_VALUE(TravelTarget*, "travel target"))
            sTravelMgr.SetNullTravelTarget(travelTarget);

        RESET_AI_VALUE(GuidPosition, "rpg target");
        RESET_AI_VALUE(std::set<ObjectGuid>&, "ignore rpg target");
        RESET_AI_VALUE(bool, "travel target active");
        RESET_AI_VALUE2(std::string, "manual string", "future travel purpose");
        RESET_AI_VALUE2(std::string, "manual string", "future travel detail");
        RESET_AI_VALUE2(std::string, "manual string", "future travel condition");

        TellMaster(std::string("Starting test: ") + ctx.testName);
        // The wall-clock start, so the panel's timer need not estimate it from later lines (2026-12-21).
        LogToConsole(std::string("[TestAction] Bot ") + bot->GetName() + " starting test: " + ctx.testName + " at " + std::to_string((uint64)time(nullptr)));
        LogRunRecord("START", "");
    }

    SET_AI_VALUE2(bool, "manual bool", "is running test", true);

    if (ctx.result != TestResult::PENDING)
    {
        RunCleanup();
        ReportResult();
        return true;
    }

#ifdef GenerateBotTests
    if (ai->GetHolder() && ai->GetHolder()->IsTestStopped(bot->GetName()))
    {
        SetResult(TestResult::CANCELLED, "stopped on request");
        return true;
    }
#endif

    // Before the monitors, so the death that ends a test is logged ahead of its verdict.
    LogDeathsAndRevivals();

    if (ctx.observing)
    {
        // Re-anchor the start position when the test moves the bot to another map (the instance tests
        // teleport after the baseline was taken at the spawn city) so "distance traveled/wanted" in
        // timeout messages measures the in-instance anchor instead of a cross-map artifact.
        if (bot->IsInWorld() && ctx.testStartPosition && bot->GetMapId() != ctx.testStartPosition.getMapId())
            ctx.testStartPosition = WorldPosition(bot);

        // Capture the party-XP baseline here rather than at test start: the script may still level the
        // host ("require bot is level") and form the party before observation begins, and both would
        // count as "gained xp" against a start-of-test baseline.
        if (!ctx.partyXpCaptured)
        {
            ctx.partyXpStart = GetPartyXpTotal(bot);
            ctx.partyXpCaptured = true;
            LogToConsole(std::string("[TestParty] ") + ctx.testName + " | " + bot->GetName() + " | " + DescribeParty(bot));
        }

        bossFocusMgr->Update();
        CheckMonitors();
        if (ctx.result != TestResult::PENDING)
        {
            return true;
        }
        return false;
    }

    if (ctx.pc >= (int)ctx.script.size())
    {
        RunCleanup();
        SetResult(TestResult::PASS, "Script completed without explicit result");
        return true;
    }

    std::string message;
    TestResult commandResult = ExecuteCommand(ctx.script[ctx.pc], message);

    // Log command execution for scenario, quest and lab tests
    if (ctx.testName.find("scenario_") == 0 || ctx.testName.find("quest_") == 0 || ctx.testName.find("lab_") == 0 || ctx.testName.find("lab_micro") == 0)
    {
        std::string result = (commandResult == TestResult::PASS ? "PASS" :
                commandResult == TestResult::FAIL               ? "FAIL" :
                commandResult == TestResult::ABORT              ? "ABORT" :
                commandResult == TestResult::IMPOSSIBLE         ? "IMPOSSIBLE" :
                                                                  "PENDING");
        sLog.outString("[TestAction] Bot %s cmd[%d]: %s => %s %s", bot->GetName(), ctx.pc,
            ctx.script[ctx.pc].c_str(), result.c_str(), message.c_str());
    }

    if (ctx.debug)
    {
        std::string result = (commandResult == TestResult::PASS ? "PASS" :
                commandResult == TestResult::FAIL               ? "FAIL" :
                commandResult == TestResult::ABORT              ? "ABORT" :
                commandResult == TestResult::IMPOSSIBLE         ? "IMPOSSIBLE" :
                                                                  "PENDING");

        ai->TellPlayer(requester, std::string("[TestAction] Executed command: ") + ctx.script[ctx.pc] + " => " + result + (message.empty() ? "" : (" (" + message + ")")));

        sLog.outString("[TestAction] Bot %s cmd[%d]: %s => %s %s", bot->GetName(), ctx.pc, ctx.script[ctx.pc].c_str(), result.c_str(), message.c_str());
    }

    if (commandResult == TestResult::PASS)
    {
        ctx.pc++;
    }
    else if (commandResult == TestResult::PENDING)
    {
        return false;
    }
    else
    {
        RunCleanup();
        SetResult(commandResult, message.empty() ? "Command " + ctx.script[ctx.pc] + " failed" : message);
    }

    return true;
}

TestResult TestAction::ExecuteCommand(const std::string& line, std::string& message)
{
    if (line.empty() || line[0] == '#')
        return TestResult::PASS;

    for (const auto& command : commands)
    {
        if (command->Matches(line))
        {
            std::string params;
            if (line.size() > command->GetNameSize())
                params = line.substr(command->GetNameSize());

            return command->Execute(params, bot, ai, ctx, message);
        }
    }

    if (line[0] == '.')
        if (ChatHandler(bot).ParseCommands(line.c_str()))
            return TestResult::PASS;

    ExternalEventHelper helper(context);
    if (helper.ParseChatCommand(line, bot))  
        return TestResult::PASS;       

    return TestResult::FAIL;
}

void TestAction::RunCleanup()
{
    for (size_t i = static_cast<size_t>(std::max(0, ctx.pc)); i < ctx.script.size(); ++i)
    {
        if (ctx.script[i].find("cleanup ") != 0)
            continue;

        std::string message;
        TestResult commandResult = ExecuteCommand(ctx.script[i].substr(8), message);
        (void)commandResult;
    }
}

void TestAction::CheckMonitors()
{
    //LogToConsole("[TestAction] CheckMonitors called, monitor count: " + std::to_string(ctx.monitors.size()));

    UpdateTransportRide();

    for (const auto& monitorStr : ctx.monitors)
    {
        bool known = false;
        for (const auto& monitor : monitors)
        {
            if (monitor->Matches(monitorStr))
            {
                known = true;
                std::string message, params;

                if (monitorStr.size() > monitor->GetNameSize())
                    params = monitorStr.substr(monitor->GetNameSize());

                TestResult r = monitor->Check(params, bot, ctx, message);
                if (r != TestResult::PENDING)
                {
                    SetResult(r, message);
                    return;
                }
            }
        }

        // It would never be met, so a test that should fail could pass.
        if (!known)
        {
            SetResult(TestResult::ABORT, "Unknown monitor: " + monitorStr);
            return;
        }
    }
}

void TestAction::LogDeathsAndRevivals()
{
    std::vector<Player*> members;
    if (Group* group = bot->GetGroup())
    {
        for (auto const& slot : group->GetMemberSlots())
            if (Player* member = sObjectMgr.GetPlayer(slot.guid))
                members.push_back(member);
    }
    else
        members.push_back(bot);

    const uint32 now = WorldTimer::getMSTime();
    const size_t aliveCount = std::count_if(members.begin(), members.end(), [](Player* member) { return member->IsAlive(); });

    for (Player* member : members)
    {
        auto [itr, isNew] = ctx.partyLife.try_emplace(member->GetObjectGuid());
        TestContext::MemberLife& life = itr->second;
        const bool alive = member->IsAlive();

        if (!isNew && alive != life.alive)
        {
            if (!alive)
                ctx.partyDeaths++;

            std::ostringstream out;
            out << (alive ? "[TestRevive] " : "[TestDeath] ") << ctx.testName << " | " << bot->GetName() << " | "
                << member->GetName() << " (" << ChatHelper::formatClass(member->getClass()) << ") ";

            if (alive)
                out << "revived after " << WorldTimer::getMSTimeDiff(life.diedAt, now) / 1000 << "s dead, with "
                    << member->GetHealth() << "/" << member->GetMaxHealth() << " health";
            else
                out << "died, last seen with " << life.health << "/" << life.maxHealth << " health, "
                    << (life.attackers.empty() ? "nothing attacking it" : "attacked by " + life.attackers)
                    << (life.inMagma || member->IsInMagma() ? ", in lava" : "");

            out << "; " << aliveCount << " of " << members.size() << " alive, "
                << WorldTimer::getMSTimeDiff(ctx.testStartTime, now) / 1000 << "s into the test";
            LogToConsole(out.str());
        }

        if (!alive)
        {
            if (isNew || life.alive)
                life.diedAt = now;
            life.alive = false;
            continue;
        }

        life.alive = true;
        life.health = member->GetHealth();
        life.maxHealth = member->GetMaxHealth();
        life.inMagma = member->IsInMagma();
        life.attackers.clear();

        // Another map's creatures belong to another thread.
        if (!member->IsInWorld() || !bot->IsInWorld() || member->GetMap() != bot->GetMap())
            continue;

        for (Unit* attacker : member->getAttackers())
        {
            if (!life.attackers.empty())
                life.attackers += ", ";
            life.attackers += std::string(attacker->GetName()) + " (" + std::to_string(int(attacker->GetHealthPercent())) + "%)";
        }
    }
}

void TestAction::UpdateTransportRide()
{
    if (!bot->IsInWorld())
        return;

    GenericTransport* transport = bot->GetTransport();
    uint32 now = WorldTimer::getMSTime();
    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");

    auto creditRide = [this](uint32 delta, uint32 entry)
    {
        if (!delta)
            return;

        ctx.transportRideMs[0] += delta;

        if (entry)
            ctx.transportRideMs[entry] += delta;
    };

    const uint32 rideTotal = lastMove.rideTotalMs + (lastMove.ride.active() ? lastMove.ride.riddenMs : 0);

    if (rideTotal > ctx.transportRideCredited)
    {
        creditRide(rideTotal - ctx.transportRideCredited, lastMove.ride.active() ? lastMove.ride.entry : lastMove.lastRideEntry);
        ctx.transportRideCredited = rideTotal;
    }
    else if (rideTotal < ctx.transportRideCredited)
        ctx.transportRideCredited = rideTotal;

    // A map change takes the bot off for a moment
    if (transport && !ctx.transportRideOnLastTick
        && (!ctx.transportBoardings || !ctx.transportLeaveTick || WorldTimer::getMSTimeDiff(ctx.transportLeaveTick, now) > 2000))
        ctx.transportBoardings++;

    if (transport)
        ctx.transportLeaveTick = 0;
    else if (ctx.transportRideOnLastTick)
    {
        WorldPosition botPos(bot);

        ctx.transportLeaveTick = now;
        ctx.transportLeaveAtStop = ctx.transportRideLastAtStop
            || (botPos.getMapId() == ctx.transportRideLastPos.getMapId() && botPos.distance(ctx.transportRideLastPos) <= 75.0f);
    }
    else if (ctx.transportLeaveTick && WorldTimer::getMSTimeDiff(ctx.transportLeaveTick, now) >= 10000)
    {
        if (!ctx.transportLeaveAtStop)
            ctx.transportLeftAway = true;

        ctx.transportLeaveTick = 0;
    }

    WorldPosition stopPosition;

    ctx.transportRideOnLastTick = transport != nullptr;
    ctx.transportRideLastPos = transport ? WorldPosition(bot) : WorldPosition();
    ctx.transportRideLastAtStop = transport && MovementAction::TransportAtStop(transport, stopPosition);
}

void TestAction::SetResult(TestResult newResult, const std::string& msg)
{
    if (ctx.result != TestResult::PENDING)
        return;

    ctx.result = newResult;
    ctx.resultMessage = msg;

    // Left behind, they joined in the next test on the same spot.
    if (bot->IsInWorld())
        for (ObjectGuid guid : ctx.spawnedMobs)
            if (Creature* mob = bot->GetMap()->GetCreature(guid))
            {
                // A summoned creature that is only despawned comes back to life after its respawn time.
                if (mob->IsTemporarySummon())
                    static_cast<TemporarySpawn*>(mob)->UnSummon();
                else
                    mob->ForcedDespawn();
            }
    ctx.spawnedMobs.clear();

    if (ctx.spawnRequest)
    {
        if (ctx.spawnRequest->done.load(std::memory_order_acquire))
            ctx.RecordCreatedGroup(ctx.spawnRequest->messages);
        ctx.spawnRequest->cancelled.store(true, std::memory_order_release);
        ctx.spawnRequest.reset();
    }

    std::string resultStr;
    switch (newResult)
    {
        case TestResult::PASS: resultStr = "PASS"; break;
        case TestResult::FAIL: resultStr = "FAIL"; break;
        case TestResult::ABORT: resultStr = "ABORT"; break;
        case TestResult::CANCELLED: resultStr = "CANCELLED"; break;
        default: resultStr = "UNKNOWN"; break;
    }

    TellMaster(std::string("TEST ") + resultStr + ": " + msg);
    LogToConsole(std::string("[TestAction] Bot ") + bot->GetName() + " test " + resultStr + ": " + msg);
}

void TestAction::ReportResult()
{
    if (ctx.result == TestResult::PENDING)
        return;

    std::string resultStr;
    switch (ctx.result)
    {
        case TestResult::PASS: resultStr = "PASS"; break;
        case TestResult::FAIL: resultStr = "FAIL"; break;
        case TestResult::ABORT: resultStr = "ABORT"; break;
        case TestResult::CANCELLED: resultStr = "CANCELLED"; break;
        case TestResult::IMPOSSIBLE: resultStr = "IMPOSSIBLE"; break;
        default: resultStr = "UNKNOWN"; break;
    }

    time_t now = time(nullptr);
    char timestamp[64];
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", localtime(&now));

    std::string logLine = "[BOTTEST] " + std::string(timestamp) + " | " +
        bot->GetName() + " | " + ctx.testName + " | " + resultStr + " | " +
                          ctx.resultMessage;
    LogToConsole(logLine);
    LogToFile(logLine);
    LogRunRecord("END", resultStr);

    RESET_AI_VALUE2(bool, "manual bool", "is running test");

#ifdef GenerateBotTests 
    if (ai->GetHolder())
        ai->GetHolder()->DepositTestResult(ctx.testName, resultStr, bot->GetName());
#endif

    // By the holder that made them; what is left without one, the reset below deletes.
    if (ai->GetHolder())
    {
        for (ObjectGuid const& guid : ctx.spawnedBots)
            if (guid.IsPlayer())
                ai->GetHolder()->DeleteBotDeferred(guid, true);
        ctx.spawnedBots.clear();
    }

    DeactivateStrategy();

    TellMaster("Test complete: " + resultStr);

    if (sRandomPlayerbotMgr.GetValue(bot, "temporary"))
    {
        std::string logLine = "[BOTTEST] " + std::string(timestamp) + " | " +
            bot->GetName() + " | deleting bot";

        LogToConsole(logLine);

        // At once: a logout by request comes after the delete and saves the bot again.
        if (ai->GetHolder())
            ai->GetHolder()->DeleteBotDeferred(bot->GetObjectGuid(), true);
    }
}

void TestAction::TellMaster(const std::string& msg)
{
    Player* master = ai->GetMaster();
    if (master)
        ai->TellPlayer(master, "[TEST] " + msg);
    else
        ai->TellPlayer(bot, "[TEST] " + msg);
}

void TestAction::LogToConsole(const std::string& msg)
{
    sLog.outString("%s", msg.c_str());
}

void TestAction::LogToFile(const std::string& msg)
{
    sPlayerbotAIConfig.logRaw("bot_test_results.log", msg);
}

void TestAction::LogRunRecord(const std::string& kind, const std::string& verdict)
{
    if (!sPlayerbotAIConfig.hasLog("bot_test_runs.csv"))
        return;

    if (kind == "END" && !ctx.testStartTime)
        return;

    auto quoted = [](std::string text)
    {
        for (char& c : text)
            if (c == '"' || c == '\n' || c == '\r')
                c = c == '"' ? '\'' : ' ';
        return "\"" + text + "\"";
    };

    std::string travelTarget;
    std::string lastAction;
    if (kind == "END")
    {
        lastAction = ai->HandleRemoteCommand("action");
        TravelTarget* target = AI_VALUE(TravelTarget*, "travel target");
        if (target && target->GetDestination())
            travelTarget = target->GetDestination()->GetTitle();
    }

    std::ostringstream out;
    out << sPlayerbotAIConfig.GetTimestampStr() << "+00," << time(nullptr) << "," << kind << ",";
    out << bot->GetObjectGuid().GetCounter() << "," << bot->GetName() << "," << ctx.testName << "," << verdict << ",";
    out << (kind == "END" && ctx.testStartTime ? WorldTimer::getMSTimeDiff(ctx.testStartTime, WorldTimer::getMSTime()) : 0) << ",";
    out << sPlayerbotAIConfig.LocationColumns(bot) << ",";
    out << quoted(kind == "END" ? ctx.resultMessage : "") << "," << quoted(lastAction) << "," << quoted(travelTarget);
    sPlayerbotAIConfig.logRaw("bot_test_runs.csv", out.str());
}

void TestAction::DeactivateStrategy()
{       
    std::string strategyName = "test::" + ctx.testName;
    ai->ChangeStrategy("-" + strategyName, BotState::BOT_STATE_ALL);
            
    ctx.Reset();
}

void TestAction::RegisterTest(const std::string& name, const std::vector<std::string>& script)
{
    TestRegistry::RegisterTest(name, script);
}

bool TestAction::HasTest(const std::string& name)
{
    return TestRegistry::HasTest(name);
}

std::vector<std::string> TestAction::GetTestScript(const std::string& name)
{
    return TestRegistry::GetTestScript(name);
}

std::vector<std::string> TestAction::GetAvailableTests()
{
    return TestRegistry::GetAvailableTests();
}