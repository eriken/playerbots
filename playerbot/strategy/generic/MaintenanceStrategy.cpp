
#include "playerbot/playerbot.h"
#include "MaintenanceStrategy.h"

using namespace ai;

void MaintenanceStrategy::InitNonCombatTriggers(std::list<TriggerNode*> &triggers)
{
    triggers.push_back(new TriggerNode(
        "random",
        NextAction::array(0, new NextAction("clean quest log", 6.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "random",
        NextAction::array(0, new NextAction("use random recipe", 1.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "better gear in bags",
        NextAction::array(0, new NextAction("equip upgrades", 7.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "can make bandage",
        NextAction::array(0, new NextAction("make bandage", 7.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "can practise trade",
        NextAction::array(0, new NextAction("practise trade", 6.995f), NULL)));

    triggers.push_back(new TriggerNode(
        "can smelt",
        NextAction::array(0, new NextAction("smelt", 7.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "can brew poison",
        NextAction::array(0, new NextAction("brew poison", 7.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "can make enchanting rod",
        NextAction::array(0, new NextAction("make enchanting rod", 7.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "random",
        NextAction::array(0, new NextAction("open random item", 0.9f), NULL)));

    triggers.push_back(new TriggerNode(
        "random",
        NextAction::array(0, new NextAction("disenchant random item", 1.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "random",
        NextAction::array(0, new NextAction("enchant random item", 1.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "random",
        NextAction::array(0, new NextAction("smart destroy item", 1.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "random",
        NextAction::array(0, new NextAction("destroy quest leftovers", 1.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "move stuck",
        NextAction::array(0, new NextAction("unstuck", 0.7f), NULL)));

    triggers.push_back(new TriggerNode(
        "move long stuck",
        NextAction::array(0, new NextAction("unstuck", 0.9f), NULL)));

    triggers.push_back(new TriggerNode(
        "movement loop stuck",
        NextAction::array(0, new NextAction("release stuck movement", 101.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "random",
        NextAction::array(0, new NextAction("use random quest item", 0.9f), NULL)));

    triggers.push_back(new TriggerNode(
        "random",
        NextAction::array(0, new NextAction("auto share quest", 0.9f), NULL)));

    triggers.push_back(new TriggerNode(
        "random",
        NextAction::array(0, new NextAction("auto complete quest", 1.0f), NULL)));
}
