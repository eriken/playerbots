
#include "playerbot/playerbot.h"
#include "PartyMemberToResurrect.h"

#include "playerbot/ServerFacade.h"
using namespace ai;

class IsTargetOfResurrectSpell : public SpellEntryPredicate
{
public:
    virtual bool Check(SpellEntry const* spell) override
    {
        for (int i=0; i<3; i++)
        {
            if (spell->Effect[i] == SPELL_EFFECT_RESURRECT ||
                spell->Effect[i] == SPELL_EFFECT_RESURRECT_NEW ||
                spell->Effect[i] == SPELL_EFFECT_SELF_RESURRECT)
                return true;
        }
        return false;
    }

};

class FindDeadPlayer : public FindPlayerPredicate, public PlayerbotAIAware
{
public:
    FindDeadPlayer(PlayerbotAI* ai, PartyMemberValue* value) : PlayerbotAIAware(ai), value(value) {}

    virtual bool Check(Unit* unit) override
    {
        Player* player = dynamic_cast<Player*>(unit);

        if (player)
        {
			if (player->HasFlag(PLAYER_FLAGS, PLAYER_FLAGS_GHOST) && player->InBattleGround())
				return false;
		}

        return player && !player->isRessurectRequested() && (player->IsInGroup(ai->GetBot()) || sServerFacade.GetDistance2d(ai->GetBot(), player) <= ai->GetRange("spell")) && sServerFacade.GetDeathState(player) == CORPSE && !value->IsTargetOfSpellCast(player, predicate);
    }

private:
    PartyMemberValue* value;
    IsTargetOfResurrectSpell predicate;
};

bool PartyMemberToResurrect::Check(Unit* player)
{
    if (PartyMemberValue::Check(player))
        return true;

    // In a dungeon the dead wait for a resurrection wherever they fell (CanGroupResurrect), also out of sight
    return player && player->IsPlayer() && player != bot && player->IsInWorld() && bot->IsInWorld() &&
        player->GetMap() == bot->GetMap() && bot->GetMap()->IsDungeon() && static_cast<Player*>(player)->IsInGroup(bot);
}

ObjectGuid PartyMemberToResurrect::Calculate()
{
	FindDeadPlayer finder(ai, this);
    Unit* target = FindPartyMember(finder);
    return target ? target->GetObjectGuid() : ObjectGuid();
}
