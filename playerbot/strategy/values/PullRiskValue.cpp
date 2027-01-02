#include "playerbot/playerbot.h"
#include "PullRiskValue.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "Entities/Pet.h"
#include "Grids/GridNotifiers.h"
#include "Grids/GridNotifiersImpl.h"
#include "Grids/CellImpl.h"

using namespace ai;

namespace
{
    struct Spot
    {
        float x, y;
    };

    float Distance(Spot const& a, Spot const& b)
    {
        return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
    }

    // From a point to the nearest point of the line between two others.
    float Distance(Spot const& p, Spot const& a, Spot const& b)
    {
        const float dx = b.x - a.x, dy = b.y - a.y, length = dx * dx + dy * dy;
        const float t = length > 0.0f ? std::max(0.0f, std::min(1.0f, ((p.x - a.x) * dx + (p.y - a.y) * dy) / length)) : 0.0f;
        return Distance(p, Spot{ a.x + t * dx, a.y + t * dy });
    }

    bool AnswersCalls(Creature const* creature)
    {
        FactionTemplateEntry const* faction = creature->GetFactionTemplateEntry();
        return faction && faction->IsRespondToCallForHelp() && !faction->IsFleeFromCallForHelp();
    }

    float CallRadius(Creature const* creature)
    {
        const float own = creature->GetCreatureInfo()->CallForHelp;
        return own > 0 ? own : sWorld.getConfig(CONFIG_FLOAT_CREATURE_FAMILY_ASSISTANCE_RADIUS);
    }
}

std::list<Creature*> PullRisk::Around(Player* bot, float radius)
{
    std::list<Creature*> creatures;
    MaNGOS::AnyUnitInObjectRangeCheck check(bot, radius);
    MaNGOS::CreatureListSearcher<MaNGOS::AnyUnitInObjectRangeCheck> searcher(creatures, check);
    Cell::VisitAllObjects(bot, searcher, radius);
    return creatures;
}

PullRisk PullRisk::Assess(PlayerbotAI* ai, Unit* target)
{
    // The farthest a creature can see the fight from: a high level one, or one that wanders.
    return Assess(ai, target, Around(ai->GetBot(), ai->GetBot()->GetDistance(target) + 45.0f));
}

PullRisk PullRisk::Assess(PlayerbotAI* ai, Unit* target, std::list<Creature*> const& around)
{
    Player* bot = ai->GetBot();
    if (!target || !target->IsCreature())
        return PullRisk();

    // Where the bot will stand: at the target, or as far off as it can shoot or cast. The target comes to it there.
    const Spot from{ bot->GetPositionX(), bot->GetPositionY() }, prey{ target->GetPositionX(), target->GetPositionY() };
    const float away = Distance(from, prey), reach = ai->IsRanged(bot) ? ai->GetRange("spell") : 0.0f;
    const float walk = away > reach ? (away - reach) / away : 0.0f;
    const WorldPosition stand(bot->GetMapId(), from.x + (prey.x - from.x) * walk, from.y + (prey.y - from.y) * walk, target->GetPositionZ());
    return Assess(ai, target, around, stand, stand);
}

