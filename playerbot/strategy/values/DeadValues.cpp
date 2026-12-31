
#include "playerbot/playerbot.h"
#include "DeadValues.h"
#include "playerbot/TravelMgr.h"

using namespace ai;

GuidPosition GraveyardValue::Calculate()
{
    WorldPosition refPosition = bot, botPos(bot);

    if (getQualifier() == "master")
    {
        if (ai->GetGroupMaster() && ai->IsSafe(ai->GetGroupMaster()) && ai->GetGroupMaster()->GetMapId() == bot->GetMapId())
        {
            refPosition = ai->GetGroupMaster();
        }
    }
    else if (getQualifier() == "corpse")
    {
        if (Corpse* corpse = bot->GetCorpse())
            refPosition = corpse;
    }

    WorldSafeLocsEntry const* ClosestGrave = bot->GetMap()->GetGraveyardManager().GetClosestGraveYard(
        refPosition.getX(),
        refPosition.getY(),
        refPosition.getZ(),
        refPosition.getMapId(),
        bot->GetTeam()
    );

    if (!ClosestGrave)
    {
        sLog.outDetail(
            "ERROR: Unable to find closest graveyard in GraveyardValue, will return GuidPosition() which is 0,0,0 - bot #%d %s:%d <%s>",
            bot->GetGUIDLow(),
            bot->GetTeam() == ALLIANCE ? "A" : "H",
            bot->GetLevel(),
            bot->GetName()
        );
        return GuidPosition();
    }

    return GuidPosition(0, ClosestGrave);
}

// The one nearest the body, where the spirit was released. Ghosts used to run or teleport to one near their quest, or after ten
// deaths to another zone: Riho died in Stranglethorn and got up in Westfall (2026-12-24).
GuidPosition BestGraveyardValue::Calculate()
{
    Corpse* corpse = bot->GetCorpse();
    if (!corpse)
        return GuidPosition();

    //Revive near master.
    if (ai->HasActivePlayerMaster() && ai->GetGroupMaster() && ai->GetGroupMaster() != bot &&
        (ai->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) || ai->HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT)))
    {
        if (GuidPosition masterGraveyard = AI_VALUE2(GuidPosition, "graveyard", "master"))
            return masterGraveyard;
    }

    return AI_VALUE2(GuidPosition, "graveyard", "corpse");
}

bool ShouldSpiritHealerValue::Calculate()
{
    if (ai->HasActivePlayerMaster()) //Only use spirit healers with direct command with active master.
        return false;

    // Sick from the last time: got up by the spirit healer once more, it would be sick for another ten minutes, and too weak for what
    // killed it. Jagyl and Yahra died 48 times in a night at the graveyard of the Badlands (2026-12-31). Nothing attacks a ghost, and
    // the sickness passes for one as well, so it waits by the spirit healer (see SpiritHealerAction) and then takes its body.
    if (ai->HasAura(SPELL_ID_PASSIVE_RESURRECTION_SICKNESS, bot))
    {
        ai->ghostPlan.diedSick = true;
        return true;
    }

    if (ai->ghostPlan.diedSick)
    {
        ai->ghostPlan.diedSick = false;
        Corpse* corpse = bot->GetCorpse();
        const GuidPosition grave = AI_VALUE(GuidPosition, "best graveyard");
        ai->ghostPlan.toBody = corpse && grave && WorldPosition(corpse).distance(grave) < 200.0f;
        ai->ghostPlan.toHealer = !ai->ghostPlan.toBody && ai->ghostPlan.toHealer;
    }

    // Once off to the spirit healer, a ghost doesn't turn round again.
    if (!ai->ghostPlan.toHealer)
        ai->ghostPlan.toHealer = WantsSpiritHealer();

    return ai->ghostPlan.toHealer;
}

bool ShouldSpiritHealerValue::WantsSpiritHealer()
{
    uint32 deathCount = AI_VALUE(uint32, "death count");
    uint8 durability = AI_VALUE(uint8, "durability");

    // The body is as near as the spirit healer. FindCorpseAction gives it up when there is no way.
    if (ai->ghostPlan.toBody && bot->GetCorpse() && time(nullptr) - bot->GetCorpse()->GetGhostTime() < 20 * MINUTE)
        return false;

    //Nothing to lose
    if (durability < 10 && !AI_VALUE(bool, "can repair"))
        return true;

    //Died too many times
    if (deathCount > DEATH_COUNT_BEFORE_REVIVING_AT_SPIRIT_HEALER)
        return true;

    Corpse* corpse = bot->GetCorpse();
    if (!corpse || !WorldPosition(corpse))
    {
        //if no corpse (?) then definitely should revive at spirit healer
        return true;
    }

    uint32 deadTime = time(nullptr) - corpse->GetGhostTime();

    //Dead for a long time
    if (deadTime > 10 * MINUTE && deathCount > 1)
        return true;

    //Dead for a long time
    if (deadTime > 20 * MINUTE)
        return true;

    // Back to the body, however many creatures are about (they used to send a ghost back from there to the spirit healer):
    // it gets up at the safest spot near it. See PlayerbotAI::OnDeath for places where the creatures are too high.
    return false;
}
