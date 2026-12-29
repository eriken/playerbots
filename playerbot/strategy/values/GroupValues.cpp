
#include "playerbot/playerbot.h"
#include "GroupValues.h"
#include "playerbot/HelpParty.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/TravelMgr.h"

using namespace ai;

bool ai::CanGroupResurrect(Player* dead)
{
    if (!dead || dead->IsAlive() || dead->HasFlag(PLAYER_FLAGS, PLAYER_FLAGS_GHOST) || !dead->IsInWorld() || !dead->GetMap()->IsDungeon())
        return false;

    Group* group = dead->GetGroup();
    if (!group)
        return false;

    if (dead->isRessurectRequested())
        return true;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->getSource();
        if (!member || !member->IsInWorld() || member->GetMap() != dead->GetMap() || !member->IsAlive())
            continue;

        // Resurrection, Redemption, Ancestral Spirit (first ranks)
        if (member->HasSpell(2006) || member->HasSpell(7328) || member->HasSpell(2008))
            return true;

        // Rebirth
        if ((member->IsInCombat() || member->IsNonMeleeSpellCasted(false)) && member->HasSpell(20484) && member->IsSpellReady(20484))
            return true;
    }

    return false;
}

std::list<ObjectGuid> GroupMembersValue::Calculate()
{
    std::list<ObjectGuid> members;

    Group* group = bot->GetGroup();
    if (group)
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            members.push_back(ref->getSource()->GetObjectGuid());
        }
    }
    else
        members.push_back(bot->GetObjectGuid());

    return members;
}


bool IsFollowingPartyValue::Calculate()
{
    if (ai->GetGroupMaster() == bot)
        return true;

    if (ai->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) ||
        ai->HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT))
        return true;

    return false;
}

bool HelpPartyGathersValue::Calculate()
{
    return HelpParty::IsGathering(bot->GetObjectGuid());
}

bool IsNearLeaderValue::Calculate()
{
    Player* groupMaster = ai->GetGroupMaster();

    if (!groupMaster)
        return false;

    if (groupMaster == bot)
        return true;

    return sServerFacade.GetDistance2d(bot, ai->GetGroupMaster()) < sPlayerbotAIConfig.reactDistance;
}

uint32 GroupBoolCountValue::Calculate()
{
    uint32 count = 0;

    for (ObjectGuid guid : AI_VALUE(std::list<ObjectGuid>, "group members"))
    {
        Player* player = sObjectMgr.GetPlayer(guid);

        if (!player)
            continue;

        if (!ai->IsSafe(player))
            continue;

        if (!player->GetPlayerbotAI())
            continue;

        if (PAI_VALUE2(bool, "and", getQualifier()))
            return count++;
    }

    return count;
};

bool GroupBoolANDValue::Calculate()
{
    for (ObjectGuid guid : AI_VALUE(std::list<ObjectGuid>, "group members"))
    {
        Player* player = sObjectMgr.GetPlayer(guid);

        if (!player)
            continue;

        if (!ai->IsSafe(player))
            continue;

        if (!player->GetPlayerbotAI())
            continue;

        if (!PAI_VALUE2(bool,"and", getQualifier()))
            return false;
    }

    return true;
};

bool GroupBoolORValue::Calculate()
{
    for (ObjectGuid guid : AI_VALUE(std::list<ObjectGuid>, "group members"))
    {
        Player* player = sObjectMgr.GetPlayer(guid);

        if (!player)
            continue;

        if (!ai->IsSafe(player))
            continue;

        if (!player->GetPlayerbotAI())
            continue;

        if (PAI_VALUE2(bool, "and", getQualifier()))
            return true;
    }

    return false;
};

bool ai::IsGroupFighting(PlayerbotAI* ai)
{
    Player* bot = ai->GetBot();
    Group* group = bot->GetGroup();
    if (!group)
        return sServerFacade.IsInCombat(bot);

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->getSource();
        if (member && ai->IsSafe(member) && member->IsAlive() && sServerFacade.IsInCombat(member) &&
            sServerFacade.GetDistance2d(bot, member) <= sPlayerbotAIConfig.sightDistance)
            return true;
    }

    return false;
}

bool ai::IsDrinking(Player* player)
{
    return player->HasAuraType(SPELL_AURA_OBS_MOD_MANA) || (!player->IsStandState() && player->HasAuraType(SPELL_AURA_MOD_POWER_REGEN));
}

