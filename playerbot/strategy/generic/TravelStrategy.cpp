
#include "playerbot/playerbot.h"
#include "TravelStrategy.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/HelpParty.h"

using namespace ai;

float TravelActionMultiplier::GetValue(Action* action)
{
    if (action == NULL) return 1.0f;

    bool hasTarget = AI_VALUE(bool, "travel target active");
    std::string name = action->getName();

    // Nor does it stop for anybody on the way: no emotes, no strolls to townsfolk or players (the user's wish, 2026-12-26).
    if (name.find("rpg") != std::string::npos || name == "greet" || name == "emote")
        if (HelpParty::Of(ai->GetBot()->GetObjectGuid()))
            return 0.0f;

    // A party that helps with an elite has one goal: the leader's quest, once they have met.
    if (name.find("request") == 0 || name.find("choose") == 0 || name.find("reset travel") == 0 || name.find("refresh travel") == 0)
        if (auto party = HelpParty::Of(ai->GetBot()->GetObjectGuid()))
            if (!party->gathered || party->leader != ai->GetBot()->GetObjectGuid() || (name.find("request") == 0 && name != "request quest travel target") ||
                name == "choose group travel target")
                return 0.0f;

    if (hasTarget && name.find("request") == 0)
    {
        if (name.find("guild meeting") != std::string::npos)
            return 1.0f;
        if (name.find("reagent vendor") != std::string::npos)
            return 1.0f;
        if (name.find("guild order") != std::string::npos)
            return 1.0f;

        return 0.0f;
    }

    return 1.0f;
}

void TravelStrategy::InitNonCombatMultipliers(std::list<Multiplier*>& multipliers)
{
    multipliers.push_back(new TravelActionMultiplier(ai));
}

NextAction** TravelStrategy::GetDefaultNonCombatActions()
{
    return NextAction::array(0, new NextAction("travel", 1.0f), NULL);
}

