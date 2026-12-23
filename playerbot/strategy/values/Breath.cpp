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

void Breath::Begin(Phase what)
{
    phase = what;
    since = WorldTimer::getMSTime();
    movedAt = surfacedAt = 0;
}
