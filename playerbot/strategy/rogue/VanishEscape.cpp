#include "playerbot/playerbot.h"
#include "VanishEscape.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/values/PullRiskValue.h"
#include "AI/BaseAI/UnitAI.h"

using namespace ai;

namespace
{
    bool IsEating(Player* bot)
    {
        for (Aura const* aura : bot->GetAurasByType(SPELL_AURA_MOD_REGEN))
            if (aura->GetSpellProto()->AuraInterruptFlags & AURA_INTERRUPT_FLAG_STANDING_CANCELS)
                return true;
        return false;
    }

    // How much too near a spot is to creatures that would attack: where they stand now and where they belong, as those the
    // bot fled from walk back there. 0: near none.
    float Danger(std::vector<std::pair<WorldPosition, float>> const& hostiles, WorldPosition const& spot)
    {
        float danger = 0.0f;
        for (auto const& [where, reach] : hostiles)
        {
            const float dx = where.getX() - spot.getX(), dy = where.getY() - spot.getY();
            danger += std::max(0.0f, reach - std::sqrt(dx * dx + dy * dy));
        }
        return danger;
    }

    // Near enough to a hunter that plays dead to attack it when it gets up. One that fights its pet stays for that.
    bool EnemyStillNear(Player* bot)
    {
        Pet* pet = bot->GetPet();
        if (pet && pet->IsAlive() && pet->IsInCombat())
            return true;

        for (Creature* creature : PullRisk::Around(bot, 45.0f))
            if (creature->IsAlive() && !creature->IsCritter() && !creature->IsTotem() && sServerFacade.IsHostileTo(creature, bot) &&
                creature->GetDistance(bot) < creature->GetAttackDistance(bot) + 3.0f && std::abs(creature->GetPositionZ() - bot->GetPositionZ()) < 20.0f)
                return true;
        return false;
    }

    void OrderPet(Player* bot, Pet* pet, uint8 flag, uint32 order)
    {
        WorldPacket data(CMSG_PET_ACTION);
        data << pet->GetObjectGuid() << uint32((uint32(flag) << 24) | order) << ObjectGuid();
        bot->GetSession()->HandlePetAction(data);
    }

    WorldPosition QuietSpot(Player* bot, bool stealth)
    {
        const WorldPosition here(bot);
        std::vector<std::pair<WorldPosition, float>> hostiles;
        for (Creature* creature : PullRisk::Around(bot, 80.0f))
        {
            if (!creature->IsAlive() || creature->IsCritter() || creature->IsTotem() || !creature->AI() || !creature->CanAttackOnSight(bot) ||
                std::abs(creature->GetPositionZ() - bot->GetPositionZ()) > 20.0f)
                continue;

            // A little more than it sees, as it may turn or take a step.
            float reach = creature->GetAttackDistance(bot) + 6.0f, x, y, z, wander = 0.0f;
            hostiles.emplace_back(WorldPosition(creature), reach);
            creature->GetRespawnCoord(x, y, z, nullptr, &wander);
            hostiles.emplace_back(WorldPosition(bot->GetMapId(), x, y, z), reach + (creature->GetDefaultMovementType() == RANDOM_MOTION_TYPE ? wander : 0.0f));
        }

        // Without stealth it stays if it can, and the way matters as much as the spot.
        if (!stealth && Danger(hostiles, here) <= 0.0f)
            return here;

        std::vector<std::pair<float, WorldPosition>> choices;
        for (float distance : { 25.0f, 35.0f, 45.0f })
            for (uint32 step = 0; step < 12; ++step)
            {
                const float angle = 2.0f * M_PI_F * step / 12;
                const WorldPosition spot(here.getMapId(), here.getX() + distance * std::cos(angle), here.getY() + distance * std::sin(angle), here.getZ());
                const WorldPosition half(here.getMapId(), here.getX() + distance * 0.5f * std::cos(angle), here.getY() + distance * 0.5f * std::sin(angle), here.getZ());
                // The way there matters less, in stealth, and the nearer of two good spots is better.
                choices.emplace_back(Danger(hostiles, spot) + Danger(hostiles, half) * (stealth ? 0.2f : 1.0f) + distance * 0.05f, spot);
            }
        std::stable_sort(choices.begin(), choices.end(), [](auto& a, auto& b) { return a.first < b.first; });

        uint32 looked = 0;
        for (auto& [danger, spot] : choices)
        {
            if (++looked > 8)
                break;

            spot.setZ(spot.getZ() + 3.0f);
            spot.setZ(spot.getHeight());
            if (std::abs(spot.getZ() - here.getZ()) > 12.0f || spot.isInWater())
                continue;

            std::vector<WorldPosition> path = here.getPathTo(spot, bot);
            if (!spot.isPathTo(path, 3.0f, 4.0f))
                continue;
            float length = 0.0f;
            for (size_t i = 1; i < path.size(); ++i)
                length += path[i - 1].distance(path[i]);
            if (length <= here.distance(spot) * 1.5f)
                return spot;
        }

        return WorldPosition();
    }
}

