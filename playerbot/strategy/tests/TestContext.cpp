#include "TestContext.h"
#include "playerbot/PlayerbotMgr.h"
#include "playerbot/RandomPlayerbotMgr.h"

using namespace ai;

void TestContext::Reset()
{
    script.clear();
    pc = 0;
    observing = false;
    testStartTime = 0;
    monitorTime = 0;
    waitTime = 0;
    monitors.clear();
    deferredCleanups.clear();
    cleanupPc = 0;
    cleanupPrepared = false;
    combatSeen = false;
    tankTargetLoose = false;
    tankTargetLogged = false;
    whoResponded = false;
    result = TestResult::PENDING;
    resultMessage.clear();
    testName.clear();
    testStartPosition = WorldPosition();
    destinationPosition = GuidPosition();
    partyXpStart = 0;
    partyXpCaptured = false;
    partyLife.clear();
    bossesKilled.clear();
    bossesSeen.clear();
    currentBoss = bossStartedAt = bossDirectedAt = bossCount = partyDeaths = 0;
    travelCopyTitle.clear();
    observedDeadMobs.clear();
    resurrectMapId = 0;
    resurrectX = resurrectY = resurrectZ = 0.0f;
    hasResurrectRequest = false;
    groupMembersSeenOnMap.clear();

    for (ObjectGuid const& guid : spawnedBots)
    {
        if (guid && guid.IsPlayer())
        {
            sRandomPlayerbotMgr.DeleteBotDeferred(guid, true);
        }
    }
    spawnedBots.clear();

    if (spawnRequest)
        spawnRequest->cancelled.store(true, std::memory_order_release);

    spawnRequest.reset();
    deliveredGroupMembers.clear();
    groupOnMapExpected = 0;
    lootStackSeen = false;
    actionSpamArmed = false;
    targetHeldSeen = false;
    transportRideMs.clear();
    transportRideCredited = 0;
    transportRideOnLastTick = false;
    transportRideLastPos = WorldPosition();
    transportRideLastAtStop = false;
    transportLeaveTick = 0;
    transportLeaveAtStop = false;
    transportLeftAway = false;
    transportBoardings = 0;
}

bool TestContext::RecordCreatedGroup(const std::list<std::string>& messages)
{
    static const std::string created = "Bot created: ";
    bool complete = true;
    for (const std::string& line : messages)
    {
        if (line.find(created) != 0)
            continue;

        const ObjectGuid guid = sObjectMgr.GetPlayerGuidByName(line.substr(created.size()));
        if (!guid)
            complete = false;
        else if (std::find(spawnedBots.begin(), spawnedBots.end(), guid) == spawnedBots.end())
            spawnedBots.push_back(guid);
    }

    return complete;
}

void TestContext::RecordDeliveredGroupMember(ObjectGuid guid)
{
    std::lock_guard<std::mutex> lock(groupDeliveryMutex);
    deliveredGroupMembers.insert(guid);
}

std::set<ObjectGuid> TestContext::GetDeliveredGroupMembers()
{
    std::lock_guard<std::mutex> lock(groupDeliveryMutex);
    return deliveredGroupMembers;
}