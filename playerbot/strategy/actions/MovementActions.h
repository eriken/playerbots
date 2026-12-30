#pragma once

#include "playerbot/strategy/Action.h"
#include "playerbot/strategy/NamedObjectContext.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/TravelNode.h"
#include "MotionGenerators/WaypointMovementGenerator.h"
#include "playerbot/strategy/values/HazardsValue.h"
#include "playerbot/strategy/values/LastMovementValue.h"

namespace ai
{
    class MovementAction : public Action
    {
    public:
        MovementAction(PlayerbotAI* ai, std::string name) : Action(ai, name) {}
        virtual bool IsMovement() override { return true; }

        static bool MinimalMove(PlayerbotAI* ai);
        static bool UseTransport(PlayerbotAI* ai, uint32 entry, WorldPosition dockPosition, WorldPosition exitPosition, bool doTeleport, const char* caller = nullptr, bool* approaching = nullptr);
        static bool MoveOnTransport(PlayerbotAI* ai, GenericTransport* transport, bool doTeleport, WorldPosition dockPosition = WorldPosition(), WorldPosition exitPosition = WorldPosition(), const char* caller = nullptr);
        static bool MoveOffTransport(PlayerbotAI* ai, WorldPosition exitPos, bool doTeleport, WorldPosition dockPosition = WorldPosition());

        static bool IsRiding(PlayerbotAI* ai);
        static bool RideUpdate(PlayerbotAI* ai);
        static bool WalkAboard(PlayerbotAI* ai, GenericTransport* transport);
        static bool WalkAshore(PlayerbotAI* ai, GenericTransport* transport, const WorldPosition& dock);
        // True while the bot is still on its way on or off
        static bool UpdateStep(PlayerbotAI* ai, GenericTransport* transport);
        static void RideEnter(PlayerbotAI* ai, GenericTransport* transport, const WorldPosition& boardStop, const WorldPosition& exitDock);
        static void RideLeave(PlayerbotAI* ai, const char* reason);

        static bool TransportAtStop(GenericTransport* transport, WorldPosition& stopPosition);

        static bool RouteRideStops(TravelPath& path, uint32 entry, WorldPosition& boardStop, WorldPosition& exitStop, WorldPosition& exitDock);

        static bool WanderOnDeck(PlayerbotAI* ai, GenericTransport* transport);
    protected:
        // The yards between a place and the nearest creature that would attack a bot there. Asks for a look around first.
        float Room(const WorldPosition& place);
        // With wholeRound, creatures that wander count as being anywhere on their round: for a place to stay at.
        void LookAround(bool wholeRound = false);
        std::vector<std::pair<WorldPosition, float>> attackers; // Where they stand, and from how far they attack
        // The place with the most room, within reach of the center (a body, a graveyard)
        WorldPosition SafestSpot(const WorldPosition& center, float reach);

        // Where on its own way to someone the bot can stop and talk: the first point within reach and in sight.
        bool FindTalkPoint(const WorldPosition& target, WorldPosition& point);
        bool ChaseTo(WorldObject *obj, float distance = 0.0f, float angle = 0.0f);
        bool MoveNear(uint32 mapId, float x, float y, float z, float distance = sPlayerbotAIConfig.contactDistance);
        bool FlyDirect(const WorldPosition &startPosition,  const WorldPosition &endPosition , WorldPosition& movePosition, TravelPath movePath);

        inline bool MoveTo(const WorldLocation& location, bool idle = false, bool react = false, bool noPath = false, bool ignoreEnemyTargets = false)
        {
           return MoveTo(location.mapid, location.coord_x, location.coord_y, location.coord_z, idle, react, noPath, ignoreEnemyTargets);
        }

        static bool UseTaxi(PlayerbotAI* ai, uint32 entry = 0, bool needNpc = true);


        bool WaitForTransport();


        TravelPath ResolveMovePath(const WorldPosition& startPosition,
            const WorldPosition& endPosition,
            Unit* mover,
            LastMovement& lastMove);

        bool HandleSpecialMovement(TravelPath& path);

