#include "playerbot/playerbot.h"
#include "CommandFlow.h"
#include "playerbot/ServerFacade.h"
#include "TestAction.h"
#include "TestRegistry.h"

using namespace ai;

TestResult CommandFlowObserve::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    ctx.observing = true;
    return TestResult::PASS;
}

TestResult CommandFlowPreconditions::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    return TestResult::PASS;
}

TestResult CommandFlowMonitor::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    ctx.monitors.push_back(params);
    return TestResult::PASS;
}

TestResult CommandFlowWait::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    if (!ctx.waitTime)
        ctx.waitTime = WorldTimer::getMSTime();

    // Scripts are written as "wait <seconds>" (e.g. "wait 5"). The older spelling is still accepted
    // as "wait time <seconds>".
    std::string value = params;
    if (value.find("time ") == 0)
        value = value.substr(5);

    uint32 waitSeconds = 0;
    if (TryParseUInt32Strict(value, waitSeconds, message, GetName()) != TestResult::PASS)
        return TestResult::IMPOSSIBLE;

    if (WorldTimer::getMSTimeDiff(ctx.waitTime, WorldTimer::getMSTime()) >= waitSeconds * 1000)
    {
        ctx.waitTime = 0;
        return TestResult::PASS;
    }
    
    return TestResult::PENDING;
}

TestResult CommandFlowAmbush::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    const bool casting = params.find("casting") != std::string::npos;
    auto number = [&](char const* key, uint32 otherwise)
    {
        const size_t at = params.find(key);
        return at == std::string::npos ? otherwise : (uint32)atoi(params.c_str() + at + strlen(key));
    };
    const uint32 entry = number("mob=", 0), level = number("level=", bot->GetLevel()), times = number("hp=", 1);
    if (ctx.spawnedMobs.empty() || !entry || !times)
    {
        message = "Needs a creature spawned before, and mob=<entry>: " + params;
        return TestResult::IMPOSSIBLE;
    }

    // Not a step that waits: those stand still while the bot casts. The event goes with the bot.
    ctx.ambusher = std::make_shared<ObjectGuid>();
    auto look = std::make_shared<std::function<void(Unit&)>>();
    std::weak_ptr<std::function<void(Unit&)>> again = look;
    *look = [=, first = ctx.spawnedMobs.front(), ambusher = ctx.ambusher](Unit& unit)
    {
        Player* bot = (Player*)&unit;
        PlayerbotAI* ai = bot->GetPlayerbotAI();
        Unit* prey = ai ? ai->GetUnit(first) : nullptr;
        if (!prey || !prey->IsAlive() || prey->IsInCombat())
            return;

        bool now;
        if (casting)
        {
            Spell const* spell = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
            now = spell && spell->getState() == SPELL_STATE_CASTING && spell->m_targets.getUnitTarget() == prey;
        }
        else
        {
            AiObjectContext* context = ai->GetAiObjectContext();
            now = AI_VALUE(ObjectGuid, "current target") == first && sServerFacade.isMoving(bot);
        }

        if (!now)
        {
            if (auto next = again.lock())
                bot->m_events.AddEvent(new UnitLambdaEvent(*bot, [next](Unit& unit) { (*next)(unit); }), bot->m_events.CalculateTime(50));
            return;
        }

        TempSpawnSettings settings(bot, entry, bot->GetPositionX() - 4.0f, bot->GetPositionY(), bot->GetPositionZ(), 0.0f, TEMPSPAWN_TIMED_DESPAWN, 3 * MINUTE * IN_MILLISECONDS);
        settings.level = level;
        Creature* creature = WorldObject::SummonCreature(settings, bot->GetMap());
        if (!creature || !creature->AI())
            return;

        creature->SetMaxHealth(creature->GetMaxHealth() * times);
        creature->SetHealth(creature->GetMaxHealth());
        creature->AI()->AttackStart(bot);
        *ambusher = creature->GetObjectGuid();
        sLog.outString("[TestAction] %s ambushed by %s, %.1f yd from its first target", bot->GetName(), creature->GetName(), bot->GetDistance(prey));
    };
    bot->m_events.AddEvent(new UnitLambdaEvent(*bot, [look](Unit& unit) { (*look)(unit); }), bot->m_events.CalculateTime(50));
    return TestResult::PASS;
}

TestResult CommandFlowWaitDestination::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    if (ctx.destinationPosition.distance(bot) < 10.0f)
        return TestResult::PASS;

    if (!ctx.waitTime)
        ctx.waitTime = WorldTimer::getMSTime();

    // Seconds, like "wait" - scripts use "wait destination 600" to mean ten minutes.
    // Optional trailing distance: "wait destination 600 4" passes within 4 yd instead of the
    // default 10. Rpg injection must happen inside INTERACTION_DISTANCE (~5.5 yd), otherwise
    // the far-from-rpg-target machinery drops the injected target again.
    std::string value = params;
    if (value.find("time ") == 0)
        value = value.substr(5);

    float arriveDistance = 10.0f;
    size_t space = value.rfind(' ');
    if (space != std::string::npos)
    {
        if (TryParseFloatStrict(value.substr(space + 1), arriveDistance, message, GetName()) != TestResult::PASS)
            return TestResult::IMPOSSIBLE;
        value = value.substr(0, space);
    }

    uint32 waitSeconds = 0;
    if (TryParseUInt32Strict(value, waitSeconds, message, GetName()) != TestResult::PASS)
        return TestResult::IMPOSSIBLE;

    if (ctx.destinationPosition.distance(bot) < arriveDistance)
        return TestResult::PASS;

    if (WorldTimer::getMSTimeDiff(ctx.waitTime, WorldTimer::getMSTime()) >= waitSeconds * 1000)
    {
        ctx.waitTime = 0;
        return TestResult::PASS;
    }

    return TestResult::PENDING;
}

TestResult CommandFlowWaitGroup::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    std::string value = params;
    size_t space = value.find(' ');

    std::string sizePart = space == std::string::npos ? value : value.substr(0, space);
    std::string timeoutPart = space == std::string::npos ? std::string() : value.substr(space + 1);

    uint32 expected = 0;
    if (TryParseUInt32Strict(sizePart, expected, message, GetName()) != TestResult::PASS)
        return TestResult::IMPOSSIBLE;

    uint32 waitSeconds = 180;
    if (!timeoutPart.empty() && TryParseUInt32Strict(timeoutPart, waitSeconds, message, GetName()) != TestResult::PASS)
        return TestResult::IMPOSSIBLE;

    if (!ctx.waitTime)
        ctx.waitTime = WorldTimer::getMSTime();

    Group* group = bot->GetGroup();

    if (group && group->GetMembersCount() >= expected)
    {
        ctx.waitTime = 0;
        return TestResult::PASS;
    }

    uint32 elapsed = WorldTimer::getMSTimeDiff(ctx.waitTime, WorldTimer::getMSTime());
    if (elapsed >= waitSeconds * 1000)
    {
        ctx.waitTime = 0;
        return TestResult::PASS;
    }

    return TestResult::PENDING;
}

TestResult CommandFlowRepeat::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    if (params.empty())
    {
        ctx.pc = 0;
        return TestResult::PENDING;
    }

    uint32 pc = 0;
    if (TryParseUInt32Strict(params, pc, message, GetName()) != TestResult::PASS)
        return TestResult::IMPOSSIBLE;

    ctx.pc = static_cast<int>(pc);

    return TestResult::PENDING;
}