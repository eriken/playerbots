#include "playerbot/playerbot.h"
#include "playerbot/strategy/values/GroupValues.h"
#include "CommandParty.h"
#include "Grids/GridNotifiers.h"
#include "Grids/GridNotifiersImpl.h"
#include "Grids/CellImpl.h"
#include "TestContext.h"
#include "playerbot/PlayerbotMgr.h"
#include "Groups/Group.h"

using namespace ai;

TestResult CommandPartySpawnBot::Execute(const std::string& params, Player* bot, PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    if (!ai->GetHolder())
    {
        message = "Failed to spawn bot with params: " + params;
        return TestResult::IMPOSSIBLE;
    }

    if (!ctx.spawnRequest)
    {
        ctx.spawnRequest = std::make_shared<BotCreateResult>();
        ai->GetHolder()->CreateBotDeferred(bot->GetGUIDLow(), params + " temporary=true", ctx.spawnRequest);
        message = "Waiting for bot creation";
        return TestResult::PENDING;
    }

    if (!ctx.spawnRequest->done.load(std::memory_order_acquire))
    {
        message = "Waiting for bot creation";
        return TestResult::PENDING;
    }

    std::shared_ptr<BotCreateResult> request = ctx.spawnRequest;
    ctx.spawnRequest.reset();

    if (!request->guid)
    {
        message = "Failed to spawn bot with params: " + params;
        for (const auto& line : request->messages)
            message += " (" + line + ")";

        return TestResult::IMPOSSIBLE;
    }

    ctx.spawnedBots.push_back(request->guid);

    return TestResult::PASS;
}

TestResult CommandPartyDespawnBot::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    if (!ai->GetHolder())
    {
        message = "Failed to delete spawned bots";
        return TestResult::IMPOSSIBLE;
    }

    for (auto& guid : ctx.spawnedBots)
    {
        ai->GetHolder()->DeleteBotDeferred(guid);
    }
    ctx.spawnedBots.clear();
    return TestResult::PASS;
}

TestResult CommandPartyForm::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    Group* group = bot->GetGroup();
    if (!group)
    {
        group = new Group;
        if (!group->Create(bot->GetObjectGuid(), bot->GetName()))
        {
            delete group;
            message = "Failed to create group";
            return TestResult::IMPOSSIBLE;
        }
        sObjectMgr.AddGroup(group);
    }

    if (!ctx.spawnedBots.empty())
    {
        for (const auto& guid : ctx.spawnedBots)
        {
            if (!guid || !guid.IsPlayer())
                continue;

            Player* member = sObjectMgr.GetPlayer(guid);
            if (!member || !member->IsInWorld())
            {
                message = "Waiting for spawned bots to enter world before forming party";
                return TestResult::PENDING;
            }
        }
    }

    for (const auto& guid : ctx.spawnedBots)
    {
        if (!guid || !guid.IsPlayer())
            continue;

        Player* member = sObjectMgr.GetPlayer(guid);
        if (!member)
            continue;

        if (!group->IsMember(guid) && !group->AddMember(guid, member->GetName()))
        {
            message = "Failed to add member to group: " + std::string(member->GetName());
            return TestResult::IMPOSSIBLE;
        }

        if (PlayerbotAI* memberAi = member->GetPlayerbotAI())
            memberAi->HandleCommand(CHAT_MSG_WHISPER, "follow " + std::string(bot->GetName()), *bot);
    }

    return TestResult::PASS;
}

TestResult CommandPartySpawnGroup::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    if (!ai->GetHolder())
    {
        message = "Failed to create group with params: " + params;
        return TestResult::IMPOSSIBLE;
    }

    if (!ctx.spawnRequest)
    {
        ctx.spawnRequest = std::make_shared<BotCreateResult>();
        ai->GetHolder()->HandleGroupDeferred(bot->GetGUIDLow(), params + " temporary=true", ctx.spawnRequest);
        message = "Waiting for group creation";
        return TestResult::PENDING;
    }

    if (!ctx.spawnRequest->done.load(std::memory_order_acquire))
    {
        message = "Waiting for group creation";
        return TestResult::PENDING;
    }

    std::shared_ptr<BotCreateResult> request = ctx.spawnRequest;

    // Else the test would not delete the missing ones when it ends.
    if (!ctx.RecordCreatedGroup(request->messages))
    {
        message = "Waiting for the group to be saved";
        return TestResult::PENDING;
    }

    ctx.spawnRequest.reset();

    for (const auto& line : request->messages)
        message += (message.empty() ? "" : "; ") + line;

    return TestResult::PASS;
}

namespace
{
    std::vector<Player*> GetMembers(Player* bot)
    {
        std::vector<Player*> members;
        if (Group* group = bot->GetGroup())
        {
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
                if (Player* member = ref->getSource())
                    members.push_back(member);
        }
        else
            members.push_back(bot);
        return members;
    }
}

