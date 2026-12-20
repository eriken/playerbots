
#include "playerbot/playerbot.h"
#include "CcTargetValue.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/Action.h"
#include "playerbot/strategy/values/RtiTargetValue.h"
#include "playerbot/strategy/values/PossibleAttackTargetsValue.h"

using namespace ai;

class FindTargetForCcStrategy : public FindTargetStrategy
{
public:
    FindTargetForCcStrategy(PlayerbotAI* ai, std::string spell) : FindTargetStrategy(ai)
    {
        this->spell = spell;
        maxDistance = sPlayerbotAIConfig.sightDistance;

        Player* bot = ai->GetBot();
        partyDungeon = bot->GetGroup() && bot->GetMap()->IsDungeon() && !bot->GetMap()->IsRaid();
        if (partyDungeon)
            allowed = IsWorthwhile();
    }

public:
    virtual void CheckAttacker(Unit* creature, ThreatManager* threatManager)
    {
        Player* bot = ai->GetBot();

        AiObjectContext* context = ai->GetAiObjectContext();

        if (ai->GetUnit(AI_VALUE(ObjectGuid,"rti cc target")) && ai->GetUnit(AI_VALUE(ObjectGuid,"rti cc target"))->GetObjectGuid() == creature->GetObjectGuid())
        {
            result = creature;
            return;
        }

        if (AI_VALUE(ObjectGuid,"current target") == creature->GetObjectGuid())
            return;

        if (AI_VALUE(ObjectGuid,"rti target") == creature->GetObjectGuid())
            return;

        if (!allowed || (partyDungeon && PossibleAttackTargetsValue::IsHeldByCC(creature, bot)))
            return;

        uint8 health = creature->GetHealthPercent();
        if (health < sPlayerbotAIConfig.mediumHealth)
            return;

        float minDistance = ai->GetRange("spell");
        Group* group = bot->GetGroup();
        if (!group)
            return;

        // In a dungeon party area spells wait for crowd control instead, see AoeTrigger.
        if (!partyDungeon && AI_VALUE(uint8,"aoe count") > 2)
        {
            WorldLocation aoe = AI_VALUE(WorldLocation,"aoe position");
            if (sServerFacade.IsDistanceLessOrEqualThan(sServerFacade.GetDistance2d(creature, aoe.coord_x, aoe.coord_y), sPlayerbotAIConfig.aoeRadius))
                return;
        }

        if (creature->HasAuraType(SPELL_AURA_PERIODIC_DAMAGE) && !(spell == "fear" || spell == "banish"))
            return;

        if (!ai->CanCastSpell(spell, creature, true, nullptr, false, true))
            return;

        // If we have rti cc none but have cc strategy, then we'll cc something that isn't occupied
        std::string rti = AI_VALUE(std::string, "rti cc");
        int index = RtiTargetValue::GetRtiIndex(rti);
        if (index == -1 && ai->HasStrategy("cc", BotState::BOT_STATE_COMBAT))
        {
            Group::MemberSlotList const& groupSlot = group->GetMemberSlots();
            for (Group::member_citerator itr = groupSlot.begin(); itr != groupSlot.end(); itr++)
            {
                Player *member = sObjectMgr.GetPlayer(itr->guid);
                if(!member || !sServerFacade.IsAlive(member) || member == bot || bot->GetMapId() != member->GetMapId())
                    continue;

                PlayerbotAI* memberAI = member->GetPlayerbotAI();
                bool isBot = member->IsPlayer() && memberAI;
                if (isBot)
                {
                    AiObjectContext* context = memberAI->GetAiObjectContext();
                    // If someone else has this target as their current target, don't cc
                    if (context && context->GetValue<ObjectGuid>("current target")->Get() == creature->GetObjectGuid())
                        return;
                }
                else
                {
                    // If member is not a bot, check if they are targeting this
                    if (member->GetSelectionGuid() == creature->GetObjectGuid())
                        return;
                }
                if (!ai->IsTank(member))
                    continue;

                float distance = sServerFacade.GetDistance2d(member, creature);
                if (distance < minDistance)
                    minDistance = distance;
            }

            if ((!result && !creature->IsPlayer()) || minDistance > maxDistance)
            {
                result = creature;
                maxDistance = minDistance;
            }
        }
    }

private:
    // Dungeon parties, once the tank has marked the one to kill: hold enemies only in a dangerous pull, as it
    // makes the fight longer. That is five enemies, or three when the party is in trouble.
    bool IsWorthwhile()
    {
        // Feared enemies fetch the next group.
        if (spell == "fear")
            return false;

        Player* bot = ai->GetBot();
        AiObjectContext* context = ai->GetAiObjectContext();
        if (!AI_VALUE(ObjectGuid, "rti target"))
            return false;

        uint32 enemies = 0, held = 0;
        for (const ObjectGuid& guid : AI_VALUE(std::list<ObjectGuid>, "attackers"))
        {
            Unit* unit = ai->GetUnit(guid);
            if (!unit || !unit->IsAlive())
                continue;

            ++enemies;
            if (PossibleAttackTargetsValue::IsHeldByCC(unit, bot))
                ++held;
        }

        if (enemies < 3 || held >= (enemies > 3 ? 2u : 1u))
            return false;

        return enemies >= 5 || IsPartyInTrouble();
    }

    // The healer is below half mana, or somebody is below 40% health.
    bool IsPartyInTrouble()
    {
        Player* bot = ai->GetBot();
        for (GroupReference* ref = bot->GetGroup()->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->getSource();
            if (!member || !member->IsAlive() || member->GetMap() != bot->GetMap())
                continue;

            if (member->GetHealthPercent() < 40.0f)
                return true;

            if (ai->IsHeal(member) && member->GetMaxPower(POWER_MANA) && member->GetPower(POWER_MANA) * 2 < member->GetMaxPower(POWER_MANA))
                return true;
        }

        return false;
    }

    std::string spell;
    float maxDistance;
    bool partyDungeon = false;
    bool allowed = true;
};

ObjectGuid CcTargetValue::Calculate()
{
    std::list<ObjectGuid> possible = AI_VALUE(std::list<ObjectGuid>,"possible targets no los");

    for (std::list<ObjectGuid>::iterator i = possible.begin(); i != possible.end(); ++i)
    {
        ObjectGuid guid = *i;
        Unit* add = ai->GetUnit(guid);
        if (!add)
            continue;

        if (!ai->IsSafe(add))
            continue;

        if (ai->HasMyAura(qualifier, add))
            return ObjectGuid();

        if (qualifier == "polymorph")
        {
            if (ai->HasMyAura("polymorph: pig", add))
                return ObjectGuid();
            if (ai->HasMyAura("polymorph: turtle", add))
                return ObjectGuid();
        }
    }

    FindTargetForCcStrategy strategy(ai, qualifier);
    Unit* target = FindTarget(&strategy);
    return target ? target->GetObjectGuid() : ObjectGuid();
}