bool VanishEscape::Alone(PlayerbotAI* ai)
{
    Player* bot = ai->GetBot();
    return !bot->GetGroup() && !ai->HasActivePlayerMaster() && !bot->InBattleGround() && !bot->GetMap()->IsDungeon();
}

bool VanishEscape::Allowed(PlayerbotAI* ai)
{
    return Alone(ai) && ai->GetBot()->GetHealthPercent() < sPlayerbotAIConfig.lowHealth;
}

bool VanishEscape::MayNeedFeign(PlayerbotAI* ai)
{
    if (!Alone(ai))
        return false;

    Player* bot = ai->GetBot();
    AiObjectContext* context = ai->GetAiObjectContext();
    if (bot->GetHealthPercent() < 60.0f || AI_VALUE(std::list<ObjectGuid>, "attackers").size() > 1)
        return true;

    Unit* target = ai->GetUnit(AI_VALUE(ObjectGuid, "current target"));
    return target && (target->GetLevel() >= bot->GetLevel() + 2 || (target->IsCreature() && static_cast<Creature*>(target)->IsElite()));
}

void VanishEscape::Begin(PlayerbotAI* ai, bool feign)
{
    Player* bot = ai->GetBot();
    AiObjectContext* context = ai->GetAiObjectContext();

    active = true;
    there = false;
    down = feign;
    tries = 0;
    started = since = WorldTimer::getMSTime();
    // A hunter looks for one when it gets up.
    spot = feign ? WorldPosition() : QuietSpot(bot, true);

    // A blow or a new chase would give it away. One that feigned has stopped already.
    if (!feign)
    {
        bot->AttackStop();
        bot->InterruptNonMeleeSpells(false);
        ai->StopMoving();
    }
    SET_AI_VALUE(ObjectGuid, "current target", ObjectGuid());
    SET_AI_VALUE(ObjectGuid, "attack target", ObjectGuid());
    bot->SetSelectionGuid(ObjectGuid());
    if (ai->GetSoloPull().IsActive())
        ai->GetSoloPull().End(ai, "vanished", false);

    // The pet would fight on and keep the enemies there.
    petState = -1;
    Pet* pet = bot->GetPet();
    if (feign && pet && pet->IsAlive() && pet->AI())
    {
        petState = pet->AI()->GetReactState() == REACT_PASSIVE ? REACT_DEFENSIVE : pet->AI()->GetReactState();
        OrderPet(bot, pet, ACT_REACTION, REACT_PASSIVE);
        OrderPet(bot, pet, ACT_COMMAND, COMMAND_FOLLOW);
    }

    sPlayerbotAIConfig.logEvent(ai, "VanishEscape", feign ? "feign" : "begin", std::to_string((uint32)bot->GetHealthPercent()));
}

void VanishEscape::End(PlayerbotAI* ai, std::string const& why)
{
    active = down = false;
    Pet* pet = ai->GetBot()->GetPet();
    if (petState >= 0 && pet && pet->AI())
        pet->AI()->SetReactState(ReactStates(petState));
    petState = -1;
    sPlayerbotAIConfig.logEvent(ai, "VanishEscape", why, std::to_string((uint32)ai->GetBot()->GetHealthPercent()));
}

