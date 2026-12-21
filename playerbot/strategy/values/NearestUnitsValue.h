#pragma once
#include "playerbot/strategy/Value.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"

#include "Grids/GridNotifiers.h"
#include "Grids/GridNotifiersImpl.h"
#include "Grids/CellImpl.h"

namespace ai
{
    class NearestUnitsValue : public ObjectGuidListCalculatedValue
	{
	public:
        NearestUnitsValue(PlayerbotAI* ai, std::string name = "nearest units", float range = sPlayerbotAIConfig.sightDistance, bool ignoreLos = false) :
            ObjectGuidListCalculatedValue(ai, name, 2), range(range), ignoreLos(ignoreLos) {}

	public:
        virtual std::list<ObjectGuid> Calculate() override
        {
            std::list<Unit*> targets;
            FindUnits(targets);

            std::list<ObjectGuid> results;
            for(std::list<Unit *>::iterator i = targets.begin(); i!= targets.end(); ++i)
            {
                Unit* unit = *i;
                if(ai->IsSafe(unit))
                {
                    if ((ignoreLos || sServerFacade.IsWithinLOSInMap(bot, unit)) && AcceptUnit(unit))
                        results.push_back(unit->GetObjectGuid());
                }
            }
            return results;
        }

    protected:
        virtual void FindUnits(std::list<Unit*> &targets) = 0;
        virtual bool AcceptUnit(Unit* unit) = 0;

    protected:
        float range;
        bool ignoreLos;
	};

    class NearestStealthedUnitsValue : public NearestUnitsValue
    {
    public:
        NearestStealthedUnitsValue(PlayerbotAI* ai, float range = 30.0f) :
            NearestUnitsValue(ai, "nearest stealthed units", range) {}

    protected:
        void FindUnits(std::list<Unit*>& targets) override
        {
            MaNGOS::AnyUnfriendlyUnitInObjectRangeCheck u_check(bot, range);
            MaNGOS::UnitListSearcher<MaNGOS::AnyUnfriendlyUnitInObjectRangeCheck> searcher(targets, u_check);
            Cell::VisitAllObjects(bot, searcher, range);
        }
        bool AcceptUnit(Unit* unit) override;
    };

    // The beast a hunter without a pet should tame: in sight, tameable, out of combat, at most the hunter's
    // level and no more than 7 below it (a pet levels up, but a much lower one is no help); the highest
    // level, then the nearest.
    class TameableBeastValue : public UnitCalculatedValue
    {
    public:
        TameableBeastValue(PlayerbotAI* ai) : UnitCalculatedValue(ai, "tameable beast", 2) {}

        virtual ObjectGuid Calculate() override
        {
            if (bot->getClass() != CLASS_HUNTER)
                return ObjectGuid();

            float const range = sPlayerbotAIConfig.sightDistance;
            uint32 const level = bot->GetLevel(), lowest = level > 8 ? level - 7 : 1;
            std::list<Unit*> units;
            MaNGOS::AnyUnitInObjectRangeCheck check(bot, range);
            MaNGOS::UnitListSearcher<MaNGOS::AnyUnitInObjectRangeCheck> searcher(units, check);
            Cell::VisitAllObjects(bot, searcher, range);

            Unit* best = nullptr;
            for (Unit* unit : units)
            {
                if (unit->GetTypeId() != TYPEID_UNIT || unit->IsInCombat() || unit->GetOwnerGuid() || unit->HasCharmer())
                    continue;
                Creature* creature = static_cast<Creature*>(unit);
                if (creature->IsPet() || !creature->GetCreatureInfo()->isTameable())
                    continue;
                if (creature->GetLevel() > level || creature->GetLevel() < lowest)
                    continue;
                if (!bot->IsWithinLOSInMap(creature))
                    continue;
                if (!best || creature->GetLevel() > best->GetLevel() ||
                    (creature->GetLevel() == best->GetLevel() && bot->GetDistance(creature) < bot->GetDistance(best)))
                    best = creature;
            }
            return best ? best->GetObjectGuid() : ObjectGuid();
        }
    };

    class NearestStealthedSingleUnitValue : public UnitCalculatedValue
    {
    public:
        NearestStealthedSingleUnitValue(PlayerbotAI* ai) :
            UnitCalculatedValue(ai, "nearest stealthed unit") {}

        virtual ObjectGuid Calculate() override
        {
            std::list<ObjectGuid> targets = AI_VALUE(std::list<ObjectGuid>, "nearest stealthed units");
            if (targets.empty())
                return ObjectGuid();

            std::vector<Unit*> units;
            for (std::list<ObjectGuid>::iterator i = targets.begin(); i != targets.end(); ++i)
            {
                Unit* unit = ai->GetUnit(*i);
                if (!unit)
                    continue;

                units.push_back(unit);
            }

            if (units.empty())
                return ObjectGuid();

            Unit* unit = units[urand(0, units.size() - 1)];
            return unit ? unit->GetObjectGuid() : ObjectGuid();
        }
    };
}
