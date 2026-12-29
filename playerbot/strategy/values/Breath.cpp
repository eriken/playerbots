#include "playerbot/playerbot.h"
#include "Breath.h"

#include <queue>

using namespace ai;

void Breath::Track(Player* bot)
{
    const WorldPosition here(bot);
    const uint32 now = WorldTimer::getMSTime();
    const auto cameFrom = [&](WorldPosition const& last)
    {
        const float way = last.distance(here);
        return last.getMapId() == here.getMapId() && way < 60.0f && (way < 20.0f || here.IsInLineOfSight(last, 0.5f, UnitPhaseMask(bot)));
    };
    if (!bot->IsUnderwater() || trail.empty() || !cameFrom(trail.back()))
    {
        trail.assign(1, here);
        airAt = now;
        // Not swum here: resurrected, or the server has restarted
        knowsAir = !bot->IsUnderwater() || Explore(bot);
        return;
    }

    // Going back it leaves no trail, see GoTo.
    if (phase != Phase::none || trail.back().distance(here) < 4.0f)
        return;

    // Back where it has been before: leave out the round.
    for (size_t i = 0; i + 2 < trail.size(); ++i)
        if (trail[i].distance(here) < 6.0f && here.IsInLineOfSight(trail[i], 0.5f, UnitPhaseMask(bot)))
        {
            trail.resize(i + 1);
            break;
        }

    if (trail.size() < 300)
        trail.push_back(here);
}

bool Breath::NearestBubbles(Player* bot, WorldPosition& spot)
{
    // Fissures in the ground with bubbles to breathe from, as by the deep boxes of the Trial of the Sea Lion
    static const std::vector<WorldPosition> fissures = []()
    {
        std::vector<WorldPosition> found;
        auto worker = [&found](GameObjectDataPair const& pair)
        {
            if (pair.second.id == 177524)
                found.push_back(WorldPosition(pair.second.mapid, pair.second.posX, pair.second.posY, pair.second.posZ + 2.0f));
            return false;
        };
        sObjectMgr.DoGOData(worker);
        return found;
    }();

    const WorldPosition here(bot);
    float nearest = 150.0f;
    for (WorldPosition const& fissure : fissures)
        if (fissure.getMapId() == here.getMapId() && fissure.distance(here) < nearest)
        {
            nearest = fissure.distance(here);
            spot = fissure;
        }
    return nearest < 150.0f;
}

bool Breath::FindAir(Player* bot, WorldPosition& next, float& distance) const
{
    const WorldPosition here(bot);
    const auto open = [&](WorldPosition const& there) { return here.IsInLineOfSight(there, 0.5f, UnitPhaseMask(bot)); };

    WorldPosition bubbles;
    const bool hasBubbles = NearestBubbles(bot, bubbles) && open(bubbles);

    WorldPosition top = here;
    if (top.setAtWaterSurface(bot))
    {
        next = top;
        distance = here.distance(top);
        if (hasBubbles && here.distance(bubbles) < distance)
        {
            next = bubbles;
            distance = here.distance(bubbles);
            return true;
        }
        if (open(top))
            return true;

        // Something is in the way, a wreck or a rock: aslant past it.
        for (float aside : { 8.0f, 16.0f, 30.0f })
            for (int i = 0; i < 8; ++i)
            {
                WorldPosition there(here.getMapId(), here.getX() + aside * std::cos(i * M_PI_F / 4), here.getY() + aside * std::sin(i * M_PI_F / 4), top.getZ());
                if (there.isInWater() && there.setAtWaterSurface(bot) && open(there))
                {
                    next = there;
                    distance = here.distance(there);
                    return true;
                }
            }
    }

    // Out of a cave the way it came in.
    if (trail.empty() || !knowsAir)
        return false;

    size_t i = 0;
    while (i + 1 < trail.size() && !open(trail[i]))
        ++i;

    // There already, and around the corner nothing else is in sight: one further back, it did come from there.
    while (i > 0 && trail[i].distance(here) < 2.0f)
        --i;
    if (trail[i].distance(here) < 2.0f)
        return false;

    next = trail[i];
    distance = here.distance(next);
    for (size_t j = i; j > 0; --j)
        distance += trail[j].distance(trail[j - 1]);
    return true;
}

