
#include "playerbot/playerbot.h"
#include "../values/ItemUsageValue.h"
#include "playerbot/TravelMgr.h"
#include "TestRegistry.h"

using namespace ai;

void TestRegistry::RegisterBankTests()
{
    std::string bankUsage = std::to_string((uint8)ItemUsage::ITEM_USAGE_BANK);

    DestinationList BankDestinations = sTravelMgr.GetDestinations(PlayerTravelInfo(), (uint32)TravelDestinationPurpose::Bank, {2461}, false);
  if (!BankDestinations.empty() && !BankDestinations.front()->GetPoints().empty())
  {
    WorldPosition* bankPos = BankDestinations.front()->GetPoints().front();
    if (bankPos)
      TestRegistry::RegisterNamedLocation("Ironforge bank", GuidPosition(ObjectGuid(), WorldPosition(*bankPos)));
  }

    // Test 1: Item usage marking - items should be marked for bank deposit
    RegisterTest("bank_item_usage_marking", {"# Test items are marked for bank deposit (ITEM_USAGE_BANK)", 
       "require bot is level=22 class=warrior", 
       "give 3840", // Green Iron Pauldrons (req level 27 > 22 → BANK)
       "monitor value uint32 item count::3840 == 0 => fail \"Item not added to inventory\"",
       "monitor value uint32 item count::usage " + bankUsage + " > 0 => pass \"Item has correct usage\"",
       "monitor time > 20 => fail \"Timeout\"",
       "q 3840",
       "observe"});

    // Test 2: Deposit items to bank via banker interaction
    RegisterTest("bank_deposit_flow", {
        "# Test bot deposits bank-worthy items to banker", 
        "require bot is level=22 class=warrior race=human", 
        "nc -travel", 
        //"nc +debug", 
        //"nc +debug rpg",
        "give 3840", // Item to deposit
        "teleport Ironforge bank", // Teleport to Ironforge bank
        "set value GuidPosition rpg target => closest entry::2461", // Ironforge banker NPC ID
        "set value string next rpg action => rpg bank deposit",
        "monitor value uint32 bank item count::3840 > 0 => pass \"Item deposited to bank\"",
        "monitor time > 20 => fail \"Deposit timed out\"",
        "observe"
    });

    // Test 3: Mirror test - withdraw item from bank when no longer bank-worthy
    RegisterTest("bank_withdraw_flow", 
       {"# Test bot withdraws item from bank when equippable",
        "require bot is level=27 class=warrior race=human", // Now can equip 3840 (req level 22)
        "nc -travel", 
        "teleport Ironforge bank",
        "set value GuidPosition rpg target => closest entry::2461", // Ironforge banker NPC ID
        "set value string next rpg action => rpg bank withdraw",
        "give bank 3840",
        "monitor value uint32 item count::3840 > 0 => pass \"Item withdrawn to inventory\"",
        "monitor time > 20 => fail \"Withdrawal timed out\"",
        "observe"
    });

    // A finished quest whose items lie in the bank: nobody takes it like that, and the bot left them there (2026-12-28).
    RegisterTest("bank_gives_items_of_finished_quest", {
        "require bot is level=20 class=warrior race=human",
        "nc -travel",
        "accept quest 150", // Murloc Poachers
        "give bank 1468 8", // Murloc Fins
        "complete quest 150",
        "teleport Ironforge bank",
        "set value GuidPosition rpg target => closest entry::2461",
        "set value string next rpg action => rpg bank withdraw",
        "monitor value uint32 item count::1468 == 8 => pass \"The bot has the fins with it\"",
        "monitor time > 30 => fail \"The bot left the fins in the bank\"",
        "observe"
    });

    // What a bot fetched from the bank isn't taken back the same day. Feladya and Dillara did nothing else for hours (2026-12-25).
    for (const bool lately : { true, false })
        RegisterTest(lately ? "bank_keeps_what_it_fetched" : "bank_takes_back_after_a_day", {
            "require bot is level=22 class=warrior",
            "nc -travel,-rpg",
            std::string("set value seconds ago manual time::from bank 3840 => ") + (lately ? "3600" : "90000"),
            "give 3840", // Green Iron Shoulders, for level 27
            "monitor value uint32 item count::3840 == 0 => fail \"Item not added to inventory\"",
            "monitor value uint32 item count::usage " + bankUsage + " > 0 => " + (lately ? "fail" : "pass") + " \"The bot wants it in the bank\"",
            std::string("monitor time > 15 => ") + (lately ? "pass" : "fail") + " \"The bot leaves it in its bags\"",
            "observe"
        });

    // Leather it may work one day: two stacks of it are kept, and more is for sale. Skinners carried hundreds (2026-12-28).
    for (const bool much : { true, false })
        RegisterTest(much ? "bank_sells_much_leather" : "bank_keeps_some_leather", {
            "require bot is level=30 class=warrior",
            "nc -bg,-travel,-rpg,-grind,-wander",
            "learn 2108", "set skill 165 1", // Leatherworking
            "wait 2",
            std::string("give 4234 ") + (much ? "100" : "30"), // Heavy Leather
            "wait 5",
            "monitor value uint32 item count::usage " + bankUsage + " > 0 => " + (much ? "fail" : "pass") + " \"The bot wants it in the bank\"",
            std::string("monitor time > 25 => ") + (much ? "pass" : "fail") + " \"The leather is for sale\"",
            "observe"
        });

    // Feladya, a hunter with 50 pieces of food for her pet, took the meat among them to the bank as too much, and from there to the
    // bags as too little, for two and a half days (2026-12-25). It is for the auction house or a vendor.
    RegisterTest("bank_not_for_pet_food", {
        "require bot is level=12 class=hunter race=troll",
        "release pet keep spells",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "gm on",
        "teleport 1;172;-4700;19;0",
        "spawn mob 3099 dist=25 level=10", // A boar, which eats anything, to tame
        "gm off",
        "wait 45",
        "learn 2550", // Cooking, which makes meat something to craft with later
        "monitor value uint32 item count::usage " + bankUsage + " > 0 => fail \"The bot would take its pet's food to the bank\"",
        "monitor time > 75 => pass \"The pet's food stays out of the bank\"",
        "give 3173 60",
        "observe"
    });

    // Having talked to an innkeeper once, a bot goes on. Natharo talked to this one for minutes (2026-12-22).
    // The bot starts within reach of her and has nothing else to do; leaving is what shows that the talk ended.
    RegisterTest("rpg_one_talk_with_innkeeper", {
        "require bot is level=8 class=mage race=undead",
        "nc -travel,-bg,-grind",
        "teleport 0;2271.35;240.3;34.4;2",
        "wait 2",
        "set value GuidPosition rpg target => closest entry::5688",
        "set value string next rpg action => rpg gossip talk",
        "monitor distance to 0;2271.35;240.3;34.4;2 > 10 => pass \"The bot moved on after <time elapsed>\"",
        "monitor time > 45 => fail \"The bot was still with the innkeeper\"",
        "observe"
    });
}
