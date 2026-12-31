#include "playerbot/playerbot.h"
#include "SoloPullStrategy.h"
#include "playerbot/ServerFacade.h"

using namespace ai;

void SoloPullStrategy::InitCombatTriggers(std::list<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode(
        "solo pull",
        NextAction::array(0, new NextAction("solo pull", ACTION_EMERGENCY + 5.0f), NULL)));
}

void SoloPullStrategy::InitNonCombatTriggers(std::list<TriggerNode*>& triggers)
{
    InitCombatTriggers(triggers);
}

void SoloPullStrategy::InitCombatMultipliers(std::list<Multiplier*>& multipliers)
{
    multipliers.push_back(new SoloPullMultiplier(ai));
}

void SoloPullStrategy::InitNonCombatMultipliers(std::list<Multiplier*>& multipliers)
{
    InitCombatMultipliers(multipliers);
}

float SoloPullMultiplier::GetValue(Action* action)
{
    if (!ai->GetSoloPull().IsActive())
        return 1.0f;

    const std::string name = action->getName();
    return name == "solo pull" || name == "surface" || name == "leave deep sea" || name == "check stealth" || name == "set combat state" || name == "set non combat state" || name == "set dead state" ? 1.0f : 0.0f;
}

bool SoloPullTrigger::IsActive()
{
    // The action ends a pull after 40 seconds. If something kept it from running, the bot would stand there for good.
    SoloPull& pull = ai->GetSoloPull();
    if (pull.IsActive() && WorldTimer::getMSTimeDiff(pull.started, WorldTimer::getMSTime()) > 60 * IN_MILLISECONDS)
        pull.End(ai, "held up", false);

    return pull.IsActive();
}

bool SoloPullAction::Execute(Event& event)
{
    using Phase = SoloPull::Phase;
    SoloPull& pull = ai->GetSoloPull();
    if (!pull.IsActive())
        return false;

    auto end = [&](std::string const& why, bool success)
    {
        pull.End(ai, why, success);
        return true;
    };

    Unit* target = ai->GetUnit(pull.target);
    if (!target || !target->IsAlive())
        return end("target gone", false);
    if (bot->GetGroup() || bot->GetHealthPercent() < 40.0f)
        return end("no longer fit", false);

    const uint32 now = WorldTimer::getMSTime(), passed = WorldTimer::getMSTimeDiff(pull.since, now);
    const bool coming = target->GetVictim() == bot;
    const float distance = bot->GetDistance(target);
    if (WorldTimer::getMSTimeDiff(pull.started, now) > 40 * IN_MILLISECONDS)
        return end("took too long", false);
    if (!coming && target->GetVictim())
        return end("taken by another", false);

    // Something else came upon the bot before it even began, or while it took aim: that fight comes first.
    if ((pull.phase == Phase::approach || (pull.phase == Phase::shot && !target->IsInCombat())) && !coming && !bot->getAttackers().empty())
        return end("attacked by another", false);

    if (pull.phase == Phase::approach)
    {
        if (coming)
            pull.Enter(Phase::back);
        else if (distance <= pull.plan.range && !pull.plan.spell.empty() && bot->IsWithinLOSInMap(target))
        {
            if (sServerFacade.isMoving(bot))
            {
                ai->StopMoving();
                SetDuration(200);
                return true;
            }

            bot->SetSelectionGuid(target->GetObjectGuid());
            if (!sServerFacade.IsInFront(bot, target, sPlayerbotAIConfig.sightDistance, CAST_ANGLE_IN_FRONT))
                sServerFacade.SetFacingTo(bot, target);
            if (!bot->IsStandState())
                bot->SetStandState(UNIT_STAND_STATE_STAND);

            if (ai->CastSpell(pull.plan.spell, target, nullptr, false))
                pull.Enter(Phase::shot);
            else if (++pull.tries > 6)
                return end("could not shoot", false);

            SetDuration(300);
            return true;
        }
        else
        {
            if (passed > 25 * IN_MILLISECONDS)
                return end("could not get near", false);

            // Towards the mob, a short way at a time: it may walk about, and without a shot the bot must stop as soon as it is seen.
            const float reach = pull.plan.spell.empty() ? 1.0f : pull.plan.range - 1.0f;
            const float step = std::min(distance - reach, pull.plan.spell.empty() && distance < pull.plan.range + 8.0f ? 4.0f : 15.0f);
            const WorldPosition here(bot), there(target);
            std::vector<WorldPosition> path = here.getPathTo(there, bot);
            WorldPosition next = there;
            float left = std::max(2.0f, step);
            for (size_t i = 1; i < path.size(); ++i)
            {
                const float length = path[i - 1].distance(path[i]);
                if (length >= left)
                {
                    const float part = left / length;
                    next = WorldPosition(here.getMapId(), path[i - 1].getX() + (path[i].getX() - path[i - 1].getX()) * part,
                        path[i - 1].getY() + (path[i].getY() - path[i - 1].getY()) * part, path[i - 1].getZ() + (path[i].getZ() - path[i - 1].getZ()) * part);
                    break;
                }
                left -= length;
            }

            if (!MoveTo(next.getMapId(), next.getX(), next.getY(), next.getZ(), false, false, false, true) && ++pull.tries > 6)
                return end("could not get near", false);

            SetDuration(pull.plan.spell.empty() ? 300 : 500);
            return true;
        }
    }

    if (pull.phase == Phase::shot)
    {
        if (bot->IsNonMeleeSpellCasted(true, false, true))
        {
            SetDuration(200);
            return true;
        }

        if (coming || target->IsInCombat())
            pull.Enter(Phase::back);
        else if (passed > 3 * IN_MILLISECONDS)
        {
            if (++pull.tries > 2)
                return end("did not come", false);
            pull.Enter(Phase::approach);
        }
        else
        {
            SetDuration(200);
            return true;
        }
    }

    if (pull.phase == Phase::back)
    {
        const float left = bot->GetDistance(pull.plan.fight.getX(), pull.plan.fight.getY(), pull.plan.fight.getZ());
        if (left <= 3.0f)
            pull.Enter(Phase::hold);
        else if (passed > 12 * IN_MILLISECONDS || (distance < 3.0f && left < 8.0f))
            return end("caught up", true);
        else
        {
            if (!sServerFacade.isMoving(bot) || passed < 500)
                if (!MoveTo(pull.plan.fight.getMapId(), pull.plan.fight.getX(), pull.plan.fight.getY(), pull.plan.fight.getZ(), false, false, false, true) &&
                    ++pull.tries > 6)
                    return end("could not fall back", true);
            SetDuration(300);
            return true;
        }
    }

    // Wait for it: going to meet it would lead back to its friends.
    if (!coming && !target->IsInCombat())
        return end("gave up on the bot", false);
    // Elemental shamans go on with Lightning Bolt while it comes.
    if (distance < 8.0f || ai->IsRanged(bot) || ai->HasStrategy("elemental", BotState::BOT_STATE_COMBAT))
        return end("pulled", true);

    if (distance < pull.closest - 1.0f)
    {
        pull.closest = distance;
        pull.closestAt = now;
    }
    if (WorldTimer::getMSTimeDiff(pull.closestAt, now) > 2500)
        return end("stays away", true); // It shoots or casts from afar.

    if (!sServerFacade.IsInFront(bot, target, sPlayerbotAIConfig.sightDistance, CAST_ANGLE_IN_FRONT))
        sServerFacade.SetFacingTo(bot, target);
    SetDuration(200);
    return true;
}