bool ai::IsAtMeal(PlayerbotAI* ai, bool drink)
{
    Player* bot = ai->GetBot();
    if (bot->IsStandState() || sServerFacade.IsInCombat(bot))
        return false;

    AiObjectContext* context = ai->GetAiObjectContext();
    for (Aura const* aura : bot->GetAurasByType(drink ? SPELL_AURA_MOD_POWER_REGEN : SPELL_AURA_MOD_REGEN))
        if ((aura->GetSpellProto()->AuraInterruptFlags & AURA_INTERRUPT_FLAG_STANDING_CANCELS) && aura->GetModifier()->m_amount > 0)
            return AI_VALUE(bool, drink ? "should drink" : "should eat");

    // Without any it sat down in a bad way, and stays until it has half (MealAction). Shamans got up at a quarter, and Ghost
    // Wolf cost them so much that they sat down again (2026-12-29).
    if (ai->HasActivePlayerMaster())
        return false;
    return drink ? bot->GetPower(POWER_MANA) * 2 < bot->GetMaxPower(POWER_MANA) : bot->GetHealthPercent() < 50.0f;
}

bool PartyRecoveringManaValue::Calculate()
{
    const float healerMana = 85.0f;
    const float otherMana = 75.0f;
    const float lowestMana = 40.0f;
    const time_t patience = 2 * MINUTE;

    Group* group = bot->GetGroup();
    if (!group || bot->InBattleGround() || IsGroupFighting(ai))
    {
        recovering = false;
        return false;
    }

    Player* leader = ai->GetGroupMaster();
    bool needed = false;
    bool full = true;
    uint32 mana = 0;
    uint32 maxMana = 0;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->getSource();
        if (!member || !ai->IsSafe(member) || !member->IsAlive() || !member->GetMaxPower(POWER_MANA))
            continue;

        // Members out of reach may be stuck somewhere: do not wait for those.
        if (leader && ai->IsSafe(leader) && sServerFacade.GetDistance2d(member, leader) > sPlayerbotAIConfig.sightDistance)
            continue;

        const float percent = 100.0f * member->GetPower(POWER_MANA) / member->GetMaxPower(POWER_MANA);
        if (percent < FULL_MANA)
            full = false;

        if (ai->IsHeal(member))
        {
            if (percent < healerMana)
                needed = true;
            continue;
        }

        if (percent < lowestMana)
            needed = true;

        mana += member->GetPower(POWER_MANA);
        maxMana += member->GetMaxPower(POWER_MANA);
    }

    if (maxMana && 100.0f * mana / maxMana < otherMana)
        needed = true;

    const time_t now = time(nullptr);
    if (recovering)
    {
        if (full)
            recovering = false;
        else if (now - startedAt >= patience)
        {
            recovering = false;
            gaveUpAt = now;
        }
    }
    else if (needed && now - gaveUpAt >= patience)
    {
        recovering = true;
        startedAt = now;
    }

    return recovering;
}

bool GroupReadyValue::Calculate()
{
    bool inDungeon = !WorldPosition(bot).isOverworld();

    if (AI_VALUE(bool, "party recovering mana"))
        return false;

    for (ObjectGuid guid : AI_VALUE(std::list<ObjectGuid>, "group members"))
    {
        Player* member = sObjectMgr.GetPlayer(guid);

        if (!member)
            continue;

        if (inDungeon) // In dungeons all following members need to be alive before continuing.
        {
            PlayerbotAI* memberAi = member->GetPlayerbotAI();

            bool isFollowing = memberAi
                ? (memberAi->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) ||
                    memberAi->HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT))
                : true;

            if (!member->IsAlive() && isFollowing)
                return false;
        }
        //We only wait for members that are in range otherwise we might be waiting for bots stuck in dead loops forever.
        if (ai->GetGroupMaster() && sServerFacade.GetDistance2d(member, ai->GetGroupMaster()) > sPlayerbotAIConfig.sightDistance)
            continue;        

        bool hasAttackers = AI_VALUE_LAZY(bool, "has attackers") || AI_VALUE_LAZY(bool, "has enemy player targets") || ai->GetUnit(AI_VALUE_LAZY(ObjectGuid, "dps target"));

        //Wait for members to recover health/mana.
        if (hasAttackers && member->GetHealthPercent() < sPlayerbotAIConfig.almostFullHealth && !member->IsInCombat())
            return false;

        // "party recovering mana" decides for a group.
        if (bot->GetGroup() || !member->GetMaxPower(POWER_MANA))
            continue;

        float mana = (static_cast<float> (member->GetPower(POWER_MANA)) / member->GetMaxPower(POWER_MANA)) * 100;

        if (mana < sPlayerbotAIConfig.mediumMana && !member->IsInCombat())
            return false;
    }

    return true;
};