void TravelStrategy::InitNonCombatTriggers(std::list<TriggerNode*>& triggers)
{
    //The way these actions work:
    //One of these request target actions will trigger and start fetching destinations. 
    //While fetching no other travel action will be usefull except choose travel target.
    //Choose travel target will wait for the fetching to complete and then set a new target.
    //If no target was found the request action is marked as no targets found and can no longer trigger until reset.
    //The next request action will then trigger until a good target is found.
    //If no targets are found reset will clear all actions and start from the top.

    //All the standard choose travel target actions using either a specific val trigger or a generic purpose trigger.
    const std::vector<std::tuple<std::string, TravelDestinationPurpose, float>> PurposeActions =
    {        
        {"",TravelDestinationPurpose::AH, 6.95f},                                                //See isAllowed  90%
        // Potions bought at the auction house, before the bot leaves town without them (2026-12-22).
        {"val::potions in mail", TravelDestinationPurpose::Mail, 6.96f},                                       //100%
        {"",TravelDestinationPurpose::Vendor, 6.94f},                                                          // 90%
        {"",TravelDestinationPurpose::Repair, 6.93f},                                                          // 90%
        {"val::and::{should get money,can get mail,should get mail}", TravelDestinationPurpose::Mail, 6.79f},  //100%
        {"val::or::{should bank deposit,should bank withdraw}", TravelDestinationPurpose::Bank, 6.78f},    //100%
        // Grinding for money after questing (6.77 until 2026-12-21, right after the quest travel for money at 6.78).
        {"val::should get money", TravelDestinationPurpose::Grind, 6.52f},                                     // 90%
        {"",TravelDestinationPurpose::Mail, 6.6f},                                                             // 30%
        {"",TravelDestinationPurpose::GatherMining, 6.5f},                                                     // 90%/40% in group
        {"",TravelDestinationPurpose::GatherSkinning, 6.5f},                                                   // 90%/40% in group
        {"",TravelDestinationPurpose::GatherHerbalism, 6.5f},                                                  // 90%/40% in group
        {"",TravelDestinationPurpose::GatherFishing, 6.5f},                                                    // 90%/40% in group
        {"",TravelDestinationPurpose::Boss, 6.4f},                                                             // 50%
        {"",TravelDestinationPurpose::Explore, 6.29f},                                                         // 10%
        {"",TravelDestinationPurpose::GenericRpg, 6.28f},                                                      // 50%
        {"",TravelDestinationPurpose::Grind, 6.27f},                                                           // 100%
    };

    for (auto& [condition, purpose, relevance] : PurposeActions)
    {
        std::string trigger = condition.empty() ? "val::need travel purpose::" + std::to_string((uint32)purpose) : condition;
        triggers.push_back(new TriggerNode(
            trigger,
            NextAction::array(0, new NextAction("request travel target::" + std::to_string((uint32)purpose), relevance), NULL)));
    }

    //Specific named exceptions
    const std::vector<std::tuple<std::string, std::string, float>> StringActions =
    {
        {"val::should travel named::trainer class","request named travel target::trainer class", 6.89f},      // See isAllowed   25%
        // A rogue or warrior without the skill for any bow, gun or crossbow, when a weapon master is near (2026-12-22).
        {"val::should travel named::trainer ranged","request named travel target::trainer ranged", 6.885f},  //100%
        // And with the skill but no weapon, to a vendor nearby who sells one.
        {"val::should travel named::ranged vendor","request named travel target::ranged vendor", 6.884f},    //100%
        //{"val::should travel named::trainer pet","request named travel target::trainer pet", 6.88f},        // 25%
        // A tailor's or a miner's hour for its trade (2027-01-01), see TradeWork.
        {"val::should travel named::trade errand","request named travel target::trade errand", 6.883f},    //100%
        // Class quests (a druid's Bear Form, a hunter's pet) before errands such as fishing, gathering or grinding.
        {"val::and::{has strategy::rpg quest,has class quest work}","request quest travel target", 6.88f},    //100%
        // Then a pet for a hunter that has learned Tame Beast and found none nearby (2026-12-21).
        {"val::should travel named::tame beast","request named travel target::tame beast", 6.879f},          //100%
        // A flight master nearby whose flight point the bot does not have yet (2026-12-23). After class quests: a shaman left
        // its trial for Ratchet's.
        {"val::should travel named::flight master","request named travel target::flight master", 6.878f},    //100%
        {"val::should travel named::trainer mount","request named travel target::trainer mount", 6.87f},      // 25%
        {"val::should travel named::mount","request named travel target::mount", 6.86f},                      // 25%
        {"val::should travel named::city","request named travel target::city", 6.85f},                        // 10%
        {"val::and::{has strategy::rpg quest,has focus travel target}","request quest travel target", 6.84f}, //100%
        {"val::should travel named::pvp","request named travel target::pvp", 6.83f},                          // 25%
        {"val::should travel named::guild meeting","request named travel target::guild meeting", 6.96f},      //100%
        {"val::should travel named::reagent vendor","request named travel target::reagent vendor", 6.955f},   //100%
        // A hungry hunter pet loses loyalty and in the end runs away: food for it before quests (2026-12-21).
        {"val::should travel named::pet food vendor","request named travel target::pet food vendor", 6.954f}, //100%
        // Short of arrows or bullets, which are no longer free (2026-12-22).
        {"val::should travel named::ammo vendor","request named travel target::ammo vendor", 6.953f},         //100%
        {"val::should travel named::guild order","request named travel target::guild order", 6.95f},          //100%
        {"val::and::{has strategy::rpg quest,should get money}", "request quest travel target", 6.78f},       // 90%
        {"val::not::travel target active","refresh travel target", 6.7f},                                     // 90%
        {"val::not::travel target active","choose group travel target", 6.65f},                               // 50%
        {"val::should travel named::trainer trade","request named travel target::trainer trade", 6.51f},      // 25%
        // Questing before fishing, gathering, boss visits and trade trainers (6.3 until 2026-12-21, below them all).
        {"val::has strategy::rpg quest", "request quest travel target", 6.55f}                                // 95%
    };

    for (auto& [trigger, action, relevance] : StringActions)
    {
        triggers.push_back(new TriggerNode(
            trigger,
            NextAction::array(0, new NextAction(action, relevance), NULL)));
    }

    triggers.push_back(new TriggerNode(
        "val::not::travel target active",
        NextAction::array(0, new NextAction("choose travel target", 6.98f), NULL)));

    triggers.push_back(new TriggerNode(
        "val::not::travel target active",
        NextAction::array(0, new NextAction("reset travel target", 6.0f), NULL)));

    // Right before class quests, whose chest waits for the skill.
    triggers.push_back(new TriggerNode(
        "val::needs lock practice",
        NextAction::array(0, new NextAction("practise locks", 6.882f), NULL)));

    // Before all else on the last yards to one.
    triggers.push_back(new TriggerNode(
        "pocket to pick",
        NextAction::array(0, new NextAction("pick pocket", 9.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "quest taker to win over",
        NextAction::array(0, new NextAction("win over quest taker", 9.0f), NULL)));

    triggers.push_back(new TriggerNode(
        "val::leave for potions",
        NextAction::array(0, new NextAction("reset travel target", 6.995f), NULL)));

    triggers.push_back(new TriggerNode(
        "has nearby quest taker",
        NextAction::array(0, new NextAction("reset travel target", 6.99f), NULL)));

    triggers.push_back(new TriggerNode(
        "val::travel target ready",
        NextAction::array(0, new NextAction("check mount state", 1), new NextAction("move to travel target", 1), NULL)));

    triggers.push_back(new TriggerNode(
        "val::travel target traveling",
        NextAction::array(0, new NextAction("check mount state", 1), new NextAction("move to travel target", 1), NULL)));

    triggers.push_back(new TriggerNode(
        "often",
        NextAction::array(0, new NextAction("travel", 1), NULL)));
}

void TravelOnceStrategy::InitNonCombatTriggers(std::list<TriggerNode*>& triggers)
{   
    triggers.push_back(new TriggerNode(
        "val::travel target traveling",
        NextAction::array(0, new NextAction("check mount state", 1), new NextAction("move to travel target", 1), NULL)));
}