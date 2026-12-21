#include "BossFocusManager.h"
#include "Entities/Creature.h"
#include "Grids/GridNotifiers.h"
#include "Grids/GridNotifiersImpl.h"
#include "Grids/CellImpl.h"
#include "Spells/Spell.h"
#include "Chat/Chat.h"

using namespace ai;

Creature* BossFocusManager::FindFocusMob()
{
    if (!ctx.focusMobEntry || ctx.focusMobKilled)
        return nullptr;

    Creature* focusMob = nullptr;
    bool foundDead = false;

    // Try stored GUID first
    if (ctx.focusMobGuid)
    {
        if (Creature* c = bot->GetMap()->GetCreature(ctx.focusMobGuid))
        {
            if (c->IsAlive())
                return c;
            else
                foundDead = true;
        }
    }

    // Search nearby
    if (!focusMob && !foundDead)
    {
        std::list<Creature*> creatures;
        MaNGOS::AnyUnitInObjectRangeCheck checker(bot, 500.0f);
        MaNGOS::CreatureListSearcher<MaNGOS::AnyUnitInObjectRangeCheck> searcher(creatures, checker);
        Cell::VisitWorldObjects(bot, searcher, 500.0f);
        for (auto& c : creatures)
        {
            if (c->GetEntry() == ctx.focusMobEntry)
            {
                if (c->IsAlive())
                {
                    focusMob = c;
                    ctx.focusMobGuid = c->GetObjectGuid();
                    break;
                }
                else
                    foundDead = true;
            }
        }
    }

    // Search map object store
    if (!focusMob && !foundDead)
    {
        auto& objectStore = bot->GetMap()->GetObjectsStore();
        for (auto itr = objectStore.begin<Creature>(); itr != objectStore.end<Creature>(); ++itr)
        {
            if (Creature* c = itr->second)
            {
                if (c->GetEntry() == ctx.focusMobEntry)
                {
                    if (c->IsAlive())
                    {
                        focusMob = c;
                        ctx.focusMobGuid = c->GetObjectGuid();
                    }
                    else
                        foundDead = true;
                    break;
                }
            }
        }
    }

    if (foundDead && !focusMob)
    {
        ctx.focusMobKilled = true;
        sLog.outString("[BossFocus] boss (entry %u) confirmed DEAD", ctx.focusMobEntry);
    }

    return focusMob;
}

void BossFocusManager::RespawnFocusMob()
{
    uint32 now = WorldTimer::getMSTime();
    if (now - lastFocusRespawnTime > 30000)
    {
        lastFocusRespawnTime = now;
        Creature* focusMob = bot->SummonCreature(ctx.focusMobEntry,
            bot->GetPositionX() + 5.0f, bot->GetPositionY(), bot->GetPositionZ(),
            bot->GetOrientation() + M_PI_F, TEMPSPAWN_MANUAL_DESPAWN, 0);
        if (focusMob)
        {
            ctx.focusMobGuid = focusMob->GetObjectGuid();
            sLog.outString("[BossFocus] re-spawned %s (entry %u)", focusMob->GetName(), ctx.focusMobEntry);
        }
    }
}

void BossFocusManager::EngageFocusMob(Creature* focusMob)
{
    // Disable leashing
    focusMob->GetCombatManager().SetLeashingDisable(true);

    // A dead host only watches the rest of the party fight
    if (!bot->IsAlive())
        return;

    // Ensure boss attacks bot
    if (focusMob->AI() && !focusMob->GetVictim())
        focusMob->AI()->AttackStart(bot);

    // Check if retarget needed
    Unit* currentTarget = bot->GetVictim();
    bool needRetarget = !currentTarget || currentTarget->GetObjectGuid() != focusMob->GetObjectGuid();

    if (needRetarget)
    {
        bot->SetSelectionGuid(focusMob->GetObjectGuid());
        bot->Attack(focusMob, true);

        // Engage group members
        if (Group* group = bot->GetGroup())
        {
            for (auto itr = group->GetFirstMember(); itr != nullptr; itr = itr->next())
            {
                Player* member = itr->getSource();
                if (member && member != bot && member->IsAlive())
                {
                    member->SetSelectionGuid(focusMob->GetObjectGuid());
                    member->Attack(focusMob, true);
                }
            }
        }
    }
}