bool Breath::Explore(Player* bot)
{
    const WorldPosition here(bot);
    const float step = 3.0f;
    const int reach = 10;                 // steps to each side
    const int size = 2 * reach + 1;
    const auto index = [&](int x, int y, int z) { return ((x + reach) * size + y + reach) * size + z + reach; };

    // Breadth first over a grid around the bot, from one spot to the next in sight, to where nothing bars the way up
    std::vector<int> from(size * size * size, -1);
    std::queue<int> open;
    from[index(0, 0, 0)] = index(0, 0, 0);
    open.push(index(0, 0, 0));
    const auto at = [&](int i)
    {
        return WorldPosition(here.getMapId(), here.getX() + (i / size / size - reach) * step, here.getY() + (i / size % size - reach) * step, here.getZ() + (i % size - reach) * step);
    };

    while (!open.empty())
    {
        const int i = open.front();
        open.pop();
        const WorldPosition spot = at(i);

        WorldPosition top = spot;
        if (top.setAtWaterSurface(bot) && spot.IsInLineOfSight(top, 0.5f, UnitPhaseMask(bot)))
        {
            trail.assign(1, top);
            for (int back = i; ; back = from[back])
            {
                trail.push_back(at(back));
                if (from[back] == back)
                    break;
            }
            return true;
        }

        const int x = i / size / size - reach, y = i / size % size - reach, z = i % size - reach;
        for (auto const& [dx, dy, dz] : { std::array<int, 3>{ 0, 0, 1 }, { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, -1 } })
        {
            if (std::abs(x + dx) > reach || std::abs(y + dy) > reach || std::abs(z + dz) > reach)
                continue;
            const int next = index(x + dx, y + dy, z + dz);
            if (from[next] >= 0)
                continue;
            const WorldPosition there = at(next);
            if (!there.isUnderWater() || there.getZ() < there.getTerrain()->GetHeightStatic(there.getX(), there.getY(), there.getZ(), false) ||
                !spot.IsInLineOfSight(there, 0.5f, UnitPhaseMask(bot)))
                continue;
            from[next] = i;
            open.push(next);
        }
    }

    return false;
}

void Breath::GoTo(WorldPosition const& next)
{
    for (size_t i = 0; i < trail.size(); ++i)
        if (trail[i].distance(next) < 0.1f)
        {
            trail.resize(i + 1);
            return;
        }
}

bool Breath::FindShore(Player* bot, WorldPosition& shore)
{
    // Seen from the surface: from the bottom of the sea, what lies around may be under the ground.
    WorldPosition here(bot);
    if (WorldPosition top = here; top.setAtWaterSurface(bot))
        here = top;
    const auto at = [&](float distance, float angle)
    {
        return WorldPosition(here.getMapId(), here.getX() + distance * std::cos(angle), here.getY() + distance * std::sin(angle), here.getZ());
    };

    if (!here.isDeepSea())
    {
        const float surface = here.getTerrain()->GetWaterLevel(here.getX(), here.getY(), here.getZ());
        for (float distance = 15.0f; distance < 800.0f; distance += 15.0f)
            for (int i = 0; i < 32; ++i)
            {
                WorldPosition land = at(distance, i * M_PI_F / 16);
                const float ground = land.getTerrain()->GetHeightStatic(land.getX(), land.getY(), surface + 6.0f);
                if (ground < surface - 0.5f || ground > surface + 5.0f)
                    continue;

                // Not just a rock in the sea
                bool isRock = false;
                for (float inland : { 20.0f, 40.0f, 60.0f })
                {
                    const WorldPosition behind = at(distance + inland, i * M_PI_F / 16);
                    isRock |= behind.getTerrain()->GetHeightStatic(behind.getX(), behind.getY(), surface + 60.0f) < surface;
                }
                if (isRock)
                    continue;

                WorldPosition there = land;
                there.setZ(here.getZ());
                if (WorldPosition::getDeepSeaDistance({ here, there }) > 0.0f)
                    continue;

                land.setZ(ground);
                shore = land;
                return true;
            }
        return false;
    }

    for (float distance = 15.0f; distance < 800.0f; distance += 15.0f)
        for (int i = 0; i < 32; ++i)
        {
            const float angle = i * M_PI_F / 16;
            if (at(distance, angle).isDeepSea() || at(distance + 25.0f, angle).isDeepSea())
                continue;

            // A bit further than the edge. If that is land already, the edge will do.
            for (float beyond : { 25.0f, 0.0f })
            {
                shore = at(distance + beyond, angle);
                if (shore.setAtWaterSurface(bot))
                    return true;
            }
        }

    return false;
}

void Breath::Begin(Phase what)
{
    phase = what;
    since = WorldTimer::getMSTime();
    movedAt = surfacedAt = bubblesAt = 0;
}