void VanishEscapeStrategy::InitCombatTriggers(std::list<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode(
        "vanish escape",
        NextAction::array(0, new NextAction("vanish escape", ACTION_EMERGENCY + 8.0f), NULL)));
}

void VanishEscapeStrategy::InitCombatMultipliers(std::list<Multiplier*>& multipliers)
{
    multipliers.push_back(new VanishEscapeMultiplier(ai));
}

float VanishEscapeMultiplier::GetValue(Action* action)
{
    if (!ai->GetVanishEscape().active)
        return 1.0f;

    const std::string name = action->getName();
    return name == "vanish escape" || name == "surface" || name == "leave deep sea" || name == "set combat state" || name == "set non combat state" || name == "set dead state" ? 1.0f : 0.0f;
}

bool VanishEscapeTrigger::IsActive()
{
    VanishEscape& escape = ai->GetVanishEscape();
    if (escape.active && !bot->IsAlive())
        escape.End(ai, "died");
    return escape.active;
}

// Plays dead until nothing is near that would attack again, or until it is well: health comes back while it lies there. Ohjosh
// lay on at full health, beside a camp whose trolls had nowhere else to go (2026-12-29). Two minutes at most.
bool VanishEscapeAction::StayDown(VanishEscape& escape)
{
    const uint32 lain = WorldTimer::getMSTimeDiff(escape.started, WorldTimer::getMSTime());
    const bool fooled = bot->IsFeigningDeathSuccessfully();
    if (lain < 500 || (fooled && bot->getAttackers().empty() && (lain < 3 * IN_MILLISECONDS || (lain < 120 * IN_MILLISECONDS && bot->GetHealthPercent() < 90.0f && EnemyStillNear(bot)))))
    {
        SetDuration(300);
        return true;
    }

    ai->RemoveAura("feign death");
    if (!bot->IsStandState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);

    if (!fooled || !bot->getAttackers().empty())
    {
        escape.End(ai, fooled ? "found" : "resisted");
        return true;
    }

    escape.down = false;
    escape.started = escape.since = WorldTimer::getMSTime();
    escape.spot = QuietSpot(bot, false);
    SetDuration(300);
    return true;
}

bool VanishEscapeAction::Execute(Event& event)
{
    VanishEscape& escape = ai->GetVanishEscape();
    if (!escape.active)
        return false;

    if (escape.down)
        return StayDown(escape);

    auto end = [&](char const* why)
    {
        if (!bot->IsStandState())
            bot->SetStandState(UNIT_STAND_STATE_STAND);
        escape.End(ai, why);
        return true;
    };

    const uint32 now = WorldTimer::getMSTime();
    // Found: then it has to fight, or drink the potion it kept. The first moment some blow may still be on its way.
    if (WorldTimer::getMSTimeDiff(escape.started, now) > 1500 && !bot->getAttackers().empty())
        return end("found");
    if (bot->GetGroup() || WorldTimer::getMSTimeDiff(escape.started, now) > 120 * IN_MILLISECONDS)
        return end("took too long");
    if (bot->GetHealthPercent() >= 90.0f)
        return end("recovered");

    if (!escape.there)
    {
        const bool lost = !escape.spot;
        const float left = lost ? 0.0f : bot->GetDistance(escape.spot.getX(), escape.spot.getY(), escape.spot.getZ());
        // In stealth it is slow: at rank one half its speed, so 45 yards take 13 seconds.
        if (left > 3.0f && WorldTimer::getMSTimeDiff(escape.started, now) < 30 * IN_MILLISECONDS && escape.tries < 6)
        {
            if (!sServerFacade.isMoving(bot) &&
                !MoveTo(escape.spot.getMapId(), escape.spot.getX(), escape.spot.getY(), escape.spot.getZ(), false, false, false, true))
                ++escape.tries;
            SetDuration(300);
            return true;
        }

        escape.there = true;
        escape.since = now;
        ai->StopMoving();
        SetDuration(300);
        return true;
    }

    // Eats, and looks up twice a second: an enemy may find it.
    if (!IsEating(bot) && !sServerFacade.IsInCombat(bot))
        ai->DoSpecificAction("food", Event(), true);
    SetDuration(500);
    return true;
}
