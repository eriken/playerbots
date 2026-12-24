#pragma once
#include "playerbot/playerbot.h"
#include "playerbot/LootObjectStack.h"
#include "playerbot/strategy/AiObjectContext.h"

namespace ai
{
    // Whether a bot in stealth, or about to enter it, has nothing to sneak up on and something to take. Stealth allows no looting,
    // and a bot with loot to take doesn't travel on: rogues went back into stealth after a kill and stood there until the loot was
    // gone, for half a minute or more (Jagyl and Agbimgem, 2026-12-24).
    inline bool LootWaitsForStealth(PlayerbotAI* ai, Player* bot)
    {
        AiObjectContext* context = ai->GetAiObjectContext();
        if (sServerFacade.IsInCombat(bot) || bot->InBattleGround() || ai->HasActivePlayerMaster())
            return false;

        Unit* target = ai->GetUnit(AI_VALUE(ObjectGuid, "current target"));
        if (target && sServerFacade.IsAlive(target))
            return false;

        // As in MoveToTravelTargetAction::isUseful
        if (AI_VALUE(LootObject, "loot target").IsLootPossible(bot))
            return true;

        return AI_VALUE(bool, "has available loot") && AI_VALUE(LootObjectStack*, "available loot")->GetLoot(ai->GetRange("loot")).IsLootPossible(bot);
    }
}
