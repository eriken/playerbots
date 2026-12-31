#pragma once

#include <vector>
#include <string>
#include <set>
#include <map>
#include <cstdint>
#include <memory>
#include <mutex>
#include "Globals/ObjectMgr.h"
#include "playerbot/GuidPosition.h"
#include "playerbot/WorldPosition.h"

class ObjectGuid;
struct BotCreateResult;

namespace ai
{
    enum class TestResult
    {
        PENDING,
        IMPOSSIBLE,
        PASS,
        FAIL,
        ABORT,
        CANCELLED
    };

    struct TestContext
    {
        std::vector<std::string> script;        
        int pc;                                 
        bool observing;                         
        uint32 testStartTime;                   
        uint32 monitorTime;
        uint32 waitTime;                        
        uint32 undergroundCount;
        uint32 foughtAt = 0;           // ms, when "totem" last saw the bot in combat
        bool frostShockSeen = false;   // Whether "frost shock without" has seen the one that is on the victim
        uint32 meleeSince = 0;         // ms, since when "fights close" has seen the bot swing at a mob in reach
        uint32 runsFreeSince = 0;      // ms, since when "mob runs free" has seen a spawned mob run away unhindered
        uint32 reachSince = 0;         // ms, since when "bolts" has seen the victim in reach of the weapon
        uint32 notSwimmingSince = 0;   // ms, since when the bot has been in deep water without swimming

        // Consecutive ticks the "can not reach nodes" monitor saw no pathable node. Right after
        // a teleport the target grid/mmaps may not be loaded yet, so the monitor only fails after
        // a grace period instead of on the first tick (same pattern as undergroundCount).
        uint32 cannotReachCount;
        bool combatSeen;
        bool tankTargetLoose = false;
        ObjectGuid lastVictim; // "let go": whom the bot attacked at the last look
        bool wasInCombat = false;
        uint32 letGo = 0;
        bool tankTargetLogged = false;
        uint32 focusMobEntry;                   
        ObjectGuid focusMobGuid;                
        std::vector<ObjectGuid> spawnedMobs; // by "spawn mob", gone when the test ends
        std::shared_ptr<ObjectGuid> ambusher; // by "ambush", empty until it came
        bool focusMobKilled;                    
        bool focusMobPassive;                   
        std::vector<ObjectGuid> spawnedBots;    
        std::shared_ptr<BotCreateResult> spawnRequest;
        std::string travelCopyTitle;
        std::vector<std::string> monitors;      
        std::vector<std::string> deferredCleanups;
        size_t cleanupPc;
        bool cleanupPrepared;
        bool whoResponded;
        TestResult result;                       
        std::string resultMessage;
        std::string testName;                    
        WorldPosition testStartPosition;
        GuidPosition destinationPosition;

        // Party XP total (all group members) captured when the test starts. The "party xp" monitor
        // measures the gain against this baseline: kill/loot-driven corpses near the host are too
        // transient (bots loot instantly) for sparse-start instances, so "party cleared trash" is
        // asserted on accumulated party XP instead.
        uint32 partyXpStart = 0;
        bool partyXpCaptured = false;

        // Each party member's state on the last tick, to log deaths and revivals. A dead player has no
        // attackers any more, so what it was up against has to come from the tick before.
        struct MemberLife
        {
            bool alive = true;
            uint32 diedAt = 0;
            uint32 health = 0;
            uint32 maxHealth = 0;
            bool inMagma = false;
            std::string attackers;
        };
        std::map<ObjectGuid, MemberLife> partyLife;

        // Progress of the "bosses" monitor through its list.
        std::set<uint32> bossesKilled;
        std::set<uint32> bossesSeen;
        uint32 currentBoss = 0;
        uint32 bossStartedAt = 0;       // when the party set out for the current boss
        uint32 bossDirectedAt = 0;      // when the host was last sent to it
        uint32 bossCount = 0;
        uint32 partyDeaths = 0;