PullRisk PullRisk::Assess(PlayerbotAI* ai, Unit* target, std::list<Creature*> const& around, WorldPosition const& openAt, WorldPosition const& fightAt)
{
    PullRisk risk;
    Player* bot = ai->GetBot();
    if (!target || !target->IsCreature())
        return risk;

    const Spot from{ bot->GetPositionX(), bot->GetPositionY() }, prey{ target->GetPositionX(), target->GetPositionY() };
    const Spot open{ openAt.getX(), openAt.getY() }, stand{ fightAt.getX(), fightAt.getY() };

    struct Neighbour
    {
        Creature* creature;
        Spot spot;
        float chance;
        float bySight; // the part that isn't an answer to the target's call: such a creature calls for help itself
    };
    std::vector<Neighbour> neighbours;

    for (Creature* creature : around)
    {
        if (creature == target || !creature->IsAlive() || creature->IsPet() || creature->IsTotem() || creature->IsCritter() ||
            creature->GetMasterGuid() || creature->IsInCombat() || !creature->CanInitiateAttack() ||
            std::abs(creature->GetPositionZ() - target->GetPositionZ()) > 15.0f)
            continue;

        const bool hostile = creature->AI() && creature->AI()->HasReactState(REACT_AGGRESSIVE) && creature->CanAttackOnSight(bot);
        const bool helps = AnswersCalls(creature) && creature->CanAssistInCombatAgainst(target, bot);
        if (!hostile && !helps)
            continue;

        const float sight = creature->GetAttackDistance(bot) + creature->GetCombatReach();
        const float call = CallRadius((Creature*)target) + creature->GetCombatReach() + target->GetCombatReach();

        auto sees = [&](Spot const& spot, bool now)
        {
            // One that comes near its fighting friend joins in as well.
            return hostile && (Distance(spot, stand) < sight || (now && (Distance(spot, from, open) < sight || Distance(spot, open, stand) < sight)) ||
                (helps && Distance(spot, prey, stand) < call));
        };

        const Spot spot{ creature->GetPositionX(), creature->GetPositionY() };
        float bySight = 0.0f, chance = 0.0f;
        if (sees(spot, true))
            bySight = 0.9f;
        else if (creature->GetDefaultMovementType() == RANDOM_MOTION_TYPE)
        {
            // It wanders about its spawn point, to a new spot every few seconds: how much of that is too close?
            float x, y, z, wander = 0.0f;
            creature->GetRespawnCoord(x, y, z, nullptr, &wander);
            uint32 close = 0, spots = 0;
            for (uint32 ring = 1; ring <= 3; ++ring)
                for (uint32 step = 0; step < ring * 4; ++step, ++spots)
                {
                    const float angle = 2.0f * M_PI_F * step / (ring * 4), distance = wander * (ring - 0.5f) / 3.0f;
                    if (sees(Spot{ x + distance * std::cos(angle), y + distance * std::sin(angle) }, false))
                        ++close;
                }
            const float share = (float)close / spots;
            bySight = 1.0f - (1.0f - share) * (1.0f - share);
        }
        else if (creature->GetDefaultMovementType() == WAYPOINT_MOTION_TYPE && hostile && Distance(spot, stand) < sight + 25.0f)
            bySight = 0.4f; // A patrol: it may come by.

        if (bySight > 0.0f && !creature->IsWithinLOSInMap(target))
            bySight *= 0.3f;

        chance = bySight;
        if (helps && Distance(spot, prey) < call)
            chance = std::max(chance, 0.95f);

        neighbours.push_back({ creature, spot, chance, bySight });
    }

    // Whoever comes by itself calls its own friends. Those that answered a call don't call others.
    std::vector<float> chances;
    for (Neighbour const& one : neighbours)
    {
        float not_ = 1.0f - one.chance;
        for (Neighbour const& other : neighbours)
            if (&other != &one && other.bySight > 0.0f && AnswersCalls(one.creature) &&
                Distance(one.spot, other.spot) < CallRadius(other.creature) + one.creature->GetCombatReach() + other.creature->GetCombatReach() &&
                one.creature->CanAssistInCombatAgainst(other.creature, bot))
                not_ *= 1.0f - other.bySight * 0.95f;
        chances.push_back(1.0f - not_);
    }

    float none = 1.0f, single = 0.0f;
    for (size_t i = 0; i < chances.size(); ++i)
    {
        const float chance = chances[i];
        Creature const* creature = neighbours[i].creature;
        const float levels = (float)creature->GetLevel() - (float)bot->GetLevel();
        risk.weight += chance * std::max(0.4f, std::min(1.5f, 1.0f + (levels < 0.0f ? 0.05f : 0.15f) * levels)) * (creature->IsElite() ? 3.0f : 1.0f);
        risk.expected += chance;
        single = single * (1.0f - chance) + none * chance;
        none *= 1.0f - chance;
    }
    risk.one = 1.0f - none;
    risk.many = std::max(0.0f, 1.0f - none - single);
    return risk;
}

void FightWatch::Begin(PlayerbotAI* ai, Unit* prey, PullRisk const* pulled, std::string const& note)
{
    Player* bot = ai->GetBot();
    if (!sPlayerbotAIConfig.hasLog("fights.csv") || !prey || !prey->IsCreature() || !bot->getAttackers().empty() || bot->GetMap()->IsDungeon())
        return;

    // The same fight, still on its way there.
    if (start && target == prey->GetObjectGuid())
        return;

    start = time(nullptr);
    target = prey->GetObjectGuid();
    name = prey->GetName();
    level = prey->GetLevel();
    risk = pulled ? *pulled : PullRisk::Assess(ai, prey);
    pull = pulled ? "under way" : note;
    seen.clear();
}

void FightWatch::Update(PlayerbotAI* ai)
{
    if (!start)
        return;

    Player* bot = ai->GetBot();
    for (Unit* attacker : bot->getAttackers())
        seen.insert(attacker->GetObjectGuid());
    if (Pet* pet = bot->GetPet())
        for (Unit* attacker : pet->getAttackers())
            seen.insert(attacker->GetObjectGuid());

    // The creature mostly stays on the one that is helped, and the helper never was its victim: such a fight was not counted.
    if (pull.rfind("help", 0) == 0 && bot->GetVictim() && bot->GetVictim()->GetObjectGuid() == target && bot->IsInCombat())
        seen.insert(target);

    const time_t lasted = time(nullptr) - start;
    const bool died = !bot->IsAlive();
    if (!died && lasted < 180 && (bot->IsInCombat() || lasted < (seen.empty() ? 30 : 3)))
        return;

    if (!seen.empty())
    {
        std::string quoted = name;
        std::replace(quoted.begin(), quoted.end(), '"', '\'');
        std::ostringstream out;
        out << sPlayerbotAIConfig.GetTimestampStr() << "+00," << bot->GetName() << "," << (uint32)bot->getClass() << "," << bot->GetLevel()
            << ",\"" << quoted << "\"," << level << "," << std::fixed << std::setprecision(2) << risk.expected << "," << risk.one << ","
            << risk.many << "," << (seen.size() - seen.count(target)) << "," << seen.count(target) << "," << lasted << "," << (died ? 1 : 0)
            << "," << (bot->GetGroup() ? 1 : 0) << "," << bot->GetPositionX() << "," << bot->GetPositionY() << "," << bot->GetMapId()
            << "," << pull;
        sPlayerbotAIConfig.logRaw("fights.csv", out.str());
    }

    start = 0;
}

std::string PullRiskValue::Calculate()
{
    Unit* target = ai->GetUnit(AI_VALUE(ObjectGuid, "grind target"));
    if (!target)
        return "no target";

    const PullRisk risk = PullRisk::Assess(ai, target);
    std::ostringstream out;
    out << target->GetName() << ": " << std::fixed << std::setprecision(2) << risk.expected << " extra expected, " << risk.one
        << " chance of any, " << risk.many << " of more than one, weight " << risk.weight;
    return out.str();
}