        void UpdateFlyingState(WorldPosition& movePosition,
            float totalDistance,
            float originalZ,
            float maxDist,
            bool isWalking);

        void DispatchMovement(TravelPath movePath, bool generatePath, bool masterWalking);

        Unit* GetMover(Player* bot);

        bool MoveTo2(const WorldPosition& endPos, bool idle = false, bool react = false, bool noPath = false, bool ignoreEnemyTargets = false);

        bool MoveTo(uint32 mapId, float x, float y, float z, bool idle = false, bool react = false, bool noPath = false, bool ignoreEnemyTargets = false);
        bool MoveTo(Unit* target, float distance = 0.0f);
        bool MoveNear(WorldObject* target, float distance = sPlayerbotAIConfig.contactDistance);
        float GetFollowAngle();
        bool Follow(Unit* target, float distance = 0);
        bool Follow(Unit* target, float distance, float angle);
        float MoveDelay(float distance);
        bool FollowOnTransport(Unit* target);

        void WaitForReach(float distance);
        void WaitForReach(const Movement::PointsArray& path);

        bool IsMovingAllowed(Unit* target);
        bool IsMovingAllowed(uint32 mapId, float x, float y, float z);
        bool Flee(Unit *target);
        void ClearIdleState();
        void UpdateMovementState();

        bool isPossible() override;
        bool isUseful() override;

        void CreateWp(Player* wpOwner, float x, float y, float z, float o, uint32 entry, bool important = false);
        float GetAngle(const float x1, const float y1, const float x2, const float y2);

        // Used when this action is executed as a reaction
        bool ShouldReactionInterruptCast() const override { return true; }
        bool ShouldReactionInterruptMovement() const override { return true; }

    private:
        bool IsValidPosition(const WorldPosition& position, const WorldPosition& visibleFromPosition);
        bool IsHazardNearPosition(const WorldPosition& position, HazardPosition* outHazard = nullptr);
        bool GeneratePathAvoidingHazards(std::vector<WorldPosition>& movePath);
    };

    class FleeAction : public MovementAction
    {
    public:
        FleeAction(PlayerbotAI* ai, float distance = sPlayerbotAIConfig.spellDistance) : MovementAction(ai, "flee"), distance(distance) {}
        virtual bool Execute(Event& event) override;

    private:
        float distance;
    };

    // Walks up to the object a quest's item is to be used on.
    class ReachQuestItemObjectAction : public MovementAction
    {
    public:
        ReachQuestItemObjectAction(PlayerbotAI* ai) : MovementAction(ai, "reach quest item object") {}
        virtual bool Execute(Event& event) override;

    private:
        ObjectGuid object;
        time_t since = 0;
    };

    // Stays by the spirit healer until the resurrection sickness is over. Back to it, if a fight led the bot away. Where
    // creatures come too near the healer, it waits at the safest spot around.
    class WaitOutSicknessAction : public MovementAction
    {
    public:
        WaitOutSicknessAction(PlayerbotAI* ai) : MovementAction(ai, "wait out sickness") {}
        virtual bool Execute(Event& event) override;

    private:
        WorldPosition spot;
    };

    // Breaks off a fight the bot is unfit for, and runs on towards the repairer it was going to.
    class RunToRepairAction : public MovementAction
    {
    public:
        RunToRepairAction(PlayerbotAI* ai) : MovementAction(ai, "run to repair") {}
        virtual bool Execute(Event& event) override;
    };

    class FleeWithPetAction : public MovementAction
    {
    public:
        FleeWithPetAction(PlayerbotAI* ai) : MovementAction(ai, "flee with pet") {}
        virtual bool Execute(Event& event) override;
    };

    class RunAwayAction : public MovementAction
    {
    public:
        RunAwayAction(PlayerbotAI* ai) : MovementAction(ai, "runaway") {}
        virtual bool Execute(Event& event) override;
    };

    class MoveToLootAction : public MovementAction
    {
    public:
        MoveToLootAction(PlayerbotAI* ai) : MovementAction(ai, "move to loot") {}
        virtual bool Execute(Event& event) override;
    private:
        bool IsGettingNowhere(ObjectGuid guid, float distance);