TestResult CommandPartyStrategy::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    const size_t space = params.find(' ');
    const std::string type = params.substr(0, space);
    const std::string changes = space == std::string::npos ? "" : params.substr(space + 1);
    if ((type != "co" && type != "nc") || changes.empty())
    {
        message = "Usage: party strategy <co|nc> <changes>, got: " + params;
        return TestResult::IMPOSSIBLE;
    }
    const BotState state = type == "co" ? BotState::BOT_STATE_COMBAT : BotState::BOT_STATE_NON_COMBAT;

    uint32 changed = 0;
    for (Player* member : GetMembers(bot))
    {
        if (PlayerbotAI* memberAi = member->GetPlayerbotAI())
        {
            memberAi->ChangeStrategy(changes, state);
            ++changed;
        }
    }

    message = type + " " + changes + " for " + std::to_string(changed) + " party member(s)";
    return TestResult::PASS;
}

TestResult CommandPartyWaitForResurrect::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    uint32 changed = 0;
    for (Player* member : GetMembers(bot))
    {
        if (PlayerbotAI* memberAi = member->GetPlayerbotAI())
        {
            AiObjectContext* context = memberAi->GetAiObjectContext();
            SET_AI_VALUE2(bool, "manual bool", "wait for resurrect", true);
            ++changed;
        }
    }

    message = std::to_string(changed) + " party member(s)";
    return TestResult::PASS;
}

TestResult CommandPartyMana::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    Group* group = bot->GetGroup();
    if (!group)
    {
        message = "party mana: the host has no group";
        return TestResult::FAIL;
    }

    std::vector<Player*> members;
    for (ObjectGuid const& guid : ctx.spawnedBots)
    {
        Player* member = sObjectMgr.GetPlayer(guid);
        if (member && member->GetGroup() == group && ai->IsSafe(member) && member->GetMaxPower(POWER_MANA))
            members.push_back(member);
    }

    auto describe = [&]()
    {
        std::ostringstream out;
        for (Player* member : members)
            out << " " << member->GetName() << (ai->IsHeal(member) ? " (healer) " : " ")
                << 100 * member->GetPower(POWER_MANA) / member->GetMaxPower(POWER_MANA) << "%"
                << (IsDrinking(member) ? " drinking" : "") << (member->IsInCombat() ? " fighting" : "");
        return out.str();
    };

    AiObjectContext* context = ai->GetAiObjectContext();

    if (params.find("set ") == 0)
    {
        uint32 healer = 100;
        std::vector<uint32> others;
        size_t pos = params.find("healer=");
        if (pos != std::string::npos)
            healer = atoi(params.c_str() + pos + 7);
        pos = params.find("dps=");
        if (pos != std::string::npos)
        {
            std::istringstream list(params.substr(pos + 4));
            std::string value;
            while (std::getline(list, value, '/'))
                others.push_back(atoi(value.c_str()));
        }
        if (others.empty())
            others.push_back(100);

        size_t index = 0;
        for (Player* member : members)
        {
            const uint32 percent = ai->IsHeal(member) ? healer : others[std::min(index++, others.size() - 1)];
            member->SetPower(POWER_MANA, member->GetMaxPower(POWER_MANA) * percent / 100);
        }
        sLog.outString("[TestMana] %s | set:%s", bot->GetName(), describe().c_str());
        return TestResult::PASS;
    }

    const bool waiting = AI_VALUE(bool, "party recovering mana");

    if (params == "expect waiting" || params == "expect ready")
    {
        sLog.outString("[TestMana] %s | %s, %s:%s", bot->GetName(), params.c_str(), waiting ? "waiting" : "ready", describe().c_str());
        if (waiting == (params == "expect waiting") && (!waiting || !AI_VALUE(bool, "can move around")))
            return TestResult::PASS;
        message = "party mana: " + params + ", but the host is " + (waiting ? "waiting" : "ready") + ":" + describe();
        return TestResult::FAIL;
    }

    const bool recover = params.find("recover ") == 0;
    if (!recover && params.find("expect engaged ") != 0)
    {
        message = "party mana: unknown: " + params;
        return TestResult::IMPOSSIBLE;
    }

    if (!ctx.waitTime)
        ctx.waitTime = WorldTimer::getMSTime();
    const uint32 elapsed = WorldTimer::getMSTimeDiff(ctx.waitTime, WorldTimer::getMSTime());

    bool done = !waiting;
    for (Player* member : members)
    {
        if (recover ? member->GetPower(POWER_MANA) * 100 < member->GetMaxPower(POWER_MANA) * 95 :
            IsDrinking(member) || (!ai->IsHeal(member) && !member->IsInCombat()))
            done = false;
    }

    if (done)
    {
        sLog.outString("[TestMana] %s | %s: done after %.1fs:%s", bot->GetName(), params.c_str(), elapsed / 1000.0f, describe().c_str());
        ctx.waitTime = 0;
        return TestResult::PASS;
    }

    if (elapsed < uint32(atoi(params.c_str() + params.rfind(' ') + 1)) * 1000)
        return TestResult::PENDING;

    message = "party mana: " + params + " took too long:" + describe();
    return TestResult::FAIL;
}

TestResult CommandPartyRaid::Execute(const std::string& params, Player* bot,
                    PlayerbotAI* ai, TestContext& ctx, std::string& message)
{
    Group* group = bot->GetGroup();
    if (!group)
    {
        message = "raid: the bot has no group";
        return TestResult::ABORT;
    }

    if (!group->IsRaidGroup())
        group->ConvertToRaid();

    return TestResult::PASS;
}