void BossFocusManager::LogObserveStatus()
{
    // Once a second when anything in the line changed, else every 30 seconds: the panel shows a running test's
    // state from these lines, which came only every 30 seconds until 2026-12-21.
    uint32 now = WorldTimer::getMSTime();
    if (now - lastObserveLogTime >= 1000)
    {
        uint32 elapsed = (now - ctx.testStartTime) / 1000;

        std::string targetInfo = "no target";
        Unit* target = bot->GetVictim();
        if (!target && ctx.focusMobGuid)
            target = bot->GetMap()->GetCreature(ctx.focusMobGuid);
        if (target)
        {
            float hpPct = target->GetHealthPercent();
            std::ostringstream targetDetail;
            targetDetail << std::string(target->GetName()) << " HP=" << (int)hpPct << "%"
                << " dist=" << bot->GetDistance(target)
                << " evade=" << (target->GetCombatManager().IsInEvadeMode() ? 1 : 0)
                << " tpos=" << target->GetPositionX() << "," << target->GetPositionY() << "," << target->GetPositionZ()
                << " vitim=" << (target->GetVictim() ? target->GetVictim()->GetName() : "-");
            targetInfo = targetDetail.str();
        }
        if (Creature* focusMob = ctx.focusMobGuid ? bot->GetMap()->GetCreature(ctx.focusMobGuid) : nullptr)
        {
            std::ostringstream focusDetail;
            focusDetail << " focus=" << focusMob->GetName()
                << " dist=" << bot->GetDistance(focusMob)
                << " evade=" << (focusMob->GetCombatManager().IsInEvadeMode() ? 1 : 0)
                << " fpos=" << focusMob->GetPositionX() << "," << focusMob->GetPositionY() << "," << focusMob->GetPositionZ();
            targetInfo += focusDetail.str();
        }

        uint32 members = 0, alive = 0, fighting = 0;
        std::ostringstream party;
        if (Group* group = bot->GetGroup())
        {
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            {
                Player* member = ref->getSource();
                if (!member)
                    continue;
                ++members;
                if (!member->IsAlive())
                    continue;
                ++alive;
                if (member->IsInCombat())
                    ++fighting;
            }
        }
        party << alive << "/" << members << " alive, " << fighting << " in combat";
        if (ctx.destinationPosition && ctx.destinationPosition.getMapId() == bot->GetMapId())
            party << ", goal " << int(WorldPosition(bot).distance(ctx.destinationPosition)) << " yd";

        char status[1024];
        snprintf(status, sizeof(status), "monitors: %u, alive: %s, hp: %u/%u, map: %u, party: %s; combat: %s, target: %s",
            (uint32)ctx.monitors.size(), bot->IsAlive() ? "yes" : "no", bot->GetHealth(), bot->GetMaxHealth(),
            bot->GetMapId(), party.str().c_str(), bot->IsInCombat() ? "yes" : "no", targetInfo.c_str());

        if (status == lastObserveStatus && now - lastObserveLogTime <= 30000)
            return;

        sLog.outString("[TestAction] Bot %s observing test %s, elapsed %us, %s", bot->GetName(), ctx.testName.c_str(), elapsed, status);
        lastObserveStatus = status;
        lastObserveLogTime = now;
    }
}

void BossFocusManager::Update()
{
    if (!ctx.observing)
        return;

    LogObserveStatus();

    if (!ctx.focusMobEntry)
        return;

    if (ctx.focusMobPassive)
        return;

    Creature* focusMob = FindFocusMob();

    if (!focusMob && !ctx.focusMobKilled)
        RespawnFocusMob();
    else if (focusMob)
        EngageFocusMob(focusMob);
}
