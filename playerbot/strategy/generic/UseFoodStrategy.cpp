
#include "playerbot/playerbot.h"
#include "UseFoodStrategy.h"
#include "playerbot/strategy/Strategy.h"

using namespace ai;

void UseFoodStrategy::InitNonCombatTriggers(std::list<TriggerNode*> &triggers)
{
    // A bot low on health or mana recovers before it loots (6 to 8 in LootNonCombatStrategy): the corpse can be among others that
    // attack (the user's wish, 2026-12-26).
    triggers.push_back(new TriggerNode(
        "critical health",
        NextAction::array(0, new NextAction("food", 8.5f), NULL)));

    triggers.push_back(new TriggerNode(
        "low health",
        NextAction::array(0, new NextAction("food", 8.5f), NULL)));

    triggers.push_back(new TriggerNode(
        "medium mana",
        NextAction::array(0, new NextAction("drink", 8.5f), NULL)));

    triggers.push_back(new TriggerNode(
        "low mana",
        NextAction::array(0, new NextAction("drink", ACTION_MOVE), NULL)));

    triggers.push_back(new TriggerNode(
        "high mana",
        NextAction::array(0, new NextAction("drink", 3.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "party recovering mana",
        NextAction::array(0, new NextAction("drink", 3.0f), NULL)));
}