        // How long the "tank holds" monitor saw the spawned creature fight, and how long the tank.
        uint32 heldLookedAt = 0;
        uint32 fightMs = 0;
        uint32 heldMs = 0;
        uint32 threatLoggedAt = UINT32_MAX;
        uint32 manaLoggedAt = UINT32_MAX;
        float lastHealth = 100.0f;
        uint32 lowManaMs = 0;
        uint32 lowestMana = 100;
        ObjectGuid heldVictim;

        // For "tank gathers": per joining creature how long it was on somebody other than the tank, and on whom last.
        struct Joined { uint32 looseMs = 0; uint32 looseLogged = 0; uint32 heldMs = 0; ObjectGuid heldVictim; ObjectGuid victim; };
        std::map<ObjectGuid, Joined> joined;
        uint32 joinedAt = 0;
        uint32 joinedLookedAt = 0;

        // Every dead creature GUID the "dead mobs" monitor has ever observed this run. Counted
        // cumulatively per unique GUID because corpses despawn on loot - a "6 corpses at once"
        // snapshot rarely happens in sparse-start instances even under heavy killing.
        std::set<ObjectGuid> observedDeadMobs;

        // Where the most recent resurrect request told its target to land, and on which map. Monitors
        // must measure against this rather than the acting bot: the caller is a random bot that can
        // random-teleport thousands of yards (or into a battleground) while the observe window runs,
        // which made a proximity check against it report a false failure.
        uint32 resurrectMapId = 0;
        float resurrectX = 0.0f;
        float resurrectY = 0.0f;
        float resurrectZ = 0.0f;
        bool hasResurrectRequest = false;

        // Latched by the "group on map" monitor: each member is recorded the first time it is observed on
        // the bot's map. Per member rather than a single snapshot, because group members are roamed random
        // bots and are rarely all settled on the same map on the same tick - the monitor asserts that the
        // delivery happened, not that it held.
        std::set<ObjectGuid> groupMembersSeenOnMap;

        // BL-44: thread-safe record of the members the "teleport group" helper ACTUALLY delivered
        // (moved=true inside the RunOnOwningThread callback, which runs on the world thread). Written
        // from the callback, read by the "group on map" monitor on the bot's update thread - hence the
        // mutex. Non-empty switches the monitor to causal mode: only delivered members count toward the
        // pass, so roaming a member to the host's map by coincidence can no longer satisfy it.
        std::mutex groupDeliveryMutex;
        std::set<ObjectGuid> deliveredGroupMembers;
        // The bots of a finished "mgroup" request, so that they are deleted with the test.
        // False while a new bot is not in the database yet, as characters are saved in the background.
        bool RecordCreatedGroup(const std::list<std::string>& messages);

        void RecordDeliveredGroupMember(ObjectGuid guid);
        std::set<ObjectGuid> GetDeliveredGroupMembers();

        bool lootStackSeen = false;
        bool actionSpamArmed = false;
        bool targetHeldSeen = false;

        std::map<uint32, uint32> transportRideMs;
        uint32 transportRideCredited = 0;
        bool transportRideOnLastTick = false;
        WorldPosition transportRideLastPos;
        bool transportRideLastAtStop = false;
        uint32 transportLeaveTick = 0;
        bool transportLeaveAtStop = false;

        bool transportLeftAway = false;
        uint32 transportBoardings = 0;

        // BL-44: snapshot of the expected group-member count, taken at the monitor's first tick. The
        // live group can shrink mid-window (a member leaves), which would silently lower the bar; the
        // snapshot keeps the original assertion strength for the whole observe window.
        uint32 groupOnMapExpected = 0;

        bool debug = false; // enable extra logging for debugging

        TestContext() : pc(0), observing(false), testStartTime(0), monitorTime(0), waitTime(0), undergroundCount(0), cannotReachCount(0), combatSeen(false), focusMobEntry(0), focusMobKilled(false), focusMobPassive(false), cleanupPc(0), cleanupPrepared(false), whoResponded(false), result(TestResult::PENDING) {}

        void Reset();
    };
}