        ObjectGuid approached;
        WorldPosition approachedFrom;
        float nearest = 0.0f;
        time_t headwayAt = 0, triedAt = 0;
    };

    class MoveOutOfEnemyContactAction : public MovementAction
    {
    public:
        MoveOutOfEnemyContactAction(PlayerbotAI* ai) : MovementAction(ai, "move out of enemy contact") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    };

    class SetFacingTargetAction : public Action
    {
    public:
        SetFacingTargetAction(PlayerbotAI* ai) : Action(ai, "set facing") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
        virtual bool isPossible() override;
    };

    class SetBehindTargetAction : public MovementAction
    {
    public:
        SetBehindTargetAction(PlayerbotAI* ai) : MovementAction(ai, "set behind") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
        virtual bool isPossible() override;
    };

    class MoveOutOfCollisionAction : public MovementAction
    {
    public:
        MoveOutOfCollisionAction(PlayerbotAI* ai) : MovementAction(ai, "move out of collision") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    };

    class MoveRandomAction : public MovementAction
    {
    public:
        MoveRandomAction(PlayerbotAI* ai) : MovementAction(ai, "move random") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    };

    class MoveToAction : public MovementAction, public Qualified
    {
    public:
        MoveToAction(PlayerbotAI* ai, std::string name = "move to") : MovementAction(ai, "name"), Qualified() {}
        virtual bool Execute(Event& event) override;
    };

    class JumpAction : public MovementAction, public Qualified
    {
    public:
        JumpAction(PlayerbotAI* ai) : MovementAction(ai, "jump"), Qualified() {}
        bool Execute(Event& event) override;
        bool isUseful() override;

        static WorldPosition CalculateJumpParameters(const WorldPosition& src, Unit* jumper, float angle, float vSpeed, float hSpeed, float &timeToLand, float &distanceToLand, float &maxHeight, bool &goodLanding, std::vector<WorldPosition> &path, float maxJumpHeight = sPlayerbotAIConfig.jumpHeightLimit);

    private:
        bool DoJump(const WorldPosition& dest, const WorldPosition& highestPoint, float angle, float vSpeed, float hSpeed, float timeToLand, float distanceToLand, float maxHeight, bool goodLanding, bool jumpInPlace, bool jumpBackward, bool showOnly);
        bool JumpTowards(const WorldPosition& src, const WorldPosition& dest, Unit* jumper, float jumpSpeed, bool preSetLanding = false);
        static float CalculateJumpTime(float srcZ, float destZ, float vSpeed, float hSpeed, float distance);
        static float CalculateJumpTime(float z_diff, float vSpeed, bool ascending);

        WorldPosition GetPossibleJumpStartFor(const WorldPosition& src, const WorldPosition& dest, WorldPosition& possiblelanding, Unit* jumper, float &requiredSpeed, float distanceTo, float distanceFrom);
        WorldPosition GetPossibleJumpStartForInRange(const WorldPosition& src, const WorldPosition& dest, WorldPosition& possiblelanding, Unit* jumper, float& requiredSpeed, float distanceTo, float distanceFrom);
        bool CanJumpTo(const WorldPosition& src, const WorldPosition& dest, WorldPosition& possiblelanding, float& jumpAngle, Unit* jumper, float jumpSpeed, float maxDistance = 10.0f);
        bool CanWalkTo(const WorldPosition& src, const WorldPosition& dest, Unit* jumper, float maxDistance = sPlayerbotAIConfig.sightDistance);
        bool IsJumpFasterThanWalking(const WorldPosition& src, const WorldPosition& dest, const WorldPosition& jumpLanding, Unit* jumper, float maxDistance = sPlayerbotAIConfig.sightDistance);

        static bool IsJumpSafe(const WorldPosition& src, const WorldPosition& dest, Unit* jumper);
        static bool CanLand(const WorldPosition& dest, Unit* jumper);
        static bool IsNotMagmaSlime(const WorldPosition& dest, Unit* jumper);
    };
}
