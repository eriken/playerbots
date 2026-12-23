#include "playerbot/playerbot.h"
#include "Breath.h"

using namespace ai;

void Breath::Track(Player* bot)
{
    const WorldPosition here(bot);
    const uint32 now = WorldTimer::getMSTime();
    if (!bot->IsUnderwater() || trail.empty() || trail.back().getMapId() != here.getMapId() || trail.back().distance(here) > 60.0f)
    {
        trail.assign(1, here);
        airAt = now;
        return;
    }

    if (trail.back().distance(here) < 4.0f)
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

bool Breath::FindAir(Player* bot, WorldPosition& next, float& distance) const
{
    const WorldPosition here(bot);
    const auto open = [&](WorldPosition const& there) { return here.IsInLineOfSight(there, 0.5f, UnitPhaseMask(bot)); };

    WorldPosition top = here;
    if (top.setAtWaterSurface(bot))
    {
        next = top;
        distance = here.distance(top);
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
    for (size_t i = 0; i < trail.size(); ++i)
        if (open(trail[i]))
        {
            next = trail[i];
            distance = here.distance(next);
            for (size_t j = i; j > 0; --j)
                distance += trail[j].distance(trail[j - 1]);
            return true;
        }

    return false;
}

bool Breath::FindShore(Player* bot, WorldPosition& shore)
{
    const WorldPosition here(bot);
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
    movedAt = surfacedAt = 0;
}
