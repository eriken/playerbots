#include "playerbot/playerbot.h"
#include "TestRegistry.h"

using namespace ai;

void TestRegistry::RegisterMoveTests()
{
    static const std::string gmInvisible = "gm visible off";
    static const std::string gmVisible = "gm visible on";
    static const std::string needAlive = "monitor bot dead => abort \"Bot died test interupted\"";
    static const std::string timeout2Min = "monitor time > 120 => fail \"Timeout: bot did not reach destination (traveled <distance traveled> / wanted <distance wanted>)\"";
    static const std::string timeout10Min = "monitor time > 600 => fail \"Timeout: bot did not reach destination (traveled <distance traveled> / wanted <distance wanted>)\"";
    static const std::string timeout20Min = "monitor time > 1200 => fail \"Timeout: bot did not reach destination (traveled <distance traveled> / wanted <distance wanted>)\"";
    // For journeys that take more than ten minutes on foot. Without this the test gets a level 1 bot of either faction.
    static const std::string longWay = "require bot is level=60 faction=alliance";
    // In front of the portal in Stranglethorn. The place called "zg" is inside the raid.
    static const std::string zgEntrance = "0;-11916.7;-1215.7;92.3;0";

    // Transport ride: Menethil Harbor -> Theramore boat. Bot waits at the pier, boards,
    // rides, disembarks and walks to Theramore. Hand-written because the generated
    // transport suite needs dock nodes the travel mesh did not create for this pier.
    RegisterTest("movement_transport_boat_menethil_theramore", {
        gmInvisible,
        needAlive,
        "monitor can not reach nodes => fail \"Bot cannot reach travel network at <current position>\"",
        timeout20Min,
        "monitor distance to theramore < 100 => pass \"Bot arrived at Theramore after <time elapsed>\"",
        "require bot is faction=alliance",
        "teleport menethilharbor",
        "set destination theramore",
        "observe",
        gmVisible
    });

    RegisterTest("movement_transport_boat_menethil_theramore_m1", {
        gmInvisible,
        needAlive,
        "monitor can not reach nodes => fail \"Bot cannot reach travel network at <current position>\"",
        timeout20Min,
        "monitor arrived theramore < 100 rode >= 90 => pass \"Bot rode the boat to Theramore after <time elapsed>\"",
        "monitor arrived theramore < 100 rode < 90 => fail \"Arrived at Theramore without riding the boat\"",
        "monitor left transport away from dock => fail \"Left the boat away from a stop after <time elapsed>\"",
        "set transport mode 1",
        "require bot is faction=alliance",
        "teleport menethilharbor",
        "set destination theramore",
        "observe",
        gmVisible,
        "cleanup set transport mode default"
    });

    // As the world bots do it: by the server's own setting, with all their other wishes. Until 2026-12-29 that was a teleport
    // from dock to dock, and nobody ever saw a bot on a zeppelin.
    auto registerRide = [&](const std::string& name, const std::string& faction, const std::string& from, const std::string& to,
        const std::string& who = "", const std::string& spell = "wait 1")
    {
        RegisterTest(name, {
            gmInvisible,
            needAlive,
            timeout20Min,
            "monitor arrived " + to + " < 100 rode >= 45 => pass \"Bot rode after <time elapsed>\"",
            "monitor arrived " + to + " < 100 rode < 45 => fail \"Arrived without the ride after <time elapsed>\"",
            "monitor left transport away from dock => fail \"Left it away from a stop after <time elapsed>\"",
            "monitor at the rail => fail \"The bot stood at the rail after <time elapsed>, at <current position>\"",
            "monitor boarded again => fail \"The bot got off again before the ride, and back on, after <time elapsed>\"",
            "require bot is " + (who.empty() ? "faction=" + faction : who),
            spell,
            "teleport " + from,
            "set destination " + to,
            "observe",
            gmVisible
        });
    };
    registerRide("rides_zeppelin_to_undercity", "horde", "durotarzeppelin_dock", "tirisfalgladeszeppelin_dock_2");
    registerRide("rides_zeppelin_to_stranglethorn", "horde", "durotarzeppelin_dock", "grom_golbasecamp_dock");
    // Hunegg turned into a wolf on the deck and walked off, twice (2026-12-30)
    registerRide("rides_zeppelin_as_shaman", "horde", "durotarzeppelin_dock", "tirisfalgladeszeppelin_dock_2", "level=34 class=shaman race=orc", "learn 2645");
    registerRide("rides_ship_to_theramore", "alliance", "menethilharbor", "theramore");
    registerRide("rides_ship_to_auberdine", "alliance", "menethilharbor_dock_2", "serenity_s_shore_176310_dock");

    RegisterTest("movement_walk_short_inside_ironforge", {gmInvisible, needAlive, timeout2Min, "monitor distance to ironforge < 50 => pass \"Bot reached Ironforge gate\"", "teleport ironforge_outside", "set destination ironforge", "observe", gmVisible});
    RegisterTest("movement_walk_long_coldridge_ironforge", {gmInvisible, needAlive, timeout10Min, "monitor distance to ironforge < 100 => pass \"Bot arrived at Ironforge\"", "teleport coldridge", "set destination ironforge", "observe", gmVisible});
    RegisterTest("movement_fly_short_ironforge_to_stormwind", {gmInvisible, needAlive, timeout10Min, "monitor distance to stormwind < 100 => pass \"Bot arrived at Stormwind\"", "money 200000", "teleport ironforge", "set destination stormwind", "observe", gmVisible});
    RegisterTest("movement_walk_long_darkshire_to_stormwind", {gmInvisible, needAlive, timeout10Min, "monitor distance to stormwind < 100 => pass \"Bot arrived at Stormwind\"", "teleport darkshire", "set destination stormwind", "observe", gmVisible});
    RegisterTest("movement_walk_long_westfall_to_stormwind", {gmInvisible, needAlive, timeout10Min, "monitor distance to stormwind < 100 => pass \"Bot arrived at Stormwind\"", "teleport westfall", "set destination stormwind", "observe", gmVisible});
    RegisterTest("movement_walk_long_wetlands_to_ironforge", {gmInvisible, needAlive, timeout20Min, "monitor distance to ironforge < 100 => pass \"Bot arrived at Ironforge\"", longWay, "teleport wetlands", "set destination ironforge", "observe", gmVisible});
    RegisterTest("movement_walk_to_zg_entrance", {gmInvisible, needAlive, timeout20Min, "monitor distance to " + zgEntrance + " < 50 => pass \"Bot reached ZG entrance\"", longWay, "teleport elwynn", "set destination " + zgEntrance, "observe", gmVisible});
    RegisterTest("movement_fly_stormwind_to_orgrimmar", {gmInvisible, needAlive, timeout20Min, "monitor distance to orgrimmar < 100 => pass \"Bot arrived at Orgrimmar\"", longWay, "money 200000", "teleport stormwind", "set destination orgrimmar", "observe", gmVisible});
    RegisterTest("movement_fly_ironforge_to_orgrimmar", {gmInvisible, needAlive, timeout20Min, "monitor distance to orgrimmar < 100 => pass \"Bot arrived at Orgrimmar\"", longWay, "money 200000", "teleport ironforge", "set destination orgrimmar", "observe", gmVisible});
    RegisterTest("movement_walk_long_redridge_to_stormwind", {gmInvisible, needAlive, timeout10Min, "monitor distance to stormwind < 100 => pass \"Bot arrived at Stormwind\"", "teleport redridge", "set destination stormwind", "observe", gmVisible});
    RegisterTest("movement_walk_long_duskwood_to_stormwind", {gmInvisible, needAlive, timeout10Min, "monitor distance to stormwind < 100 => pass \"Bot arrived at Stormwind\"", "teleport duskwood", "set destination stormwind", "observe", gmVisible});

    // From Moonglade the route to Azshara leads through Everlook. A player flies on there, bots got off (2026-12-23).
    RegisterTest("movement_flies_through_everlook", {
        gmInvisible,
        needAlive,
        "monitor landed near 1;6815;-4610;710;0 300 => fail \"The bot got off at Everlook\"",
        "monitor landed near 1;3664;-4390;114;0 60 => pass \"The bot flew on to Azshara, there after <time elapsed>\"",
        "monitor time > 400 => fail \"The bot did not get to Azshara, it is at <current position>\"",
        "require bot is level=60 race=tauren class=warrior",
        "money 200000",
        "nc -bg,-rpg,-grind,-wander",
        "teleport 1;7466;-2122;493;0",
        "wait 3",
        "set destination 1;3664;-4390;114;0",
        "observe",
        gmVisible});

    // Where the druids' teleport lands: the way out on foot is by the Timbermaw and Felwood.
    for (auto const& [name, race, town, goal] : std::vector<std::tuple<std::string, std::string, std::string, std::string>>{
        { "movement_druid_flies_from_moonglade_horde", "tauren", "1;-1197;30;177;0", "1;-437;-2596;95.9;0" },
        { "movement_druid_flies_from_moonglade_alliance", "night_elf", "1;8643;841;23.3;0", "1;6440;364;13.9;0" } })
        RegisterTest(name, {
            gmInvisible,
            needAlive,
            "monitor straight distance to " + town + " < 60 => pass \"The druid took the druids' flight, there after <time elapsed>\"",
            "monitor straight distance to 1;7300;-2160;549;0 < 80 => fail \"The druid walked into the Timbermaw's tunnel\"",
            "monitor time > 500 => fail \"The druid did not get home, it is at <current position>\"",
            "require bot is level=18 class=druid race=" + race,
            "nc -bg,-rpg,-grind,-wander,-loot,-gather",
            "teleport 1;7992;-2680;512;0",
            "forget flights",
            "take hearthstone",
            "wait 3",
            "set destination " + goal,
            "observe",
            gmVisible });

    // Flight points are for those who have been there (2026-12-23): 250 yards from the Crossroads the bot has yet to meet Devrak.
    RegisterTest("flight_point_is_discovered", {
        needAlive,
        "monitor knows flight 25 => pass \"The bot learned the flight point after <time elapsed>\"",
        "monitor time > 240 => fail \"The bot did not go to the flight master, it is at <current position>\"",
        "require bot is level=12 class=druid race=tauren",
        "nc -bg,-grind,-wander,-loot,-gather",
        "give 4541 20", "give 1179 20", "give 4542 20", "give 1205 20", // No shopping trip for a meal
        "teleport 1;-381.6;-2349.3;95;0",
        "forget flights",
        "observe"
    });

    // And without the one there, a bot at Orgrimmar's flight master walks to the Crossroads.
    RegisterTest("flight_not_to_unknown_point", {
        needAlive,
        "monitor straight distance to 1;-437;-2596;95.9;0 < 300 => fail \"The bot flew to a place it does not know\"", // The checks wait while it flies
        "monitor straight distance to 1;1676;-4313;61.7;0 > 150 => pass \"The bot went on foot, after <time elapsed>\"",
        "monitor time > 120 => fail \"The bot did not set out, it is at <current position>\"",
        "require bot is level=12 class=warrior race=orc",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "teleport 1;1676;-4313;61.7;0",
        "forget flights",
        "wait 3",
        "set destination 1;-437;-2596;95.9;0",
        "observe"
    });

    // The flight master at Kargath takes the bot to Grom'gol, which it knows, though it has never been to Kargath.
    RegisterTest("flight_from_kargath_on_the_way", {
        gmInvisible,
        needAlive,
        "monitor straight distance to 0;-12414;146;3.3;0 < 60 => pass \"The bot flew to Grom'gol, there after <time elapsed>\"",
        "monitor straight distance to 0;-6800;-1750;250;0 < 300 => fail \"The bot walks into the Searing Gorge\"",
        "monitor time > 500 => fail \"The bot did not take a flight, it is at <current position>\"",
        "require bot is level=38 class=warrior race=orc",
        "money 900000",
        "nc -bg,-rpg,-grind,-wander,-loot,-gather",
        "teleport 0;-6634;-2416;243;0",
        "forget flights 17 20",
        "take hearthstone",
        "wait 3",
        "set destination 0;-11578.9;-920.5;68.9;0",
        "observe",
        gmVisible    });

    // The way there from Loch Modan is through the Badlands. The Stonewrought Pass is shorter, but its gates are locked: a level 38
    // went through, and died in the Searing Gorge three times (2026-12-30).
    RegisterTest("movement_not_through_locked_pass", {
        gmInvisible,
        needAlive,
        "monitor straight distance to 0;-6203;-3393;240;0 < 60 => pass \"The bot came to the Badlands after <time elapsed>\"",
        "monitor straight distance to 0;-6035;-2489;311;0 < 60 => fail \"The bot went for the locked gate\"",
        "monitor time > 400 => fail \"The bot did not get to the Badlands, it is at <current position>\"",
        "require bot is level=38 class=warrior race=orc",
        "money 900000",
        "nc -bg,-rpg,-grind,-wander,-loot,-gather",
        "teleport 0;-5200.9;-2856.7;336.4;0",
        "forget flights 17 20",
        "take hearthstone",
        "wait 3",
        "set destination 0;-11578.9;-920.5;68.9;0",
        "observe",
        gmVisible    });

    // With the key it may take the short way.
    RegisterTest("movement_through_locked_pass_with_key", {
        gmInvisible,
        needAlive,
        "monitor straight distance to 0;-6355;-2080;244;0 < 40 => pass \"The bot came through the pass after <time elapsed>\"",
        "monitor straight distance to 0;-6203;-3393;240;0 < 60 => fail \"The bot went round through the Badlands\"",
        "monitor time > 400 => fail \"The bot did not get through the pass, it is at <current position>\"",
        "require bot is level=38 class=warrior race=orc",
        "money 900000",
        "nc -bg,-rpg,-grind,-wander,-loot,-gather",
        "give 5396",
        "teleport 0;-5200.9;-2856.7;336.4;0",
        "forget flights 17 20",
        "take hearthstone",
        "wait 3",
        "set destination 0;-6577.7;-1881.2;245.1;0",
        "observe",
        gmVisible    });

    // The cauldron in Alterac trades 24 charms for what Cyclonian asks for. The hunt needs no visit there first, and a restart, after
    // which that quest is gone from the log, changes nothing (2026-12-30).
    for (auto const& [name, item, place, charms] : std::vector<std::tuple<std::string, std::string, std::string, std::string>>{
        { "quest_warrior_hunts_charms", "", "0;-790;-1800;47;0", "0" }, { "quest_warrior_trades_charms", "6851", "0;215;-1420;50;0", "8" } })
    {
        std::vector<std::string> lines = {
            needAlive,
            item.empty() ? "monitor quest active 1714 => pass \"The warrior looks for charms after <time elapsed>\""
                         : "monitor has item " + item + " => pass \"The warrior has the essence after <time elapsed>\"",
            "monitor time > 300 => fail \"The warrior did not get on with it, it is at <current position>\"",
            "require bot is level=40 class=warrior race=orc",
            "nc -bg,-travel", // No errand to town first
            "reward quest 1791", "accept quest 1712",
            "give 3357 8", "give 3901 30" };
        if (charms != "0")
            lines.insert(lines.end(), { "give 4479 " + charms, "give 4480 " + charms, "give 4481 " + charms });
        lines.insert(lines.end(), { "give 4599 20", "give 1645 20", "teleport " + place, "wait 3", "do action request quest travel target", "nc +travel", "observe" });
        RegisterTest(name, lines);
    }

    // From afar it sets out for the cauldron, and then hands in Cyclonian to Bath'rah beside it.
    RegisterTest("quest_warrior_travels_to_cauldron", {
        needAlive,
        "monitor quest rewarded 1712 => pass \"The warrior handed in Cyclonian after <time elapsed>\"",
        "monitor time > 600 => fail \"The warrior did not hand in Cyclonian, it is at <current position>\"",
        "require bot is level=40 class=warrior race=orc",
        "nc -bg,-travel",
        "reward quest 1791", "accept quest 1712",
        "give 3357 8", "give 3901 30", "give 4479 8", "give 4480 8", "give 4481 8",
        "give 4599 20", "give 1645 20",
        "teleport 0;-30;-920;55;0",
        "wait 3",
        "do action request quest travel target",
        "nc +travel",
        "observe"
    });

    // It keeps them, too, though they are common goods and that quest is not in its log.
    RegisterTest("quest_warrior_keeps_charms", {
        needAlive,
        "monitor has item 4479 < 5 => fail \"The warrior sold its charms\"",
        "monitor has item 4558 < 1 => pass \"The warrior sold the barrel and kept its charms after <time elapsed>\"",
        "monitor time > 180 => fail \"The warrior sold nothing\"",
        "require bot is level=38 class=warrior race=orc",
        "nc -bg,-travel,-grind,-loot,-gather",
        "teleport 1;308;-4672;17;0",
        "reward quest 1791", "accept quest 1712",
        "give 4479 5", "give 4558",
        "wait 3",
        "set rpg target npc 3881",
        "observe"
    });

    // The last trial of a shaman's Call of Fire. The manifestation is invisible to who has not drunk the Fire Sapta.
    RegisterTest("quest_shaman_call_of_fire_1526", {
        needAlive,
        "monitor quest rewarded 1526 => pass \"The shaman lit the brazier after <time elapsed>\"",
        "monitor time > 300 => fail \"The shaman did not finish Call of Fire, it is at <current position>\"",
        "require bot is level=16 class=shaman race=orc",
        "nc -bg",
        "accept quest 1526",
        "give 6636",
        "give 4541 20", "give 1179 20", "give 4542 20", "give 1205 20", // No shopping trip for a meal
        "teleport 1;-245;-4012;187.4;0",
        "observe"
    });

    // Quests with an item to fill somewhere, which comes with the quest. No world bot had done any of them (2027-01-01).
    for (auto const& [name, quest, who, place, water] : std::vector<std::array<std::string, 5>>{
        { "brown_waterskin", "1535", "level=24 class=shaman race=orc", "1;-3617;-1776;136.5", "1;-3573.2;-1864.4;82.5" }, // By Brine, who gives it
        { "red_waterskin", "1536", "level=24 class=shaman race=troll", "0;-19;-977;55.9", "0;-43.4;-923.2;55.9" },
        { "blue_waterskin", "1534", "level=30 class=shaman race=tauren", "1;2009.7;-368.2;99.8", "1;2079.4;-234.6;98.9" },
        { "dreadmist_sampler", "6127", "level=24 class=druid race=tauren", "1;281;-2318;213.5", "1;336.6;-2281.5;239.4" },
        { "cliffspring_sampler", "6122", "level=26 class=druid race=night_elf", "1;6845.4;-699.3;83.5", "1;6878.8;-655.5;84.5" },
        { "jenneas_flask", "1861", "level=20 class=mage race=human", "0;-9433.2;482.5;54", "0;-9360.5;543.8;48.4" },
        { "deinos_flask", "1944", "level=36 class=mage race=undead", "1;3042.5;-2797.4;197.5", "1;3078.2;-2699.4;208.8" } })
        RegisterTest("quest_fills_" + name, { needAlive,
            "monitor quest complete " + quest + " => pass \"It is filled, after <time elapsed>\"",
            "monitor time > 240 => fail \"It is still empty, the bot is at <current position>\"",
            "require bot is " + who, gmInvisible, "nc -bg,-rpg,-grind,-gather,-travel,-wander", "money 0", "accept quest " + quest,
            "give 4541 20", "give 1179 20", "give 4542 20", "give 1205 20", // No shopping trip for a meal
            "teleport " + place + ";0", "wait 3", "set destination " + water + ";0", "observe" });

    // The steps of Call of Water after the three waterskins: a spirit only seen after the sapta, and the one that comes at the brazier.
    RegisterTest("quest_shaman_call_of_water_63", { needAlive,
        "monitor has item 7813 > 0 => pass \"The shaman has the Shard of Water after <time elapsed>\"", // For who gives the totem
        "monitor time > 300 => fail \"The shaman has no Shard of Water, it is at <current position>\"",
        "require bot is level=25 class=shaman race=orc", "nc -bg", "accept quest 63", "give 6637",
        "give 4541 20", "give 1179 20", "give 4542 20", "give 1205 20", "teleport 0;424;1860;13;0", "observe" });

    // What lies in an object without being marked as a quest item, and the mages' creatures at the mana rifts (2027-01-01).
    for (auto const& [name, item, quest, who, place] : std::vector<std::array<std::string, 5>>{
        { "treatise_1938", "7266", "1938", "level=32 class=mage race=human", "0;-9262.5;-3288.5;150.2" },
        { "snapdragons_1882", "7227", "1882", "level=16 class=mage race=undead", "0;1985;-455;36.5" } })
        RegisterTest("quest_mage_finds_" + name, { needAlive, "monitor has item " + item + " > 0 => pass \"The mage has it after <time elapsed>\"",
            "monitor time > 180 => fail \"The mage has not got it, it is at <current position>\"", "require bot is " + who, gmInvisible, "nc -bg,-rpg,-wander",
            "accept quest " + quest, "give 4541 20", "give 1179 20", "give 4542 20", "give 1205 20", "teleport " + place + ";0", "observe" });
    for (auto const& [quest, who, place] : std::vector<std::array<std::string, 3>>{
        { "1920", "level=24 class=mage race=human", "0;-8993.8;866.6;29.6" }, { "1960", "level=24 class=mage race=undead", "0;1810;53;-47.4" } })
        RegisterTest("quest_mage_catches_rift_spawn_" + quest, { needAlive, "monitor quest complete " + quest + " => pass \"Three are caught after <time elapsed>\"",
            "monitor time > 900 => fail \"They are not caught, the mage is at <current position>\"", "require bot is " + who, "nc -bg",
            "accept quest " + quest, "give 4541 20", "give 1179 20", "give 4542 20", "give 1205 20", "teleport " + place + ";0", "observe" });

    // A gem channelled on a demon that is about to die, and bones to bend until eight hold.
    for (auto const& [quest, race, demon, place] : std::vector<std::array<std::string, 4>>{
        { "4962", "orc", "4681", "1;-600;-2550;92;0" }, { "4963", "human", "4676", "1;172;-4700;19;0" } })
        RegisterTest("quest_warlock_catches_spirit_" + quest, { needAlive, "monitor quest complete " + quest + " => pass \"The spirit is caught after <time elapsed>\"",
            "monitor time > 200 => fail \"No spirit is caught, the warlock is at <current position>\"", "require bot is level=42 class=warlock race=" + race, "nc -bg,-rpg,-wander,-grind,-travel",
            "accept quest " + quest, "give 4544 20", "give 1645 20", "give 6265 5", "teleport " + place, "wait 45", "spawn mob " + demon + " dist=28 level=38", "nc +grind", "observe" });
    RegisterTest("quest_warrior_bends_shinbones_1846", { needAlive, "monitor quest complete 1846 => pass \"Eight hold after <time elapsed>\"",
        "monitor time > 800 => fail \"Not enough of them hold, the warrior is at <current position>\"", "require bot is level=38 class=warrior race=orc", "nc -bg,-rpg,-wander,-travel",
        "accept quest 1846", "give 7134 5", "take hearthstone", "give 4544 20", "give 4544 20", "teleport 0;-3404.9;-2290;51.9;0", "observe" });

    // The Symbol of Life comes with the step before, and again from who gave that.
    RegisterTest("quest_paladin_raises_henze", { needAlive,
        "monitor quest complete 1786 => pass \"Henze lives, after <time elapsed>\"",
        "monitor time > 200 => fail \"Henze is still dead, the paladin is at <current position>\"",
        "require bot is level=20 class=paladin race=human", "nc -bg,-rpg,-grind,-gather", "money 0", "accept quest 1786", "give 6866",
        "give 4541 20", "give 1179 20", "teleport 0;-9090.9;-951.9;69.5;0", "observe" });
    RegisterTest("quest_paladin_fetches_symbol", { needAlive,
        "monitor has item 6866 > 0 => pass \"The paladin has a Symbol of Life again after <time elapsed>\"",
        "monitor time > 200 => fail \"The paladin has no Symbol of Life, it is at <current position>\"",
        "require bot is level=20 class=paladin race=human", "nc -bg,-grind,-gather,-travel", "money 0", "accept quest 1786",
        // A log as full as that of the six who waited for it
        "accept quest 62", "accept quest 60", "accept quest 47", "accept quest 40", "accept quest 85", "accept quest 106", "accept quest 176", "accept quest 46",
        "accept quest 109", "accept quest 12", "accept quest 9",
        "give 4541 20", "give 1179 20", "teleport 0;-8565;825;106.6;0", "wait 3", "set destination 0;-8545.8;845.8;106.6;0", "observe" });

    // Mana Spring takes the Water Totem, and the shaman fights on without it.
    for (bool has : { false, true })
        RegisterTest(has ? "fight_shaman_with_water_totem" : "fight_shaman_without_water_totem", { needAlive,
            has ? "monitor casts mana spring totem => pass \"Mana Spring after <time elapsed>\"" : "monitor casts mana spring totem => fail \"Mana Spring without a Water Totem, after <time elapsed>\"",
            has ? "monitor time > 150 => fail \"No Mana Spring\"" : "monitor mob 3099 is dead => pass \"It won without, after <time elapsed>\"",
            "monitor time > 180 => fail \"The creature still lives\"",
            "require bot is level=30 class=shaman race=orc", "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind,+elemental", "co +elemental",
            "learn 5675", has ? "wait 1" : // It has the totem for the spells of its level
                 "take item 5177", has ? "teleport 1;-1974;-14;-0.9;0" : "teleport 1;-1519;-350;-40.2;0", "wait 3",
            "set mana 50", "spawn mob 3099 dist=28 level=28 hp=3", "nc +grind", "observe" });

    // The same for a healer, which on its own has to fight as well: three restoration shamans stood before the spirit.
    RegisterTest("quest_shaman_healer_fights_alone", {
        needAlive,
        "monitor has item 6655 => pass \"The shaman has the ember after <time elapsed>\"",
        "monitor time > 300 => fail \"The shaman did not fight for the ember, it is at <current position>\"",
        "require bot is level=16 class=shaman race=tauren",
        "nc -bg,-travel,-wander,+restoration",
        "accept quest 1526",
        "give 6636",
        "give 4541 20", "give 1179 20", "give 4542 20", "give 1205 20", // No shopping trip for a meal
        "teleport 1;-245;-4012;187.4;0",
        "observe"
    });

    // Totems when the fight is on, not when the target is chosen: they were out of reach once the shaman stood before it, and
    // were bought twice (2026-12-24).
    for (auto const& [spec, place] : std::vector<std::pair<std::string, std::string>>{ { "restoration", "172;-4700;19" }, { "enhancement", "-600;-2550;92" } })
        RegisterTest("fight_shaman_totems_" + spec, {
            needAlive,
            "monitor totem out of combat => fail \"Totems before the fight, after <time elapsed>\"",
            "monitor totem in combat => pass \"Totems in the fight, after <time elapsed>\"",
            "monitor time > 150 => fail \"No totems\"",
            "require bot is level=20 class=shaman race=orc",
            "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind,+" + spec,
            "co +" + std::string(spec == "restoration" ? "elemental" : spec), // Healers on their own fight as elemental
            "teleport 1;" + place + ";0", // Each its own: they kill each other's boar
            "wait 3",
            "spawn mob 3099 dist=35 level=20",
            "wait 5",
            "nc +grind",
            "observe"
        });

    // Elemental and restoration shamans fight as an enhancement shaman does, up close: they stood before the mob between bolts,
    // and with their mana gone did nothing at all (2026-12-26). Lightning Bolt is for a mob that is far off.
    for (auto const& [spec, place] : std::vector<std::pair<std::string, std::string>>{ { "elemental", "172;-4700;19" }, { "restoration", "-600;-2550;92" }, { "enhancement", "-2254;-818;-4.2" } })
    {
        const std::string strategies = spec == "restoration" ? "co +restoration,+elemental" : "co +" + spec; // Healers on their own fight as elemental
        auto fight = [&, spec = spec, place = place](std::vector<std::string> steps, std::vector<std::string> const& after, std::string const& dist = "30")
        {
            steps.insert(steps.end(), { "require bot is level=20 class=shaman race=orc role=" + std::string(spec == "restoration" ? "healer" : "dps"),
                "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind,+" + spec, strategies, "teleport 1;" + place + ";0", "wait 3" });
            steps.insert(steps.end(), { "spawn mob 3099 dist=" + dist + " level=18 hp=5", "nc +grind" });
            steps.insert(steps.end(), after.begin(), after.end());
            steps.push_back("observe");
            return steps;
        };

        RegisterTest("fight_shaman_close_" + spec, fight({ needAlive,
            "monitor bolts close => fail \"A bolt at a mob in reach, after <time elapsed>\"",
            "monitor fights close > 8 => pass \"The shaman swings its weapon, after <time elapsed>\"",
            "monitor time > 120 => fail \"The shaman does not swing its weapon\"" }, {}));
        RegisterTest("fight_shaman_shocks_" + spec, fight({ needAlive,
            "monitor casts flame shock => pass \"Flame Shock, after <time elapsed>\"",
            "monitor casts frost shock => fail \"Frost Shock came first, after <time elapsed>\"",
            "monitor casts earth shock => fail \"Earth Shock came first, after <time elapsed>\"",
            "monitor time > 60 => fail \"No Flame Shock\"" }, {}));
        // No other shock while it burns: that took more than half of the mana (2026-12-31).
        RegisterTest("fight_shaman_spares_shocks_" + spec, fight({ needAlive,
            "monitor casts frost shock => fail \"A Frost Shock at a creature that neither runs nor casts, after <time elapsed>\"",
            "monitor casts earth shock => fail \"An Earth Shock at a creature that neither runs nor casts, after <time elapsed>\"",
            "monitor time > 50 => pass \"No other shock than Flame Shock\"" }, {}));
        RegisterTest("fight_shaman_no_mana_" + spec, fight({ needAlive,
            "monitor fights close > 8 => pass \"The shaman swings its weapon, after <time elapsed>\"",
            "monitor time > 120 => fail \"The shaman does not swing its weapon\"" }, { "wait 12", "set mana 0" }));
        if (spec != "enhancement")
            RegisterTest("fight_shaman_bolts_far_" + spec, fight({ needAlive,
            "monitor bolts far => pass \"A bolt at the mob from afar, after <time elapsed>\"",
            "monitor time > 120 => fail \"No bolt at the mob from afar\"" }, {}, "40"));
    }

    // Stormstrike makes Earth Shock worth its mana.
    RegisterTest("fight_shaman_shocks_after_stormstrike", { needAlive,
        "monitor casts earth shock => pass \"Earth Shock after Stormstrike, after <time elapsed>\"",
        "monitor time > 90 => fail \"No Earth Shock\"",
        "require bot is level=42 class=shaman race=orc role=dps", "learn 17364",
        "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind,+enhancement", "co +enhancement", "teleport 1;-2544;12;10.5;0", "wait 3",
        "spawn mob 3099 dist=20 level=40 hp=5", "nc +grind", "observe" });

    // Earth Shock stops a cast. Shamans never did so: the rule was for Wind Shear, which came much later (2026-12-31).
    for (auto const& [spec, place] : std::vector<std::pair<std::string, std::string>>{ { "elemental", "1;172;-4700;19" }, { "enhancement", "1;-600;-2550;92" },
        { "restoration", "1;-1974;-14;-0.9" } })
        RegisterTest("fight_shaman_interrupts_" + spec, { needAlive,
            "monitor interrupts > 1 => pass \"The shaman stopped two spells, after <time elapsed>\"",
            "monitor time > 90 => fail \"The shaman did not stop two spells\"",
            "require bot is level=20 class=shaman race=orc role=" + std::string(spec == "restoration" ? "healer" : "dps"),
            "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind,+" + spec,
            spec == "restoration" ? "co +restoration,+elemental,+cc" : "co +" + spec + ",+cc", "teleport " + place + ";0", "wait 3",
            "spawn mob 450 dist=20 level=18 hp=8", "nc +grind", "observe" }); // Defias Renegade Mage

    // A restoration druid on its own roots the creature first, which has no mana: only those that have were rooted until 2027-01-01.
    // And no Insect Swarm or Moonfire for one that is nearly dead.
    for (bool roots : { true, false })
        RegisterTest(roots ? "fight_druid_opens_with_roots" : "fight_druid_spares_dots", { needAlive,
            roots ? "monitor casts entangling roots => pass \"Roots first, after <time elapsed>\"" : "monitor wasted dot => fail \"A spell that takes twelve seconds on a creature nearly dead, after <time elapsed>\"",
            roots ? "monitor casts faerie fire => fail \"Faerie Fire came first, after <time elapsed>\"" : "monitor mob 3099 is dead => pass \"It died without one, after <time elapsed>\"",
            roots ? "monitor time > 60 => fail \"No roots\"" : "monitor time > 180 => fail \"The creature still lives\"",
            "require bot is level=30 class=druid race=tauren role=healer",
            "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind,+restoration", "co +restoration,+balance,+cc",
            roots ? "teleport 1;-2879;283;91.4;0" : // No other creature by: that one is pulled away from it with Faerie Fire
                 "teleport 1;-2544;12;10.5;0", "wait 3",
            "spawn mob 3099 dist=28 level=29 hp=" + std::string(roots ? "1" : "2"), "nc +grind", "observe" });

    // A bot sets out for one creature and another comes upon it: that one first, and the cast at the other broken off.
    for (auto const& [name, who, strategy, when, place] : std::vector<std::tuple<std::string, std::string, std::string, std::string, std::string>>{
        { "elemental", "class=shaman race=orc", "+elemental", "casting", "1;172;-4700;19" },
        { "mage", "class=mage race=troll", "+frost", "casting", "1;-600;-2550;92" },
        { "warrior", "class=warrior race=orc", "+arms", "closing in", "1;-2179;84;40.5" },
        { "tank", "class=warrior race=dwarf role=tank", "+protection", "closing in", "0;-9240;-2150;64" } })
        RegisterTest("fight_ambushed_" + name, { needAlive,
            "monitor second pulled => fail \"It pulled the first creature as well, after <time elapsed>\"",
            "monitor ambusher dead => pass \"It dealt with the one that came upon it first, after <time elapsed>\"",
            "monitor time > 120 => fail \"The creature that came upon it is still alive\"",
            "require bot is level=22 " + who,
            "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind," + strategy, "co " + strategy, "teleport " + place + ";0", "wait 3",
            "spawn mob 3099 dist=30 level=17 still", "ambush " + when + " mob=3099 level=18 hp=2", "nc +grind", "observe" });

    // A wand shoots at any distance: a mage with a mob on it hit it with its staff (2026-12-28).
    RegisterTest("fight_mage_wands_close", {
        needAlive,
        "monitor fights close > 1 => fail \"The mage hits the mob with its weapon after <time elapsed>\"",
        "monitor time > 50 => pass \"The mage did not hit the mob with its weapon\"",
        "require bot is level=20 class=mage race=troll",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;172;-4700;19;0",
        "wait 3",
        "set mana 0",
        "spawn mob 3099 dist=3 level=14 hp=6 aggro",
        "observe"
    });

    // Four in ten creatures that bots fight run for ten seconds at 15% health, and bring others along: extras joined 15% of those
    // fights and 6% of the rest (155,000 fights, 2026-12-26). A bot slows them just before, or stops them. Each at its own place.
    for (auto const& [name, who, strategy, place] : std::vector<std::tuple<std::string, std::string, std::string, std::string>>{
        { "warrior", "class=warrior race=orc", "+arms", "1;172;-4700;19" }, { "hunter", "class=hunter race=orc", "+marksmanship", "1;-600;-2550;92" },
        { "shaman", "class=shaman race=orc", "+enhancement", "1;172;-4700;19" }, { "paladin", "class=paladin race=human", "+retribution", "0;-9240;-2150;64" },
        { "warlock", "class=warlock race=orc", "+affliction", "1;-600;-2550;92" }, { "low_shaman", "class=shaman race=orc", "+enhancement", "1;172;-4700;19" } })
        RegisterTest("fight_holds_runner_" + name, {
            needAlive,
            "monitor mob hindered => pass \"The mob can't run away, after <time elapsed>\"",
            "monitor mob runs free => fail \"The mob runs away, after <time elapsed>\"",
            "monitor spawned mob dead => fail \"The mob died before it was held\"",
            "monitor time > 240 => fail \"The mob neither ran nor was held\"",
            "require bot is level=" + std::string(name == "low_shaman" ? "16 " : "20 ") + who,
            "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind," + strategy,
            "co " + strategy,
            "teleport " + place + ";0",
            "wait 3",
            "spawn mob " + std::string(name == "paladin" ? "97" : "3206") + " dist=25 level=" + std::string(name == "low_shaman" ? "14" : name == "paladin" ? "13" : "18") + (name == "warlock" || name == "hunter" ? " hp=3" : " hp=6"), // The troll heals itself, and a paladin stuns it for that
            "nc +grind",
            "observe"
        });

    // The lists of enemies are kept for a second and did not know the creature the bot had just chosen: four in ten were dropped
    // at once, and taken again a second later (2026-12-29). They stand still, and it goes from one to the next.
    RegisterTest("bot_keeps_chosen_target", {
        needAlive,
        "monitor let go > 0 => fail \"The bot let go of a living creature after <time elapsed>\"",
        "monitor all spawned dead => pass \"All were killed one by one, after <time elapsed>\"",
        "monitor time > 300 => fail \"They were not killed in time\"",
        "require bot is level=20 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind,+arms",
        "co +arms",
        "teleport 1;-6360;-3960;-58.5;0",
        "wait 3",
        "spawn mob 3099 dist=20 level=9 hp=1 still",
        "spawn mob 3099 dist=26 level=9 hp=1 still",
        "spawn mob 3099 dist=32 level=9 hp=1 still",
        "spawn mob 3099 dist=38 level=9 hp=1 still",
        "spawn mob 3099 dist=44 level=9 hp=1 still",
        "spawn mob 3099 dist=50 level=9 hp=1 still",
        "nc +grind",
        "observe"
    });

    // Charge stuns the creature before it has fought back: the warrior stopped attacking until that was over.
    RegisterTest("warrior_hits_what_it_charged", {
        needAlive,
        "monitor let go > 0 => fail \"The warrior let go of the creature after <time elapsed>\"",
        "monitor all spawned dead => pass \"The warrior killed it, after <time elapsed>\"",
        "monitor time > 90 => fail \"It was not killed in time\"",
        "require bot is level=20 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind,+arms",
        "co +arms",
        "learn 100",
        "teleport 1;-6360;-3960;-58.5;0",
        "wait 3",
        "spawn mob 3099 dist=20 level=14 hp=2 still",
        "nc +grind",
        "observe"
    });

    // A paladin replaced a third of its Seals of Righteousness by Seal of the Crusader before it had judged them.
    RegisterTest("paladin_judges_seal_it_has", {
        needAlive,
        "monitor casts judgement => pass \"The paladin judged the seal it had, after <time elapsed>\"",
        "monitor casts seal of the crusader => fail \"The paladin replaced its seal, after <time elapsed>\"",
        "monitor time > 60 => fail \"The paladin judged nothing\"",
        "require bot is level=20 class=paladin race=human",
        "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind,+retribution",
        "co +retribution",
        "teleport 0;-9240;-2150;64;0",
        "wait 3",
        "aura 20287",
        "spawn mob 97 dist=6 level=18 hp=4 aggro",
        "observe"
    });

    // Nor does it open the fight with another seal than the one it has.
    RegisterTest("paladin_pulls_with_seal_it_has", {
        needAlive,
        "monitor casts judgement => pass \"The paladin judged the seal it had, after <time elapsed>\"",
        "monitor casts seal of righteousness => fail \"The paladin replaced its seal, after <time elapsed>\"",
        "monitor time > 60 => fail \"The paladin judged nothing\"",
        "require bot is level=20 class=paladin race=human",
        "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind,+retribution",
        "co +retribution",
        "teleport 0;-9240;-2150;64;0",
        "wait 3",
        "aura 20162",
        "spawn mob 97 dist=20 level=18 hp=4 still",
        "nc +grind",
        "observe"
    });

    // Alone against three, a bot kills one after the other. For a tank there is nobody whose creatures it must take.
    for (auto const& [name, who, strategy, place] : std::vector<std::tuple<std::string, std::string, std::string, std::string>>{
        { "retribution", "class=paladin race=human", "+retribution", "0;-9240;-2150;64" },
        { "rogue", "class=rogue race=orc", "+combat", "1;-600;-2550;92" },
        { "enhancement", "class=shaman race=orc", "+enhancement", "1;172;-4700;19" },
        { "warrior", "class=warrior race=dwarf role=tank", "+protection", "0;-9240;-2150;64" },
        { "paladin", "class=paladin race=human role=tank", "+protection", "0;-9240;-2150;64" },
        { "warrior_horde", "class=warrior race=orc role=tank", "+protection", "1;172;-4700;19" } })
        RegisterTest("lone_bot_keeps_target_" + name, {
            needAlive,
            "monitor target switches > 0 => fail \"It went from one creature to another, by <time elapsed>\"",
            "monitor all spawned dead => pass \"All three died one by one, after <time elapsed>\"",
            "monitor time > 300 => fail \"The three were not killed in time\"",
            "require bot is level=26 " + who,
            "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind," + strategy,
            "co " + strategy,
            "teleport " + place + ";0",
            "wait 3",
            "spawn mob 1007 dist=6 level=18 aggro",
            "spawn mob 1007 dist=9 level=18 aggro",
            "spawn mob 1008 dist=12 level=18 aggro",
            "observe"
        });

    // Rate.Threat.Tank: 30% more threat for those built to tank, and no more than in 1.12.1 for others in the same stance or form.
    for (auto const& [name, who, spec, threat] : std::vector<std::tuple<std::string, std::string, std::string, std::string>>{
        { "prot_warrior", "class=warrior race=orc role=tank", "pve prot", "169-195 spell=71" },
        { "fury_warrior", "class=warrior race=orc", "pve fury", "130-150 spell=71" },
        { "bear", "class=druid race=tauren", "pve dps feral (dps/tank hybrid)", "169-196 spell=9634" },
        { "cat", "class=druid race=tauren", "pve dps feral (dps/tank hybrid)", "50-100 spell=768" },
        { "resto_bear", "class=druid race=tauren", "pvp dps resto", "130-150 spell=9634" },
        { "prot_paladin", "class=paladin race=human role=tank", "pvp tank prot", "208-248 spell=25780 school=holy" },
        { "holy_paladin", "class=paladin race=human role=tank", "pvp heal holy", "160-191 spell=25780 school=holy" } })
        RegisterTest("threat_of_" + name, {
            needAlive,
            "require bot is level=60 " + who,
            "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind",
            "premade talents " + spec,
            "teleport 1;172;-4700;19;0",
            "wait 3",
            "spawn mob 3099 dist=30 level=10 still",
            "require threat " + threat
        });

    RegisterNamedLocation("tank_warrior_side", GuidPosition(ObjectGuid(), WorldPosition(1, 72, -4700, 19)));
    RegisterNamedLocation("tank_paladin_side", GuidPosition(ObjectGuid(), WorldPosition(0, -9140, -2150, 64)));
    RegisterNamedLocation("tank_bear_side", GuidPosition(ObjectGuid(), WorldPosition(1, -500, -2550, 92)));
    // A tank keeps a creature that three damage dealers of its level go all out on. In "holds_reckless" they don't mind its threat.
    // An elite, the Stonevault Basher: a boar with as much health hit so softly that the tank got no rage and the healer no work.
    // The young warrior is no match for them: there it takes their restraint.
    for (auto const& [name, who, spec, place] : std::vector<std::tuple<std::string, std::string, std::string, std::string>>{
        { "warrior", "level=40 class=warrior race=orc role=tank", "pve prot", "1;172;-4700;19" },
        { "young_warrior", "level=30 class=warrior race=orc role=tank", "pve prot", "1;172;-4700;19" },
        { "bear", "level=40 class=druid race=tauren", "pve dps feral (dps/tank hybrid)", "1;-600;-2550;92" },
        { "paladin", "level=40 class=paladin race=human role=tank", "pvp tank prot", "0;-9240;-2150;64" } })
        for (std::string const& kind : { "holds", "holds_reckless", "pulls", "gathers", "gathers_frozen" })
        {
            const bool reckless = kind == "holds_reckless", gathers = kind.rfind("gathers", 0) == 0;
            const std::string side = name == "bear" ? "tank_bear_side" : name == "paladin" ? "tank_paladin_side" : "tank_warrior_side"; // away from Razor Hill's guards
            const std::string level = name == "young_warrior" ? "30" : "40";
            const std::string lasts = name == "paladin" ? "150" : "75"; // long enough to run out of mana
            const bool shoots = name != "bear" && name != "paladin";
            std::vector<std::string> steps = {
                needAlive,
                gathers ? "monitor tank gathers < 8 for 40 => pass \"The tank took them\"" : "monitor tank holds > 90 for " + lasts + " => pass \"The tank kept it\"",
                gathers ? "monitor tank gathers > 8 => fail \"One stayed on somebody else\"" : "monitor tank holds < 90 for " + lasts + " => fail \"The tank did not keep it\"",
                "monitor time > 280 => fail \"The fight was too short to tell, or somebody died\"",
                "require bot is " + who,
                "premade talents " + spec,
                name == "paladin" ? "co +protection,+tank assist,+pull,+pull back,+close,-retribution,-holy,-dps assist,-offheal,-flee,-ranged" :
                name == "bear" ? "co +tank feral,+tank assist,+pull,+pull back,+close,-dps feral,-dps assist,-behind,-stealth,-ranged,-flee,-balance,-restoration" : "co +protection,+pull,+pull back",
                name == "paladin" ? "nc +protection,-retribution,-holy,-mount" : name == "bear" ? "nc -mount" : "learn 264",          // A warrior pulls with a bow.
                !shoots ? "nc -mount" : "equip 2507",
                !shoots ? "nc -mount" : "give 2515 200",
                !shoots ? "nc -mount" : "do action equip upgrades",
                "spawn level=40 class=priest role=healer login=1",
                "spawn level=40 class=mage role=dps login=1",
                "spawn level=40 class=rogue role=dps login=1",
                "spawn level=40 class=warrior role=dps login=1",
                "wait group 5 120",
                "party strategy nc -bg,-travel,-rpg,-rpg quest,-rpg vendor,-rpg explore,-rpg maintenance,-rpg guild,-rpg bg,-rpg player,-rpg bank,-rpg jump,-grind,-gather,-loot,-wander",
                std::string("party strategy co ") + (reckless ? "-threat" : "+threat") + (kind == "gathers_frozen" ? ",-cc" : ""), // no Polymorph on the frozen one
                "teleport " + place + ";0",
                "teleport group expect=5",
                "wait 8"
            };
            // "holds": the creature falls on the group unannounced. Otherwise the tank pulls it, as in a dungeon.
            steps.push_back("spawn mob 6733 hp=20 level=" + level + (kind.rfind("holds", 0) == 0 ? " dist=8 aggro" : " dist=25 toward " + side + " still pulled"));
            // "gathers": some 20 seconds into the fight two more elites come for the healer.
            // "gathers_frozen": one, that a mage has frozen to the spot next to the healer.
            if (kind == "gathers_frozen")
            {
                steps.push_back("wait 30");
                steps.push_back("spawn mob 6733 aggro healer frozen level=" + level);
            }
            else if (gathers)
            {
                steps.push_back("wait 30");
                steps.push_back("spawn mob 6733 dist=20 toward " + side + " aggro healer level=" + level);
                steps.push_back("spawn mob 6733 dist=24 toward " + side + " aggro healer level=" + level);
            }
            steps.push_back("observe");
            RegisterTest("tank_" + kind + "_" + name, steps);
        }

    // Talents while levelling, in the order of singleplayer/talents.py. The level after a step must not take anything back.
    for (auto const& [name, who, spec, spell] : std::vector<std::tuple<std::string, std::string, std::string, std::string>>{
        { "shadow_19", "level=19 class=priest race=troll", "pve dps shadow", "15338" }, // Spirit Tap 5
        { "shadow_20", "level=20 class=priest race=troll", "pve dps shadow", "15407" }, // Mind Flay
        { "shadow_21", "level=21 class=priest race=troll", "pve dps shadow", "15407" },
        { "disc_14", "level=14 class=priest race=troll", "pve heal disc", "14528" },    // Wand Specialization 5
        { "prot_30", "level=30 class=warrior race=orc", "pve prot", "12809" } })        // Concussion Blow
        RegisterTest("talents_" + name, {
            needAlive,
            "require bot is " + who,
            "premade talents " + spec,
            "require bot knows " + spell
        });

    // What a class does on its own against one creature, and what it leaves out. Each at its own place.
    for (auto const& [name, who, strategy, place, does, not_] : std::vector<std::tuple<std::string, std::string, std::string, std::string, std::string, std::string>>{
        { "protection_rend", "class=warrior race=orc role=tank", "+protection", "1;172;-4700;19", "rend", "sunder armor" },
        { "rogue_eviscerate", "class=rogue race=orc", "+combat", "1;-600;-2550;92", "eviscerate", "" },
        { "demonology_immolate", "class=warlock race=orc", "+demonology", "1;172;-4700;19", "immolate", "" },
        { "affliction_immolate", "class=warlock race=orc", "+affliction", "1;-600;-2550;92", "immolate", "" }})
    {
        std::vector<std::string> steps = { needAlive, "monitor casts " + does + " => pass \"It casts " + does + ", after <time elapsed>\"" };
        if (!not_.empty())
            steps.push_back("monitor casts " + not_ + " => fail \"It casts " + not_ + "\"");
        steps.insert(steps.end(), {
            "monitor spawned mob dead => fail \"The mob died without it\"",
            "monitor time > 240 => fail \"It did not\"",
            "require bot is level=20 " + who,
            "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind," + strategy,
            "co " + strategy,
            "teleport " + place + ";0",
            "wait 3",
            "spawn mob " + std::string(name == "rogue_eviscerate" ? "3099 dist=25 level=18 hp=3" : "3099 dist=25 level=18 hp=6"),
            "nc +grind",
            "observe"
        });
        RegisterTest("fight_" + name, steps);
    }

    // Rockbiter is all a shaman has below level 10, and those that fight as elemental never got to it.
    RegisterTest("shaman_imbues_weapon_at_5", {
        needAlive,
        "monitor weapon imbued => pass \"The weapon is imbued after <time elapsed>\"",
        "monitor time > 60 => fail \"The weapon has no imbue\"",
        "require bot is level=5 class=shaman race=orc",
        "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind",
        "learn 8017",
        "teleport 1;172;-4700;19;0",
        "observe"
    });

    // The healer kept no Lightning Shield. At 20 it is the second or third rank.
    RegisterTest("shaman_healer_keeps_lightning_shield", {
        needAlive,
        "monitor has aura 905 => pass \"Lightning Shield is up after <time elapsed>\"",
        "monitor has aura 325 => pass \"Lightning Shield is up after <time elapsed>\"",
        "monitor has aura 324 => pass \"Lightning Shield is up after <time elapsed>\"",
        "monitor time > 60 => fail \"No Lightning Shield\"",
        "require bot is level=20 class=shaman race=orc role=healer",
        "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind,+restoration",
        "teleport 1;172;-4700;19;0",
        "observe"
    });

    // Bots passed the time with a dwarf in the caves before Uldaman, among Shadowforge dwarves of 35 to 37 (2026-12-31).
    // Elites live there too, so the place counts as level 46.
    RegisterTest("travel_visit_too_high", {
        "monitor time > 3 => pass \"A bot of 21 leaves the dwarf before Uldaman alone\"",
        "require bot is level=21 class=hunter race=dwarf",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "teleport 0;-5377;-2973;323;0",
        "wait 3",
        "require visit too high 2909", // Hammertoe Grez
        "require visit fine 1090", // Mountaineer Wallbang in Thelsamar
        "observe"
    });

    RegisterTest("travel_visit_fine_at_44", {
        "monitor time > 3 => pass \"A bot of 44 may visit the dwarf before Uldaman\"",
        "require bot is level=44 class=hunter race=dwarf",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "teleport 0;-5377;-2973;323;0",
        "wait 3",
        "require visit fine 2909", // Hammertoe Grez
        "require visit fine 1090", // Mountaineer Wallbang in Thelsamar
        "observe"
    });

    // From Ratchet the boat goes to Booty Bay, and the way on to Westfall is through Stranglethorn: Riho died there four times in a
    // night (2026-12-24). For a bot of 45 there is nothing to it, and the Crossroads are near.
    RegisterTest("travel_way_through_jungle_too_dangerous", {
        gmInvisible,
        "monitor time > 5 => pass \"The jungle is no place for a bot of 24\"",
        "require bot is level=24 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "teleport 1;-977;-3788;5;0",
        "wait 3",
        "require trip too dangerous 0;-11406;1965;10",
        "require trip safe enough 1;-441;-2596;96",
        "observe",
        gmVisible
    });

    // Kravoz (32) walked past the elites of 33 and 34 before Razorfen Downs to a copper vein, died there twice in two minutes and
    // got up by its body each time (2026-12-26). 159 deaths were for the Serpentbloom before the Wailing Caverns.
    RegisterTest("travel_elites_count_as_much_higher", {
        gmInvisible,
        "monitor time > 5 => pass \"Elites count as much higher than their level\"",
        "require bot is level=32 class=warlock race=orc",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "teleport 1;-441;-2596;96;0",
        "wait 3",
        "require area level 1;-4837;-2192;83 43-45", // Before Razorfen Downs
        "require area level 1;-4921;-2151;-56 20-32", // The canyon below
        "require area level 0;1650;250;50 0-20", // The Undercity, where only the creatures of festivals are hostile
        "require area level 0;1850;250;50 0-20",
        "require area level 1;-651;-2351;21 24-27", // Serpentbloom, among Deviates of 15 to 17
        "require area level 1;-651;-2351;95 0-20", // The Barrens above, where nothing attacks
        "require trip too dangerous 1;-4640;-2266;84",
        "observe",
        gmVisible
    });

    RegisterTest("dead_among_elites_to_graveyard", {
        gmInvisible,
        "monitor value uint8 health::self target > 20 => pass \"The bot got up after <time elapsed>, at <current position>\"",
        "monitor value bool should spirit healer == false => fail \"The bot wants to go back to its body\"",
        "monitor time > 240 => fail \"The bot is still dead, at <current position>\"",
        "require bot is level=32 class=warlock race=orc",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "teleport 1;-4837;-2192;83;0",
        "ghost 1;-4640;-2266;84;0", // Among them as well: the bot looks where it is once the ghost has moved
        "wait 2",
        "observe",
        gmVisible
    });

    // Redridge had one death in four on 2026-12-25: bots of 24 to 27 among creatures of 19 to 25, in camps. Those of the gnolls and
    // orcs are spawns with several creatures to choose from, which counted for nothing.
    RegisterTest("travel_camps_count_as_higher", {
        gmInvisible,
        "monitor time > 5 => pass \"Camps count as higher than their creatures\"",
        "require bot is level=24 class=warrior race=human",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "teleport 0;-9240;-2150;64;0",
        "wait 3",
        "require area level 0;-8690;-2243;154 27-30", // Blackrock Champions of 24 and 25, ten around
        "require area level 0;-9110;-3260;103 27-31", // Lieutenant Fangore's gnolls of 24 to 26
        "require area level 0;-9110;-2025;128 16-19", // Four Redridge Brutes of 17 and 18
        "require area level 0;-9180;-3190;101 22-26", // Shadowhide gnolls that count for themselves
        "observe",
        gmVisible
    });

    // Guards of 55 vanished in one average with the wildlife around their town: half of the 59 bots they killed in a morning died
    // where the map saw nothing (2027-01-02). Zaricotl was left out as a rare one, and is there nearly always.
    RegisterTest("travel_guards_count_for_themselves_alliance", {
        gmInvisible,
        "monitor time > 5 => pass \"Horde guards count for the Alliance only\"",
        "require bot is level=35 class=warrior race=human",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "require area level 0;-71;-726;67 55-55", // By Tarren Mill
        "require area level 0;-851;-539;11 0-40", // Southshore
        "require area level 0;-6784;-2932;241 55-55", // Zaricotl
        "observe",
        gmVisible
    });

    RegisterTest("travel_guards_count_for_themselves_horde", {
        gmInvisible,
        "monitor time > 5 => pass \"Alliance guards count for the Horde only\"",
        "require bot is level=35 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "require area level 0;-71;-726;67 0-40", // By Tarren Mill
        "require area level 0;-851;-539;11 55-55", // Southshore
        "require area level 0;-6784;-2932;241 55-55", // Zaricotl
        "observe",
        gmVisible
    });

    RegisterTest("travel_way_through_jungle_fine_at_45", {
        gmInvisible,
        "monitor time > 5 => pass \"The jungle is fine for a bot of 45\"",
        "require bot is level=45 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "teleport 1;-977;-3788;5;0",
        "wait 3",
        "require trip safe enough 0;-11406;1965;10",
        "observe",
        gmVisible
    });

    // Riho died in Stranglethorn on the way to Westfall, and got up in Westfall (2026-12-24).
    RegisterTest("dead_gets_up_near_the_body", {
        gmInvisible,
        "monitor time > 5 => pass \"The bot gets up near its body, not near where it was going\"",
        "require bot is level=20 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "teleport 1;-1647.75;-1786.51;91.67;0",
        "set destination 1;1500;-4400;20;0",
        "ghost 1;-1600;-1950;92;0",
        "wait 2",
        "require graveyard near body",
        "observe",
        gmVisible
    });

    // Where a bot died decides what its ghost does (the user's wish, 2026-12-24): among raptors 12 levels above it, it gets up at
    // the graveyard; among geomancers of its own level it goes back to its body and gets up at the safest spot there.
    RegisterTest("dead_in_deadly_place_to_graveyard", {
        gmInvisible,
        "monitor value uint8 health::self target > 20 => pass \"The bot got up after <time elapsed>, at <current position>\"",
        "monitor value bool should spirit healer == false => fail \"The bot wants to go back to its body\"",
        "monitor time > 240 => fail \"The bot is still dead, at <current position>\"",
        "require bot is level=24 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "teleport 0;-12179;105;18;0",
        "ghost 0;-12000;-100;30;0",
        "wait 2",
        "observe",
        gmVisible
    });

    RegisterTest("dead_among_many_gets_up_by_body", {
        "monitor value uint8 my attacker count > 0 => fail \"The bot got up among them, at <current position>\"",
        "monitor value uint8 health::self target > 20 => pass \"The bot got up after <time elapsed>, at <current position>\"",
        "monitor value bool should spirit healer == true => fail \"The bot wants to go to the spirit healer\"",
        "monitor time > 300 => fail \"The bot is still dead, at <current position>\"",
        "require bot is level=20 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "teleport 1;-1647.75;-1786.51;91.67;0",
        "ghost 1;-1600;-1950;92;0",
        "wait 2",
        "gm off", // Nothing is hostile to a game master, and all of it is safe
        "observe"
    });

    // Aldiir got up by its body ten times in an hour, and died there again every time (2026-12-24).
    RegisterTest("dead_again_in_same_place_to_graveyard", {
        gmInvisible,
        "monitor value uint8 health::self target > 20 => pass \"The bot got up after <time elapsed>, at <current position>\"",
        "monitor value bool should spirit healer == false => fail \"The bot wants to go back to its body a second time\"",
        "monitor time > 240 => fail \"The bot is still dead, at <current position>\"",
        "require bot is level=20 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "teleport 1;-1647.75;-1786.51;91.67;0",
        "ghost 1;-1600;-1950;92;0 again",
        "wait 2",
        "observe",
        gmVisible
    });

    // A Highland Strider roams within reach of the graveyard of Arathi Highlands. Feladya (level 20) got up in front of it and
    // waited there for its sickness to pass, 99 times in two hours (2026-12-26).
    RegisterTest("dead_gets_up_out_of_reach_at_graveyard", {
        "monitor value uint8 my attacker count > 0 => fail \"The bot was attacked after <time elapsed>, at <current position>\"",
        "monitor value uint32 death count > 1 => fail \"The bot died again after <time elapsed>, at <current position>\"",
        "monitor dead for > 330 => fail \"The bot is still dead, at <current position>\"",
        "monitor time > 420 => pass \"The bot got up and waits in peace, at <current position>\"",
        "require bot is level=20 class=warrior race=human",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "teleport 0;-1475;-2660;48;0",
        "ghost 0;-1472.29;-2617.96;49.28;0",
        "wait 2",
        "gm off", // Nothing is hostile to a game master, and all of it is safe
        "observe"
    });

    // Bots that died sick got up sick again, beside the creatures that had killed them: 48 deaths of two bots in a night at the graveyard
    // of the Badlands (2026-12-31). "again" has them make for the spirit healer.
    RegisterTest("dead_while_sick_gets_up_well", {
        "monitor value bool should wait out sickness == true => fail \"The bot is sick again after <time elapsed>, at <current position>\"",
        "monitor dead for > 240 => fail \"The bot is still dead, at <current position>\"",
        "monitor value uint8 health::self target > 20 => pass \"The bot got up well after <time elapsed>, at <current position>\"",
        "require bot is level=39 class=rogue race=night_elf",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "teleport 0;-6297;-3470;252;0",
        "sickness 45",
        "ghost 0;-6289.91;-3493.11;251.48;0 again",
        "wait 2",
        "gm off",
        "observe"
    });

    // The same graveyard has a campfire at the feet of the spirit healer, see MovementAction::LookAround.
    RegisterTest("sick_bot_stays_out_of_campfire", {
        "monitor bot dead => fail \"It burned to death after <time elapsed>, at <current position>\"",
        "monitor hp < 80 => fail \"It stood in the fire, at <current position>, for <time elapsed>\"",
        "monitor time > 100 => pass \"It waits out of the fire, at <current position>\"",
        "require bot is level=30 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "teleport 0;-1472.29;-2617.96;49.28;0",
        "sickness",
        "gm off",
        "observe"
    });

    // The mine of Nethergarde runs under the graveyard of Stonard, see MovementAction::SafestSpot. Nothing threatens above ground:
    // the bot has no reason to go anywhere.
    RegisterNamedLocation("Stonard graveyard", GuidPosition(ObjectGuid(), WorldPosition(0, -10567.8f, -3377.2f, 22.25f)));
    RegisterTest("sick_bot_stays_out_of_mine_below", {
        "monitor bot dead => fail \"The bot died after <time elapsed>, at <current position>\"",
        "monitor height < 18 => fail \"The bot is inside the hill after <time elapsed>, at <current position>\"",
        "monitor distance to Stonard graveyard > 20 => fail \"The bot keeps clear of the miners below it, at <current position>\"",
        "monitor time > 60 => pass \"The bot waits above ground, at <current position>\"",
        "require bot is level=38 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "teleport 0;-10567.8;-3377.2;22.25;0",
        "sickness",
        "gm off",
        "observe"
    });

    // Bots died here waiting for the sickness to pass: to the Galak Messenger, whose round leads by the graveyard of the Great Lift, and
    // to the skeletons beside the one of Raven Hill (16 deaths each in two days, 2026-12-30).
    struct SickPlace { std::string name, place, race, then, time; };
    for (SickPlace const& at : { SickPlace{ "great_lift", "1;-4656;-1765;-41;0", "orc", "spawn mob 10617 dist=85 toward 1;-4697;-1870;-46;0 waypoint=11", "90" }, SickPlace{ "raven_hill", "0;-10606.8;294.05;31.8;0", "human", "wait 1", "540" } })
        for (std::string const& who : { "level=25 class=warrior", "level=30 class=rogue", "level=33 class=warlock" })
            RegisterTest("sick_bot_in_peace_at_" + at.name + "_" + who.substr(who.rfind('=') + 1), {
                "monitor bot dead => fail \"The bot died after <time elapsed>, at <current position>\"",
                "monitor value uint8 my attacker count > 0 => fail \"The bot was attacked after <time elapsed>, at <current position>\"",
                "monitor time > " + at.time + " => pass \"The bot waited in peace, at <current position>\"",
                "require bot is " + who + " race=" + at.race,
                "nc -bg,-travel,-rpg,-wander,-grind",
                "teleport " + at.place,
                "sickness",
                "gm off",
                "wait 3",
                at.then,
                "observe"
            });

    // Ghosts got up as soon as the healer was in sight, 75 yards off, and went to it sick, through the creatures in between.
    struct GhostPlace { std::string name, body, ghost, healer, who; };
    for (GhostPlace const& at : {
        GhostPlace{ "raven_hill_east", "0;-10495;290;31;0", "0;-10540;285;30;0", "0;-10606.8;294.05;31.8;0", "level=25 class=warrior race=human" },
        GhostPlace{ "raven_hill_north_east", "0;-10495;400;31;0", "0;-10555;345;30;0", "0;-10606.8;294.05;31.8;0", "level=28 class=rogue race=human" },
        GhostPlace{ "great_lift", "1;-4814;-1904;-45;0", "1;-4690;-1840;-54;0", "1;-4656;-1765;-41;0", "level=30 class=warrior race=orc" } })
        RegisterTest("dead_gets_up_beside_healer_" + at.name, {
            "monitor alive 25 from " + at.healer + " => fail \"The bot got up far from the healer, at <current position>\"",
            "monitor value uint8 my attacker count > 0 => fail \"The bot was attacked after <time elapsed>, at <current position>\"",
            "monitor value uint32 death count > 1 => fail \"The bot died again after <time elapsed>, at <current position>\"",
            "monitor dead for > 400 => fail \"The bot is still dead, at <current position>\"",
            "monitor time > 90 => pass \"The bot got up and waits in peace, at <current position>\"",
            "require bot is " + at.who,
            "nc -bg,-travel,-rpg,-wander,-grind",
            "teleport " + at.body,
            "ghost " + at.ghost + " again",
            "wait 2",
            "gm off",
            "observe"
        });

    // The same once the sickness is over
    for (std::string const& who : { "class=warrior race=orc", "class=shaman race=troll", "class=priest race=undead", "class=hunter race=tauren" })
        RegisterTest("well_bot_stays_out_of_mine_below_" + who.substr(6, who.find(' ') - 6), {
            "monitor bot dead => fail \"The bot died after <time elapsed>, at <current position>\"",
            "monitor height < 18 => fail \"The bot is under the ground after <time elapsed>, at <current position>\"",
            "monitor time > 100 => pass \"The bot kept above ground, at <current position>\"",
            "require bot is level=38 " + who,
            "teleport 0;-10567.8;-3377.2;22.25;0",
            "sickness 25",
            "gm off",
            "observe"
        });

    // New bots of level 1 went to the trainers of Dolanaar and Razor Hill, and died on the way (2026-12-24).
    RegisterTest("travel_new_bot_stays_in_valley", {
        gmInvisible,
        "monitor time > 5 => pass \"New characters stay where they begin until level 3\"",
        "require bot is level=5 class=hunter race=night_elf",
        "nc -bg,-travel,-rpg,-grind",
        "wait 3",
        "require starts in own valley",
        "observe",
        gmVisible
    });

    // Imeeck died 12 times in six hours at Lucius's Lockbox in Redridge (2026-12-24). Here it is the murlocs of Westfall.
    RegisterTest("travel_leaves_deadly_goal_for_later", {
        gmInvisible,
        "monitor time > 5 => pass \"After two deaths the bot leaves the murlocs for later\"",
        "require bot is level=20 class=rogue race=human",
        "nc -bg,-travel,-rpg,-grind,+wander,+rpg quest", // Without "wander" a bot counts as no party of its own, and has no quests to do
        "teleport 0;-11020;1500;44;0",
        "wait 3",
        "accept quest 152",
        "wait 5",
        "require goal put off 152",
        "observe",
        gmVisible
    });

    // A neighbour that is losing its fight comes before a boar of one's own, a nearer one (the user's wish, 2026-12-24). One that
    // does well needs no help.
    RegisterTest("fight_helps_neighbour_losing", {
        needAlive,
        "monitor attacks focus => pass \"It helps its neighbour after <time elapsed>\"",
        "monitor attacks other => fail \"It fights a boar of its own\"",
        "monitor time > 120 => fail \"It fights nothing\"",
        "require bot is level=20 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind,-attack tagged",
        "teleport 1;172;-4700;19;0",
        "wait 3",
        "spawn level=18 class=warrior race=orc login=1 group=",
        "wait 5",
        "spawn mob 3099 dist=12 level=19 xp still",
        "neighbour in trouble 3099 dist=30 level=20 wound=45",
        "nc +grind",
        "observe"
    });

    // Kravoz went for an infernal three levels above him on his way to a questgiver (2026-12-24).
    for (bool tooHigh : { false, true })
        RegisterTest(tooHigh ? "fight_leaves_three_levels_above" : "fight_takes_two_levels_above", {
            needAlive,
            tooHigh ? "monitor attacks focus => fail \"It attacks a boar three levels above it\"" : "monitor attacks focus => pass \"It attacks a boar two levels above it after <time elapsed>\"",
            tooHigh ? "monitor time > 50 => pass \"It leaves a boar three levels above it alone\"" : "monitor time > 90 => fail \"It leaves a boar two levels above it alone\"",
            "require bot is level=20 class=warlock race=orc",
            "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind",
            "teleport 1;172;-4700;19;0",
            "wait 3",
            tooHigh ? "spawn mob 3099 dist=12 level=23 xp still" : "spawn mob 3099 dist=12 level=22 xp still",
            "nc +grind",
            "observe"
        });

    // Also one that does well, in passing. The second time within a few minutes it is left to itself.
    RegisterTest("fight_helps_neighbour_in_passing", {
        needAlive,
        "monitor attacks focus => pass \"It helps its neighbour after <time elapsed>\"",
        "monitor time > 120 => fail \"It passed by, and is at <current position>\"",
        "require bot is level=20 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-loot,-gather,-attack tagged",
        "unlearn professions",
        "money 0",
        "teleport 1;-600;-2550;92;0",
        "wait 3",
        "spawn level=20 class=warrior race=orc login=1 group=",
        "wait 5",
        "neighbour in trouble 3099 dist=30 level=20",
        "nc +travel",
        "set destination crossroads",
        "observe"
    });

    RegisterTest("fight_helps_neighbour_once", {
        needAlive,
        "monitor attacks focus => fail \"It helps the same one all the time\"",
        "monitor time > 110 => pass \"It left the second boar to its neighbour\"",
        "require bot is level=20 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind,-attack tagged",
        "teleport 1;-600;-2550;92;0",
        "wait 3",
        "spawn level=20 class=warrior race=orc login=1 group=",
        "wait 5",
        "neighbour in trouble 3099 dist=30 level=18 helped",
        "wait 45",
        "neighbour in trouble 3099 dist=30 level=18",
        "nc +grind",
        "observe"
    });

    // An elite well below the helper, or one of its level that is nearly beaten (2027-01-02). Any other would kill the two.
    RegisterTest("fight_helps_against_low_elite", {
        needAlive,
        "monitor attacks focus => pass \"It helps against the elite after <time elapsed>\"",
        "monitor time > 40 => fail \"It leaves its neighbour to the elite\"",
        "require bot is level=26 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind,-attack tagged",
        "teleport 1;-2254;-818;-4.2;0",
        "wait 3",
        "spawn level=22 class=warrior race=orc login=1 group=",
        "wait 5",
        "neighbour in trouble 3861 dist=25 level=19",
        "nc +grind",
        "observe"
    });

    RegisterTest("fight_helps_finish_elite", {
        needAlive,
        "monitor attacks focus => pass \"It helps against the elite after <time elapsed>\"",
        "monitor time > 40 => fail \"It leaves its neighbour to the elite\"",
        "require bot is level=20 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind,-attack tagged",
        "teleport 1;-2879;283;91.4;0",
        "wait 3",
        "spawn level=20 class=warrior race=orc login=1 group=",
        "wait 5",
        "neighbour in trouble 3861 dist=18 level=20 wound=45 hurt=48",
        "nc +grind",
        "observe"
    });

    RegisterTest("fight_leaves_fresh_elite", {
        needAlive,
        "monitor attacks focus => fail \"It attacks an elite of its own level\"",
        "monitor time > 25 => pass \"It leaves the elite alone\"",
        "require bot is level=20 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander,-loot,-gather,-grind,-attack tagged",
        "teleport 1;-2179;84;40.5;0",
        "wait 3",
        "spawn level=28 class=warrior race=orc login=1 group=",
        "wait 5",
        "neighbour in trouble 3861 dist=30 level=20 wound=60 hp=4",
        "nc +grind",
        "observe"
    });

    // Each city has its own version of a class quest, for the same reward: one is enough. A rogue's dagger from Ironforge,
    // Stormwind (2206) or Darnassus (2242), a warrior's Defensive Stance from Stormwind, Ironforge (1679) or Darnassus (1684).
    RegisterTest("quest_class_one_version_rogue", {
        gmInvisible,
        "monitor time > 5 => pass \"The rogue wants one version of the quest\"",
        "require bot is level=12 class=rogue race=dwarf",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "require class quest wanted 2242",
        "require class quest wanted 2238",
        "reward quest 2238",
        "require class quest wanted 2239",
        "reward quest 2239",
        "require class quest unwanted 2242",
        "require class quest unwanted 2206",
        "observe",
        gmVisible
    });

    RegisterTest("quest_class_one_version_warrior", {
        gmInvisible,
        "monitor time > 5 => pass \"The warrior wants one version of the quest\"",
        "require bot is level=12 class=warrior race=dwarf",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "require class quest wanted 1684",
        "accept quest 1679",
        "require class quest unwanted 1684",
        "require class quest unwanted 1638",
        "reward quest 1679",
        "require class quest wanted 1678",
        "observe",
        gmVisible
    });

    // A class quest to hand in at Syurna in Darnassus, behind the Wetlands: not at level 12 (2026-12-25).
    RegisterTest("quest_class_not_through_wetlands", {
        needAlive,
        "monitor straight distance to 0;-4318;-2438;210;0 < 200 => fail \"The rogue went into the Wetlands after <time elapsed>\"",
        "monitor on map 1 => fail \"The rogue went to Kalimdor after <time elapsed>\"",
        "monitor time > 200 => pass \"The rogue did not go through the Wetlands\"",
        "require bot is level=12 class=rogue race=dwarf",
        "nc -bg",
        "accept quest 2241",
        "teleport 0;-4830;-2670;326;0",
        "observe"
    });

    // The last step of Call of Fire, done but for the way to Kranal Fiss, 350 yards off, with other quests in the log.
    RegisterTest("quest_shaman_hands_in_call_of_fire_1527", {
        needAlive,
        "monitor quest rewarded 1527 => pass \"The shaman has its fire totem after <time elapsed>\"",
        "monitor time > 240 => fail \"The shaman did not go to Kranal Fiss, it is at <current position>\"",
        "require bot is level=16 class=shaman race=orc",
        "nc -bg,-grind,-gather,-travel",
        "accept quest 844", // Plainstrider Menace
        "accept quest 845", // The Zhevra
        "accept quest 869", // Raptor Thieves
        "accept quest 1527",
        "give 4541 20", "give 1179 20", "give 4542 20", "give 1205 20", // No shopping trip for a meal
        "teleport 1;-52.6;-2885.6;91.8;0",
        "wait 11", // Whether there is class quest work is looked up every 10 seconds. Without wander, a bot does no quests.
        "nc +travel",
        "observe"
    });

    // The road through Goldshire, with the guards in its middle: an orc goes around the town, a human through it.
    for (auto const& [name, race, near, there] : std::vector<std::tuple<std::string, std::string, std::string, std::string>>{
        { "movement_around_enemy_town", "orc", "fail \"The orc walked into Goldshire after <time elapsed>\"", "pass \"The orc got past Goldshire after <time elapsed>\"" },
        { "movement_through_own_town", "human", "pass \"The human took the road through Goldshire\"", "fail \"The human went around Goldshire\"" } })
    {
        RegisterTest(name, {
            needAlive,
            "monitor straight distance to 0;-9470;62;56.8;0 < 40 => " + near,
            "monitor straight distance to 0;-9472.9;-268.7;58.3;0 < 25 => " + there,
            "monitor time > 300 => fail \"The bot did not get there, it is at <current position>\"",
            "require bot is level=30 class=warrior race=" + race,
            "nc -bg,-rpg,-grind,-wander,-travel",
            "teleport 0;-9495.6;457.1;52.3;0",
            "wait 3",
            "set destination 0;-9472.9;-268.7;58.3;0",
            "observe"
        });
    }

    // From the entrance of Gnomeregan, 180 yards from its teleporter to Booty Bay, which takes only who carries a Goblin
    // Transponder. A bot without rode against it for good.
    RegisterTest("movement_not_by_gnomeregan_teleporter", {
        needAlive,
        "monitor straight distance to 0;-5096.8;750.2;256.5;0 < 12 => fail \"The bot went to the teleporter\"",
        "monitor straight distance to 0;-5096.8;750.2;256.5;0 > 250 => pass \"The bot took another way, after <time elapsed>\"",
        "monitor time > 480 => fail \"The bot did not set out, it is at <current position>\"",  // the lepers on the way to the lift can take minutes
        "require bot is level=60 class=warrior race=dwarf",
        "money 200000",
        "nc -bg,-rpg,-grind,-wander,-loot,-gather",
        "teleport 0;-5162.6;927.8;257.2;0",
        "wait 3",
        "set destination 0;-14460;463.3;15.2;0",
        "observe"
    });

    // Arantir in Redridge is of the Alliance, but not of a faction on the reputation screen. Doras flies the Horde.
    RegisterTest("npc_generic_faction_is_hostile", {
        "monitor npc hostile 3310 => fail \"A troll thinks the wind rider master of Orgrimmar hostile\"",
        "monitor npc hostile 7009 => pass \"A troll knows that Arantir is hostile\"",
        "monitor time > 10 => fail \"A troll thinks that Arantir is not hostile\"",
        "require bot is level=18 class=rogue race=troll",
        "observe"});

    // At the edge of the lava in Ragefire Chasm, where a bot that backed off from an enemy ran in.
    RegisterTest("movement_stops_before_lava", {
        gmInvisible,
        timeout2Min,
        "teleport 389;-102.5;-35.9;-29.8;0",
        "gm off",
        "walk toward lava 389;-93.9;-34.2;-29.8;0",
        gmVisible});

    // On a ledge at lava level below the walkway to Bazzalan. Only steep ground leads off it, so bots found
    // no path and went straight for the goal, across the lava.
    RegisterTest("movement_leaves_lava_ledge", {
        gmInvisible,
        needAlive,
        timeout2Min,
        "monitor distance to 389;-384.9;146;7.8;0 < 100 => pass \"Bot left the ledge after <time elapsed>\"",
        "teleport 389;-249.6;201.1;-27.8;0",
        "set destination 389;-384.9;146;7.8;0",
        "observe",
        gmVisible});

    // Bot paths end before lava. That must not stop a bot on a bridge or walkway over it, or in flight: bots
    // fell off the gryphon over the Great Forge's lava.
    struct LavaCrossing { const char* name; const char* start; const char* goal; const char* seconds; };
    for (const LavaCrossing& c : std::vector<LavaCrossing>{
        {"great_forge_in", "0;-4821.1;-1152.4;502.3;0", "0;-4788;-1129;498.9;0", "100"},
        {"great_forge_out", "0;-4788;-1129;498.9;0", "0;-4708.1;-1110;504.5;0", "100"},
        {"blackrock_mountain", "0;-7535;-1213;285.5;0", "0;-7596;-1115;253;0", "290"},
        {"searing_gorge", "0;-6560;-1169;310;0", "0;-7328;-1095;278;0", "290"},
        {"ironforge_flight", "0;-4821.1;-1152.4;502.3;0", "0;-8835.8;490.1;109.6;0", "290"}})
        RegisterTest(std::string("movement_over_lava_") + c.name, {
            gmInvisible,
            needAlive,
            "require bot is level=60 class=warrior faction=alliance",
            std::string("monitor straight distance to ") + c.goal + " < 12 => pass \"The bot got across after <time elapsed>\"",
            std::string("monitor time > ") + c.seconds + " => fail \"The bot did not get across\"",
            "monitor group size > 1 => abort \"The bot joined a party, which it follows\"",
            std::string("teleport ") + c.start,
            "wait 3",
            std::string("set destination ") + c.goal,
            "observe"});

    // The party's healer, a priest, lies dead in Ragefire Chasm. Whoever is left with a resurrection spell
    // has to use it, whatever its role, also when it has to walk there.
    struct Resurrector { const char* name; const char* faction; const char* bot; };
    for (const Resurrector& r : std::vector<Resurrector>{
        {"healer_priest", "alliance", "class=priest role=healer"},
        {"dps_priest", "horde", "class=priest role=dps"},
        {"tank_paladin", "alliance", "class=paladin role=tank"},
        {"dps_paladin", "alliance", "class=paladin role=dps"},
        {"dps_shaman", "horde", "class=shaman role=dps"}})
    {
        for (const bool isFar : {false, true})
        {
            RegisterTest(std::string("party_resurrect_by_") + r.name + (isFar ? "_far" : "_near"), {
                gmInvisible,
                needAlive,
                std::string("require bot is level=60 class=warrior faction=") + r.faction,
                "monitor spawn alive => pass \"The dead healer was resurrected\"",
                "monitor time > 170 => fail \"Nobody resurrected the dead healer in time\"",
                "spawn level=60 class=priest role=healer login=1",
                std::string("spawn level=60 login=1 ") + r.bot,
                "wait group 3 120",
                "party strategy nc -travel,-rpg,-rpg quest,-rpg vendor,-rpg explore,-rpg maintenance,-rpg guild,-rpg bg,-rpg player,-rpg bank,-rpg jump",
                "gm visible on",
                "gm off",
                "teleport 389;0.8;-8.2;-15.5;0",
                "teleport group expect=3",
                "wait 5",
                std::string("move spawn 389;") + (isFar ? "-82;-38.6;-19.3" : "-8.1;-38.1;-20.9") + ";0",
                "wait 2",
                "kill spawn",
                "observe"});
        }
    }

    // A druid can't resurrect out of combat: the dead member has to release at once and run back.
    RegisterTest("party_druid_only_member_returns", {
        gmInvisible,
        needAlive,
        "require bot is level=60 class=warrior",
        "monitor spawn alive => pass \"The dead member is back\"",
        "monitor time > 600 => fail \"The dead member never came back\"",
        "spawn level=60 class=mage login=1",
        "spawn level=60 class=druid role=healer login=1",
        "wait group 3 120",
        "party strategy nc -travel,-rpg,-rpg quest,-rpg vendor,-rpg explore,-rpg maintenance,-rpg guild,-rpg bg,-rpg player,-rpg bank,-rpg jump",
        "gm visible on",
        "gm off",
        "teleport 389;0.8;-8.2;-15.5;0",
        "teleport group expect=3",
        "wait 5",
        "kill spawn",
        "observe"});

    // Where a party stood for good on its way from Oggleflint to Taragaman the Hungerer.
    RegisterTest("movement_ragefire_stuck_spot", {
        gmInvisible,
        needAlive,
        "require bot is level=60",
        "monitor distance to 389;-244.7;150.1;-18.7;0 < 40 => pass \"The bot walked on after <time elapsed>\"",
        "monitor time > 120 => fail \"The bot never left the spot\"",
        "teleport 389;-178.513;105.699;-22.2706;0",
        "wait 3",
        "set destination 389;-244.7;150.1;-18.7;0",
        "observe"});

    // The Deadmines' ship: from Cookie's deck up to Captain Greenskin's, and from the bottom of the hull right
    // below Greenskin, where two parties stood for good.
    struct ShipCase { const char* name; const char* start; };
    for (const ShipCase& c : std::vector<ShipCase>{{"deck", "36;-66.3;-845.7;17;0"}, {"hull", "36;-64;-832;0.2;0"}})
        RegisterTest(std::string("movement_deadmines_ship_from_") + c.name, {
            gmInvisible,
            needAlive,
            "require bot is level=60",
            "monitor distance to 36;-64.1;-832.9;41.2;0 < 8 => pass \"The bot reached the upper deck after <time elapsed>\"",
            "monitor time > 110 => fail \"The bot never reached the upper deck\"",
            std::string("teleport ") + c.start,
            "wait 3",
            "set destination 36;-64.1;-832.9;41.2;0",
            "observe"});

    // When the leader waits for mana: a healer below 85%, the others below 75% together, or one below 40%.
    struct ManaCase { const char* name; std::vector<std::string> steps; };
    const std::vector<ManaCase> manaCases = {
        {"healer_low", {"party mana set healer=80 dps=100", "wait 3", "party mana expect waiting", "party mana recover 60"}},
        {"healer_fine", {"party mana set healer=90 dps=100", "wait 3", "party mana expect ready"}},
        {"dps_together_low", {"party mana set healer=100 dps=70", "wait 3", "party mana expect waiting", "party mana recover 60"}},
        {"dps_one_low", {"party mana set healer=100 dps=35/100", "wait 3", "party mana expect waiting", "party mana recover 90"}},
        {"dps_fine", {"party mana set healer=100 dps=60/100", "wait 3", "party mana expect ready"}},
        {"fight_interrupts", {"party mana set healer=40 dps=40", "wait 6", "party mana expect waiting", "engage spawn 299",
            "party mana expect engaged 6"}},
    };
    for (const ManaCase& c : manaCases)
    {
        std::vector<std::string> script = {
            gmInvisible,
            needAlive,
            "require bot is level=60 class=warrior",
            "monitor time > 5 => pass \"The party handled its mana as intended\"",
            "spawn level=60 class=mage login=1",
            "spawn level=60 class=mage login=1",
            "spawn level=60 class=mage login=1",
            "spawn level=60 class=priest role=healer login=1",
            "wait group 5 120",
            "party strategy nc -travel,-rpg,-rpg quest,-rpg vendor,-rpg explore,-rpg maintenance,-rpg guild,-rpg bg,-rpg player,-rpg bank,-rpg jump",
            "gm visible on",
            "gm off",
            "teleport 389;0.8;-8.2;-15.5;0",
            "teleport group expect=5",
            // The priest may spend half its mana on buffs after its first drink.
            "wait 20", "party mana recover 120",
            "wait 15", "party mana recover 120",
            "wait 15", "party mana recover 120"};
        script.insert(script.end(), c.steps.begin(), c.steps.end());
        script.push_back("observe");
        RegisterTest(std::string("party_mana_") + c.name, script);
    }

    RegisterTest("movement_travel_copy_survives_owner_move", {
        gmInvisible,
        needAlive,
        "monitor time > 180 => fail \"Timeout: the copied travel destination did not survive the owner moving on\"",
        "monitor time > 45 => pass \"The copied travel destination survived the owner moving on\"",
        "spawn level=1 temporary=1 login=1 group=",
        "wait 5",
        "teleport stormwind",
        "set destination stormwind",
        "copy travel target",
        "set destination elwynn",
        "set destination redridge",
        "set destination westfall",
        "set destination elwynn",
        "wait 1",
        "require travel copy",
        "observe",
        gmVisible
    });

    RegisterTest("scenario_group_skinning_wait_loot_default", {
        "monitor group size < 2 => fail \"Expected second bot in group\"",
        "monitor time > 20 => pass \"Group stayed stable during loot hold window\"",
        "monitor time > 300 => fail \"Timeout in grouped skinning scenario\"",
        "spawn level=60 temporary=1 login=1",
        "wait 5",
        "form party",
        "wait 5",
        "teleport elwynn",
        "set destination elwynn",
        "observe"
    });

    // The fastest way to a repairer starts with the hearthstone, and the bot already stands where that way begins.
    RegisterTest("movement_broken_weapon_to_repairer", {
        gmInvisible,
        needAlive,
        "monitor time > 600 => fail \"The weapon wasn't repaired, the bot is at <current position>\"",
        "monitor value uint8 lowest durability == 100 => pass \"Repaired after <time elapsed>\"",
        "require bot is level=20 class=rogue faction=alliance",
        "teleport 0;2604.5;-543.4;89.0;0",
        "break weapon",
        "observe",
        gmVisible
    });

    // Without a copper, but with something to sell: the loot pays for the repair.
    RegisterTest("movement_broken_gear_sells_loot_to_repair", {
        gmInvisible,
        needAlive,
        "monitor time > 600 => fail \"The gear wasn't repaired, the bot is at <current position>\"",
        "monitor value uint8 durability > 80 => pass \"Repaired after <time elapsed>\"",
        "require bot is level=20 class=warrior race=orc",
        "teleport 1;-600;-2550;92;0",
        "give 3301 10", // Sharp Canine, a grey one: with the leather 40 silver, and the repair takes 32
        "give 3301 10",
        "give 2319 20",
        "give 2319 20", // Medium Leather, which would do better in the auction house
        "money 0",
        "break weapon all",
        "wait 2",
        "observe",
        gmVisible
    });

    // From Dun Algaz north through the Wetlands by the road. The way went by the middle of each named area: Thelgen Rock with
    // its spiders and the gnolls of Mosshide Fen (2026-12-25).
    RegisterTest("travel_wetlands_by_road", {
        needAlive,
        "monitor straight distance to 0;-3932;-2653;30;0 < 60 => fail \"The bot went to Thelgen Rock\"",
        "monitor straight distance to 0;-3746;-2948;11;0 < 90 => fail \"The bot went to the gnolls of Mosshide Fen\"",
        "monitor straight distance to 0;-3412;-2610;20;0 < 60 => pass \"The bot took the road, after <time elapsed>\"",
        "monitor time > 300 => fail \"The bot did not get there, it is at <current position>\"",
        "require bot is level=60 class=warrior race=dwarf",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "take hearthstone",
        "teleport 0;-4065.7;-2451.5;153;0",
        "wait 2",
        "set destination 0;-3753;-852;10;0",
        "observe"
    });

    // From Theramore to Dun Morogh by the ship to Menethil. It went through the marsh for the ship of Ratchet, to take the
    // teleporter in Booty Bay that it has no transponder for (2026-12-25).
    RegisterTest("travel_sails_out_of_theramore", {
        needAlive,
        "monitor on map 0 => pass \"The bot sailed after <time elapsed>\"",
        "monitor straight distance to 1;-2900;-3870;30;0 < 700 => fail \"The bot went into the marsh, it is at <current position>\"",
        "monitor time > 500 => fail \"The bot did not sail, it is at <current position>\"",
        "require bot is level=10 class=warrior race=night_elf",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "take hearthstone",
        "teleport 1;-3619;-4471;14.3;0",
        "wait 2",
        "set destination 0;-6240;331;382.8;0",
        "observe"
    });

    // With all its gear broken, far from home, a bot goes home by hearthstone and repairs there instead of walking to the
    // nearest repairer: for an undead rogue at Sentinel Hill that is the Defias Profiteer, among the Defias in Moonbrook.
    // Iniand died 73 times on the way to repairers there (2026-12-21).
    RegisterTest("movement_broken_gear_hearths_home", {
        gmInvisible,
        needAlive,
        "monitor time > 600 => fail \"The gear wasn't repaired, the bot is at <current position>\"",
        "monitor value uint8 lowest durability == 100 => pass \"Repaired after <time elapsed>\"",
        "require bot is level=17 class=rogue race=undead",
        "teleport 0;-10546.9;1197.2;31.7;0",
        "break weapon all",
        "observe",
        gmVisible
    });

    // Without a hearthstone the nearest repairer is the Defias Profiteer, inside Moonbrook among the Defias: the bot must go
    // to another one. Iniand died 73 times there, and on the way back from the graveyard (2026-12-21).
    RegisterNamedLocation("Defias Profiteer", GuidPosition(ObjectGuid(HIGHGUID_UNIT, 1669u, 191607u), WorldPosition(0, -10957.7f, 1495.12f, 50.61f)));
    RegisterTest("movement_broken_gear_avoids_repairer_among_enemies", {
        gmInvisible,
        needAlive,
        "monitor distance to Defias Profiteer < 80 => fail \"The bot went to the Defias Profiteer\"",
        "monitor time > 300 => pass \"The bot kept away from the Defias Profiteer, it is at <current position>\"",
        "require bot is level=17 class=rogue race=undead",
        "teleport 0;-10546.9;1197.2;31.7;0",
        "do destroy 6948",
        "break weapon all",
        "observe",
        gmVisible
    });

    // Iniand at the Sepulcher: gear broken, many deaths, no hearthstone, a repairer a few yards off. It counted as level 6,
    // too low for Silverpine, and went to repairers far away instead (2026-12-21).
    RegisterTest("movement_broken_gear_after_deaths_repairs_in_town", {
        gmInvisible,
        needAlive,
        "monitor value uint8 lowest durability == 100 => pass \"Repaired after <time elapsed>\"",
        "monitor time > 180 => fail \"The gear wasn't repaired, the bot is at <current position>\"",
        "require bot is level=17 class=rogue race=undead",
        "teleport 0;506.3;1634.6;126.1;0",
        "do destroy 6948",
        "set value uint32 death count => 10",
        "break weapon all",
        "observe",
        gmVisible
    });

    // Sick from the spirit healer of Lakeshire: the bot has to stay with it, and to move on once it is well again.
    // It starts thirty yards off, as if a fight had led it away.
    RegisterNamedLocation("Lakeshire graveyard", GuidPosition(ObjectGuid(), WorldPosition(0, -9403.25f, -2037.69f, 58.37f)));
    RegisterTest("scenario_resurrection_sickness_waits", {
        gmInvisible,
        needAlive,
        "monitor distance to Lakeshire graveyard > 60 => fail \"The bot went off while still sick, after <time elapsed>\"",
        "monitor time > 120 => pass \"The bot stayed, it is at <current position>\"",
        "require bot is level=20 class=warrior faction=alliance",
        "teleport 0;-9375;-2030;60;0",
        "sickness",
        "observe",
        gmVisible
    });

    RegisterTest("scenario_resurrection_sickness_over", {
        gmInvisible,
        needAlive,
        "monitor distance to Lakeshire graveyard > 60 => pass \"The bot moved on after <time elapsed>\"",
        "monitor time > 240 => fail \"The bot never moved on, it is at <current position>\"",
        "require bot is level=20 class=warrior faction=alliance",
        "teleport 0;-9375;-2030;60;0",
        "sickness 30",
        "observe",
        gmVisible
    });

    // A seller of Coarse Thread stands thirty yards away. The quest lacks nothing else.
    RegisterNamedLocation("Abigail Shiel", GuidPosition(ObjectGuid(HIGHGUID_UNIT, 2118u, 28471u), WorldPosition(0, 2259.73f, 275.57f, 34.86f)));
    RegisterTest("scenario_buy_quest_item_with_mail_waiting", {
        gmInvisible,
        needAlive,
        "monitor value uint32 item count::2320 > 0 => pass \"The thread was bought after <time elapsed>\"",
        "monitor time > 240 => fail \"The thread wasn't bought, the bot is at <current position>\"",
        "require bot is level=12 class=warrior race=undead",
        "accept quest 375",
        "give 2876", "give 2876", "give 2876", "give 2876", "give 2876",
        "mail 2589",
        "teleport 0;2269.5;244.9;34.4;0",
        "set destination Abigail Shiel nonforced",
        "observe",
        gmVisible
    });

    // A letter that just came in must not hold up the one that has waited for hours.
    RegisterTest("scenario_collect_old_mail_behind_new", {
        gmInvisible,
        needAlive,
        "monitor value bool should get mail == true => pass \"The bot wants to collect its mail\"",
        "monitor time > 90 => fail \"The new letter kept the bot from collecting the old one\"",
        "require bot is level=12 class=warrior race=undead",
        "mail 2589 5",
        "mail 2589",
        "observe",
        gmVisible
    });

    // Jagyl stood for over half an hour on the hill above Jangolode Mine, his target a smuggler in
    // the tunnel below, 8 yards down and far round by foot. Every try to reach it counted as a step.
    RegisterTest("scenario_drop_target_below_hill", {
        needAlive,
        "monitor focus dropped => pass \"The bot gave up on the smuggler it could not reach\"",
        "monitor mob 95 is dead => pass \"The bot found its way down and killed the smuggler\"",
        "monitor time > 90 => fail \"The bot stood above the smuggler for 90 seconds, at <current position>\"",
        "require bot is level=16 class=rogue race=night_elf",
        "nc -rpg,-travel,-follow,-wander",
        "teleport 0;-9821.4;1423;36.8;0",
        "wait 3",
        "spawn mob 95 dist=1 level=12 select",
        "teleport 0;-9813.3;1421.5;44.4;3",
        "wait 2",
        "stealth self",
        "nc +stealthed",
        "co +stealthed",
        "observe"
    });

    // In stealth a bot loots nothing, and with loot to take it doesn't travel on: Jagyl and Agbimgem stood by their last kill for
    // half a minute and more (2026-12-24).
    for (bool cat : { false, true })
        RegisterTest(cat ? "loot_druid_leaves_prowl" : "loot_rogue_leaves_stealth", {
            needAlive,
            "monitor time > 5 => pass \"The bot leaves stealth for its loot\"",
            cat ? "require bot is level=24 class=druid race=night_elf" : "require bot is level=24 class=rogue race=night_elf",
            cat ? "talents 1" : "wait 1", // Feral: no other druid prowls
            "nc -rpg,-travel,-follow,-wander,-grind,-gather,-loot", // Or it empties the body before the check
            "teleport 0;-9813.3;1421.5;44.4;3",
            "wait 3",
            "spawn mob 95 dist=3 level=12 select",
            "kill focus",
            cat ? "learn 768" : "wait 1",
            cat ? "stealth self spell=768" : "wait 1",
            "wait 1",
            cat ? "require leaves stealth for loot 5215" : "require leaves stealth for loot 1784",
            "observe"
        });

    // The core's line of sight goes through the ground. A bot on the hill must not see the smugglers in
    // the mine below it and pick one of them to fight.
    RegisterTest("scenario_no_target_through_hill", {
        needAlive,
        "monitor target held => fail \"The bot picked a smuggler in the mine below it, through the hill\"",
        "monitor time > 40 => pass \"The bot left the smuggler in the mine below it alone\"",
        "require bot is level=16 class=rogue race=night_elf",
        "nc -rpg,-travel,-follow,-wander",
        "gm on",
        "teleport 0;-9821.4;1423;36.8;0",
        "wait 3",
        "spawn mob 95 dist=1 level=12",
        "teleport 0;-9813.3;1421.5;44.4;3",
        "wait 2",
        "gm off",
        "observe"
    });

    // Class quests that end in an event: here the hunter's first Taming the Beast. With a Dire Mottled Boar
    // in sight the bot has to use the Taming Rod on it and stay alive until it is tamed.
    RegisterTest("quest_event_taming_the_beast_6062", {
        needAlive,
        "monitor quest complete 6062 => pass \"The hunter tamed the boar after <time elapsed>\"",
        "monitor time > 300 => fail \"The hunter did not tame a boar, it is at <current position>\"",
        "require bot is level=10 class=hunter race=troll",
        "release pet",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "accept quest 6062",
        "gm on",
        "teleport 1;172;-4700;19;0",
        "spawn mob 3099 dist=25 level=10",
        "gm off",
        "observe"
    });

    // Quests that are done by walking into a place. From close by the bot has to find its own way there.
    struct SpotCase { std::string name; uint32 questId; int level; std::string who; std::string from; int seconds; };
    for (SpotCase const& c : std::vector<SpotCase>{
        { "quest_spot_ravenholdt_6681", 6681, 31, "class=rogue race=night_elf", "0;65;-1497;174.1;0", 240 },
        { "quest_spot_red_crystal_4811", 4811, 20, "class=warrior race=night_elf", "1;6213;-51;40.1;0", 300 },
        { "quest_spot_bashalaran_954", 954, 20, "class=priest race=night_elf", "1;6648;14;38;0", 300 },
        { "quest_spot_forgotten_pools_870", 870, 20, "class=warrior race=orc", "1;-20;-1985;93.8;0", 300 },
        { "quest_spot_how_big_a_threat_984", 984, 20, "class=warrior race=night_elf", "1;6147;316;26.7;0", 300 },
        { "quest_spot_huldar_and_miran_273", 273, 20, "class=warrior race=dwarf", "0;-5804;-3395;306;0", 300 } })
    {
        std::string const quest = std::to_string(c.questId);
        RegisterTest(c.name, {
            needAlive,
            "monitor quest complete " + quest + " => pass \"The bot got there after <time elapsed>\"",
            "monitor time > " + std::to_string(c.seconds) + " => fail \"The bot did not get there, it is at <current position>\"",
            "require bot is level=" + std::to_string(c.level) + " " + c.who,
            "nc -bg,-grind,-gather",
            "gm on",
            "accept quest " + quest,
            "money 0", // Or it goes to a trainer or for ammunition first
            "set value seconds ago manual time::class quests out of reach until => -600", // Those come first, and a new bot has them all to do
            "do doquest " + quest,
            "teleport " + c.from,
            c.questId == 273 ? "gm off" : "wait 1", // Its script passes game masters by
            "observe"
        });
    }

    // An item for a dead creature: kill Rageclaw, then use the Voodoo Charm on the body. Nobody had finished it: Aldiir stood in
    // his den for 40 hours (2026-12-24).
    RegisterTest("quest_event_druid_of_the_claw_2561", {
        needAlive,
        "monitor quest complete 2561 => pass \"Rageclaw was released after <time elapsed>\"",
        "monitor time > 420 => fail \"Rageclaw was not released, the bot is at <current position>\"",
        "require bot is level=15 class=hunter race=night_elf",
        "nc -bg,-wander,-gather",
        "accept quest 2561",
        "gm on",
        "teleport 1;9831;1494;1259;0",
        "spawn mob 7318 dist=12 level=10",
        "gm off",
        "observe"
    });

    // The troll and orc hunter's third Taming the Beast: an Armored Scorpid, with the Taming Rod for it. Level 16, as the
    // world hunter Ohjosh was when it still had not done it (2026-12-21), near the scorpids in Durotar.
    RegisterTest("quest_event_taming_the_beast_6082", {
        needAlive,
        "monitor quest complete 6082 => pass \"The hunter tamed the scorpid after <time elapsed>\"",
        "monitor time > 300 => fail \"The hunter did not tame a scorpid, it is at <current position>\"",
        "require bot is level=16 class=hunter race=troll",
        "release pet",
        "accept quest 6082",
        "teleport 1;419;-4242;27;0",
        "observe"
    });

    // The tauren hunter's third Taming the Beast: a Swoop in Mulgore. Level 14, as the world hunter Kwinkta, which used up
    // three rods there without taming one (2026-12-21).
    RegisterTest("quest_event_taming_the_beast_6088", {
        needAlive,
        "monitor quest complete 6088 => pass \"The hunter tamed the swoop after <time elapsed>\"",
        "monitor time > 300 => fail \"The hunter did not tame a swoop, it is at <current position>\"",
        "require bot is level=14 class=hunter race=tauren",
        "release pet",
        "accept quest 6088",
        "teleport 1;-2060;-152;-9;0",
        "observe"
    });

    // A hunter with Tame Beast and no pet, where every beast around is too low for a pet, goes and finds one to tame:
    // Ohjosh, level 17, quested among level 6-8 beasts near Razor Hill and never tamed (2026-12-21).
    RegisterTest("hunter_goes_to_tame_a_pet", {
        needAlive,
        "monitor has pet => pass \"The hunter tamed a pet after <time elapsed>\"",
        "monitor time > 600 => fail \"The hunter did not tame a pet, it is at <current position>\"",
        "require bot is level=17 class=hunter race=troll",
        "release pet keep spells",
        "nc -rpg,-grind",
        "teleport 1;331;-4719;13;0",
        "observe"
    });

    // The same from the top of Thunder Bluff, where Kwinkta stood: the beasts are below, down a lift (2026-12-21).
    RegisterTest("hunter_goes_to_tame_a_pet_from_thunder_bluff", {
        needAlive,
        "monitor has pet => pass \"The hunter tamed a pet after <time elapsed>\"",
        "monitor time > 600 => fail \"The hunter did not tame a pet, it is at <current position>\"",
        "require bot is level=14 class=hunter race=tauren",
        "release pet keep spells",
        "nc -rpg,-grind",
        "teleport 1;-1286.2;189.7;130.1;0",
        "observe"
    });

    // A hunter with Tame Beast and no pet, as after its class quests, tames a beast it sees: a Dire Mottled Boar
    // 25 yards off, below its level. Before 2026-12-21 bots only ever had the pet the factory handed them.
    RegisterTest("hunter_tames_a_pet", {
        needAlive,
        "monitor has pet => pass \"The hunter tamed a pet after <time elapsed>\"",
        "monitor time > 120 => fail \"The hunter did not tame a pet, it is at <current position>\"",
        "require bot is level=12 class=hunter race=troll",
        "release pet keep spells",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "gm on",
        "teleport 1;172;-4700;19;0",
        "spawn mob 3099 dist=25 level=10",
        "gm off",
        "observe"
    });

    // The same with everything a world bot does left on (travel, rpg, grinding), where Gorgug, level 18 with Tame Beast
    // and no pet, walked past boars for an hour by Miran in Loch Modan: one 40 yards off, beyond Tame Beast's 30.
    RegisterTest("hunter_tames_a_pet_while_levelling", {
        needAlive,
        "monitor has pet => pass \"The hunter tamed a pet after <time elapsed>\"",
        "monitor time > 180 => fail \"The hunter did not tame a pet, it is at <current position>\"",
        "require bot is level=18 class=hunter race=dwarf",
        "release pet keep spells",
        "gm on",
        "teleport 0;-5762;-3436;305.9;0",
        "spawn mob 1191 dist=40 level=15",
        "gm off",
        "observe"
    });

    // A tame that goes wrong: two Forest Lurkers (aggressive, level 16) on a level 18 hunter with no pet. It breaks off
    // Tame Beast when the second joins in or its health runs low, and fights; before, it went on channelling and died.
    RegisterTest("hunter_breaks_off_tame_in_danger", {
        needAlive,
        "monitor time > 120 => pass \"The hunter is alive after <time elapsed>\"",
        "require bot is level=18 class=hunter race=dwarf",
        "release pet keep spells",
        "nc -travel,-rpg",
        "gm on",
        "teleport 0;-5373;-2800;359.6;0",
        "spawn mob 1195 dist=12 level=16",
        "spawn mob 1195 dist=14 level=16",
        "gm off",
        "observe"
    });

    // Kravoz's imp stood by (2026-12-25): passive, as a pull that was cut short had left it, and in Phase Shift.
    RegisterTest("warlock_imp_fights_after_cut_short_pull", {
        needAlive,
        "monitor pet fights => pass \"The imp fights after <time elapsed>\"",
        "monitor time > 90 => fail \"The imp stood by\"",
        "require bot is level=20 class=warlock race=orc",
        "nc -bg,-travel,-rpg,-wander",
        "summon pet 416 passive",
        "gm on",
        "teleport 1;172;-4700;19;0",
        "spawn mob 3099 dist=25 level=17",
        "gm off",
        "observe"
    });

    // With a soul shard at hand the voidwalker comes first, also while the mana for it is still coming back: at 40% there
    // was enough for the imp only, and that then stayed (Kravoz, 2026-12-25).
    RegisterTest("warlock_waits_for_mana_for_voidwalker", {
        needAlive,
        "monitor demon out 1860 => pass \"The voidwalker is out after <time elapsed>\"",
        "monitor demon out 416 => fail \"The warlock settled for the imp\"",
        "monitor time > 180 => fail \"The warlock has no demon\"",
        "require bot is level=20 class=warlock race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "learn 697", "give 6265",
        "teleport 1;172;-4700;19;0",
        "release pet keep spells",
        "set mana 40",
        "observe"
    });

    // Back from the dead at half its mana, a warlock gets its demon back before it goes on.
    RegisterTest("warlock_summons_after_resurrection", {
        gmInvisible,
        "monitor demon out 1860 => pass \"The voidwalker is out after <time elapsed>\"",
        "monitor time > 150 => fail \"The warlock has no demon, it is at <current position>\"",
        "require bot is level=20 class=warlock race=orc",
        "nc -bg",
        "learn 697", "give 6265 3", "give 4541 20", "give 1179 20",
        "teleport 1;-600;-2550;92;0",
        "release pet keep spells",
        "ghost 1;-600;-2570;92;0",
        "observe",
        gmVisible
    });

    // Low on health or mana after a fight, a bot eats and drinks before it loots (the user's wish, 2026-12-26).
    for (std::string const& kind : { std::string("warrior"), std::string("mage") })
        RegisterTest("loot_after_meal_" + kind, {
            needAlive,
            "monitor loots weak 74 => fail \"The bot looted before it had recovered, after <time elapsed>\"",
            "monitor spawned mob looted => pass \"The bot recovered and then looted after <time elapsed>\"",
            "monitor time > 160 => fail \"The bot did not loot\"",
            "require bot is level=20 class=" + kind + (kind == "mage" ? " race=troll" : " race=orc"),
            "nc -bg,-travel,-rpg,-grind,-wander",
            "give 4541 20", "give 1179 20", "give 2136 20", "give 1114 20", // The last two are a mage's own
            kind == "mage" ? "teleport 1;-600;-2550;92;0" : "teleport 1;172;-4700;19;0", // Apart: they took each other's kills
            "wait 3",
            "spawn mob 97 dist=5 level=13 hp=" + std::string(kind == "mage" ? "2" : "4"),
            "nc +grind",
            "wait 4",
            kind == "mage" ? "set mana 35" : "wound 30",
            "observe"
        });

    // With an errand to run, and woken from its rest by whatever it is, a bot finishes its drink: Bribalneth drank, turned into
    // a wolf, drank and turned into a wolf again on the same spot (2026-12-29).
    RegisterTest("rest_shaman_finishes_drink", {
        needAlive,
        "monitor time > 90 => fail \"The shaman did not drink\"",
        "require bot is level=35 class=shaman race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;172;-4700;19;0",
        "take food",
        "give 1708 20",
        "wait 25", // For its buffs
        "set destination 1;-600;-4200;41;0",
        "set mana 50",
        "wake after 5", // At about 70%
        "monitor value uint8 mana::self target > 84 => pass \"The shaman drank enough after <time elapsed>\"",
        "monitor has aura 2645 => fail \"The shaman got up as a wolf after <time elapsed>\"",
        "wait 1", // It thinks about drinking once a second
        "nc +travel",
        "observe"
    });

    // The same without anything to drink: it sat down below a quarter of its mana, got up at a quarter, and the wolf cost it more (Uhgo).
    RegisterTest("rest_shaman_without_water", {
        needAlive,
        "monitor time > 120 => fail \"The shaman did not recover\"",
        "require bot is level=20 class=shaman race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;172;-4700;19;0",
        "wait 25", // For its buffs
        "take item 159", "take item 1179", "take item 1205",
        "set destination 1;-600;-4200;41;0",
        "monitor value uint8 mana::self target > 45 => pass \"The shaman recovered after <time elapsed>\"",
        "set mana 15",
        "wait 3", // It thinks about drinking every two seconds
        "monitor has aura 2645 => fail \"The shaman got up as a wolf after <time elapsed>\"",
        "nc +travel",
        "observe"
    });

    // A corpse where every path ends a few yards short, among the Kal'ai Ruins: leave it.
    RegisterTest("loot_out_of_reach_in_ruins", {
        needAlive,
        "monitor loot given up => pass \"The bot left the loot after <time elapsed>\"",
        "monitor spawned mob looted => fail \"The bot got at the loot after <time elapsed>, so this shows nothing\"",
        "monitor time > 90 => fail \"The bot is still at it, at <current position>\"",
        "require bot is level=45 class=warrior race=tauren",
        "nc -bg,-travel,-rpg,-grind,-wander,-gather",
        "teleport 0;-12158.4;56.27;0.48;0",
        "wait 3",
        "spawn mob 4458 still xp corpse=-12161.5;51;0.2",
        "observe"
    });

    // The Worn Chest of Raene's Cleansing opens to the Wooden Key only, which the ancients around it drop. Five bots stood at the
    // chest without it (2026-12-31).
    RegisterTest("quest_locked_chest_key_first", {
        needAlive,
        "monitor spawned mob looted => pass \"The bot hunted and looted what drops the key after <time elapsed>\"",
        "monitor time > 180 => fail \"The bot did not go for the key, it is at <current position>\"",
        "require bot is level=29 class=hunter race=night_elf",
        "nc -bg,-travel", // No errand to town first
        "money 0",
        "accept quest 1026",
        "teleport 1;3313;-1437;175;0", "spawn mob 3919 dist=25", // The others hunt the few there are
        "do doquest 1026", "wait 3", "do action request quest travel target", "nc +travel",
        "observe"
    });

    RegisterTest("quest_locked_chest_with_key", {
        needAlive,
        "monitor has item 5464 => pass \"The bot opened the chest after <time elapsed>\"",
        "monitor time > 240 => fail \"The bot did not open the chest, it is at <current position>\"",
        "require bot is level=29 class=hunter race=night_elf",
        "nc -bg,-travel", // No errand to town first
        "money 0",
        "accept quest 1026",
        "give 5475",
        "teleport 1;3340;-1420;176;0",
        "wait 3", "do action request quest travel target", "nc +travel",
        "observe"
    });

    // Keeper Ordanus at the top of his tree house: the ramp up from the ground was cut in two in the navigation mesh, and none of
    // 27 bots had ever got to him (2026-12-31).
    RegisterTest("movement_up_to_ordanus", {
        gmInvisible,
        "monitor bot dead => abort \"Bot died test interupted\"",
        "monitor straight distance to 1;2698.6;-1878.4;234.4;0 < 8 => pass \"The bot got up after <time elapsed>\"",
        "monitor time > 240 => fail \"The bot did not get up, it is at <current position>\"",
        "require bot is level=60 race=tauren",
        "nc -bg,-rpg,-grind,-wander,-travel",
        "teleport 1;2620;-1850;190;0",
        "wait 3",
        "set destination 1;2698.6;-1878.4;234.4;0",
        "observe",
        gmVisible
    });

    // A creature that gives no experience is left alone, one that does is not: Slimeshell Makrura (18 to 19) for a bot of 28 and of 20.
    for (bool const gives : { false, true })
        RegisterTest(gives ? "grind_attacks_what_gives_experience" : "grind_leaves_what_gives_no_experience", {
            needAlive,
            std::string("monitor spawned mob looted => ") + (gives ? "pass" : "fail") + " \"The bot killed the creature after <time elapsed>\"",
            std::string("monitor time > 60 => ") + (gives ? "fail" : "pass") + " \"The bot left the creature alone\"",
            std::string("require bot is level=") + (gives ? "20" : "28") + " class=warrior race=orc",
            "nc -bg,-travel,-rpg,-wander,-gather,-grind",
            gives ? "teleport 1;172;-4700;19;0" : "teleport 1;-6360;-3960;-58.5;0",
            "wait 3",
            "spawn mob 6020 dist=12 level=18 xp still",
            "nc +grind",
            "observe"
        });

    // The cloth lies there with one bandit in three. A paladin with bandages left it, since it had cloth for those down as something to
    // keep, and one with little room in its bags took nothing it had no stack of.
    for (std::string const kind : { "", "_with_bandages", "_with_full_bags" })
        RegisterTest("loot_quest_cloth" + kind, [kind]
        {
            std::vector<std::string> steps = { needAlive,
                "monitor has item 2589 > 0 => pass \"The paladin has the cloth after <time elapsed>\"",
                "monitor time > 60 => fail \"The paladin took no cloth\"",
                "require bot is level=20 class=paladin race=human",
                "nc -bg,-travel,-rpg,-wander,-gather,-grind",
                kind.empty() ? "teleport 1;-600;-2550;92;0" : kind == "_with_bandages" ? "teleport 1;3313;-1437;175;0" : "teleport 1;-6360;-3960;-58.5;0",
                "accept quest 1642", "complete quest 1642", "reward quest 1642",
                "accept quest 1643", "complete quest 1643", "reward quest 1643",
                "accept quest 1644" };
            if (kind == "_with_bandages")
                steps.insert(steps.end(), { "learn 3273", "learn 3275", "give 1251 20" });
            if (kind == "_with_full_bags")
                steps.push_back("give 5956 65"); // Blacksmith Hammers, which don't stack
            steps.push_back("wait 3");
            for (int i = 0; i < 16; i++)
            {
                steps.push_back("spawn mob 116 dist=" + std::to_string(4 + i % 4) + " level=6 hp=1 aggro");
                if (i % 4 == 3)
                    steps.push_back("wait 18");
            }
            steps.push_back("observe");
            return steps;
        }());

    // The cloth of The Tome of Divinity: from bandits, not from the wolves of which one in 5000 has some.
    for (bool const bandit : { false, true })
        RegisterTest(bandit ? "grind_quest_cloth_from_bandit" : "grind_quest_cloth_not_from_wolf", {
            needAlive,
            std::string("monitor spawned mob looted => ") + (bandit ? "pass" : "fail") + " \"The paladin killed it after <time elapsed>\"",
            std::string("monitor time > 60 => ") + (bandit ? "fail" : "pass") + " \"The paladin left it alone\"",
            "require bot is level=20 class=paladin race=human",
            "nc -bg,-travel,-rpg,-wander,-gather,-grind",
            bandit ? "teleport 1;-600;-2550;92;0" : "teleport 1;3313;-1437;175;0",
            "accept quest 1642", "complete quest 1642", "reward quest 1642",
            "accept quest 1643", "complete quest 1643", "reward quest 1643",
            "accept quest 1644",
            "wait 3",
            std::string("spawn mob ") + (bandit ? "116" : "525") + " dist=12 level=6 xp still",
            "nc +grind",
            "observe"
        });

    // High spots with no way up or down for the navigation mesh. In Westfall Mastal stood for half an hour while a smuggler
    // threw knives at it, the ground is five yards below; in Thousand Needles Bernok did, ten yards up.
    for (bool const needles : { false, true })
        RegisterTest(needles ? "bot_jumps_off_high_ledge_to_enemy" : "bot_jumps_off_ledge_to_enemy", {
        needAlive,
        "monitor all spawned dead => pass \"The paladin got down and killed it after <time elapsed>\"",
        "monitor time > 120 => fail \"The paladin stayed on its ledge\"",
        "require bot is level=20 class=paladin race=human",
        "nc -bg,-travel,-rpg,-wander,-gather,-grind",
        needles ? "teleport 1;-5106.5;-2237.9;-39.5;0" : "teleport 0;-9869.54;1320.16;49.14;0",
        "wait 3",
        "spawn mob 95 dist=14 level=11 aggro",
        "observe"
    });

    // One in good health loots at once.
    RegisterTest("loot_at_once_when_healthy", {
        needAlive,
        "monitor spawned mob looted => pass \"The bot looted after <time elapsed>\"",
        "monitor time > 60 => fail \"The bot did not loot at once\"",
        "require bot is level=20 race=troll class=warrior",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "give 4541 20", "give 1179 20",
        "teleport 1;-6360;-3960;-58.5;0",
        "wait 3",
        "spawn mob 97 dist=5 level=13 hp=2",
        "nc +grind",
        "observe"
    });

    // Without a soul shard there is no voidwalker (free by the item cheat until 2026-12-26), but the imp costs none.
    RegisterTest("warlock_without_shard_takes_imp", {
        needAlive,
        "monitor demon out 416 => pass \"The imp is out after <time elapsed>\"",
        "monitor demon out 1860 => fail \"The voidwalker is out without a shard\"",
        "monitor time > 180 => fail \"The warlock has no demon\"",
        "require bot is level=20 class=warlock race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "learn 697", "take item 6265",
        "teleport 1;172;-4700;19;0",
        "release pet keep spells",
        "observe"
    });

    // A warlock out of shards drains one from a creature it kills, and changes its imp for the voidwalker with it: that shard is spent.
    RegisterTest("warlock_drains_shard_for_voidwalker", {
        needAlive,
        "monitor demon out 1860 => pass \"The voidwalker is out after <time elapsed>\"",
        "monitor time > 200 => fail \"The warlock has no voidwalker\"",
        "require bot is level=20 class=warlock race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "learn 697", "learn 1120", "take item 6265", "give 4541 20", "give 1179 20",
        "teleport 1;172;-4700;19;0",
        "wait 40",
        "spawn mob 3275 dist=20 level=18",
        "nc +grind",
        "observe"
    });

    // Sharptalon's Claw starts the quest and is what it asks for. It does not drop again: a bot killed Sharptalon 105 times
    // (2026-12-28). Washte Pawne's Feather is the same, and needs no other quest first.
    RegisterTest("quest_keeps_starting_item", {
        needAlive,
        "monitor quest complete 885 => pass \"The bot took the quest and still has the feather, after <time elapsed>\"",
        "monitor time > 20 => fail \"The bot has not got what the quest asks for\"",
        "require bot is level=34 class=warlock race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander,-quest",
        "teleport 1;172;-4700;19;0",
        "give 5103",
        "do action use random quest item",
        "observe"
    });

    // The voidwalker takes the shard.
    RegisterTest("warlock_pays_shard", {
        needAlive,
        "require bot is level=20 class=warlock race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "learn 697", "take item 6265", "give 6265",
        "monitor has item 6265 < 1 => pass \"The shard is spent after <time elapsed>\"",
        "monitor time > 120 => fail \"The warlock still has its shard\"",
        "teleport 1;172;-4700;19;0",
        "release pet keep spells",
        "observe"
    });

    // A rogue that knows Poisons brews from what it has and puts the poison on. Without any it has none (free until 2026-12-26).
    RegisterTest("rogue_brews_poison", {
        needAlive,
        "monitor has item 6947 > 3 => pass \"The rogue brewed its poison after <time elapsed>\"",
        "monitor time > 120 => fail \"The rogue has not brewed\"",
        "require bot is level=22 class=rogue race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "learn 2842",
        "take item 6947", "give 2928 10", "give 3371 10",
        "teleport 1;172;-4700;19;0",
        "observe"
    });

    RegisterTest("rogue_applies_own_poison", {
        needAlive,
        "monitor has item 6947 < 9 => pass \"The rogue poisoned both weapons after <time elapsed>\"",
        "monitor time > 120 => fail \"The rogue has not used its poison\"",
        "require bot is level=22 class=rogue race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "teleport 1;172;-4700;19;0",
        "give 6947 10",
        "observe"
    });

    // Poison goes on standing and on foot only. Agbimgem tried it for 17 minutes after a meal (2026-12-31).
    RegisterTest("rogue_stands_up_for_poison", {
        needAlive,
        "monitor has item 6947 < 9 => pass \"The rogue poisoned both weapons after <time elapsed>\"",
        "monitor time > 60 => fail \"The rogue has not used its poison\"",
        "require bot is level=22 class=rogue race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "take item 6947",
        "teleport 1;3313;-1437;175;0",
        "give 4599 10",
        "wound 40",
        "wait 10",
        "give 6947 10",
        "observe"
    });

    // In the saddle it rides on, and leaves the poison for later. Onjain sat on a raptor in Grom'gol, trying.
    RegisterTest("rogue_rides_on_without_poison", {
        needAlive,
        "monitor arrived 1;-1081;-3478;63.6;0 < 20 => pass \"The rogue rode on and arrived after <time elapsed>\"",
        "monitor time > 300 => fail \"The rogue has not arrived, it is at <current position>\"",
        "require bot is level=40 class=rogue race=orc",
        "nc -bg,-rpg,-grind,-wander,-loot,-gather",
        "co -solo pull",
        "take item 6947", "take item 6949", "take item 6950",
        "teleport 1;-600;-2550;92;0",
        "wait 3",
        "set destination 1;-1081;-3478;63.6;0",
        "wait 12",
        "give 6947 10",
        "observe"
    });

    // Blind takes a Blinding Powder (free until 2026-12-29). It counts as ranged for its chance to hit, and so took an arrow as well.
    RegisterTest("rogue_blind_takes_powder", {
        needAlive,
        "monitor has item 2515 < 200 => fail \"Blind took an arrow\"",
        "monitor has item 5530 < 5 => pass \"The rogue cast Blind with a powder, after <time elapsed>\"",
        "monitor time > 45 => fail \"The rogue still has all its powder\"",
        "require bot is level=40 class=rogue race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "co -solo pull",
        "take ranged", "take ammo", "take item 5530",
        "learn 264", "learn 2094",
        "equip 2507",
        "do action equip upgrades",
        "give 2515 200",
        "teleport 1;172;-4700;19;0",
        "wait 5",
        "require equip ranged=2507",
        "spawn mob 95 dist=3 level=40 aggro",
        "wait 2",
        "do refused action blind",
        "give 5530 5",
        "do soon action blind",
        "observe"
    });

    // Three powders from a Fadeleaf, and no more than it needs: the second leaf brings it to six, the third stays a leaf.
    RegisterTest("rogue_makes_blinding_powder", {
        needAlive,
        "monitor has item 5530 > 6 => fail \"The rogue made more powder than it needs\"",
        "monitor has item 3818 < 1 => fail \"The rogue used up all its Fadeleaf\"",
        "monitor time > 60 => fail \"The rogue has not made its powder\"",
        "require bot is level=35 class=rogue race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "learn 2842", "learn 2094", "learn 6510",
        "take item 5530", "take item 6947", "take item 6949", "give 3818 3",
        "teleport 1;172;-4700;19;0",
        "wait 40",
        "monitor has item 5530 > 5 => pass \"The rogue made its powder after <time elapsed>\"",
        "observe"
    });

    // Out of poison and in a town whose vendor sells what it takes: it buys that, brews, and has the poison.
    RegisterTest("rogue_shops_for_poison", {
        needAlive,
        "monitor has item 6947 > 9 => pass \"The rogue has a stock of poison after <time elapsed>\"",
        "monitor time > 300 => fail \"The rogue has no stock of poison, it is at <current position>\"",
        "require bot is level=22 class=rogue race=orc",
        "learn 2842",
        "take ranged", "take ammo",
        "money 50000",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;-455;-2650;96;0",
        "wait 35",
        "nc +travel,+rpg",
        "observe"
    });

    // Riding, and the mount to go with it, near the trainer of its own people. A second case has the slow mount already.
    struct MountCase { std::string name, who, place, money, speed; std::vector<std::string> has; };
    for (MountCase const& c : std::vector<MountCase>{
        { "troll_40", "level=40 class=mage race=troll", "1;-800;-4900;21;0", "450000", "50", {} },
        { "human_40", "level=40 class=mage race=human", "0;-9465;-1370;47;0", "450000", "50", {} },
        { "undead_40", "level=40 class=mage race=undead", "0;2250;290;35;0", "450000", "50", {} },
        { "troll_60", "level=60 class=mage race=troll", "1;-800;-4900;21;0", "1500000", "90", { "learn 33388", "give 8588" } } })
    {
        std::vector<std::string> script = {
            needAlive,
            "monitor value uint32 max mount speed > " + c.speed + " => pass \"The bot has its mount after <time elapsed>\"",
            "monitor time > 900 => fail \"The bot has no mount, it is at <current position>\"",
            "require bot is " + c.who,
            "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
            "unlearn mounts", "money " + c.money };
        script.insert(script.end(), c.has.begin(), c.has.end());
        for (std::string const& step : { std::string("teleport ") + c.place, std::string("wait 35"), std::string("nc +travel,+rpg"), std::string("observe") })
            script.push_back(step);
        RegisterTest("shops_for_mount_" + c.name, script);
    }

    // Enchanting takes materials and a rod since 2026-12-28; until then bots had both for free and hoarded the dust.
    // Bots roll dice for these chores, about once in two minutes: hence the long waits.
    struct EnchantCase { std::string name; std::vector<std::string> monitors, gives; };
    for (EnchantCase const& c : std::vector<EnchantCase>{
        { "makes_rod", { "monitor has item 6218 > 0 => pass \"The bot made its rod after <time elapsed>\"",
            "monitor time > 90 => fail \"The bot did not make a rod\"" }, { "give 6217", "give 10940 1", "give 10938 1" } },
        { "pays_with_dust", { "monitor has item 10940 < 5 => pass \"The bot paid for its enchant after <time elapsed>\"",
            "monitor time > 500 => fail \"The bot has not used any dust\"" }, { "give 6218", "give 10940 5" } },
        { "needs_rod", { "monitor has item 10940 < 5 => fail \"The bot enchanted without a rod\"",
            "monitor time > 300 => pass \"The bot enchanted nothing without a rod\"" }, { "give 10940 5" } },
        { "disenchants_for_dust", { "monitor has item 14090 < 1 => pass \"The bot disenchanted the britches after <time elapsed>\"",
            "monitor time > 500 => fail \"The bot kept the britches although it has no dust\"" }, { "give 6218", "give 14090" } },
        { "keeps_armor_with_enough_dust", { "monitor has item 14090 < 1 => fail \"The bot disenchanted without a need\"",
            "monitor time > 300 => pass \"The bot kept the britches to sell\"" },
            { "give 6218", "give 10940 60", "give 10938 20", "give 10939 20", "give 10978 10", "give 14090" } },
        { "keeps_dear_weapon", { "monitor has item 4437 < 1 => fail \"The bot disenchanted a staff worth more than its dust\"",
            "monitor time > 300 => pass \"The bot kept the staff to sell\"" }, { "give 6218", "give 4437" } } })
    {
        std::vector<std::string> script = { needAlive };
        script.insert(script.end(), c.monitors.begin(), c.monitors.end());
        for (std::string const& step : { "require bot is level=20 class=warrior race=orc", "nc -bg,-travel,-rpg,-grind,-wander", "learn 7411", "learn 7420",
            "take item 6217", "take item 6218", "take item 10940", "take item 10938" })
            script.push_back(step);
        script.insert(script.end(), c.gives.begin(), c.gives.end());
        script.push_back("teleport 1;172;-4700;19;0");
        script.push_back("observe");
        RegisterTest("enchanter_" + c.name, script);
    }

    // With the materials but no rod, in a town where somebody sells the plain one.
    RegisterTest("enchanter_shops_for_rod", {
        needAlive,
        "monitor has item 6218 > 0 => pass \"The bot bought a rod and runed it after <time elapsed>\"",
        "monitor time > 300 => fail \"The bot has no rod, it is at <current position>\"",
        "require bot is level=20 class=warrior race=orc",
        "learn 7411",
        "take item 6217", "take item 6218", "give 10940 1", "give 10938 1",
        "take ranged", "take ammo", "give 4541 20", "give 4542 20",
        "money 50000",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;-440;-2600;96;0",
        "wait 35",
        "nc +travel,+rpg",
        "observe"
    });

    // More dust than it has a use for goes to the auction house, and what it has a use for stays.
    RegisterTest("enchanter_auctions_spare_dust", {
        needAlive,
        "monitor has item 10940 < 20 => fail \"The bot sold the dust it needs\"",
        "monitor time > 60 => fail \"The bot kept all its dust\"",
        "require bot is level=20 class=warrior race=orc",
        "money 50000",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "learn 7411",
        "take item 10940", "give 6218", "give 10940 60",
        "teleport 1;1688.5;-4461;20.2;4.9",
        "wait 5",
        "do ah vendor",
        "wait 5",
        "monitor has item 10940 < 60 => pass \"The bot put spare dust up for auction\"",
        "observe"
    });

    // A newly tamed pet is unhappy: the hunter feeds it from its bags with Feed Pet (no free happiness since 2026-12-21).
    RegisterTest("hunter_feeds_its_pet", {
        needAlive,
        "monitor pet fed => pass \"The hunter fed its pet after <time elapsed>\"",
        "monitor time > 180 => fail \"The hunter did not feed its pet, it is at <current position>\"",
        "require bot is level=12 class=hunter race=troll",
        "release pet keep spells",
        "give 2287", "give 2287", "give 2287",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "gm on",
        "teleport 1;172;-4700;19;0",
        "spawn mob 3099 dist=25 level=10",
        "gm off",
        "observe"
    });

    // A hunter whose pet has no food in the bags buys some from the innkeeper (Haunch of Meat and others).
    RegisterNamedLocation("Innkeeper Grosk", GuidPosition(ObjectGuid(HIGHGUID_UNIT, 6928u, 7671u), WorldPosition(1, 340.4f, -4686.3f, 16.5f)));
    RegisterTest("hunter_buys_pet_food", {
        needAlive,
        "monitor has item 117 > 0 => pass \"The hunter bought food for its pet after <time elapsed>\"",
        "monitor has item 2287 > 0 => pass \"The hunter bought food for its pet after <time elapsed>\"",
        "monitor has item 4540 > 0 => pass \"The hunter bought food for its pet after <time elapsed>\"",
        "monitor has item 4541 > 0 => pass \"The hunter bought food for its pet after <time elapsed>\"",
        "monitor has item 4536 > 0 => pass \"The hunter bought food for its pet after <time elapsed>\"",
        "monitor has item 4537 > 0 => pass \"The hunter bought food for its pet after <time elapsed>\"",
        "monitor has item 2070 > 0 => pass \"The hunter bought food for its pet after <time elapsed>\"",
        "monitor has item 414 > 0 => pass \"The hunter bought food for its pet after <time elapsed>\"",
        "monitor has item 4604 > 0 => pass \"The hunter bought food for its pet after <time elapsed>\"",
        "monitor has item 4605 > 0 => pass \"The hunter bought food for its pet after <time elapsed>\"",
        "monitor time > 240 => fail \"The hunter bought no food for its pet, it is at <current position>\"",
        "require bot is level=12 class=hunter race=troll",
        "release pet keep spells",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "gm on",
        "teleport 1;172;-4700;19;0",
        "spawn mob 3099 dist=25 level=10",
        "gm off",
        "wait 45",
        "nc +travel,+rpg,-loot,-gather",
        "set destination Innkeeper Grosk nonforced",
        "observe"
    });

    // A hunter whose pet has no food in the bags goes to a vendor that sells some by itself (no destination given).
    RegisterTest("hunter_goes_for_pet_food", {
        needAlive,
        "monitor has item 117 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 2287 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 4540 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 4541 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 4536 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 4537 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 2070 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 414 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 4604 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 4605 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 4592 > 0 => pass \"The hunter went and bought food for both after <time elapsed>\"",
        "monitor has item 21072 > 0 => pass \"The hunter went and bought food for both after <time elapsed>\"",
        "monitor time > 300 => fail \"The hunter bought no food for its pet, it is at <current position>\"",
        "require bot is level=12 class=hunter race=troll",
        "take food", // it is created with some, which its pet may eat
        "release pet keep spells",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "gm on",
        "teleport 1;172;-4700;19;0",
        "spawn mob 3099 dist=25 level=10",
        "gm off",
        "wait 45",
        "nc +travel,+rpg,-loot,-gather",
        "observe"
    });

    // The same on little money: 15 silver, which a bot keeps for travel and ammo, leaves nothing for consumables. Pet food
    // comes out of the ammo budget instead (2026-12-21): Onnu stood at the Thelsamar baker with 30 silver and a
    // starving pet, as its unlearned spells took the rest.
    RegisterTest("hunter_goes_for_pet_food_on_little_money", {
        needAlive,
        "monitor has item 117 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 2287 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 4540 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 4541 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 4536 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 4537 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 2070 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 414 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 4604 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor has item 4605 > 0 => pass \"The hunter went and bought food for its pet after <time elapsed>\"",
        "monitor time > 300 => fail \"The hunter bought no food for its pet, it is at <current position>\"",
        "require bot is level=12 class=hunter race=troll",
        "release pet keep spells",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "gm on",
        "teleport 1;172;-4700;19;0",
        "spawn mob 3099 dist=25 level=10",
        "gm off",
        "wait 45",
        "money 1500",
        "nc +travel,+rpg,-loot,-gather",
        "observe"
    });

    // A class quest waiting at its giver comes first too: Training the Beast, which teaches Feed Pet, at Thotar in Razor
    // Hill, for a hunter questing at the Crossroads (Kronurn left it there for hours).
    RegisterTest("quest_class_first_pick_up_training_the_beast_6081", {
        needAlive,
        "monitor quest active 6081 => pass \"The hunter picked up Training the Beast after <time elapsed>\"",
        "monitor time > 900 => fail \"The hunter did not pick up Training the Beast, it is at <current position>\"",
        "require bot is level=16 class=hunter race=orc",
        "release pet",
        "accept quest 6062", "complete quest 6062", "reward quest 6062",
        "accept quest 6083", "complete quest 6083", "reward quest 6083",
        "accept quest 6082", "complete quest 6082", "reward quest 6082",
        "nc -bg",
        "teleport 1;-450;-2650;96;0",
        "observe"
    });

    // A lone bot does not go into a dungeon to hand in a dungeon quest. Searching for the Lost Satchel is handed in at
    // Maur Grimtotem's body in Ragefire Chasm; until 2026-12-21 the check was the wrong way round, and bots went in
    // alone and died.
    RegisterTest("no_solo_dungeon_hand_in_ragefire", {
        needAlive,
        "monitor on map 389 => fail \"The bot went into Ragefire Chasm alone after <time elapsed>\"",
        "monitor time > 150 => pass \"The bot stayed out of Ragefire Chasm\"",
        "require bot is level=16 class=warrior race=orc",
        "accept quest 5722",
        "complete quest 5722",
        "nc -grind,-wander",
        "teleport 1;1813;-4413;-16;0",
        "observe"
    });

    // The druid's Great Bear Spirit: the event is a chain of gossip options on the spirit in Moonglade.
    RegisterTest("quest_event_great_bear_spirit_5930", {
        needAlive,
        "monitor quest complete 5930 => pass \"The druid talked to the spirit after <time elapsed>\"",
        "monitor time > 180 => fail \"The druid did not finish talking to the spirit, it is at <current position>\"",
        "require bot is level=10 class=druid race=tauren",
        "nc -bg",
        "accept quest 5930",
        "teleport 1;8048;-2290;498;0",
        "observe"
    });

    // Rogues of the Horde learn poisons at the end of a chain that begins with a salute. Until 2026-12-26 none got past it.
    RegisterTest("quest_event_shattered_salute_2460", {
        needAlive,
        "monitor quest complete 2460 => pass \"The rogue saluted after <time elapsed>\"",
        "monitor time > 180 => fail \"The rogue did not salute, it is at <current position>\"",
        "require bot is level=20 class=rogue race=orc",
        "nc -bg",
        "take ranged",
        "money 0",
        "accept quest 2460",
        "teleport 1;1768;-4290;8;0",
        "observe"
    });

    // The cure for the Touch of Zanzil. Doc Mixilpixil wants the rogue to lie down, soon after it took the quest: by the time these
    // come to him he waits for nobody, and they have to take it again.
    RegisterTest("quest_event_touch_of_zanzil_2608", {
        needAlive,
        "monitor quest complete 2608 => pass \"The rogue was examined after <time elapsed>\"",
        "monitor time > 600 => fail \"The rogue was not examined, it is at <current position>\"",
        "require bot is level=24 class=rogue race=human",
        "nc -bg,-grind,-gather",
        "take ranged",
        "money 0",
        "reward quest 2607",
        "accept quest 2608",
        "do doquest 2608", // It has other class quests to do
        "teleport 0;-8800;345;95.2;0",
        "observe"
    });

    // Objects out in the wild that nobody had ever handed in at (2026-12-28). At this level the locals can't stop the bot.
    struct WildHandIn { std::string quest, before, title, race, position; };
    for (auto const& hand : {
        WildHandIn{ "465", "464", "Nek'rosh's Gambit at the Dragonmaw Catapult", "human", "0;-3441.4;-2354.8;52.5;0" },
        WildHandIn{ "248", "94", "Looking Further at the Empty Jar", "human", "0;-9295;-2944;165.5;0" },
        WildHandIn{ "136", "", "Captain Sander's Hidden Treasure at the Footlocker", "human", "0;-10517;2110;3.7;0" },
        WildHandIn{ "1437", "", "Vahlarriel's Search at the Malem Chest", "human", "1;-112.2;1682.8;92.8;0" } })
    {
        std::vector<std::string> steps = {
            needAlive,
            "monitor time > 300 => fail \"" + hand.title + " isn't handed in, the bot is at <current position>\"",
            "require bot is level=45 class=paladin race=" + hand.race,
            "nc -bg,-grind,-gather",
            "take ranged",
            "money 0" };
        if (!hand.before.empty())
            steps.push_back("reward quest " + hand.before);
        steps.insert(steps.end(), {
            "accept quest " + hand.quest,
            "monitor quest rewarded " + hand.quest + " => pass \"" + hand.title + " is handed in after <time elapsed>\"",
            "do doquest " + hand.quest,
            "teleport " + hand.position,
            "observe" });
        RegisterTest("quest_handed_in_in_the_wild_" + hand.quest, steps);
    }

    // A finished quest for somebody in a town whose zone is rated above the bot: it stayed in the log (2026-12-28).
    RegisterTest("quest_trip_to_town_of_higher_zone_145", {
        needAlive,
        "require bot is level=20 class=paladin race=human",
        "nc -bg,-travel,-grind,-wander,-gather",
        "reward quest 144",
        "accept quest 145", // Messenger to Darkshire
        "teleport 0;-10273;-1164;24;4",
        "wait 3",
        "require hand-in trip for quest 145"
    });

    // The Sealed Crate in Stormwind always stands open, and bots only used what is closed: 26 of them waited there with a finished quest.
    RegisterTest("quest_handed_in_at_open_crate_72", {
        needAlive,
        "monitor time > 180 => fail \"The Legend of Stalvan isn't handed in, the bot is at <current position>\"",
        "require bot is level=28 class=paladin race=human",
        "nc -bg,-grind,-gather",
        "take ranged",
        "money 0",
        "reward quest 70",
        "accept quest 72",
        "monitor quest rewarded 72 => pass \"The Legend of Stalvan is handed in after <time elapsed>\"",
        "teleport 0;-8822;971;100.5;0",
        "do doquest 72",
        "observe"
    });

    // What a quest wants is kept until it is handed in, also when nothing more is missing.
    RegisterTest("quest_items_kept_for_hand_in_2609", {
        needAlive,
        "monitor time > 20 => pass \"The rogue kept them\"",
        "require bot is level=24 class=rogue race=human",
        "nc -bg,-travel,-rpg,-wander,-grind,-gather",
        "reward quest 2607",
        "reward quest 2608",
        "accept quest 2609",
        "give 3421",
        "give 3372",
        "give 8431",
        "give 4371",
        "monitor has item 4371 < 1 => fail \"The rogue sold its Bronze Tube\"",
        "monitor has item 3421 < 1 => fail \"The rogue sold its flowers\"",
        "teleport 0;-8342;638;95.4;0", // Billibub Cogspinner
        "wait 3",
        "do sell vendor",
        "observe"
    });

    // And the Bronze Tube nobody has more than two of: four rogues had all but that (2026-12-27).
    RegisterTest("quest_buys_scarce_bronze_tube_2609", {
        needAlive,
        "monitor has item 4371 > 0 => pass \"The rogue has the tube after <time elapsed>\"",
        "monitor time > 600 => fail \"The rogue has no tube, it is at <current position>\"",
        "require bot is level=24 class=rogue race=human",
        "nc -bg,-grind,-gather",
        "take ranged",
        "money 20000",
        "reward quest 2607",
        "reward quest 2608",
        "accept quest 2609",
        "do doquest 2609",
        "give 3421",
        "give 3372",
        "give 8431",
        "teleport 0;-5500;-665;395.9;0", // By Loslor Rudge: the few in Stormwind are for the bots who live there
        "observe"
    });

    RegisterTest("rogue_cures_touch_of_zanzil", {
        needAlive,
        "monitor time > 60 => fail \"The rogue still has its oil\"",
        "require bot is level=24 class=rogue race=orc",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "give 8095", // Hinott's Oil
        "aura 9991",
        "monitor lacks aura 9991 => pass \"The rogue is clean after <time elapsed>\"",
        "observe"
    });

    RegisterTest("rogue_uses_up_cure", {
        needAlive,
        "monitor time > 60 => fail \"The rogue still has its oil\"",
        "require bot is level=24 class=rogue race=orc",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "give 8095",
        "aura 9991",
        "monitor has item 8095 < 1 => pass \"The oil is gone after <time elapsed>\"",
        "observe"
    });

    // Whoever can remove a poison does so with this one as well, although its spell doesn't look harmful.
    RegisterTest("paladin_cleanses_touch_of_zanzil", {
        needAlive,
        "monitor time > 60 => fail \"The paladin is still poisoned\"",
        "require bot is level=24 class=paladin race=human",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "learn 1152", // Purify
        "aura 9991",
        "wait 1",
        "monitor lacks aura 9991 => pass \"The paladin is clean after <time elapsed>\"",
        "observe"
    });

    // Two flares and a salute make a friend of the one who takes Deep Cover, for two minutes: time to hand it in and take the next.
    RegisterTest("quest_event_deep_cover_2458", {
        needAlive,
        "monitor quest active 2478 => pass \"The rogue has its next mission after <time elapsed>\"",
        "monitor time > 600 => fail \"The rogue has not won Fizzule over, it is at <current position>\"",
        "require bot is level=22 class=rogue race=orc",
        "nc -bg",
        "take ranged",
        "money 0",
        "accept quest 2458",
        "complete quest 2458",
        "teleport 1;1230;-3045;93;0",
        "observe"
    });

    // The tower key is in the Foreman's pocket.
    RegisterTest("rogue_picks_pocket_for_key_8072", {
        needAlive,
        "monitor has item 8072 > 0 => pass \"The rogue has the key after <time elapsed>\"",
        "monitor time > 600 => fail \"The rogue has no key, it is at <current position>\"",
        "require bot is level=23 class=rogue race=orc",
        "nc -bg",
        "take ranged",
        "money 0",
        "learn 921",
        "set skill 633 100",
        "accept quest 2478",
        "teleport 1;1162;-2955;93;0",
        "observe"
    });

    // This one walks on, and does not wait to be robbed.
    RegisterTest("rogue_picks_pocket_2242", {
        needAlive,
        "monitor has item 7737 > 0 => pass \"The rogue has the journal after <time elapsed>\"",
        "monitor time > 90 => fail \"The rogue has no journal, it is at <current position>\"",
        "require bot is level=26 class=rogue race=human",
        "nc -bg,-travel,-rpg,-wander,-grind",
        "take ranged",
        "learn 921",
        "aura 9991", // Touch of Zanzil, from the quest before this one: it took itself for hidden, in plain sight
        "accept quest 2242",
        "teleport 1;-600;-2550;92;0",
        "wait 3",
        "spawn mob 6909 dist=15",
        "nc +travel",
        "observe"
    });

    // Without the skill for the lock its class quest leads to, a rogue goes to practise.
    RegisterTest("rogue_practises_locks", {
        needAlive,
        "monitor skill 633 > 25 => pass \"The rogue can pick better locks after <time elapsed>\"",
        "monitor time > 1000 => fail \"The rogue has not practised, it is at <current position>\"",
        "require bot is level=20 class=rogue race=orc",
        "nc -bg",
        "take ranged",
        "money 0",
        "learn 1804",
        "set skill 633 1",
        "accept quest 2381",
        "teleport 1;-1210;-3840;5;0",
        "observe"
    });

    // The barrel stands free for a minute once its guard has had an ale.
    RegisterTest("quest_bitter_rivals_barrel", {
        needAlive,
        "monitor quest rewarded 310 => pass \"Handed in at the barrel after <time elapsed>\"",
        "monitor time > 400 => fail \"The quest is still there, the bot is at <current position>\"",
        "require bot is level=21 class=paladin race=dwarf",
        "nc -bg",
        "money 10000",
        "accept quest 310",
        "teleport 0;-5588;-440;398;0",
        "observe"
    });

    // Who comes out of the box is level 50, until she gets her cracker. First with it in the bags, then from the machine in Ratchet on.
    for (auto const& [name, item, place] : std::vector<std::array<std::string, 3>>{
        { "feeds_polly", "give 7970", "1;-1400;-3900;5;0" }, { "fetches_cracker", "wait 1", "1;-860;-3740;20;0" } })
        RegisterTest("quest_rogue_" + name, {
            needAlive,
            "monitor quest complete 2381 => pass \"The treasure is taken after <time elapsed>\"",
            "monitor time > 900 => fail \"It has no treasure, the rogue is at <current position>\"",
            "require bot is level=24 class=rogue race=orc",
            "nc -bg",
            "take ranged",
            "unlearn professions",
            "money 0",
            "learn 1804",
            "set skill 633 120",
            "accept quest 2381",
            item,
            "teleport " + place,
            "observe"
        });

    // A rogue whose quest wants an elite calls a tank and a healer. They meet, set out, kill it, and part.
    RegisterTest("help_party_gallywix_2478", {
        "monitor help party done 2478 => pass \"The quest is done and the party has parted after <time elapsed>\"",
        "monitor time > 1500 => fail \"The party did not do it, the rogue is at <current position>\"",
        "require bot is level=23 class=rogue race=orc",
        "spawn level=27 class=warrior race=orc role=tank login=1 group=",
        "spawn level=27 class=priest race=troll role=healer login=1 group=",
        "move spawn all 1;2184;-2640;109;0",
        "nc -bg",
        "take ranged",
        "learn 1804",
        "set skill 633 100",
        "accept quest 2478",
        "give 8072",
        "teleport 1;2154;-2498;80;0",
        "observe"
    });

    // The same with the helpers in Durotar and the rogue in Ratchet: each makes its own way to where they meet.
    RegisterTest("help_party_from_afar_2478", {
        "monitor help party done 2478 => pass \"The quest is done and the party has parted after <time elapsed>\"",
        "monitor time > 2400 => fail \"The party did not do it, the rogue is at <current position>\"",
        "require bot is level=23 class=rogue race=orc",
        "spawn level=27 class=warrior race=orc role=tank login=1 group=",
        "spawn level=27 class=priest race=troll role=healer login=1 group=",
        "nc -bg",
        "take ranged",
        "learn 1804",
        "set skill 633 100",
        "accept quest 2478",
        "give 8072",
        "teleport 1;-900;-3740;11;0",
        "observe"
    });

    // Cyclonian comes when the warrior takes the quest: not before the tank and the healer are with it.
    RegisterTest("help_party_cyclonian_1713", {
        "monitor help party done 1713 => pass \"The heart is won and the party has parted after <time elapsed>\"",
        "monitor time > 1500 => fail \"The party did not do it, the warrior is at <current position>\"",
        "require bot is level=40 class=warrior race=orc",
        "spawn level=40 class=warrior race=orc role=tank login=1 group=",
        "spawn level=40 class=priest race=troll role=healer login=1 group=",
        "move spawn all 0;-30;-920;55;0",
        "nc -bg,-travel", // No errand home first
        "take ranged",
        "reward quest 1712",
        "teleport 0;-20;-930;55;0",
        "wait 5",
        "do action ask for help",
        "wait 3",
        "nc +travel",
        "observe"
    });

    // The healer comes from the far end of the continent. The tank took its hearthstone home after a quarter of an hour (2026-12-31).
    RegisterTest("help_party_waits_long_1713", {
        "monitor distance to 0;-20;-930;55;0 > 100 => fail \"The warrior left the meeting place after <time elapsed>\"",
        "monitor time > 1080 => pass \"The warrior still waits after <time elapsed>\"",
        "require bot is level=40 class=warrior race=orc",
        "spawn level=40 class=warrior race=orc role=tank login=1 group=",
        "spawn level=40 class=priest race=troll role=healer login=1 group=",
        "wait 5",
        "move spawn last 0;-14300;500;9;0",
        "move spawn 0;-30;-920;55;0",
        "nc -bg,-travel",
        "take ranged",
        "reward quest 1712",
        "teleport 0;-20;-930;55;0",
        "wait 5",
        "do action ask for help",
        "wait 3",
        "nc +travel",
        "observe"
    });

    // From the bed of a stream south-east of Tarren Mill no way was found: a help party stood in it for good (2026-12-31).
    RegisterTest("walks_out_of_stream_bed", {
        "monitor arrived 0;158;-1240;39;0 < 25 => pass \"Out of the stream after <time elapsed>\"",
        "monitor time > 120 => fail \"Still at <current position>\"",
        "require bot is level=40 class=warrior race=orc",
        "nc -bg,-grind",
        "teleport 0;114.06;-1153.49;35.3;0",
        "set destination 0;250.84;-1470.58;55.45;0",
        "observe"
    });

    // On its own a warrior leaves it.
    RegisterTest("quest_warrior_waits_for_party_1713", {
        "monitor quest active 1713 => fail \"The warrior took the quest on its own after <time elapsed>\"",
        "monitor time > 90 => pass \"The warrior left the quest with Bath'rah\"",
        "require bot is level=36 class=warrior race=orc",
        "nc -bg,-travel",
        "reward quest 1712",
        "teleport 0;252;-1462;53.5;0",
        "observe"
    });

    // The chest at the top of Klaven's Tower takes a lockpicking skill of 70.
    RegisterTest("quest_klavens_tower_2359", {
        needAlive,
        "monitor quest complete 2359 => pass \"The rogue has the journal after <time elapsed>\"",
        "monitor time > 700 => fail \"The rogue did not get the journal, it is at <current position>\"", // It wants the key of the one drone too
        "require bot is level=30 class=rogue race=human",
        "nc -bg",
        "set skill 633 150",
        "take ranged", // No shopping for ammunition first
        "money 0",
        "accept quest 2359",
        "teleport 0;-11035;615;36;0",
        "observe"
    });

    // Sentinel Shaya wants Lesser Heal rank 2 and Fortitude rank 1, also from a priest who knows better ones.
    RegisterTest("quest_event_garments_5621", {
        needAlive,
        "monitor quest complete 5621 => pass \"The priest healed and blessed the guard after <time elapsed>\"",
        "monitor time > 180 => fail \"The priest did not help the guard, it is at <current position>\"",
        "require bot is level=13 class=priest race=night_elf",
        "nc -bg,-travel",
        "accept quest 5621",
        "teleport 1;9690;912;1286;0",
        "set rpg target npc 12429",
        "observe"
    });

    // Guard Roberts wants Lesser Heal rank 2 and Fortitude rank 1, also from a priest who knows better ones.
    RegisterTest("quest_event_garments_5624", {
        needAlive,
        "monitor quest complete 5624 => pass \"The priest healed and blessed the guard after <time elapsed>\"",
        "monitor time > 180 => fail \"The priest did not help the guard, it is at <current position>\"",
        "require bot is level=15 class=priest race=human",
        "nc -bg,-travel",
        "accept quest 5624",
        "teleport 0;-9505;-120;60;0",
        "set rpg target npc 12423",
        "observe"
    });

    // Mountaineer Dolf wants Lesser Heal rank 2 and Fortitude rank 1, also from a priest who knows better ones.
    RegisterTest("quest_event_garments_5625", {
        needAlive,
        "monitor quest complete 5625 => pass \"The priest healed and blessed the guard after <time elapsed>\"",
        "monitor time > 180 => fail \"The priest did not help the guard, it is at <current position>\"",
        "require bot is level=14 class=priest race=dwarf",
        "nc -bg,-travel",
        "accept quest 5625",
        "teleport 0;-5655;-460;394.5;0",
        "set rpg target npc 12427",
        "observe"
    });

    // Grunt Kor'ja wants Lesser Heal rank 2 and Fortitude rank 1, also from a priest who knows better ones.
    RegisterTest("quest_event_garments_5648", {
        needAlive,
        "monitor quest complete 5648 => pass \"The priest healed and blessed the guard after <time elapsed>\"",
        "monitor time > 180 => fail \"The priest did not help the guard, it is at <current position>\"",
        "require bot is level=16 class=priest race=troll",
        "nc -bg,-travel",
        "accept quest 5648",
        "teleport 1;160;-4780;14;0",
        "set rpg target npc 12430",
        "observe"
    });

    // Deathguard Kel wants Lesser Heal rank 2 and Fortitude rank 1, also from a priest who knows better ones.
    RegisterTest("quest_event_garments_5650", {
        needAlive,
        "monitor quest complete 5650 => pass \"The priest healed and blessed the guard after <time elapsed>\"",
        "monitor time > 180 => fail \"The priest did not help the guard, it is at <current position>\"",
        "require bot is level=11 class=priest race=undead",
        "nc -bg,-travel",
        "accept quest 5650",
        "teleport 0;2425;350;34;0",
        "set rpg target npc 12428",
        "observe"
    });

    // A druid with Great Bear Spirit and an ordinary quest open, in the Barrens: the class quest comes first, with
    // Teleport: Moonglade (taught by accepting Moonglade, 5922). Before 2026-12-21 a class quest after an ordinary one in the quest log was never chosen first.
    RegisterTest("quest_class_first_great_bear_spirit_5930", {
        needAlive,
        "monitor quest complete 5930 => pass \"The druid went to Moonglade and talked to the spirit after <time elapsed>\"",
        "monitor time > 300 => fail \"The druid did not do Great Bear Spirit, it is at <current position>\"",
        "require bot is level=12 class=druid race=tauren",
        "money 0", // No shopping trip for water
        "accept quest 844",
        "accept quest 5922",
        "reward quest 5922",
        "require bot knows 18960",
        "accept quest 5930",
        "teleport 1;-450;-2650;96;0",
        "observe"
    });

    // A feral druid with Bear Form and no Cat Form yet fights as a bear. Until 2026-12-22 it kept to the cat strategies,
    // which tried Cat Form in vain, and swung its weapon in caster form (Puha, level 17).
    RegisterTest("scenario_feral_druid_fights_as_bear", {
        needAlive,
        "monitor has aura 5487 => pass \"The druid took Bear Form after <time elapsed>\"",
        "monitor time > 60 => fail \"The druid never took Bear Form\"",
        "require bot is level=17 class=druid race=tauren",
        "learn 5487",
        "talents 1",
        "nc -bg,-travel,-rpg,-wander",
        "gm on",
        "teleport 1;172;-4700;19;0",
        "spawn mob 3099 dist=10 level=17",
        "gm off",
        "observe"
    });

    // And it has to win the fight. With the tank's "pull" strategy it took the form and then held back its attacks.
    // A smuggler, as none live near: "is dead" wants every creature of that kind within 500 yards dead.
    RegisterTest("scenario_feral_druid_bear_wins_fight", {
        needAlive,
        "monitor mob 95 is dead => pass \"The druid killed the smuggler after <time elapsed>\"",
        "monitor time > 90 => fail \"The druid did not kill the smuggler\"",
        "require bot is level=17 class=druid race=tauren",
        "learn 5487",
        "talents 1",
        "nc -bg,-travel,-rpg,-wander",
        "gm on",
        "teleport 1;172;-4700;19;0",
        "spawn mob 95 dist=10 level=17",
        "gm off",
        "observe"
    });

    // Class quests and the zone check, on the rogue's The Shattered Hand (level 13): Tazan is in a part of the Barrens rated
    // 16. A rogue of 13 is up to the quest and goes there, one of 12 has to wait.
    RegisterTest("quest_class_zone_up_to_quest_1963", {
        needAlive,
        "monitor distance to 1;-1361.8;-3629.8;91.8;0 < 60 => pass \"The rogue went to Tazan after <time elapsed>\"",
        "monitor time > 300 => fail \"The rogue did not go to Tazan, it is at <current position>\"",
        "require bot is level=13 class=rogue race=orc",
        "accept quest 1963",
        "teleport 1;-450;-2650;96;0",
        "observe"
    });

    RegisterTest("quest_class_zone_below_quest_1963", {
        needAlive,
        "monitor distance to 1;-1361.8;-3629.8;91.8;0 < 60 => fail \"The rogue went to Tazan below the quest's level, after <time elapsed>\"",
        "monitor time > 300 => pass \"The rogue left Tazan alone\"",
        "require bot is level=12 class=rogue race=orc",
        "nc -grind",
        "accept quest 1963",
        "teleport 1;-450;-2650;96;0",
        "observe"
    });

    // The druid's Body and Heart (Horde): use the Lunardust at the Moonkin Stone, kill the Lunaclaw it brings,
    // then talk to the Lunaclaw Spirit. Starts by the stone, clear of the Thunderheads (level 20) to the south.
    RegisterTest("quest_event_body_and_heart_6002", {
        needAlive,
        "monitor quest complete 6002 => pass \"The druid earned body and heart after <time elapsed>\"",
        "monitor time > 300 => fail \"The druid did not finish Body and Heart, it is at <current position>\"",
        "require bot is level=11 class=druid race=tauren",
        "nc -bg",
        "accept quest 6002",
        "money 0", // No shopping trip for a meal
        "teleport 1;-2508;-1616;99;0",
        "observe"
    });

    // A bot keeps the destination it is given. For up to two seconds it could still think it had none, and then choose a trip
    // of its own (a vendor, the spirit healer) or wait a minute instead (2026-12-22). Chance decides, so run it several times.
    RegisterTest("movement_keeps_set_destination", {
        gmInvisible,
        needAlive,
        "monitor straight distance to 0;-6255;279;385.4;0 < 8 => pass \"The bot got there after <time elapsed>\"",
        "monitor time > 45 => fail \"The bot did not go where it was sent, it is at <current position>\"",
        "require bot is level=1 race=gnome",
        "teleport coldridge",
        "set destination 0;-6255;279;385.4;0",
        "observe",
        gmVisible
    });

    // Between Fenris Isle and the far shore of Lordamere Lake, alive and as a ghost. The route runs along the bottom, the bot
    // on the surface. It swam straight ahead, spits of land or not, and took the way around the shore from there: a ghost ran
    // up and down for ten minutes (2026-12-23).
    for (auto const& [name, from, to] : std::vector<std::array<std::string, 3>>{
        { "movement_crosses_lake_from_ledge", "0;1158.7;594.9;34.6;0", "0;1269;858;32;0" },
        { "movement_crosses_lake_from_water", "0;1150.5;409.7;31.6;0", "0;1269;858;32;0" },
        { "movement_crosses_lake_to_isle", "0;1269;858;32;0", "0;1158.7;594.9;34.6;0" },
        { "movement_ghost_crosses_lake", "0;1158.7;594.9;34.6;0", "0;1269;858;32;0" },
        { "movement_ghost_leaves_water", "0;1150.5;409.7;31.6;0", "0;1269;858;32;0" } })
    {
        const bool ghost = name.find("ghost") != std::string::npos;
        std::vector<std::string> commands = {
            gmInvisible,
            "monitor straight distance to " + to + " < 40 => pass \"The bot got across after <time elapsed>\"",
            "monitor time > 150 => fail \"The bot did not get across, it is at <current position>\"",
            "require bot is level=60 race=orc",
            std::string("nc -bg,-rpg,-grind,-wander") + (ghost ? ",-travel" : ""),
            "teleport " + (ghost ? to : from),
            ghost ? "ghost " + from : "set destination " + to,
            "observe",
            gmVisible
        };
        RegisterTest(name, commands);
    }

    // Out of the middle of the Loch, from the surface and from the bottom fifty yards down. Bots walked on the water or
    // on the bottom, and no client was told that they swim (2026-12-22).
    for (auto const& [name, from] : std::vector<std::pair<std::string, std::string>>{
        { "movement_swims_on_surface", "0;-5220;-3320;299;1.5" },
        { "movement_swims_up_from_bottom", "0;-5220;-3320;248;1.5" } })
    {
        RegisterTest(name, {
            "gm visible off",
            "monitor bot dead => abort \"Bot died test interupted\"",
            "monitor not swimming => fail \"The bot did not swim, it is at <current position>\"",
            "monitor straight distance to 0;-5218;-3112;301.2;0 < 15 => pass \"The bot swam ashore after <time elapsed>\"",
            "monitor time > 150 => fail \"The bot did not get ashore, it is at <current position>\"",
            "require bot is level=60 race=human",
            "nc -bg,-rpg,-grind,-wander,-travel",
            "teleport " + from,
            "wait 1",
            "set destination 0;-5218;-3112;301.2;0",
            "observe",
            "gm visible on"
        });
    }

    // Bots need air (2026-12-23). Left alone at the bottom of the Loch, one comes up in time.
    RegisterTest("breath_bot_comes_up", {
        needAlive,
        "monitor value uint8 health::self target < 70 => fail \"The bot is drowning\"",
        "monitor time > 80 => fail \"The bot did not come up\"",
        "require bot is level=60 class=warrior race=human",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "teleport 0;-5220;-3320;251;1.5",
        "wait 10",
        "monitor under water < 1 => pass \"The bot came up for air after <time elapsed>\"",
        "observe"
    });

    // Hungry on the bottom, it goes up first and eats there.
    RegisterTest("breath_eats_at_the_surface", {
        needAlive,
        "monitor under water > 25 => fail \"The bot stays down with its wounds\"",
        "monitor time > 100 => fail \"The bot did not recover\"",
        "require bot is level=60 class=warrior race=human",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "give 8952 5", // Roasted Quail
        "teleport 0;-5220;-3320;251;1.5",
        "wait 2",
        "wound 40",
        "monitor value uint8 health::self target > 74 => pass \"The bot came up and ate, well after <time elapsed>\"",
        "observe"
    });

    // Without food it waits up there too.
    RegisterTest("breath_rests_at_the_surface", {
        needAlive,
        "monitor time > 60 => pass \"The bot waited at the surface\"",
        "require bot is level=60 class=warrior race=human",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "take food",
        "teleport 0;-5220;-3320;251;1.5",
        "wait 2",
        "wound 30",
        "wait 25",
        "monitor under water > 1 => fail \"The bot is under water with its wounds\"",
        "observe"
    });

    // With Water Breathing it needs none.
    RegisterTest("breath_not_needed", {
        needAlive,
        "monitor value uint8 health::self target < 70 => fail \"The bot is drowning\"",
        "monitor under water > 80 => pass \"The bot stayed down with Water Breathing for <time elapsed>\"",
        "require bot is level=60 class=warrior race=human",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "teleport 0;-5220;-3320;251;1.5",
        "wait 2",
        "stealth self spell=131",
        "wait 8",
        "monitor under water < 1 => fail \"The bot came up although it can breathe\"",
        "observe"
    });

    // Warlocks give Unending Breath to themselves in the water, and to others when either of them is in it.
    RegisterTest("breath_warlock_helps_itself", {
        needAlive,
        "monitor has aura 5697 => pass \"The warlock has Unending Breath after <time elapsed>\"",
        "monitor time > 30 => fail \"The warlock has no Unending Breath\"",
        "require bot is level=60 class=warlock race=human",
        "learn 5697",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "teleport 0;-5220;-3320;290;1.5",
        "observe"
    });

    // The user saw a bot buff an npc (2026-12-28). There were two ways to it: whom a bot was to talk to could be chosen for a buff,
    // and one time in eleven it cast any spell it has on them. Another bot still gets its buff.
    RegisterTest("buff_choice_not_npc", {
            needAlive,
            "require bot is level=20 class=priest race=human",
            "learn 1244", // Power Word: Fortitude
            "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
            "teleport 0;-9465;71;56.8;1.5",
            "wait 3",
            "require no buff for npc 240: power word: fortitude"
    });

    std::vector<std::string> spells = {
            "monitor gave npc 240 a buff => fail \"The druid gave the marshal a buff after <time elapsed>\"",
            "monitor time > 50 => pass \"The marshal got no buff\"",
            needAlive,
            "require bot is level=5 class=druid race=night_elf", // Mark of the Wild is among the few it has
            "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
            "teleport 0;-9465;71;56.8;1.5",
            "wait 3" };
    for (uint32 i = 0; i < 20; ++i)
    {
        spells.push_back("do at npc 240 action cast random spell");
        spells.push_back("wait 2");
    }
    spells.push_back("observe");
    RegisterTest("buff_random_spell_not_npc", spells);

    RegisterTest("buff_for_other_bot", {
            "monitor gave player a buff => pass \"The priest gave the other bot a buff after <time elapsed>\"",
            "monitor time > 60 => fail \"The other bot got no buff\"",
            needAlive,
            "require bot is level=20 class=priest race=human",
            "learn 1244", // Power Word: Fortitude
            "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
            "teleport 0;-9040;-45;88;0",
            "wait 3",
            "spawn level=18 class=warrior race=human login=1",
            "observe"
    });

    // The next three pairs belong together: run both at the same time. The first of each only stands by and always passes.
    for (auto const& [name, who, where, spell] : std::vector<std::tuple<std::string, std::string, std::string, std::string>>{
        { "breath_with_warlock_ashore", "class=warlock race=human", "0;-5218;-3112;301.2;1.5", "5697" },
        { "breath_with_warlock_on_land", "class=warlock race=orc", "1;172;-4700;19;0", "5697" },
        { "breath_with_shaman", "class=shaman race=orc", "0;-5220;-3320;251;1.5", "131" } })
    {
        RegisterTest(name, {
            needAlive,
            "monitor time > 50 => pass \"It was there\"",
            "require bot is level=60 " + who,
            "learn " + spell,
            "give 17057 5",
            "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
            "teleport " + where,
            "observe"
        });
    }

    RegisterTest("breath_swimmer_by_warlock", {
        needAlive,
        "monitor has aura 5697 => pass \"The warlock ashore gave the swimmer Unending Breath after <time elapsed>\"",
        "monitor time > 50 => fail \"The swimmer got no Unending Breath, it is at <current position>\"",
        "require bot is level=60 class=warrior race=human",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "teleport 0;-5218;-3134;297;1.5",
        "observe"
    });

    RegisterTest("breath_on_land_by_warlock", {
        needAlive,
        "monitor has aura 5697 => fail \"The warlock gave Unending Breath on dry land\"",
        "monitor time > 40 => pass \"No Unending Breath on dry land\"",
        "require bot is level=60 class=warrior race=orc",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "teleport 1;175;-4700;19;0",
        "observe"
    });

    RegisterTest("breath_swimmer_by_shaman", {
        needAlive,
        "monitor has aura 131 => fail \"The shaman spent its scales on another\"",
        "monitor time > 40 => pass \"The shaman kept Water Breathing for itself\"",
        "require bot is level=60 class=warrior race=orc",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "teleport 0;-5220;-3316;251;1.5",
        "observe"
    });

    // Without fish scales a shaman can't; with one it does so by itself, and that one is used up.
    RegisterTest("breath_shaman_uses_scales", {
        needAlive,
        "require bot is level=60 class=shaman race=orc",
        "learn 131",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "teleport 0;-5220;-3325;285;1.5",
        "wait 2",
        "do refused action water breathing",
        "give 17057",
        "monitor has item 17057 < 1 => pass \"The shaman used up its scales after <time elapsed>\"",
        "monitor time > 40 => fail \"The shaman still has its scales\"",
        "observe"
    });

    // A fall of eighty yards is deadly. A priest with a feather casts Levitate on the way down, but not for a lesser fall.
    RegisterTest("fall_kills", {
        "monitor bot dead => pass \"The fall killed the warrior\"",
        "monitor time > 15 => fail \"The warrior survived the fall\"",
        "require bot is level=60 class=warrior race=orc",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "teleport 1;172;-4700;19;0",
        "wait 3",
        "fall 80",
        "observe"
    });

    RegisterTest("fall_into_water", {
        "monitor bot dead => fail \"The fall into the Loch killed the warrior\"",
        "monitor value uint8 health::self target < 90 => fail \"The fall into the Loch hurt the warrior\"",
        "monitor time > 12 => pass \"The water broke the fall\"",
        "require bot is level=60 class=warrior race=human",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "teleport 0;-5220;-3320;297.6;1.5",
        "wait 3",
        "fall 80",
        "observe"
    });

    for (auto const& [name, yards] : std::vector<std::pair<std::string, std::string>>{ { "fall_priest_levitates", "80" }, { "fall_priest_saves_feather", "35" } })
    {
        const bool deadly = yards == "80";
        RegisterTest(name, {
            "monitor bot dead => fail \"The fall killed the priest\"",
            "monitor time > 15 => " + std::string(deadly ? "fail \"The priest used no feather\"" : "pass \"The priest took the fall without Levitate\""),
            "require bot is level=60 class=priest race=troll",
            "learn 1706",
            "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
            "teleport 1;172;-4700;19;0",
            "give 17056",
            "wait 3",
            "fall " + yards,
            "wait 8",
            "monitor has item 17056 < 1 => " + std::string(deadly ? "pass \"Levitate saved the priest\"" : "fail \"The priest wasted its feather\""),
            "observe"
        });
    }

    // Out of the middle of the Loch it is 200 yards: a shaman with fish oil walks them, which takes half the time. It swims
    // the last seventy, and from the dock of Booty Bay it walks to the island in the bay.
    RegisterTest("water_shaman_walks_far", {
        needAlive,
        "monitor straight distance to 0;-5218;-3112;301.2;0 < 15 => pass \"The shaman walked ashore after <time elapsed>\"",
        "monitor time > 48 => fail \"The shaman is not ashore, it is at <current position>\"",
        "require bot is level=60 class=shaman race=orc",
        "learn 546",
        "give 17058",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "teleport 0;-5220;-3320;298;1.5",
        "wait 3",
        "set destination 0;-5218;-3112;301.2;0",
        "observe"
    });

    RegisterTest("water_shaman_swims_near", {
        needAlive,
        "monitor has aura 546 => fail \"The shaman spent its fish oil on a short swim\"",
        "monitor straight distance to 0;-5218;-3112;301.2;0 < 15 => pass \"The shaman swam ashore after <time elapsed>\"",
        "monitor time > 60 => fail \"The shaman is not ashore, it is at <current position>\"",
        "require bot is level=60 class=shaman race=orc",
        "learn 546",
        "give 17058",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "teleport 0;-5218;-3190;298;1.5",
        "wait 3",
        "set destination 0;-5218;-3112;301.2;0",
        "observe"
    });

    RegisterTest("water_shaman_to_janeiros_point", {
        needAlive,
        "monitor not swimming => pass \"The shaman walks over the water after <time elapsed>, at <current position>\"",
        "monitor time > 150 => fail \"The shaman does not walk on water, it is at <current position>\"",
        "require bot is level=60 class=shaman race=orc",
        "learn 546",
        "give 17058",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "teleport 0;-14279.5;571.2;6.1;0",
        "wait 3",
        "set destination 0;-14204;700;18.5;0",
        "observe"
    });

    // Night elf druids kept drowning off Teldrassil (2026-12-23): 31 deaths by exhaustion in two days. By air, and by boat.
    struct SeaTrip { const char* name; const char* who; const char* from; const char* to; const char* seconds; uint32 form; };
    for (auto const& [name, who, from, to, seconds, form] : std::vector<SeaTrip>{
        { "sea_druid_flies_from_auberdine", "class=druid race=night_elf", "1;6343;562;16.5;0", "1;8641;841;23.5;0", "200", 0 },
        { "sea_druid_flies_in_cat_form", "class=druid race=night_elf", "1;6343;562;16.5;0", "1;8641;841;23.5;0", "200", 768 },
        { "sea_druid_flies_from_moonglade", "class=druid race=night_elf", "1;7454;-2491;462.5;0", "1;8641;841;23.5;0", "290", 0 },
        { "sea_druid_flies_on_from_moonglade", "class=druid race=night_elf", "1;7992;-2680;512.2;0", "1;6407;519;8.7;0", "450", 0 }, // Two flights, with a stop between
        { "sea_priest_sails_from_auberdine", "class=priest race=night_elf", "1;6581;769;5.6;0", "1;8553;1020;5.6;0", "600", 0 },
        { "sea_druid_sails_in_cat_form", "class=druid race=night_elf", "1;6581;769;5.6;0", "1;8553;1020;5.6;0", "600", 768 } })
    {
        RegisterTest(name, {
            needAlive,
            "monitor fatigue left < 50 => fail \"The bot swims in deep sea after <time elapsed>, at <current position>\"",
            "monitor straight distance to " + std::string(to) + " < 60 => pass \"The bot arrived after <time elapsed>\"",
            "monitor time > " + std::string(seconds) + " => fail \"The bot did not arrive, it is at <current position>\"",
            "require bot is level=20 " + std::string(who),
            "money 200000",
            "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
            "teleport " + std::string(from),
            "wait 3",
            std::string(name) == "sea_druid_flies_on_from_moonglade" ? "forget flights" : "wait 1", // Those of the world know few
            form ? "stealth self spell=" + std::to_string(form) : std::string("wait 1"),
            "set destination " + std::string(to),
            "observe"
        });
    }

    // Off the coast of Darkshore, where the water is still shallow. With a hearthstone set to Teldrassil the bots swam to
    // where it would take them, 1300 yards across deep sea. The boat from the dock behind them is quicker than the stone
    // (two and a half minutes, 2026-12-25); either will do, as long as they arrive.
    RegisterTest("sea_bot_sails_with_hearthstone", {
        needAlive,
        "monitor fatigue left < 50 => fail \"The bot swims in deep sea after <time elapsed>, at <current position>\"",
        "monitor straight distance to 1;8553;1020;5.6;0 < 60 => pass \"The bot arrived after <time elapsed>\"",
        "monitor time > 420 => fail \"The bot did not arrive, it is at <current position>\"",
        "require bot is level=20 class=warrior race=night_elf",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "teleport 1;7200;640;-1.8;0",
        "wait 2",
        "set destination 1;8553;1020;5.6;0",
        "observe"
    });

    // Without one they swim back to the dock, and take the boat.
    RegisterTest("sea_bot_sails_without_hearthstone", {
        needAlive,
        "monitor fatigue left < 50 => fail \"The bot swims in deep sea after <time elapsed>, at <current position>\"",
        "monitor straight distance to 1;8553;1020;5.6;0 < 60 => pass \"The bot arrived after <time elapsed>\"",
        "monitor time > 290 => fail \"The bot did not arrive, it is at <current position>\"",
        "require bot is level=20 class=warrior race=night_elf",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "take hearthstone",
        "teleport 1;6700;640;-1.8;0",
        "wait 2",
        "set destination 1;8553;1020;5.6;0",
        "observe"
    });

    // 130 yards out in the deep sea, wherever it wanted to go: it tires, and turns back.
    RegisterTest("sea_bot_turns_back", {
        needAlive,
        "monitor value uint8 health::self target < 90 => fail \"The bot dies of exhaustion, at <current position>\"",
        "monitor straight distance to 1;7000;190;5;0 < 120 => pass \"The bot turned back, and goes on by land after <time elapsed>\"",
        "monitor time > 200 => fail \"The bot did not get to land, it is at <current position>\"",
        "require bot is level=20 class=warrior race=night_elf",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "take hearthstone",
        "teleport 1;7440;690;-1.8;0",
        "wait 2",
        "set destination 1;8553;1020;5.6;0",
        "observe"
    });

    // Off Teldrassil it is farther to anywhere, and no way is found from there: the druids lay still at this spot until they died.
    RegisterTest("sea_bot_turns_back_off_teldrassil", {
        needAlive,
        "monitor value uint8 health::self target < 90 => fail \"The bot dies of exhaustion, at <current position>\"",
        "monitor straight distance to 1;6407;519;8.7;0 < 60 => pass \"The bot turned back, and got to Auberdine after <time elapsed>\"",
        "monitor time > 540 => fail \"The bot did not arrive, it is at <current position>\"",
        "require bot is level=20 class=druid race=night_elf",
        "money 200000",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "take hearthstone",
        "teleport 1;8290;760;-1.8;0",
        "wait 2",
        "set destination 1;6407;519;8.7;0",
        "observe"
    });

    // The threshadons of the Loch live thirty yards down: bots fetch one and fight it at the surface.
    for (auto const& [name, who, where] : std::vector<std::tuple<std::string, std::string, std::string>>{
        { "breath_warrior_fights_at_surface", "class=warrior race=human", "0;-5290;-3400;" },
        { "breath_mage_fights_at_surface", "class=mage race=gnome", "0;-5420;-3321;" } })
    {
        RegisterTest(name, {
            needAlive,
            "monitor under water > 15 => fail \"The bot fought under water, it is at <current position>\"",
            "monitor time > 150 => fail \"The bot killed no threshadon, it is at <current position>\"",
            "require bot is level=24 " + who,
            "take ranged",
            "take ammo",
            "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
            "teleport " + where + "281;1.5",
            "spawn mob 1224 dist=5 level=20 xp",
            "teleport " + where + "297;1.5",
            "wait 3",
            "monitor mob 1224 is dead => pass \"The bot killed the threshadon after <time elapsed>\"",
            "nc +grind",
            "observe"
        });
    }

    // A tank that pulled a murloc under water stood by it until it drowned: most of 100 drownings in three days (2026-12-29).
    // Where Medone did, twice in five minutes, and Thelaeth and Chathannius off Darkshore.
    for (auto const& [name, who, where, how] : std::vector<std::array<std::string, 4>>{
        { "breath_tank_warrior_among_murlocs", "level=30 class=warrior race=dwarf role=tank", "0;-4034.5;-779.4;-11;1.5", "co +protection,+tank assist,+pull,+pull back,+close,-fury,-arms,-dps assist" },
        { "breath_tank_warrior_off_darkshore", "level=20 class=warrior race=night_elf role=tank", "1;7030;425;-14;1.5", "co +protection,+tank assist,+pull,+pull back,+close,-fury,-arms,-dps assist" },
        { "breath_tank_bear_off_darkshore", "level=20 class=druid race=night_elf", "1;7135;350;-20;1.5", "co +tank feral,+tank assist,+pull,+pull back,+close,-dps feral,-dps assist,-behind,-stealth,-ranged,-balance,-restoration" } })
        RegisterTest(name, {
            "monitor bot dead => fail \"The bot died after <time elapsed>, at <current position>\"",
            "monitor time > 180 => pass \"The bot lives, it is at <current position>\"",
            "require bot is " + who,
            how,
            "take ranged",
            "take ammo",
            "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
            "teleport " + where,
            "wait 2",
            "nc +grind",
            "observe"
        });

    // To Mist Veil's Lockbox, in a sunken ship full of murlocs off Darkshore, 42 yards down. Tetklack, a gnome, drowned there
    // four times in an hour (2026-12-23): the decks bar the way up.
    for (auto const& [name, who] : std::vector<std::pair<std::string, std::string>>{
        { "breath_gnome_in_wreck", "class=warrior race=gnome" },
        { "breath_human_in_wreck", "class=warrior race=human" } })
    {
        RegisterTest(name, {
            "monitor has aura 131 => abort \"It can breathe there\"",
            "monitor bot dead => fail \"The bot died, at <current position>\"",
            "monitor value uint8 health::self target < 15 => fail \"The bot is drowning, at <current position>\"",
            "monitor time > 280 => pass \"The bot lives, it is at <current position>\"",
            "require bot is level=30 " + who,
            "nc -bg,-rpg,-grind,-wander,-travel,-gather",
            "teleport 1;7009;394;-0.9;0.5",
            "wait 3",
            "set destination 1;7134.3;345.9;-41;0",
            "observe"
        });
    }

    // Tetklack floated beside the box, on the right quest, and never opened it.
    RegisterTest("loot_box_in_wreck", {
        "monitor bot dead => fail \"The bot died, at <current position>\"",
        "monitor has item 12192 > 0 => pass \"The bot has Mist Veil's Lockbox after <time elapsed>\"",
        "monitor time > 25 => fail \"The bot has no lockbox, it is at <current position>\"",
        "require bot is level=30 class=warrior race=gnome",
        "accept quest 982",
        "nc -bg,-rpg,-grind,-wander,-travel,-gather",
        "teleport 1;7137.3;342.1;-41.9;2.2",
        "observe"
    });

    // The whole trip to either box of that quest, from the surface and back to it.
    for (auto const& [name, item, from, box] : std::vector<std::tuple<std::string, std::string, std::string, std::string>>{
        { "loot_box_dive_mist_veil", "12192", "7120;330;-0.9", "7134.3;345.9;-41" },
        { "loot_box_dive_silver_dawning", "12191", "7050;425;-0.9", "7075.8;437.3;-20.5" } })
    {
        RegisterTest(name, {
            "monitor bot dead => fail \"The bot died, at <current position>\"",
            "monitor has item " + item + " > 0 => pass \"The bot has the lockbox after <time elapsed>\"",
            "monitor time > 200 => fail \"The bot has no lockbox, it is at <current position>\"",
            "require bot is level=30 class=warrior race=gnome",
            "accept quest 982",
            "nc -bg,-rpg,-grind,-wander,-travel,-gather",
            "teleport 1;" + from + ";0.5",
            "wait 3",
            "set destination 1;" + box + ";0",
            "observe"
        });
    }

    // From a ledge two yards above the lake, down to a bauble 34 yards under it
    RegisterTest("loot_bauble_dive_from_ledge", {
        "monitor bot dead => fail \"The bot died, at <current position>\"",
        "monitor has item 15877 > 0 => pass \"The druid has a bauble after <time elapsed>\"",
        "monitor time > 120 => fail \"The druid has no bauble, it is at <current position>\"",
        "require bot is level=18 class=druid race=tauren",
        "money 0",
        "accept quest 28",
        "nc -bg,-rpg,-grind,-wander,-travel,-gather",
        "teleport 1;7768.5;-2477.9;452.7;0",
        "wait 3",
        "set destination 1;7770;-2488;418;0",
        "observe"
    });

    // Without having swum in: resurrected there, or after a restart of the server
    RegisterTest("breath_starts_in_wreck", {
        "monitor bot dead => fail \"The bot died, at <current position>\"",
        "monitor value uint8 health::self target < 15 => fail \"The bot is drowning, at <current position>\"",
        "monitor time > 100 => pass \"The bot lives, it is at <current position>\"",
        "require bot is level=30 class=warrior race=gnome",
        "nc -bg,-rpg,-grind,-wander,-travel,-gather",
        "teleport 1;7133.5;345.5;-40.2;0.5",
        "observe"
    });

    // The covered bridge on the road to Brill, both ways. Natharo turned back on it and walked through the gully underneath,
    // among its undead (2026-12-22). The deck is at 34, the bottom of the gully at 25.
    for (auto const& [name, from, to] : std::vector<std::tuple<std::string, std::string, std::string>>{
        { "movement_bridge_to_brill", "0;2195.8;1063.7;30;4.7", "0;2278;296;35.5;0" },
        { "movement_bridge_from_brill", "0;2259;533;34.5;1.8", "0;2195.8;1063.7;30;0" },  // not from the town, whose trainers it would visit
        // Planning anew at the bridge's southern end, as after a fight: that is where a bot turned round.
        { "movement_bridge_end_from_brill", "0;2233.1;610.9;34.2;2.2", "0;2195.8;1063.7;30;0" },
        { "movement_bridge_end_to_brill", "0;2243.7;596.4;34.2;5.4", "0;2278;296;35.5;0" } })
    {
        RegisterTest(name, {
            "gm visible off",
            "monitor bot dead => abort \"Bot died test interupted\"",
            "monitor straight distance to 0;2215.5;635.2;25.4;0 < 7 => fail \"The bot went under the bridge after <time elapsed>\"",
            "monitor straight distance to " + to + " < 25 => pass \"The bot got across after <time elapsed>\"",
            "monitor time > 240 => fail \"The bot did not get across, it is at <current position>\"",
            "require bot is level=60 race=undead",
            "nc -bg,-rpg,-grind,-wander,-travel",   // no trips of its own; "set destination" lets it travel to that one place
            "teleport " + from,
            "wait 3",
            "set destination " + to,
            "observe",
            "gm visible on"
        });
    }

    // Marla's Last Wish: kill Samuel Fipps for his remains, then bury them at Marla's Grave. Starts at the grave, where
    // Natharo went over and over without the remains and gained no level in 21 hours (2026-12-22).
    // Samuel Fipps comes back only every five minutes and other bots want him too, so the test brings its own.
    RegisterTest("quest_fetch_item_first_6395", {
        needAlive,
        "monitor quest complete 6395 => pass \"The remains were buried after <time elapsed>\"",
        "monitor time > 600 => fail \"The remains weren't buried, the bot is at <current position>\"",
        "require bot is level=8 class=mage race=undead",
        "nc -bg",
        "accept quest 6395",
        "teleport 0;1983;1380;63.5;0",
        "spawn mob 1919 dist=5",
        "teleport 0;1870;1622;95;0",
        "observe"
    });

    // A rogue's bags full of the throwing knives it wears: it has to throw the spare ones out, not keep them as upgrades.
    // Asks for the clean-up itself, which a bot otherwise does at random, every 100 seconds or so.
    RegisterTest("scenario_rogue_drops_spare_throwing_knives", {
        needAlive,
        "monitor has item 2947 < 401 => pass \"The rogue threw the spare knives out after <time elapsed>\"",
        "monitor time > 30 => fail \"The rogue kept its bags full of throwing knives\"",
        "require bot is level=14 class=rogue race=orc",
        "equip 2947",
        "give 2947 fill",
        "nc -bg,-travel,-rpg,-wander",
        "teleport 1;172;-4700;19;0",
        "wait 5",
        "do action smart destroy item",
        "observe"
    });

    // The druids' way to Aquatic Form: a bauble from the bottom of the lake, used at the shrine within half an hour.
    for (auto& [race, quest] : std::vector<std::array<std::string, 2>>{ { "tauren", "28" }, { "night_elf", "29" } })
        RegisterTest("quest_trial_of_the_lake_" + quest, {
            needAlive,
            "monitor quest complete " + quest + " => pass \"The druid passed the trial after <time elapsed>\"",
            "monitor time > 540 => fail \"The druid did not pass the trial, it is at <current position>\"",
            "require bot is level=18 class=druid race=" + race,
            "nc -bg",
            "money 0", // No shopping trip for water
            "accept quest " + quest,
            "teleport 1;8018;-2676;524.6;0", // By Dendrite Starblaze, who gives it
            "observe"
        });

    // The second half of it, without the others who look for baubles in the same six places
    RegisterTest("quest_bauble_to_shrine", {
        needAlive,
        "monitor quest complete 28 => pass \"The druid used the bauble at the shrine after <time elapsed>\"",
        "monitor time > 200 => fail \"The druid did not use the bauble, it is at <current position>\"",
        "require bot is level=18 class=druid race=tauren",
        "nc -bg",
        "money 0",
        "accept quest 28",
        "give 15877",
        "teleport 1;8018;-2676;524.6;0",
        "observe"
    });

    // The halves of the druids' pendant. Two of the boxes lie 139 yards down, half a minute of swimming each way, beside bubbles to
    // breathe from; the others are in Darkshore's sea and in a lake of the Sludge Fen.
    for (auto const& [name, race, quest, item, from, box] : std::vector<std::tuple<std::string, std::string, std::string, std::string, std::string, std::string>>{
        { "loot_pendant_dive_westfall", "night_elf", "272", "15882", "0;-10190;2345;-0.9;0", "0;-10172.3;2389.1;-138;0" },
        { "loot_pendant_dive_silverpine", "tauren", "30", "15882", "0;848;2185;-0.9;0", "0;846.2;2207.7;-136;0" },
        { "loot_pendant_dive_darkshore", "night_elf", "272", "15883", "1;7820;-259;-0.9;0", "1;7839;-259.2;-26;0" },
        { "loot_pendant_dive_sludge_fen", "tauren", "30", "15883", "1;1051;-3125;82;0", "1;1050.6;-3119.5;72;0" } })
    {
        RegisterTest(name, {
            "monitor bot dead => fail \"The bot died, at <current position>\"",
            "monitor has item " + item + " > 0 => pass \"The druid has its half after <time elapsed>\"",
            "monitor time > 200 => fail \"The druid has no pendant half, it is at <current position>\"",
            "require bot is level=20 class=druid race=" + race,
            "money 0",
            "accept quest " + quest,
            "nc -bg,-rpg,-grind,-wander,-travel,-gather",
            "teleport " + from,
            "wait 3",
            "set destination " + box,
            "observe"
        });
    }

    // The whole of it from the water off Westfall, away from the murlocs on the beach, with the other half in the bags: down, up again alive, and to the shrine in Moonglade
    for (auto const& [name, race, quest, from] : std::vector<std::array<std::string, 4>>{
        { "quest_sea_lion_from_westfall", "night_elf", "272", "0;-10200;2150;-0.9;1.5" } })
    {
        RegisterTest(name, {
            "monitor bot dead => fail \"The bot died, at <current position>\"",
            "monitor quest complete " + quest + " => pass \"The druid has its pendant after <time elapsed>\"",
            "monitor time > 540 => fail \"The druid has no pendant, it is at <current position>\"",
            "require bot is level=20 class=druid race=" + race,
            "nc -bg,-travel",
            "money 0",
            "accept quest " + quest,
            "give 15883",
            "learn 18960",
            "teleport " + from,
            "wait 3",
            "nc +travel",
            "observe"
        });
    }

    // Both halves in the bags: to Moonglade's shrine, and there they become the pendant
    RegisterTest("quest_pendant_at_shrine", {
        needAlive,
        "monitor quest complete 30 => pass \"The druid joined the halves after <time elapsed>\"",
        "monitor time > 200 => fail \"The druid did not join the halves, it is at <current position>\"",
        "require bot is level=18 class=druid race=tauren",
        "nc -bg",
        "money 0",
        "accept quest 30",
        "give 15882",
        "give 15883",
        "teleport 1;8018;-2676;524.6;0",
        "observe"
    });

    // Whether the bubbles in the sea give air at all: beside them, with nothing that makes the bot come up
    RegisterTest("breath_at_bubbles", {
        "monitor bot dead => fail \"The bot drowned, at <current position>\"",
        "monitor value uint8 health::self target < 60 => fail \"The bot is drowning after <time elapsed>, at <current position>\"",
        "monitor time > 100 => pass \"The bot can breathe, it is at <current position>\"",
        "require bot is level=20 class=druid race=tauren",
        "nc -bg,-rpg,-grind,-wander,-travel,-gather,-breath",
        "co -breath",
        "teleport 1;7677;-2659;408.5;0", // In Lake Elune'ara, for out in the sea it tires
        "observe"
    });

    // The blossoms share their places in the world with nothing the bots knew of: no destination, and 29 bots dropped the quest while
    // none finished it (2026-12-29). Starts beside the gnolls' field, so that it is found by the trip and not by chance.
    RegisterTest("quest_elixir_of_agony_509", {
        needAlive,
        "monitor has item 3502 => pass \"The bot has a Mudsnout Blossom after <time elapsed>\"",
        "monitor time > 240 => fail \"The bot got no blossom, it is at <current position>\"",
        "require bot is level=34 class=warrior race=orc",
        "nc -bg,-travel",
        "money 0", // Or it goes to a trainer or for water first
        "accept quest 509",
        "teleport 0;-781.5;-891.4;27.6;0",
        "wait 3",
        "nc +travel",
        "observe"
    });

    // A log of 14 quests is as full as a bot keeps it. What it would drop again it does not take then: a quest far above its level, or
    // one it dropped before. With room it does, and a new quest it always takes. Krusk gives "The Rescue" (22) and nothing else.
    {
        std::vector<std::string> const log = { "480", "496", "501", "516", "527", "528", "546", "843", "878", "879", "893", "1066", "1068", "6301" };
        auto quests = [&log](size_t count)
        {
            std::vector<std::string> lines;
            for (size_t i = 0; i < count; ++i)
                lines.push_back("accept quest " + log[i]);
            return lines;
        };
        auto test = [&](std::string const& name, uint32 level, size_t held, bool dropped, bool taken)
        {
            std::vector<std::string> lines = {
                needAlive,
                std::string("monitor quest active 498 => ") + (taken ? "pass \"Taken after <time elapsed>\"" : "fail \"The bot took a quest it would drop again\""),
                std::string("monitor time > 30 => ") + (taken ? "fail \"The bot did not take the quest\"" : "pass \"The bot left the quest\""),
                "require bot is level=" + std::to_string(level) + " class=warrior race=orc",
                "nc -bg,-travel,-rpg,-rpg quest,-grind,-wander,-loot,-gather" };
            if (dropped)
                lines.insert(lines.end(), { "accept quest 498", "drop quest 498" });
            for (std::string const& line : quests(held))
                lines.push_back(line);
            lines.insert(lines.end(), { "teleport 0;-41.5;-957;56.3;0", "wait 5", taken ? "do action accept all quests" : "do refused action accept all quests", "observe" });
            RegisterTest("quest_giver_" + name, lines);
        };
        test("full_log_dropped_before", 22, 14, true, false);
        test("full_log_far_above_level", 17, 14, false, false);
        test("full_log_new_quest", 22, 14, false, true);
        test("room_dropped_before", 22, 5, true, true);

        // Nobody can go anywhere for the reports of "The Warsong Reports": three npcs give them for quests they have themselves.
        RegisterTest("quest_giver_no_way_to_do_it", {
            needAlive,
            "monitor quest active 6543 => fail \"The bot took a quest it has no way to do\"",
            "monitor time > 30 => pass \"The bot left the quest\"",
            "require bot is level=22 class=warrior race=orc",
            "nc -bg,-travel,-rpg,-rpg quest,-grind,-wander,-loot,-gather",
            "teleport 1;1246.3;-2253.3;108.4;0",
            "wait 5",
            "do refused action accept all quests",
            "observe"
        });
        RegisterTest("quest_no_way_to_do_it_is_dropped", {
            needAlive,
            "monitor has item 16783 < 1 => pass \"The bot dropped the quest, and gave back its bundle\"",
            "monitor time > 30 => fail \"The bot kept a quest it has no way to do\"",
            "require bot is level=22 class=warrior race=orc",
            "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
            "teleport 1;172;-4700;19;0",
            "nc +rpg quest",
            "accept quest 6543",
            "wait 3",
            "do action clean quest log",
            "observe"
        });

        std::vector<std::string> lines = {
            needAlive,
            "monitor time > 30 => pass \"The bot kept the quest it only has to hand in\"",
            "require bot is level=25 class=warrior race=orc",
            "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
            "teleport 1;172;-4700;19;0",
            "nc +rpg quest", // What cleaning the log belongs to
            "accept quest 1130" };
        for (std::string const& line : quests(log.size()))
            lines.push_back(line);
        lines.insert(lines.end(), { "wait 3", "do action clean quest log", "wait 3", "require quest 1130", "observe" });
        RegisterTest("quest_to_hand_in_is_kept", lines);
    }

    // Items of quests that are not in the log go, whatever the quest; those a quest in the log asks for stay, and those that an earlier
    // quest gave for one still to come, which cannot be had again (2026-12-29).
    for (auto const& [name, setup, item, thrown] : std::vector<std::tuple<std::string, std::string, std::string, bool>>{
        { "of_dropped_quest", "", "5058", true },
        { "given_by_dropped_quest", "", "5088", true },
        { "unless_in_log", "accept quest 868", "5058", false },
        { "unless_from_earlier_quest", "", "4904", false } })
    {
        std::vector<std::string> lines = {
            needAlive,
            "monitor has item " + item + " < 1 => " + (thrown ? "pass \"The bot threw it out after <time elapsed>\"" : "fail \"The bot threw out what it needs\""),
            std::string("monitor time > 40 => ") + (thrown ? "fail \"The bot kept it\"" : "pass \"The bot kept it\""),
            "require bot is level=20 class=warrior race=orc",
            "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
            "teleport 1;172;-4700;19;0" };
        if (!setup.empty())
            lines.push_back(setup);
        lines.insert(lines.end(), { "give " + item, "wait 3", thrown ? "do action destroy quest leftovers" : "do refused action destroy quest leftovers", "observe" });
        RegisterTest("quest_leftover_goes_" + name, lines);
    }

    // Bags full of junk: a few of the cheapest stacks go, the dear pieces and the rest of the cheap ones stay for the vendor.
    RegisterTest("scenario_throws_out_cheapest_first", {
        needAlive,
        "monitor has item 4558 < 1 => fail \"The bot threw the barrel out, worth 15 silver\"",
        "monitor has item 21227 < 1 => fail \"The bot threw the skull out, worth 75 silver\"",
        "monitor has item 4814 < 1 => fail \"The bot threw every fang out\"",
        "monitor value uint8 bag space < 90 => pass \"The bot threw out a few fangs after <time elapsed>\"",
        "monitor time > 40 => fail \"The bot kept its bags full\"",
        "require bot is level=20 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;172;-4700;19;0",
        "give 4558",
        "give 21227",
        "give 4814 fill",
        "wait 5",
        "do action smart destroy item",
        "observe"
    });

    // A rogue with throwing knives in hand and a common bow in its bags: it has to put the bow on and part with every knife.
    RegisterTest("scenario_rogue_prefers_bow_to_throwing_knives", {
        needAlive,
        "monitor has item 2947 < 1 => pass \"The rogue took the bow and threw the knives out after <time elapsed>\"",
        "monitor time > 30 => fail \"The rogue held on to its throwing knives\"",
        "require bot is level=14 class=rogue race=orc",
        "learn 264",
        "equip 2947",
        "give 2507",
        "give 2947 fill",
        "nc -bg,-travel,-rpg,-wander",
        "teleport 1;172;-4700;19;0",
        "wait 5",
        "do action smart destroy item",
        "observe"
    });

    // The same for a warrior, with a gun.
    RegisterTest("scenario_warrior_prefers_gun_to_throwing_axes", {
        needAlive,
        "monitor has item 3111 < 1 => pass \"The warrior took the gun and threw the axes out after <time elapsed>\"",
        "monitor time > 30 => fail \"The warrior held on to its throwing axes\"",
        "require bot is level=14 class=warrior race=orc",
        "learn 266",
        "equip 3111",
        "give 2511",
        "give 3111 fill",
        "nc -bg,-travel,-rpg,-wander",
        "teleport 1;172;-4700;19;0",
        "wait 5",
        "do action smart destroy item",
        "observe"
    });

    // With a little money in Orgrimmar, not knowing any bow, gun or crossbow: to a weapon master for the lesson in bows.
    RegisterTest("rpg_rogue_learns_bows", {
        needAlive,
        "require bot is level=15 class=rogue race=orc",
        "unlearn 264",
        "unlearn 266",
        "unlearn 5011",
        "monitor knows 264 => pass \"The rogue learned to use a bow after <time elapsed>\"",
        "monitor time > 400 => fail \"The rogue did not learn to use a bow, it is at <current position>\"",
        "money 5000",
        "nc -bg,-travel",
        "teleport 1;1684;-4455;20;4.7",
        "wait 35", // What it can pay for is looked up every 30 seconds.
        "nc +travel",
        "observe"
    });

    // A mage of level 21 has 600 to 850 health: at 65% a Healing Potion (280 to 360) makes up for what is missing, a Lesser
    // one doesn't, and a Greater one is more than it takes. One of each, so what is gone tells which it drank.
    RegisterTest("scenario_potion_fits_the_gap", {
        needAlive,
        "monitor has item 1710 < 1 => fail \"The bot drank the Greater Healing Potion\"",
        "monitor has item 858 < 1 => fail \"The bot drank the Lesser Healing Potion\"",
        "monitor has item 929 < 1 => pass \"The bot drank the Healing Potion after <time elapsed>\"",
        "monitor time > 20 => fail \"The bot drank nothing\"",
        "require bot is level=21 class=mage race=undead",
        "take potions",
        "give 858",
        "give 1710",
        "give 929",
        "nc -bg,-travel,-rpg,-wander",
        "teleport 1;172;-4700;19;0",
        "spawn mob 95 dist=2 level=21 aggro",
        "wait 2",
        "wound 65",
        "do soon action healing potion",
        "observe"
    });

    // In a fight with a potion of either kind it drinks one, and hurt again right after it can't drink the other: they share a
    // cooldown of two minutes.
    RegisterTest("scenario_potion_cooldown", {
        needAlive,
        "monitor has item 929 < 1 => fail \"The bot drank a second potion after <time elapsed>\"",
        "monitor time > 25 => pass \"The bot drank one potion and kept to the cooldown\"",
        "require bot is level=30 class=warrior race=orc",
        "take potions",
        "give 1710",
        "give 929",
        "nc -bg,-travel,-rpg,-wander",
        "teleport 1;172;-4700;19;0",
        "spawn mob 95 dist=2 level=22 aggro",
        "wait 2",
        "wound 50",
        "do soon action healing potion",
        "wound 50",
        "do refused action healing potion",
        "wait 5",
        "do refused action healing potion",
        "observe"
    });

    // Badly hurt in a fight with an empty bag there is nothing to drink; given a potion, it drinks that at once.
    RegisterTest("scenario_drinks_only_its_own_potion", {
        needAlive,
        "require bot is level=30 class=warrior race=orc",
        "take potions",
        "nc -bg,-travel,-rpg,-wander",
        "teleport 1;172;-4700;19;0",
        "spawn mob 95 dist=2 level=22 aggro",
        "wait 2",
        "wound 15",
        "do refused action healing potion",
        "give 929",
        "monitor has item 929 < 1 => pass \"The bot drank its own potion after <time elapsed>\"",
        "monitor time > 40 => fail \"The bot did not drink the potion it was given\"",
        "observe"
    });

    // With the skill for bows and no weapon, in the middle of Orgrimmar: to a vendor who sells one, and wear it.
    RegisterTest("rpg_rogue_buys_a_bow", {
        needAlive,
        "require bot is level=15 class=rogue race=orc",
        "take ranged",
        "learn 264",
        "unlearn 266",
        "unlearn 5011",
        "monitor has item 2507 > 0 => pass \"The rogue bought a Laminated Recurve Bow after <time elapsed>\"",
        "monitor has item 11303 > 0 => pass \"The rogue bought a Fine Shortbow after <time elapsed>\"",
        "monitor has item 11304 > 0 => pass \"The rogue bought a Fine Longbow after <time elapsed>\"",
        "monitor has item 2511 > 0 => pass \"The rogue bought a Hunter's Boomstick after <time elapsed>\"",
        "monitor time > 400 => fail \"The rogue bought no bow, it is at <current position>\"",
        "money 9000",
        "nc -bg,-travel",
        "teleport 1;1684;-4455;20;4.7",
        "wait 35", // What it can pay for is looked up every 30 seconds.
        "nc +travel",
        "observe"
    });

    // Out of arrows near Razor Hill: it goes and buys them, a hunter four stacks. Until 2026-12-22 they were free.
    RegisterTest("hunter_goes_for_arrows", {
        needAlive,
        "monitor has item 2515 > 799 => pass \"The hunter bought four stacks of Sharp Arrows after <time elapsed>\"",
        "monitor time > 300 => fail \"The hunter has no full stock of arrows, it is at <current position>\"",
        "require bot is level=14 class=hunter race=orc",
        "take ranged",
        "learn 264",
        "equip 2507",
        "do action equip upgrades",
        "take ammo",
        "money 3000",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;172;-4700;19;0",
        "wait 35",
        "nc +travel,+rpg",
        "observe"
    });

    // Only axes, as Drugthima and Minme (2026-12-24): a hunter who can dual wield, with nothing in the other hand.
    RegisterTest("hunter_goes_for_second_weapon", {
        needAlive,
        "monitor wears second weapon => pass \"The hunter wears a second weapon after <time elapsed>, at <current position>\"",
        "monitor time > 240 => fail \"The hunter has no second weapon, it is at <current position>\"",
        "require bot is level=20 class=hunter race=orc",
        "learn 674",
        "equip 790", // Forester's Axe, main hand only
        "take offhand",
        // A hungry pet comes first, and what it eats differs: meat, fish, bread, cheese, fruit and mushrooms
        "give 3770 20", "give 4593 20", "give 4542 20", "give 422 20", "give 4538 20", "give 4606 20",
        "money 20000",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;2050;-4790;24;0",
        "wait 35",
        "nc +travel,+rpg",
        "observe"
    });

    // Where Onnu stood after the bank, two hundred yards from the Wellers, and went elsewhere.
    RegisterTest("hunter_goes_for_second_weapon_stormwind", {
        needAlive,
        "monitor wears second weapon => pass \"The hunter wears a second weapon after <time elapsed>, at <current position>\"",
        "monitor time > 240 => fail \"The hunter has no second weapon, it is at <current position>\"",
        "require bot is level=20 class=hunter race=dwarf",
        "learn 674",
        "equip 790", // Forester's Axe, main hand only
        "take offhand",
        // A hungry pet comes first, and what it eats differs: meat, fish, bread, cheese, fruit and mushrooms
        "give 3770 20", "give 4593 20", "give 4542 20", "give 422 20", "give 4538 20", "give 4606 20",
        "money 20000",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 0;-8892;637;100.3;0",
        "wait 35",
        "nc +travel,+rpg",
        "observe"
    });

    // 40 silver, far too little for all the lessons of a rogue of level 16, but enough for the old ones like Dual Wield.
    RegisterTest("rogue_goes_to_learn_dual_wield", {
        needAlive,
        "monitor knows 674 => pass \"The rogue learned Dual Wield after <time elapsed>\"",
        "monitor time > 400 => fail \"The rogue did not learn Dual Wield, it is at <current position>\"",
        "require bot is level=16 class=rogue race=orc",
        "unlearn 674",
        "learn 264",
        "money 4000",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;172;-4700;19;0",
        "wait 35",
        "nc +travel,+rpg",
        "observe"
    });

#ifdef MANGOSBOT_ZERO
    // Dwarf shamans and undead paladins (2026-12-25) learn from their own trainers what others get for class quests.
    struct NewPair { std::string name, bot, place; uint32 spell; };
    for (NewPair const& pair : std::vector<NewPair>{
            { "dwarf_shaman_learns_searing_totem", "level=10 class=shaman race=dwarf", "0;-5597.7;-521.9;399.7;4.8", 3599 },    // Kharanos
            { "undead_paladin_learns_redemption", "level=12 class=paladin race=undead", "0;2262.3;244.3;33.7;3.4", 7328 } })    // Brill
    {
        const std::string spell = std::to_string(pair.spell);
        RegisterTest(pair.name, {
            needAlive,
            "monitor knows " + spell + " => pass \"The bot learned the spell after <time elapsed>\"",
            "monitor time > 400 => fail \"The bot did not learn the spell, it is at <current position>\"",
            "require bot is " + pair.bot,
            "unlearn " + spell,
            "money 9000",
            "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
            "teleport " + pair.place,
            "wait 35", // What it can pay for is looked up every 30 seconds.
            "nc +travel,+rpg",
            "observe"
        });
    }

    // A human paladin still has Redemption from a quest, so it doesn't look for a trainer of it: that one is in Brill.
    RegisterTest("human_paladin_wants_no_redemption_lesson", {
        needAlive,
        "require bot is level=12 class=paladin race=human",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "unlearn 7328",
        "wait 35",
        // Redemption costs 1000.
        "monitor value uint32 train cost::0 > 999 => fail \"The bot wants the lesson\"",
        "monitor time > 45 => pass \"The bot does not want the lesson\"",
        "observe"
    });

    // Earth at level 4 and fire at 10, but not water, which comes at 20.
    RegisterTest("dwarf_shaman_gets_totems", {
        needAlive,
        "require bot is level=1 class=shaman race=dwarf",
        "reach level 10",
        "monitor has item 5175 < 1 => fail \"The bot has no Earth Totem\"",
        "monitor has item 5176 < 1 => fail \"The bot has no Fire Totem\"",
        "monitor has item 5177 > 0 => fail \"The bot has a Water Totem too early\"",
        "monitor time > 20 => pass \"The bot has the totems for its level\"",
        "observe"
    });
#endif

    RegisterTest("rogue_goes_for_arrows", {
        needAlive,
        "monitor has item 2515 > 199 => pass \"The rogue bought a stack of Sharp Arrows after <time elapsed>\"",
        "monitor time > 300 => fail \"The rogue bought no arrows, it is at <current position>\"",
        "require bot is level=14 class=rogue race=orc",
        "take ranged",
        "learn 264",
        "equip 2507",
        "do action equip upgrades",
        "take ammo",
        "give 2287 fill", // or it goes for food first
        "money 3000",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;172;-4700;19;0",
        "wait 35",
        "nc +travel,+rpg",
        "observe"
    });

    // A warrior who fights one-handed with an orb in the other hand, in Orgrimmar where Sana sells shields (2026-12-23).
    RegisterTest("warrior_goes_for_shield", {
        needAlive,
        "monitor has item 2445 > 0 => pass \"The warrior bought a Large Metal Shield after <time elapsed>\"",
        "monitor has item 17188 > 0 => pass \"The warrior bought a Ringed Buckler after <time elapsed>\"",
        "monitor has item 1202 > 0 => pass \"The warrior bought a Wall Shield after <time elapsed>\"",
        "monitor time > 240 => fail \"The warrior bought no shield, it is at <current position>\"",
        "require bot is level=17 class=warrior race=orc",
        "equip 2028",
        "take offhand",
        "equip 15912",
        "money 50000",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;1590;-4460;8;0",
        "wait 10",
        "nc +rpg",
        "observe"
    });

    // Hurt, with some bread: it eats that, one at a time. Until 2026-12-23 food was free and never used up.
    RegisterTest("bot_eats_its_own_food", {
        needAlive,
        "monitor time > 60 => fail \"The bot did not eat and get well\"",
        "require bot is level=20 class=warrior race=orc",
        "take food",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;-6360;-3960;-58.5;0",
        "wait 3",
        "give 4542", "give 4542", "give 4542", "give 4542", "give 4542",
        "wound 35",
        "monitor has item 4542 < 3 => fail \"The bot ate everything at once\"",
        "monitor value uint8 health::self target > 85 => pass \"The bot ate its bread and was well again after <time elapsed>\"",
        "observe"
    });

    // And without any it gets none from nowhere (24005 is the food bots used to get for free): it sits down and rests.
    // A warrior is well again soon that way, a priest or mage takes minutes.
    RegisterTest("bot_without_food_only_rests", {
        needAlive,
        "monitor has aura 24005 => fail \"The bot ate food it did not have\"",
        "monitor has aura 11196 => fail \"The bot used a bandage it did not have\"",
        "monitor value uint8 health::self target > 80 => pass \"The bot rested without food and was well again after <time elapsed>\"",
        "monitor time > 120 => fail \"The bot did not rest\"",
        "require bot is level=20 class=warrior race=orc",
        "take food",
        "take potions",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;1590;-4460;8;0",
        "wait 3",
        "wound 20",
        "observe"
    });

    // A rare dagger with strength and agility is nothing to a mage, a common staff with intellect is.
    RegisterTest("mage_prefers_caster_staff", {
        needAlive,
        "monitor wears 4437 => pass \"The mage wields the Channeler's Staff after <time elapsed>\"",
        "monitor time > 90 => fail \"The mage kept the Assassin's Blade\"",
        "require bot is level=21 class=mage race=human",
        "learn 227",
        "equip 1935",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "wait 3",
        "give 4437",
        "observe"
    });

    // Bandages are made of cloth, which they use up, and teach First Aid.
    RegisterTest("bot_makes_bandages", {
        needAlive,
        "monitor has item 1251 > 9 => pass \"The bot has ten Linen Bandages after <time elapsed>\"",
        "monitor time > 120 => fail \"The bot made too few bandages\"",
        "require bot is level=20 class=warrior race=orc",
        "learn 3273",
        "learn 3275",
        "unlearn 3276",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;1590;-4460;8;0",
        "wait 3",
        "give 2589 12",
        "wait 40",
        "monitor has item 2589 > 9 => fail \"The bandages cost no cloth\"",
        "observe"
    });

    // The Tome of Divinity wants ten Linen Cloth: those are no bandages to be.
    RegisterTest("bot_keeps_quest_cloth", {
        needAlive,
        "monitor has item 1251 > 0 => fail \"The paladin made a bandage of the quest's cloth\"",
        "monitor time > 45 => pass \"The paladin kept the cloth for its quest\"",
        "require bot is level=14 class=paladin race=human",
        "learn 3273",
        "learn 3275",
        "unlearn 3276",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 0;-9460;62;56;0",
        "accept quest 1642", "complete quest 1642", "reward quest 1642",
        "accept quest 1643", "complete quest 1643", "reward quest 1643",
        "accept quest 1644",
        "give 2589 8",
        "observe"
    });

    // Someone on the road stops once, makes them all and goes on.
    RegisterTest("bot_makes_bandages_on_the_road", {
        gmInvisible,
        needAlive,
        "monitor has item 1251 > 5 => pass \"The bot has six Linen Bandages after <time elapsed>\"",
        "monitor time > 60 => fail \"The bot made too few bandages\"",
        "require bot is level=20 class=warrior race=dwarf",
        "learn 3273",
        "learn 3275",
        "unlearn 3276",
        "nc -bg,-rpg,-grind,-wander,-travel,-loot,-gather",
        "take hearthstone",
        "teleport 0;-4065.7;-2451.5;153;0",
        "wait 2",
        "set destination 0;-3753;-852;10;0",
        "wait 5",
        "give 2589 6",
        "observe",
        gmVisible
    });

    // A wounded bot uses the bandage it has.
    RegisterTest("bot_uses_its_own_bandage", {
        needAlive,
        "monitor time > 60 => fail \"The bot did not use its bandage\"",
        "require bot is level=20 class=warrior race=orc",
        "take food",
        "take potions",
        "learn 3273",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;1590;-4460;8;0",
        "wait 3",
        "give 1251",
        "wait 1",
        "wound 25",
        "monitor has item 1251 < 1 => pass \"The bot used its bandage after <time elapsed>\"",
        "observe"
    });

    // First Aid is worth a walk to its trainer: Rawrk in Razor Hill.
    RegisterTest("warrior_learns_first_aid", {
        needAlive,
        "monitor knows 3273 => pass \"The warrior learned First Aid after <time elapsed>\"",
        "monitor time > 300 => fail \"The warrior learned no First Aid, it is at <current position>\"",
        "require bot is level=12 class=warrior race=orc",
        "learn 264",
        "unlearn 3273",
        "money 20000",
        "nc -bg,-grind,-wander",
        "teleport 1;305;-4740;10;0",
        "observe"
    });

    // Out of food and drink at the Crossroads, with an innkeeper about: a priest stocks up on both.
    RegisterTest("priest_goes_for_food_and_drink", {
        needAlive,
        // The better one first, and only then the other.
        "monitor has item 1179 > 19 => pass \"The priest stocked up on Melon Juice and milk after <time elapsed>\"",
        "monitor time > 300 => fail \"The priest bought too little to drink, it is at <current position>\"",
        "require bot is level=20 class=priest race=troll",
        "take food",
        "money 50000",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;-440;-2600;96;0",
        "wait 35",
        "nc +travel,+rpg",
        "observe"
    });

    // A little water for a little mana, the dear one when much is missing (2026-12-28).
    for (auto const& [name, mana, right, wrong] : std::vector<std::array<std::string, 4>>{ { "little", "55", "1205", "1708" }, { "much", "3", "1708", "1179" } })
        RegisterTest("priest_drinks_for_" + name, {
            needAlive,
            "monitor has item " + right + " < 20 => pass \"The priest drank the right water after <time elapsed>\"",
            "monitor has item " + wrong + " < 20 => fail \"The priest drank the wrong water\"",
            "monitor time > 90 => fail \"The priest drank nothing\"",
            "require bot is level=30 class=priest race=troll",
            "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
            "teleport 1;172;-4700;19;0",
            "take food",
            "wait 30", // For its buffs
            "set mana 100",
            "give " + right + " 20", "give " + wrong + " 20",
            "wait 2",
            "set mana " + mana,
            "observe"
        });

    // A hunter keeps its quiver when it finds a bag with more room, and puts one on where a bag is.
    RegisterTest("hunter_puts_quiver_on", {
        needAlive,
        "monitor wears 11362 => pass \"The hunter wears its quiver after <time elapsed>\"",
        "monitor wears 11363 => pass \"The hunter wears its shot pouch after <time elapsed>\"",
        "monitor time > 60 => fail \"The hunter does not wear the quiver\"",
        "require bot is level=25 class=hunter race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;172;-4700;19;0",
        "give 4500 4",
        "wait 10",
        "give 11362", "give 11363", // For a bow or a gun, whichever it has
        "observe"
    });
    RegisterTest("hunter_keeps_quiver", {
        needAlive,
        "monitor wears 4499 => fail \"The hunter put a bag on, after <time elapsed>\"",
        "monitor time > 45 => pass \"The hunter did not put the bag on\"",
        "require bot is level=25 class=hunter race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;172;-4700;19;0",
        "give 4500 3", "give 11362", "give 11363",
        "wait 15",
        "give 4499",
        "observe"
    });

    // A mage without any makes its own.
    RegisterTest("mage_conjures_food_and_drink", {
        needAlive,
        "monitor has item 2136 > 9 => pass \"The mage conjured Purified Water after <time elapsed>\"",
        "monitor has item 2288 > 9 => pass \"The mage conjured Fresh Water after <time elapsed>\"",
        "monitor time > 90 => fail \"The mage conjured too little water\"",
        "require bot is level=20 class=mage race=troll",
        "take food",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;-6360;-3960;-58.5;0",
        "observe"
    });

    // Jagyl picked the practice boxes in Alther's Mill for half a day and never got the token out of the one it had come for.
    RegisterTest("rogue_picks_quest_lockbox", {
        needAlive,
        "monitor has item 7871 > 0 => pass \"The rogue has the Token of Thievery after <time elapsed>\"",
        "monitor time > 120 => fail \"The rogue has no token, it is at <current position>\"",
        "require bot is level=24 class=rogue race=human",
        "learn 1804",
        "accept quest 2282",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "teleport 0;-9228;-2700;89.2;0",
        "observe"
    });

    // Not without Thieves' Tools, which it buys.
    RegisterTest("rogue_picks_no_lock_without_tools", { needAlive, "monitor has item 7871 > 0 => fail \"It opened the box without tools\"",
        "monitor time > 60 => pass \"It left the box alone\"", "require bot is level=24 class=rogue race=human", "money 0", "learn 1804",
        "accept quest 2282", "take item 5060", "nc -bg,-travel,-rpg,-grind,-wander", "teleport 0;-9228;-2700;89.2;0", "observe" });
    RegisterTest("rogue_shops_for_thieves_tools", { needAlive, "monitor has item 5060 > 0 => pass \"The rogue has its tools after <time elapsed>\"",
        "monitor time > 400 => fail \"The rogue has no tools, it is at <current position>\"", "require bot is level=20 class=rogue race=orc",
        "money 20000", "nc -bg", "learn 1804", "take item 5060", "set skill 633 1", "give 4541 20", "give 1179 20", "give 4542 20", "give 1205 20",
        "teleport 1;-437;-2640;96;0", "observe" });

    // A new bot's outfit: four Traveler's Backpacks (and 4 gold).
    RegisterTest("new_bot_outfit", {
        needAlive,
        "monitor has item 4500 > 3 => pass \"The new bot has its four backpacks\"",
        "monitor time > 20 => fail \"The new bot lacks its backpacks\"",
        "require bot is level=1 class=warrior race=orc",
        "observe"
    });

    // New casters also have a wand for when they are level 5.
    RegisterTest("new_caster_has_wand", {
        needAlive,
        "monitor has item 11287 > 0 => pass \"The new caster has its wand\"",
        "monitor time > 20 => fail \"The new caster lacks its wand\"",
        "require bot is level=1 class=priest race=undead",
        "observe"
    });

    // At level 1 the wand is kept, not sold to the vendor or thrown out.
    RegisterTest("new_caster_keeps_wand", {
        gmInvisible,
        needAlive,
        "monitor time > 30 => pass \"The wand is still there\"",
        "monitor has item 11287 < 1 => fail \"The wand is gone\"",
        "require bot is level=1 class=warlock race=undead",
        "set destination 0;2253;270;34.3;0",
        "do sell vendor",
        "wait 3",
        "do destroy all gray",
        "observe",
        gmVisible
    });

    // From level 5 on it wears the wand.
    RegisterTest("caster_wears_wand_at_level_5", {
        gmInvisible,
        needAlive,
        "monitor time > 20 => pass \"It wears the wand\"",
        "require bot is level=5 class=mage gear=empty",
        "give 11287",
        "do equip upgrades",
        "wait 3",
        "require equip ranged=11287",
        "observe",
        gmVisible
    });

    // A rogue with Vanish and no Flash Powder, at the Crossroads where Hula'mahi sells it: it stocks up. Until 2026-12-22
    // bots needed none.
    RegisterTest("rogue_goes_for_flash_powder", {
        needAlive,
        "monitor has item 5140 > 9 => pass \"The rogue stocked up on Flash Powder after <time elapsed>\"",
        "monitor time > 300 => fail \"The rogue has no stock of Flash Powder, it is at <current position>\"",
        "require bot is level=22 class=rogue race=orc",
        "learn 1856",
        "take ranged",
        "take ammo",
        "money 50000",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;-455;-2650;96;0",
        "wait 35",
        "nc +travel,+rpg",
        "observe"
    });

    // Without powder it can't vanish; with one it can, and that one is used up.
    RegisterTest("rogue_vanish_uses_powder", {
        needAlive,
        "require bot is level=22 class=rogue race=orc",
        "learn 1856",
        "nc -bg,-travel,-rpg,-wander",
        "teleport 1;172;-4700;19;0",
        "spawn mob 95 dist=2 level=20 aggro",
        "wait 2",
        "do refused action vanish",
        "give 5140",
        "monitor has item 5140 < 1 => pass \"The rogue vanished and used up its powder after <time elapsed>\"",
        "monitor time > 30 => fail \"The rogue still has its powder\"",
        "do soon action vanish",
        "observe"
    });

    // Losing against two, it vanishes by itself, gets away from them and comes back to health. Its potions are taken, so that
    // only the escape saves it. The mobs are strong and would soon kill it.
    RegisterTest("rogue_vanishes_and_recovers", {
        needAlive,
        "monitor mob any 480 is dead => fail \"The rogue fought on and won\"",
        "monitor time > 100 => fail \"The rogue did not recover, it is at <current position>\"",
        "require bot is level=22 class=rogue race=orc",
        "learn 1856",
        "take potions",
        "give 5140",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;-6360;-3960;-58.5;0",
        "wait 3",
        "spawn mob 480 dist=3 level=20 aggro",
        "spawn mob 480 dist=4 level=20 aggro",
        "wait 3",
        "wound 18",
        "monitor value uint8 health::self target > 85 => pass \"The rogue got away and recovered after <time elapsed>, at <current position>\"",
        "observe"
    });

    // The same for a hunter with Feign Death: it stays down until they have gone home, 30 yards off, gets up and eats. Without a pet,
    // which could win the fight.
    RegisterTest("hunter_feigns_and_recovers", {
        needAlive,
        "monitor mob any 480 is dead => fail \"The hunter fought on and won\"",
        "monitor time > 150 => fail \"The hunter did not recover, it is at <current position>\"",
        "require bot is level=32 class=hunter race=orc",
        "learn 5384",
        "unlearn 13795", "unlearn 14302", "unlearn 1499", "unlearn 13809", "unlearn 13813", // Traps, which would use it up
        "take potions",
        "release pet",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;-6360;-3960;-58.5;0",
        "wait 3",
        "spawn mob 480 dist=30 level=30 aggro",
        "spawn mob 480 dist=32 level=30 aggro",
        "wait 8",
        "wound 18",
        "monitor value uint8 health::self target > 85 => pass \"The hunter got away and recovered after <time elapsed>, at <current position>\"",
        "observe"
    });

    // And with its pet, which it calls back.
    RegisterTest("hunter_feigns_with_pet", {
        needAlive,
        "monitor mob any 480 is dead => fail \"The hunter fought on and won\"",
        "monitor time > 200 => fail \"The hunter did not recover, it is at <current position>\"",
        "require bot is level=32 class=hunter race=orc",
        "learn 5384",
        "unlearn 13795", "unlearn 14302", "unlearn 1499", "unlearn 13809", "unlearn 13813", // Traps, which would use it up
        "take potions",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;-6360;-3960;-58.5;0",
        "wait 3",
        "spawn mob 480 dist=30 level=30 aggro",
        "spawn mob 480 dist=32 level=30 aggro",
        "wait 8",
        "wound 18",
        "monitor value uint8 health::self target > 85 => pass \"The hunter got away and recovered after <time elapsed>, at <current position>\"",
        "observe"
    });

    // Beside an enemy that belongs there, and so never goes away. It gets well while it lies there, and then it must get up.
    RegisterTest("hunter_gets_up_when_well", {
        needAlive,
        "monitor mob any 480 is dead => fail \"The hunter fought on and won\"",
        "monitor time > 140 => fail \"The hunter did not get well\"",
        "require bot is level=32 class=hunter race=orc",
        "learn 5384",
        "unlearn 13795", "unlearn 14302", "unlearn 1499", "unlearn 13809", "unlearn 13813", // Traps, which would use it up
        "take potions", "release pet",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;-6360;-3960;-58.5;0",
        "wait 3",
        "spawn mob 480 dist=8 level=32 aggro",
        "wait 4",
        "wound 18",
        "wait 6",
        "monitor lacks aura 5384 => pass \"The hunter got up after <time elapsed>\"",
        "monitor value uint8 health::self target > 97 => fail \"The hunter is well and still plays dead after <time elapsed>\"",
        "observe"
    });

    // Feign Death makes room for a trap in the middle of a fight, but not against two: then it may need it to get away.
    for (bool two : { false, true })
    {
        std::vector<std::string> steps = { needAlive,
            std::string("monitor casts immolation trap => ") + (two ? "fail \"The hunter spent Feign Death on a trap after <time elapsed>\"" : "pass \"The hunter laid its trap after <time elapsed>\""),
            std::string("monitor mob any 480 is dead => ") + (two ? "pass \"The hunter kept Feign Death until it had only one left, after <time elapsed>\"" : "fail \"The hunter won without a trap after <time elapsed>\""),
            std::string("monitor time > ") + (two ? "30" : "50") + " => " + (two ? "pass \"The hunter kept Feign Death\"" : "fail \"The hunter laid no trap\""),
            "require bot is level=32 class=hunter race=orc",
            "learn 5384", "learn 14302", "release pet",
            "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
            "teleport 1;-6360;-3960;-58.5;0",
            "wait 3",
            two ? "spawn mob 480 dist=12 level=28 aggro" : "spawn mob 480 dist=12 level=32 aggro" };
        if (!two)
            steps.insert(steps.begin() + 1, "monitor value uint8 health::self target < 60 => fail \"The hunter was hurt too much for a trap\"");
        if (two)
            steps.push_back("spawn mob 480 dist=13 level=28 aggro");
        steps.push_back("observe");
        RegisterTest(two ? "hunter_keeps_feign_against_two" : "hunter_feigns_for_trap", steps);
    }

    // Between Mind Blasts, before Mind Flay at level 20, a shadow priest stood there and waited. Shadow Word: Pain once is
    // enough: its 18 seconds are longer than the test.
    RegisterTest("shadow_priest_uses_wand", {
        needAlive,
        "monitor action spam shoot > 1 => pass \"The priest used its wand after <time elapsed>\"",
        "monitor time > 60 => fail \"The priest did not use its wand\"",
        "require bot is level=14 class=priest race=undead",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "co +shadow,+shadow pve,-holy,-holy pve,-discipline,-discipline pve,-offdps,-offdps pve",
        "equip 5212",
        "teleport 1;-6360;-3960;-58.5;0",
        "wait 3",
        "spawn mob 480 dist=20 level=16 aggro",
        "observe"
    });


    // The refill came within a second or so: none in a minute, and the hunter fights on in melee, here without a pet.
    RegisterTest("hunter_without_arrows_fights_on", {
        needAlive,
        "monitor mob 16422 is dead => pass \"The hunter killed its enemy without arrows or a pet after <time elapsed>\"",
        "monitor has item 2515 > 0 => fail \"The hunter was given arrows for free\"",
        "monitor time > 90 => fail \"The hunter did not kill its enemy, it is at <current position>\"",
        "require bot is level=14 class=hunter race=orc",
        "take ranged",
        "learn 264",
        "equip 2507",
        "do action equip upgrades",
        "take ammo",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;172;-4700;19;0",
        "wait 5",
        "release pet",
        "spawn mob 16422 dist=5 level=10 aggro",
        "observe"
    });

    // Three golems close together, and another by itself twice as far off the other way, that one first. On the
    // Shimmering Flats, level and with nothing else within 95 yards.
    RegisterNamedLocation("camp_side", GuidPosition(ObjectGuid(), WorldPosition(1, -6260, -3960, -58.7)));
    RegisterNamedLocation("lone_side", GuidPosition(ObjectGuid(), WorldPosition(1, -6460, -3960, -58.7)));
    RegisterTest("grind_prefers_lone_mob", {
        needAlive,
        "monitor mob 36 is dead => pass \"The bot took the mob by itself first, after <time elapsed>\"",
        "monitor mob any 480 is dead => fail \"The bot went for the group first\"",
        "monitor time > 120 => fail \"The bot killed nothing, it is at <current position>\"",
        "require bot is level=14 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;-6360;-3960;-58.5;0",
        "wait 3",
        "spawn mob 480 dist=26 toward camp_side level=12 still xp",
        "spawn mob 480 dist=29 toward camp_side level=12 still xp",
        "spawn mob 480 dist=32 toward camp_side level=12 still xp",
        "spawn mob 36 dist=45 toward lone_side level=12 still xp",
        "wait 12", // New spawns don't attack at first.
        "co -solo pull", // It can draw one out of the group as well.
        "nc -solo pull",
        "nc +grind",
        "observe"
    });

    // Nothing but a camp in sight: the bot first waits half a minute for something better to turn up.
    RegisterTest("grind_waits_before_camp", {
        needAlive,
        "monitor straight distance to 1;-6360;-3960;-58.5;0 > 8 => fail \"The bot went for the camp at once\"",
        "monitor time > 38 => pass \"The bot waited for something better than a camp\"",
        "require bot is level=14 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "co -solo pull",
        "nc -solo pull",
        "teleport 1;-6360;-3960;-58.5;0",
        "wait 3",
        "spawn mob 480 dist=26 toward camp_side level=12 still xp",
        "spawn mob 480 dist=29 toward camp_side level=12 still xp",
        "wait 12", // New spawns don't attack at first.
        "nc +grind",
        "observe"
    });

    // In the sea off Scuttle Coast, over a hole in the mesh. Without a route the chase never began: Aivuhmi hung there for
    // twenty minutes, in plain sight of the crawlers it wanted to fight (2026-12-22).
    RegisterTest("fight_swims_over_mesh_hole", {
        needAlive,
        "monitor straight distance to 1;-0.03;-5183.73;-1.84;0 > 20 => pass \"The bot swam to a crawler after <time elapsed>\"",
        "monitor time > 45 => fail \"The bot did not get to the crawler, it is at <current position>\"",
        "require bot is level=10 class=warrior race=troll",
        "take ranged",
        "take ammo",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "co -solo pull",
        "nc -solo pull",
        "teleport 1;-0.03;-5183.73;-1.84;3.1",
        "wait 3", // The crawlers that live there, on the bottom, 35 yards to either side.
        "nc +grind",
        "observe"
    });

    // The mesh has the seabed and the surface, which meet only at the shore. The crawlers that Ohjosh shot from the surface off
    // Desolace walked ashore and came back over the water, and it went the same way to them (2026-12-28).
    for (bool mob : { true, false })
        RegisterTest(mob ? "fight_mob_swims_up_from_bottom" : "fight_bot_swims_down_to_bottom", {
            needAlive,
            "monitor mob distance < 5 => pass \"They met after <time elapsed>\"",
            "monitor mob distance > 45 => fail \"One of them went a long way around, the bot is at <current position>\"",
            "monitor time > 40 => fail \"They did not meet, the bot is at <current position>\"",
            mob ? "require bot is level=40 class=hunter race=troll" : "require bot is level=40 class=warrior race=troll",
            "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
            "co -solo pull,-flee",
            "nc -solo pull",
            mob ? "wait 1" : "take ranged",
            "teleport 1;-589;2690;-1.58;0",
            "wait 3",
            "spawn mob 11562 dist=25 level=36 hp=20 bottom aggro",
            "observe"
        });

    // Three golems in a triangle, too far from each other to answer a call, but near enough to see a fight at any of them.
    // The warrior is to draw one out and kill it with the others still where they were.
    RegisterNamedLocation("camp_left", GuidPosition(ObjectGuid(), WorldPosition(1, -6315, -3951, -58.7)));
    RegisterNamedLocation("camp_right", GuidPosition(ObjectGuid(), WorldPosition(1, -6315, -3969, -58.7)));
    for (bool bow : { true, false })
        RegisterTest(bow ? "pull_with_bow" : "pull_without_bow", {
            needAlive,
            "monitor mob 36 is dead => pass \"The bot drew the mob out and killed it alone after <time elapsed>\"",
            "monitor mob any 480 is dead => pass \"The bot drew the mob out and killed it alone after <time elapsed>\"",
            "monitor value uint8 my attacker count > 1 => fail \"The others came along, at <current position>\"",
            "monitor time > 120 => fail \"The bot killed nothing, it is at <current position>\"",
            "require bot is level=14 class=warrior race=orc",
            bow ? "learn 264" : "take ranged",
            bow ? "equip 2507" : "take ammo",
            "do action equip upgrades",
            "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
            "teleport 1;-6360;-3960;-58.5;0",
            "wait 3",
            "spawn mob 36 dist=40 toward camp_side level=12 still xp",
            "spawn mob 480 dist=52 toward camp_left level=12 still xp",
            "spawn mob 480 dist=52 toward camp_right level=12 still xp",
            "wait 12",
            "nc +grind",
            "observe"
        });

    // A pull begun in stealth: each let nothing else through, and eight of twelve rogues stood still, some for two hours
    // (2026-12-23).
    RegisterTest("rogue_pulls_out_of_stealth", {
        needAlive,
        "monitor mob any 36 is dead => pass \"The rogue pulled and killed a mob after <time elapsed>\"",
        "monitor mob any 480 is dead => pass \"The rogue pulled and killed a mob after <time elapsed>\"",
        "monitor time > 100 => fail \"The rogue killed nothing, it is at <current position>\"",
        "require bot is level=16 class=rogue race=orc",
        "learn 264",
        "equip 2507",
        "do action equip upgrades",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;-6360;-3960;-58.5;0",
        "wait 3",
        "spawn mob 36 dist=40 toward camp_side level=12 still xp",
        "spawn mob 480 dist=52 toward camp_left level=12 still xp",
        "spawn mob 480 dist=52 toward camp_right level=12 still xp",
        "wait 12",
        "do action stealth",
        "do soon action attack anything",
        "nc +grind",
        "observe"
    });

    // A better quiver goes in the place of the one it wears: only one can be worn.
    RegisterTest("hunter_changes_quiver", {
        needAlive,
        "monitor wears 11362 => pass \"The hunter put the better quiver on after <time elapsed>\"",
        "monitor time > 60 => fail \"The hunter still wears its old quiver\"",
        "require bot is level=14 class=hunter race=orc",
        "take ranged",
        "learn 264",
        "equip 2507",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "teleport 1;172;-4700;19;0",
        "do action equip upgrades",
        "wait 12", // What an item is good for is remembered for ten seconds.
        "equip 2101",
        "do action equip upgrades",
        "wait 12",
        "give 11362",
        "do action equip upgrades",
        "observe"
    });

    // To a trader in the open, 45 yards off: it stops on this side of him, within reach, and doesn't run past.
    RegisterNamedLocation("Flakk", GuidPosition(ObjectGuid(HIGHGUID_UNIT, 3168u, 6381u), WorldPosition(1, 328.7f, -4763.8f, 12.6f)));
    RegisterTest("travel_stops_ahead_of_npc", {
        needAlive,
        "monitor stopped ahead of 328.7 -4763.8 from 290 -4738 => pass \"The bot stopped in front of the trader after <time elapsed>\"",
        "monitor stopped past 328.7 -4763.8 from 290 -4738 => fail \"The bot stopped past the trader, at <current position>\"",
        "monitor time > 60 => fail \"The bot did not reach the trader, it is at <current position>\"",
        "require bot is level=12 class=warrior race=orc",
        "nc -bg,-rpg,-grind,-wander",
        "teleport 1;290;-4738;11;0",
        "wait 3",
        "set destination Flakk nonforced",
        "observe"
    });

    // With money and no potion, next to the auctioneers of Orgrimmar: it has to buy some and fetch them from the mailbox.
    RegisterTest("rpg_buys_potions_at_auction", {
        needAlive,
        "monitor has item 929 > 0 => pass \"The bot had its potions after <time elapsed>\"",
        "monitor time > 400 => fail \"The bot got no potions, it is at <current position>\"",
        "require bot is level=16 class=warrior race=orc",
        "take potions",
        "money 5000",
        "nc -bg",
        "teleport 1;1684;-4455;20;4.7",
        "wait 2",
        "set value GuidPosition rpg target => closest entry::9856",
        "set value string next rpg action => rpg ah buy",
        "observe"
    });

    // At a bag vendor with money, four big bags on and the vendor's bag up for auction at three times the price: it buys none to
    // sell on. Hamerico bought five for 10 of his 15 gold, and none of them sold (2026-12-26).
    RegisterTest("buys_nothing_from_vendor_to_resell", {
        needAlive,
        "monitor has item 4497 > 0 => fail \"The bot bought a bag to sell on\"",
        "monitor time > 60 => fail \"The test did not get to its end\"",
        "require bot is level=20 class=warrior race=orc",
        "money 150000",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "auction 4497 60000",
        "teleport 1;1891.6;-4326.75;23.3;0",
        "wait 5",
        "do b vendor",
        "wait 5",
        "monitor has item 4497 < 1 => pass \"The bot left the vendor's bags alone\"",
        "observe"
    });

    // Common weapons from a vendor are for an empty hand only (the user's rule, 2026-12-28). Kareth in Orgrimmar sells Kris and Longsword.
    struct CommonWeapon { std::string name, talents, has; bool buys; };
    for (CommonWeapon const& c : { CommonWeapon{ "not_for_better_one", "talents 2", "give 2028", false }, CommonWeapon{ "for_empty_hand", "talents 2", "take offhand", true },
        CommonWeapon{ "for_empty_off_hand", "talents 1", "give 2028", true } })
        RegisterTest("buys_common_weapon_" + c.name, {
            needAlive,
            "monitor time > 60 => fail \"The test did not get to its end\"",
            "require bot is level=22 class=warrior race=orc gear=empty",
            c.talents,
            "learn 674",
            "learn 198",
            "learn 201",
            "learn 1180",
            c.has, // Hammer, of level 16
            "nc -bg,-travel,-rpg,-grind,-wander",
            "do equip upgrades",
            "wait 3",
            c.has == "give 2028" ? "require equip main hand=2028" : "wait 1",
            "money 150000",
            "teleport 1;1750;-4319;6.5;0",
            "wait 5",
            "do b vendor",
            "wait 5",
            std::string("monitor has item 2209 > 0 => ") + (c.buys ? "pass" : "fail") + " \"The warrior bought a Kris\"",
            std::string("monitor has item 923 > 0 => ") + (c.buys ? "pass" : "fail") + " \"The warrior bought a Longsword\"",
            std::string("monitor time > 45 => ") + (c.buys ? "fail" : "pass") + " \"The warrior bought no weapon\"",
            "observe"
        });

    // Common gear is for a vendor, not for the auction house, whatever it might bring there (the user's rule, 2026-12-28).
    RegisterTest("sells_common_gear_to_vendor", {
        needAlive,
        "require bot is level=40 class=warrior race=orc",
        "money 20000",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "auction 7809 60000",
        "auction 923 90000",
        "give 7809", // Easter Dress
        "give 923", // Longsword
        "wait 3",
        "monitor value uint32 item count::usage 9 > 0 => fail \"The bot wants to auction common gear\"",
        "monitor value uint32 item count::usage 12 > 1 => pass \"It is for a vendor\"",
        "monitor time > 25 => fail \"The bot has no use for it at all\"",
        "observe"
    });

    // An enchanter with the recipe for a Lesser Mystic Wand, which takes one Star Wood of 45 silver: enough for two, not a stack.
    RegisterTest("enchanter_buys_star_wood_for_two_wands", {
        needAlive,
        "monitor has item 11291 > 2 => fail \"The bot bought more Star Wood than two wands take\"",
        "monitor time > 60 => fail \"The bot bought no Star Wood\"",
        "require bot is level=26 class=warrior race=orc",
        "money 150000",
        "nc -bg,-travel,-rpg,-grind,-wander",
        "learn 14809",
        "teleport 1;1918.26;-4436.26;24.6;0",
        "wait 5",
        "do b vendor",
        "wait 5",
        "monitor has item 11291 > 1 => pass \"The bot bought Star Wood for two wands\"",
        "observe"
    });

    // A bot makes its home at an inn where the zone suits its level, or in a capital. The first is the control for the second.
    struct InnCase { std::string name; int level; std::string place; int innkeeper; bool binds; };
    for (InnCase const& c : std::vector<InnCase>{
        { "binds_in_razor_hill_at_14", 14, "1;338;-4689;16.5;0", 6928, true },
        { "does_not_bind_in_razor_hill_at_26", 26, "1;338;-4689;16.5;0", 6928, false },
        { "does_not_bind_in_ratchet_at_9", 9, "1;-1048;-3665;23.9;0", 6791, false },
        { "binds_in_crossroads_at_26", 26, "1;-409;-2645;96.2;0", 3934, true },
        { "binds_in_orgrimmar_at_30", 30, "1;1632;-4438;15.5;0", 6929, true } })
    {
        std::string const active = "monitor value bool trigger active::rpg home bind == true => ";
        RegisterTest(c.name, {
            needAlive,
            c.binds ? "monitor time > 60 => fail \"The bot does not want to bind here\"" : "monitor time > 30 => pass \"The bot leaves its home where it is\"",
            "require bot is level=" + std::to_string(c.level) + " class=warrior race=orc",
            "nc -bg,-travel,-rpg,-grind,-wander",
            "teleport " + c.place,
            "wait 5",
            "set value GuidPosition rpg target => closest entry::" + std::to_string(c.innkeeper),
            active + (c.binds ? "pass \"The bot wants to bind here\"" : "fail \"The bot wants to bind here\""),
            "observe"
        });
    }

    // Of two pairs of boots among the thousands of auctions it has to find both, and buy the better pair only (2026-12-25).
    // It has its potions, which would send it to the mailbox anyway. Any other bot that buys at the same time may take the boots.
    RegisterTest("rpg_buys_best_gear_at_auction", {
        needAlive,
        "monitor has item 3302 > 0 => fail \"The bot bought the lesser boots\"",
        "monitor wears 12982 => pass \"The bot wore the better boots after <time elapsed>\"",
        "monitor time > 420 => fail \"The bot wears no new boots, it is at <current position>\"",
        "require bot is level=16 class=warrior race=orc",
        "money 100000",
        "give 929 40",
        "nc -bg",
        "auction 3302 1000",
        "auction 12982 9000",
        "teleport 1;1684;-4455;20;4.7",
        "wait 2",
        "set value GuidPosition rpg target => closest entry::9856",
        "set value string next rpg action => rpg ah buy",
        "observe"
    });

    // With money to spare it takes along four stacks, and keeps them: more than two stacks used to count as surplus.
    RegisterTest("rpg_stocks_up_on_potions", {
        needAlive,
        "monitor value uint32 item count::healing potion > 19 => pass \"The bot had its potions after <time elapsed>\"",
        "monitor time > 540 => fail \"The bot got too few potions, it is at <current position>\"",
        "require bot is level=16 class=warrior race=orc",
        "take potions",
        "money 50000",
        "nc -bg",
        "teleport 1;1684;-4455;20;4.7",
        "wait 2",
        "set value GuidPosition rpg target => closest entry::9856",
        "set value string next rpg action => rpg ah buy",
        "observe"
    });

    // Out of potions in Razor Hill, with a quest to do there: the auction house of Orgrimmar is 1,400 yards away (2026-12-24).
    RegisterTest("travel_far_for_potions_when_out", {
        needAlive,
        "monitor straight distance to 1;1684;-4455;20;0 < 700 => pass \"The bot was on its way to the auction house after <time elapsed>\"",
        "monitor time > 360 => fail \"The bot did not go to the auction house, it is at <current position>\"",
        "require bot is level=10 class=warrior race=orc",
        "take potions",
        "give 4541 20",                                     // nor out of anything else: food, arrows and bullets have shops nearby
        "give 2515 200",
        "give 2519 200",
        "money 30000",
        "nc -bg",
        "accept quest 784",
        "teleport 1;317;-4700;17;0",
        "observe"
    });

    // Below level 10 it makes no trip for potions, with the same money in the same place (the user's wish, 2026-12-24).
    RegisterTest("travel_not_for_potions_below_10", {
        needAlive,
        "monitor value bool should buy potions == true => fail \"The bot wants to go for potions\"",
        "monitor time > 25 => pass \"The bot does without potions\"",
        "require bot is level=9 class=warrior race=orc",
        "take potions",
        "money 30000",
        "nc -bg,-travel,-rpg,-grind",
        "teleport 1;317;-4700;17;0",
        "observe"
    });

    // Across the city from the auction house, with money for a potion or two but not for its trainer: it has to go there for them.
    RegisterTest("rpg_goes_to_auction_for_potions", {
        needAlive,
        "monitor value uint32 item count::healing potion > 0 => pass \"The bot had its potions after <time elapsed>\"",
        "monitor straight distance to 1;1684;-4455;20;0 > 700 => fail \"The bot left the city, it is at <current position>\"",
        "monitor time > 540 => fail \"The bot got no potions, it is at <current position>\"",
        "require bot is level=16 class=warrior race=orc",
        "take potions",
        "money 3000",
        "nc -bg",
        "teleport 1;1850;-4530;24;0",
        "observe"
    });

    // Critters give no experience and next to no loot: Klickish (28) killed a rat and stood by its corpse (2026-12-25).
    {
        std::vector<std::string> lines = {
            needAlive,
            "monitor spawned mob dead => fail \"The bot killed a rat after <time elapsed>\"",
            "monitor time > 90 => pass \"The bot left the rats alone\"",
            // At 28 a rat now and then joined a fight with a boar and went for the voidwalker, and then it may be killed.
            "require bot is level=20 class=warlock race=orc",
            "nc -bg,-travel,-rpg,-wander",
            "gm on",
            "teleport 1;172;-4700;19;0" };
        for (int dist = 6; dist < 26; dist += 2)
            lines.push_back("spawn mob 2110 dist=" + std::to_string(dist) + " still");
        lines.insert(lines.end(), { "gm off", "nc +grind", "observe" });
        RegisterTest("grind_leaves_critters_alone", lines);
    }

    // But the horde's Dig Rat Stew wants eight of them.
    RegisterTest("quest_dig_rat_stew_862", {
        needAlive,
        "monitor has item 5051 => pass \"The bot has a dig rat after <time elapsed>\"",
        "monitor time > 120 => fail \"The bot got no dig rat, it is at <current position>\"",
        "require bot is level=25 class=warrior race=orc",
        "nc -bg,-travel,-rpg,-wander",
        "learn 2550",
        "accept quest 862",
        "gm on",
        "teleport 1;172;-4700;19;0",
        "spawn mob 3444 dist=10 still",
        "spawn mob 3444 dist=16 still",
        "spawn mob 3444 dist=22 still",
        "gm off",
        "nc +grind",
        "observe"
    });

    // The warlock's The Binding: use the start item at the summoning circle and kill the demon that comes. In Stormwind the
    // circle is in the cellar, fifty yards below the quest giver, and all nine Alliance warlocks were stuck there: only the
    // demon was a destination, and that is nowhere until it is summoned (2026-12-25). Starts by the quest giver.
    for (auto& [name, who, quest, place] : std::vector<std::array<std::string, 4>>{
        { "quest_the_binding_voidwalker_stormwind_1689", "level=12 class=warlock race=human", "1689", "0;-8980;1038;101.5;0" },
        { "quest_the_binding_succubus_stormwind_1739", "level=22 class=warlock race=gnome", "1739", "0;-8980;1038;101.5;0" },
        { "quest_the_binding_voidwalker_orgrimmar_1504", "level=12 class=warlock race=orc", "1504", "1;1848;-4359;-14.7;0" },
        { "quest_the_binding_succubus_undercity_1474", "level=22 class=warlock race=undead", "1474", "0;1711;55;-62.2;0" } })
        RegisterTest(name, {
            needAlive,
            "monitor quest complete " + quest + " => pass \"The warlock bound its demon after <time elapsed>\"",
            "monitor time > 600 => fail \"The warlock did not finish The Binding, it is at <current position>\"",
            "require bot is " + who,
            "money 0", // Or it goes shopping first, which takes minutes.
            "nc -bg,-grind,-gather",
            "accept quest " + quest,
            "give 4541 20", "give 1179 20",
            "teleport " + place,
            "observe"
        });

    // In Ratchet the circle is there for three minutes after the quest is taken. This one is given the quest, so there is no
    // circle: it has to drop the quest and take it again from Strahad.
    RegisterTest("quest_the_binding_felhunter_circle_missed_1795", {
        needAlive,
        "monitor quest complete 1795 => pass \"The warlock bound its demon after <time elapsed>\"",
        "monitor time > 840 => fail \"The warlock did not finish The Binding, it is at <current position>\"",
        "require bot is level=30 class=warlock race=orc",
        "money 0",
        "nc -bg,-grind,-gather",
        "accept quest 1801", "complete quest 1801", "reward quest 1801", // Or it goes to Undercity first
        "accept quest 1803", "complete quest 1803", "reward quest 1803",
        "accept quest 1805", "complete quest 1805", "reward quest 1805",
        "accept quest 1795",
        "give 4599 20", "give 1645 20",
        "teleport 1;-780;-3721;42.3;0", "wait 3", "do doquest 1795", "do action clean quest log", // From here it counts
        "observe"
    });

    // The same with the circle drawn: the quest taken from Strahad, the tome read and the felhunter killed within three minutes.
    RegisterTest("quest_the_binding_felhunter_ratchet", {
        needAlive,
        "monitor quest complete 1795 => pass \"The warlock bound its demon after <time elapsed>\"",
        "monitor time > 260 => fail \"The warlock did not finish The Binding, it is at <current position>\"",
        "require bot is level=30 class=warlock race=orc",
        "money 0",
        "nc -bg,-grind,-gather",
        "accept quest 1801", "complete quest 1801", "reward quest 1801",
        "accept quest 1803", "complete quest 1803", "reward quest 1803",
        "accept quest 1805", "complete quest 1805", "reward quest 1805",
        "give 4599 20", "give 1645 20",
        "teleport 1;-783;-3721;41.4;0", "wait 3", "do doquest 1795",
        "observe"
    });

    // The same for a feral druid, who fights as a bear and has to talk to the spirit afterwards.
    // Short of food or drink a bot shops first, a few minutes' walk to Camp Taurajo, and then does its quest.
    for (bool const hungry : { false, true })
        RegisterTest(hungry ? "quest_event_body_and_heart_after_shopping_6002" : "quest_event_body_and_heart_as_bear_6002", {
            needAlive,
            "monitor quest complete 6002 => pass \"The druid earned body and heart after <time elapsed>\"",
            "monitor time > " + std::string(hungry ? "900" : "240") + " => fail \"The druid did not finish Body and Heart, it is at <current position>\"",
            "require bot is level=" + std::string(hungry ? "18" : "11") + " class=druid race=tauren",
            "talents 1",
            "learn 5487",
            "nc -bg,-travel,-rpg",
            hungry ? "take food" : "give 4541 20",
            hungry ? "wait 1" : "give 1179 20",
            "wait 31", // What it is short of is worked out every 30 seconds
            // The quests before it, or it goes for those
            "accept quest 5928", "complete quest 5928", "reward quest 5928",
            "accept quest 5922", "complete quest 5922", "reward quest 5922",
            "accept quest 5930", "complete quest 5930", "reward quest 5930",
            "accept quest 5932", "complete quest 5932", "reward quest 5932",
            hungry ? "money 50000" : "money 0", // No trip to the trainer
            "accept quest 6002",
            "teleport 1;-2508;-1616;99;0",
            "nc +travel,+rpg",
            "observe"
        });

    // Nobody talks to a bear: a druid still in the form it fought in, beside Kirge Sternhorn, who has a quest for it. It has its
    // buffs already, as it leaves the form to cast those.
    RegisterTest("quest_druid_leaves_bear_form_to_talk", {
        needAlive,
        "monitor quest active 854 => pass \"The druid took the quest after <time elapsed>\"",
        "monitor time > 150 => fail \"The druid did not take the quest\"",
        "require bot is level=14 class=druid race=tauren",
        "talents 1",
        "learn 5487",
        "nc -bg,-travel,-rpg,-loot,-gather,-grind,-wander",
        "give 4541 20", "give 1179 20",
        "teleport 1;-2349;-1928;96;0",
        "wait 15",
        "do action bear form",
        "wait 3",
        "nc +rpg",
        "observe"
    });

    // Two trips from the same spot: over the hill, and by the road north, which bots take to Mulgore since 2026-12-25.
    // An orc, as the hearthstone of a tauren leads straight to Mulgore.
    // Both pass without TravelPath::AvoidDetour too: the route on which bots ran back and forth here is no longer used.
    struct DetourCase { std::string name, goal, passes; };
    for (DetourCase const& c : std::vector<DetourCase>{
        { "movement_no_detour_durotar", "1;-1161;-4522;20;0", "1;-1161;-4522;20;0" },
        { "movement_road_north_durotar", "1;-1286;89;129;0", "1;-603;-4728;36;0" } })
        RegisterTest(c.name, {
            gmInvisible,
            needAlive,
            "require bot is level=60 class=warrior race=orc",
            "monitor straight distance to " + c.passes + " < 40 => pass \"The bot got there after <time elapsed>\"",
            "monitor time > 80 => fail \"The bot ran back and forth, it is at <current position>\"",
            "teleport 1;-1132;-4780;4;0",
            "wait 3",
            "set destination " + c.goal,
            "observe",
            gmVisible
        });

    RegisterTest("scenario_fury_equip_upgrades_default", {
        gmInvisible,
        needAlive,
        "require bot is level=60 class=warrior role=dps gear=empty",
        "monitor time > 10 => pass \"Test complete items properly equiped\"",
        "give 913",
        "do equip upgrades",
        "wait 5",
        "require equip main hand=913",
        "observe",
        gmVisible
    });

    // A protection warrior who can dual wield wore a second weapon rather than the shield in its bags (Drergihr, 2026-12-24).
    RegisterTest("gear_protection_warrior_carries_shield", {
        gmInvisible,
        needAlive,
        "require bot is level=20 class=warrior gear=empty",
        "monitor time > 25 => pass \"It carries the shield\"",
        "talents 2",
        "learn 674",
        "give 2028", // Hammer
        "give 2029", // Cleaver
        "do equip upgrades",
        "wait 3",
        "give 6572", // Defender Shield
        "do equip upgrades",
        "wait 3",
        "require equip off hand=6572",
        "do equip upgrades",
        "wait 3",
        "require equip off hand=6572",
        "observe",
        gmVisible
    });

    // Fifty mana on the chest of a warrior, who never gets any back: it waited for them for days (2026-12-29).
    RegisterTest("warrior_with_mana_enchant_moves_on", {
        gmInvisible,
        needAlive,
        "require bot is level=26 class=warrior gear=empty",
        "monitor value bool can move around == false => fail \"The bot waits for mana it never gets\"",
        "monitor time > 30 => pass \"The bot can move on\"",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "give 9783 enchant=857", // Raider's Chestpiece, Greater Mana
        "do equip upgrades",
        "wait 3",
        "require equip chest=9783",
        "observe",
        gmVisible
    });

    // Channis put the Robes of Arcana on, which a quest asks for, and the enchanters would have taken them apart (2027-01-01).
    RegisterTest("gear_warlock_keeps_quest_robe", {
        gmInvisible,
        needAlive,
        "require bot is level=32 class=warlock gear=empty",
        "monitor wears 5770 => fail \"It put on the robe for its quest\"",
        "monitor has item 5770 < 1 => fail \"The robe is gone\"",
        "monitor time > 40 => pass \"It keeps the robe for its quest\"",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "accept quest 1796",
        "give 5770",
        "learn 7411",
        "do equip upgrades",
        "observe",
        gmVisible
    });

    // Nobody made anything of cloth, and all tailors stood at a skill of 1 (2027-01-01).
    RegisterTest("trade_tailor_weaves", {
        gmInvisible,
        needAlive,
        "require bot is level=20 class=warrior race=human",
        "monitor has item 2996 > 4 => pass \"It wove the linen in <time elapsed>\"",
        "monitor time > 120 => fail \"It did not weave\"",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 0;215;-1420;50;0",
        "unlearn professions",
        "learn 3908",
        "give 2589 20",
        "wait 2",
        "observe",
        gmVisible
    });

    RegisterTest("trade_tailor_buys_thread", {
        needAlive,
        "require bot is level=20 class=warrior race=human",
        "monitor has item 2320 > 0 => pass \"It went for its lessons and bought thread in <time elapsed>\"",
        "monitor time > 900 => fail \"It bought no thread\"",
        "nc -bg,-grind,-gather,-travel",
        "money 50000",
        "unlearn professions",
        "learn 3908",
        "set skill 197 52",
        "give 2996 10",
        "teleport 0;-9460;40;56.5;0",
        "wait 2",
        "trade hour",
        "do action request named travel target::trade errand",
        "nc +travel",
        "observe"
    });

    // The warlocks' robes: the pattern learnt, the silk woven, and the finished robe for sale and not for its maker.
    RegisterTest("trade_tailor_makes_robe", {
        gmInvisible,
        needAlive,
        "require bot is level=32 class=warrior race=human gear=empty",
        "monitor has item 5770 > 0 => pass \"It made the robe in <time elapsed>\"",
        "monitor time > 240 => fail \"It made no robe\"",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 0;-9240;-2150;64;0",
        "unlearn 3273", // No bandages of the silk while it has not learnt the pattern yet
        "unlearn 3274",
        "unlearn 7924",
        "unlearn professions",
        "learn 3908",
        "set skill 197 150",
        "learn 3839",
        "give 5773",
        "give 4306 20",
        "give 2321 4",
        "give 3182 4",
        "observe",
        gmVisible
    });

    // Without gmInvisible: to a game master nothing is hostile.
    RegisterTest("trade_tailor_hunts_cloth", {
        needAlive,
        "require bot is level=24 class=warrior race=human",
        "monitor has item 2589 > 3 => pass \"It got linen in <time elapsed>\"",
        "monitor has item 2996 > 0 => pass \"It wove the linen it got in <time elapsed>\"",
        "monitor time > 900 => fail \"It got no linen\"",
        "nc -bg,-gather,-rpg,-travel",
        "money 0",
        "unlearn professions",
        "unlearn 3273", // Its first linen would go into bandages
        "unlearn 3274",
        "unlearn 7924",
        "learn 3908",
        "teleport 0;-9460;40;56.5;0",
        "wait 2",
        "trade hour",
        "do action request named travel target::trade errand",
        "nc +travel",
        "observe"
    });

    RegisterTest("trade_miner_smelts", {
        gmInvisible,
        needAlive,
        "require bot is level=20 class=warrior race=dwarf",
        "monitor has item 2840 > 9 => pass \"It smelted its ore in <time elapsed>\"",
        "monitor time > 120 => fail \"It did not smelt\"",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 0;-5588;-440;398;0",
        "unlearn professions",
        "learn 2575",
        "give 2770 10",
        "wait 15",
        "monitor has item 2770 > 9 => fail \"The bars cost no ore\"",
        "observe",
        gmVisible
    });

    // Miners stood at 24 on average, herbalists at 145 (2027-01-01).
    for (auto const& [name, object, skill] : { std::make_tuple("trade_miner_mines_copper", "1731", "2575"), std::make_tuple("trade_herbalist_picks_herb", "1618", "2366") })
        RegisterTest(name, {
            needAlive,
            "require bot is level=20 class=warrior race=orc",
            std::string("monitor has item ") + (skill == std::string("2575") ? "2770 > 1" : "2447 > 0") + " => pass \"It took it in <time elapsed>\"",
            "monitor time > 120 => fail \"It left it there\"",
            "nc -bg,-travel,-rpg,-grind,-wander",
            skill == std::string("2575") ? "teleport 1;172;-4700;19;0" : "teleport 1;-600;-2550;92;0",
            std::string("learn ") + skill,
            "give 2901",
            std::string("spawn object ") + object,
            "observe"
        });

    RegisterTest("trade_miner_finds_vein", {
        needAlive,
        "require bot is level=28 class=warrior race=orc gear=empty",
        "monitor has item 2770 > 0 => pass \"It mined copper in <time elapsed>\"",
        "monitor time > 900 => fail \"It mined nothing\"",
        "nc -bg,-travel",
        "unlearn professions",
        "learn 2575",
        "set skill 186 1", // Some are miners at the top of their skill already
        "give 2901",
        "teleport 1;340;-4690;16;0",
        "give 935", // Without any gear it looks for a repairer
        "do equip upgrades",
        "money 0", // No lessons of any kind first
        "wait 2",
        "trade hour",
        "do action request named travel target::trade errand",
        "nc +travel",
        "observe"
    });

    // The other crafts all stood at a skill of 1 (2027-01-02). One thing made by each, of what it has in its bags.
    struct Craft { std::string name; std::vector<std::string> has; std::string makes, place; };
    for (Craft const& c : {
        Craft{ "trade_smith_makes_bracers", { "learn 2018", "give 5956", "give 2840 10" }, "2853", "0;-5588;-440;398;0" },
        Craft{ "trade_smith_smelts_and_forges", { "learn 2018", "learn 2575", "set skill 186 1", "give 5956", "give 2901", "give 2835 5", "give 2770 10" }, "2862", "0;-5588;-440;398;0" },
        Craft{ "trade_leatherworker_makes_kit", { "learn 2108", "give 2318 10" }, "2304", "0;215;-1420;50;0" },
        Craft{ "trade_alchemist_brews", { "learn 2259", "give 2447 5", "give 765 5", "give 3371 5" }, "118", "0;-9240;-2150;64;0" },
        Craft{ "trade_engineer_makes_powder", { "learn 4036", "give 5956", "give 2835 5" }, "4357", "1;172;-4700;19;0" } })
    {
        std::vector<std::string> steps = { gmInvisible, needAlive, "require bot is level=20 class=warrior race=dwarf gear=empty",
            "monitor has item " + c.makes + " > 0 => pass \"It made it in <time elapsed>\"", "monitor time > 150 => fail \"It made nothing\"",
            "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather" };
        steps.push_back("unlearn professions");
        steps.push_back("teleport " + c.place);
        steps.insert(steps.end(), c.has.begin(), c.has.end());
        steps.push_back("observe");
        steps.push_back(gmVisible);
        RegisterTest(c.name, steps);
    }

    // And out for what it takes, also where that teaches the gatherer nothing any more.
    struct Fetch { std::string name; std::vector<std::string> has; std::string item, place; };
    for (Fetch const& c : {
        Fetch{ "trade_smith_mines_gray_copper", { "learn 2018", "learn 2575", "give 5956", "give 2901", "set skill 186 149" }, "2770", "1;340;-4690;16;0" },
        Fetch{ "trade_alchemist_picks_gray_herb", { "learn 2259", "learn 2366", "set skill 182 149" }, "765", "1;340;-4690;16;0" },
        Fetch{ "trade_leatherworker_hunts_leather", { "learn 2108", "learn 8613", "give 7005", "set skill 393 100" }, "2318", "1;-600;-2550;92;0" } })
    {
        std::vector<std::string> steps = { needAlive, "require bot is level=28 class=warrior race=orc gear=empty",
            "monitor has item " + c.item + " > 0 => pass \"It got it in <time elapsed>\"", "monitor time > 900 => fail \"It got nothing\"", "nc -bg,-travel" };
        steps.push_back("unlearn professions");
        steps.insert(steps.end(), c.has.begin(), c.has.end());
        steps.insert(steps.end(), { "teleport " + c.place, "give 935", "do equip upgrades", "money 0", "wait 2", "trade hour", "do action request named travel target::trade errand", "nc +travel", "observe" });
        RegisterTest(c.name, steps);
    }

    // A chance on hit is nothing for those who never hit. Wistine, a mage, had Flesh Piercer, as it beat another weapon without stats by its level.
    struct ProcWeapon { std::string name, who, worn, found, wields; };
    for (ProcWeapon const& c : { ProcWeapon{ "mage_turns_down_chance_on_hit", "class=mage", "3227", "3336", "3227" }, // Nightbane Staff
        ProcWeapon{ "priest_turns_down_chance_on_hit", "class=priest", "3227", "3336", "3227" },
        ProcWeapon{ "hunter_turns_down_chance_on_hit", "class=hunter", "3227", "3336", "3227" },
        ProcWeapon{ "mage_gives_up_chance_on_hit", "class=mage", "3336", "15242 property=112", "15242" }, // Honed Stiletto of Intellect
        ProcWeapon{ "rogue_takes_chance_on_hit", "class=rogue", "2819", "3336", "3336" } }) // Cross Dagger
        RegisterTest("gear_" + c.name, {
            gmInvisible,
            needAlive,
            "require bot is level=29 " + c.who + " gear=empty",
            "monitor time > 15 => pass \"It wields the right one\"",
            "learn 1180",
            "learn 227",
            "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
            "give " + c.worn,
            "do equip upgrades",
            "wait 3",
            "require equip main hand=" + c.worn,
            "give " + c.found,
            "do equip upgrades",
            "wait 3",
            "require equip main hand=" + c.wields,
            "observe",
            gmVisible
        });

    // A green sword of 2.7 seconds against the common Longsword of 2.3: only its suffix counted (2026-12-28).
    RegisterTest("gear_protection_warrior_takes_slower_weapon", {
        gmInvisible,
        needAlive,
        "require bot is level=25 class=warrior gear=empty",
        "monitor time > 15 => pass \"It took the better sword\"",
        "talents 2",
        "learn 201",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "give 923", // Longsword
        "do equip upgrades",
        "wait 3",
        "require equip main hand=923",
        "give 3186 property=1187", // Viking Sword of the Bear
        "do equip upgrades",
        "wait 3",
        "require equip main hand=3186",
        "observe",
        gmVisible
    });

    // Hatchet and mace do the same damage, 1.8 and 2.9 seconds a blow: a tank takes the faster, but at 60 as well the better one if that is slow.
    struct TankWeapon { std::string name, level, worn, found, wields; };
    for (TankWeapon const& c : { TankWeapon{ "takes_faster_of_two_alike", "26", "865", "15231", "15231" }, TankWeapon{ "keeps_faster_of_two_alike", "26", "15231", "865", "15231" },
        TankWeapon{ "takes_faster_of_two_alike_at_60", "60", "865", "15231", "15231" }, TankWeapon{ "keeps_faster_of_two_alike_at_60", "60", "15231", "865", "15231" },
        TankWeapon{ "takes_slower_better_one_at_60", "60", "15231", "15228", "15228" } }) // Smashing Star, 2.8 seconds
        RegisterTest("gear_protection_warrior_" + c.name, {
            gmInvisible,
            needAlive,
            "require bot is level=" + c.level + " class=warrior gear=empty",
            "monitor time > 15 => pass \"It wields the right one\"",
            "talents 2",
            "learn 196",
            "learn 198",
            "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
            "give " + c.worn + " property=1188", // of the Bear
            "do equip upgrades",
            "wait 3",
            "require equip main hand=" + c.worn,
            "give " + c.found + " property=1188",
            "do equip upgrades",
            "wait 3",
            "require equip main hand=" + c.wields,
            "observe",
            gmVisible
        });

    // The Flail is for the main hand only and came first, so the better mace went to the off hand and made way for the shield again.
    RegisterTest("gear_protection_warrior_swaps_main_hand_weapon", {
        gmInvisible,
        needAlive,
        "require bot is level=25 class=warrior gear=empty",
        "monitor time > 15 => pass \"It wields the better mace\"",
        "talents 2",
        "learn 198",
        "learn 674",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "give 925", // Flail
        "give 3655", // Burnished Shield
        "do equip upgrades",
        "wait 3",
        "require equip main hand=925",
        "give 15224 property=1185", // Battlesmasher of the Bear
        "do equip upgrades",
        "wait 3",
        "require equip main hand=15224",
        "require equip off hand=3655",
        "observe",
        gmVisible
    });

    // Caronato fought with a two-handed hammer, and had this mace and shield in the bags for sale (2026-12-28).
    RegisterTest("gear_protection_warrior_leaves_two_hander", {
        gmInvisible,
        needAlive,
        "require bot is level=25 class=warrior gear=empty",
        "monitor time > 15 => pass \"It fights with mace and shield\"",
        "talents 2",
        "learn 198",
        "learn 199",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "give 5322", // Demolition Hammer
        "do equip upgrades",
        "wait 3",
        "require equip main hand=5322",
        "require wants to wear 15223",
        "give 15223", // Jagged Star
        "give 3655", // Burnished Shield
        "do equip upgrades",
        "wait 3",
        "require equip main hand=15223",
        "require equip off hand=3655",
        "observe",
        gmVisible
    });

    // A poor or common one never takes the place of an uncommon one, whatever its damage (Onjain's Stone Club, 2026-12-31). It fills an empty slot.
    for (auto const& [name, who, worn, wears, found, main, off] : std::vector<std::tuple<std::string, std::string, std::string, std::string, std::string, std::string, std::string>>{
        { "rogue_sword_over_club", "class=rogue", "3740", "main hand=3740", "3787", "main hand=3740", "main hand=3740" },
        { "rogue_sword_and_blade", "class=rogue", "15213", "main hand=15213", "3787", "main hand=3787", "off hand=15213" },
        { "warrior_axe_over_maul", "class=warrior", "12249", "main hand=12249", "2533", "main hand=12249", "main hand=12249" },
        { "rogue_gloves", "class=rogue", "3058", "hands=3058", "2469", "hands=3058", "hands=3058" } })
        RegisterTest("gear_plain_" + name, {
            gmInvisible,
            needAlive,
            "require bot is level=40 gear=empty " + who,
            "monitor time > 25 => pass \"It wears what it should\"",
            "learn 201", "learn 198", "learn 197", "learn 199", "learn 674", // Swords, maces, two-handed axes and maces, two weapons
            "give " + worn,
            "do equip upgrades",
            "wait 3",
            "require equip " + wears,
            "give " + found,
            "do equip upgrades",
            "wait 3",
            "require equip " + main,
            "require equip " + off,
            "observe",
            gmVisible
        });

    // A healer puts a two-hander of a better quality away for both a weapon and a shield of such, not for less.
    for (auto const& [name, weapon, shield, wields] : std::vector<std::tuple<std::string, std::string, std::string, std::string>>{
        { "both_green", "3740", "3656", "3740" },
        { "common_shield", "3740", "2446", "13041" },
        { "common_weapon", "925", "3656", "13041" },
        { "no_shield", "3740", "", "13041" },
        { "no_weapon", "", "3656", "13041" } })
        RegisterTest("gear_holy_paladin_two_hander_" + name, {
            gmInvisible,
            needAlive,
            "require bot is level=30 class=paladin race=human gear=empty",
            "monitor time > 30 => pass \"It wields what it should\"",
            "premade talents pvp heal holy",
            "learn 202", "learn 201", "learn 198", // Swords for two hands and for one, maces
            "give 13041", // Guardian Blade
            "do equip upgrades",
            "wait 3",
            "require equip main hand=13041",
            weapon.empty() ? "wait 1" : "give " + weapon,
            shield.empty() ? "wait 1" : "give " + shield,
            "do equip upgrades",
            "wait 3",
            "require equip main hand=" + wields,
            wields == "13041" ? "wait 1" : "require equip off hand=" + shield,
            weapon != "3740" ? "wait 1" : "monitor has item 3740 < 1 => fail \"It got rid of the sword\"",
            "observe",
            gmVisible
        });

    // An orb is for a caster's other hand, and for no fighter's.
    for (auto const& [name, who, holds] : std::vector<std::tuple<std::string, std::string, bool>>{
        { "mage", "class=mage", true }, { "priest", "class=priest", true }, { "rogue", "class=rogue", false }, { "warrior", "class=warrior", false } })
        RegisterTest("gear_orb_" + name, {
            gmInvisible,
            needAlive,
            holds ? "monitor time > 25 => fail \"The orb stays in the bags\"" : "monitor time > 25 => pass \"It does not hold the orb\"",
            std::string("monitor wears 15930 => ") + (holds ? "pass \"It holds the orb\"" : "fail \"It holds the orb\""),
            "require bot is level=60 gear=empty " + who,
            "learn 1180", // Daggers
            "give 2266",
            "do equip upgrades",
            "wait 3",
            "require equip main hand=2266",
            "give 15930", // Imperial Red Scepter
            "do equip upgrades",
            "observe",
            gmVisible
        });

    // Restoration shamans do the same. At 60 a rare or epic two-hander or off-hand item takes the shield's place if it scores more.
    for (auto const& [name, who, spec, first, second, main, off] : std::vector<std::tuple<std::string, std::string, std::string, std::vector<std::string>, std::string, std::string, std::string>>{
        { "shaman_prefers_shield", "level=34 class=shaman race=orc", "talents 2", { "4826", "3656" }, "16889", "4826", "3656" },
        { "shaman_leaves_staff", "level=34 class=shaman race=orc", "talents 2", { "16889", "4826" }, "3656", "4826", "3656" },
        { "paladin_60_green_two_hander", "level=60 class=paladin race=human", "premade talents pvp heal holy", { "3740", "2021" }, "1566", "3740", "2021" },
        { "paladin_60_epic_two_hander", "level=60 class=paladin race=human", "premade talents pvp heal holy", { "18321", "14800" }, "18803", "18803", "" },
        { "paladin_60_green_offhand", "level=60 class=paladin race=human", "premade talents pvp heal holy", { "18321", "14800" }, "15930", "18321", "14800" },
        { "paladin_60_rare_offhand", "level=60 class=paladin race=human", "premade talents pvp heal holy", { "18321", "14800" }, "18695", "18321", "18695" } })
    {
        std::vector<std::string> script = {
            gmInvisible,
            needAlive,
            "require bot is gear=empty " + who,
            "monitor time > 30 => pass \"It holds what it should\"",
            spec,
            "learn 202", "learn 201", "learn 198", "learn 199", "learn 196", "learn 227" }; // Swords, maces, axes, staves
        for (std::string const& item : first)
            script.push_back("give " + item);
        script.insert(script.end(), { "do equip upgrades", "wait 3", "require equip main hand=" + first[0], "give " + second, "do equip upgrades", "wait 3", "require equip main hand=" + main });
        script.push_back(off.empty() ? "wait 1" : "require equip off hand=" + off);
        script.push_back("observe");
        script.push_back(gmVisible);
        RegisterTest("gear_healer_" + name, script);
    }

    RegisterTest("gear_holy_paladin_prefers_shield", {
        gmInvisible,
        needAlive,
        "require bot is level=33 class=paladin race=human gear=empty",
        "monitor time > 30 => pass \"It kept sword and shield\"",
        "premade talents pvp heal holy",
        "learn 202", "learn 201",
        "give 3740", "give 3656",
        "do equip upgrades",
        "wait 3",
        "require equip main hand=3740",
        "require equip off hand=3656",
        "give 1566", // Edge of the People's Militia, for two hands, with stamina
        "do equip upgrades",
        "wait 3",
        "require equip main hand=3740",
        "require equip off hand=3656",
        "observe",
        gmVisible
    });

    // Fury wants two weapons, but not at any price: a grey mace took the place of a far better axe, which was then sold (Qumollo, 2026-12-27).
    RegisterTest("gear_fury_warrior_keeps_better_two_hander", {
        gmInvisible,
        needAlive,
        "require bot is level=32 class=warrior gear=empty",
        "monitor time > 25 => pass \"It keeps the axe\"",
        "talents 1",
        "learn 197", // Two-Handed Axes
        "learn 198", // One-Handed Maces
        "give 12249", // Merciless Axe
        "do equip upgrades",
        "wait 3",
        "require equip main hand=12249",
        "give 1815", // Ornamental Mace
        "do equip upgrades",
        "wait 3",
        "require equip main hand=12249",
        "observe",
        gmVisible
    });

    // Fury fights with two weapons: together they count against the two-hander, the first waits for the second, and a shield is never one (2026-12-27).
    RegisterTest("gear_fury_warrior_takes_two_weapons", {
        gmInvisible,
        needAlive,
        "monitor wears 2220 => fail \"It carries a shield\"",
        "require bot is level=32 class=warrior gear=empty",
        "monitor time > 40 => pass \"It fights with two axes\"",
        "talents 1",
        "learn 674", // Dual Wield
        "learn 196", // One-Handed Axes
        "learn 197", // Two-Handed Axes
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "give 12249", // Merciless Axe
        "do equip upgrades",
        "wait 3",
        "require equip main hand=12249",
        "give 4825", // Callous Axe
        "give 2220", // Box Shield
        "do equip upgrades",
        "wait 3",
        "require equip main hand=12249",
        "monitor has item 4825 < 1 => fail \"It got rid of the first axe\"",
        "do sell vendor",
        "give 4825",
        "do equip upgrades",
        "wait 3",
        "require equip main hand=4825",
        "require equip off hand=4825",
        "do equip upgrades",
        "wait 3",
        "require equip off hand=4825",
        "observe",
        gmVisible
    });

    // Two come first (the user's wish, 2026-12-28), also when they are somewhat less together, and the first is worth buying.
    RegisterTest("gear_fury_warrior_prefers_two_weapons", {
        gmInvisible,
        needAlive,
        "require bot is level=32 class=warrior gear=empty",
        "monitor time > 25 => pass \"It wanted the first axe, and fights with two\"",
        "talents 1",
        "learn 674",
        "learn 196",
        "learn 197",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "give 12249", // Merciless Axe
        "do equip upgrades",
        "wait 3",
        "require equip main hand=12249",
        "require wants to wear 4568", // Grunt Axe
        "give 4568",
        "give 4568",
        "do equip upgrades",
        "wait 3",
        "require equip main hand=4568",
        "require equip off hand=4568",
        "observe",
        gmVisible
    });

    // Nobody tells it to change: what lay in the bags stayed there until the next loot, level or repair (2026-12-31).
    RegisterTest("gear_fury_warrior_changes_unasked", {
        gmInvisible,
        needAlive,
        "require bot is level=32 class=warrior gear=empty",
        "monitor wears 4568 => pass \"It took the axes from its bags\"",
        "monitor time > 100 => fail \"The axes are still in its bags\"",
        "talents 1",
        "learn 674",
        "learn 196",
        "learn 197",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "give 12249",
        "do equip upgrades",
        "wait 3",
        "require equip main hand=12249",
        "give 4568",
        "give 4568",
        "observe",
        gmVisible
    });

    // But two bad ones don't make up for a good two-hander.
    RegisterTest("gear_fury_warrior_keeps_axe_over_two_maces", {
        gmInvisible,
        needAlive,
        "monitor wears 1815 => fail \"It wields a grey mace\"",
        "require bot is level=32 class=warrior gear=empty",
        "monitor time > 25 => pass \"It keeps the axe\"",
        "talents 1",
        "learn 674",
        "learn 197",
        "learn 198", // One-Handed Maces
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "give 12249",
        "do equip upgrades",
        "wait 3",
        "give 1815", // Ornamental Mace
        "give 2028", // Hammer
        "do equip upgrades",
        "wait 3",
        "require equip main hand=12249",
        "observe",
        gmVisible
    });

    // An enhancement shaman wants a two-hander and may not have the skill yet: it kept a grey mace, and sold the better daggers and axes it found (Bangug, 2026-12-27).
    RegisterTest("gear_shaman_takes_better_one_hander", {
        gmInvisible,
        needAlive,
        "require bot is level=19 class=shaman gear=empty",
        "monitor time > 30 => pass \"It wields the better one each time\"",
        "talents 1",
        "learn 1180", // Daggers
        "learn 196", // One-Handed Axes
        "learn 198", // One-Handed Maces
        "give 1011", // Sharp Axe
        "do equip upgrades",
        "wait 3",
        "require equip main hand=1011",
        "give 1815", // Ornamental Mace
        "do equip upgrades",
        "wait 3",
        "require equip main hand=1815",
        "give 2266", // Stonesplinter Dagger
        "do equip upgrades",
        "wait 3",
        "require equip main hand=2266",
        "observe",
        gmVisible
    });

    // Nothing goes on during a cast, so nothing may come off: two hunters shot on with their two-handers in the bags (2026-12-27).
    RegisterTest("gear_stays_on_during_a_cast", {
        gmInvisible,
        needAlive,
        "require bot is level=20 class=mage gear=empty",
        "monitor time > 35 => pass \"It kept its staff in hand\"",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "learn 227", // Staves
        "give 4575", // Medicine Staff
        "do equip upgrades",
        "wait 3",
        "require equip main hand=4575",
        "do during hearthstone refused action equip upgrades",
        "require equip main hand=4575",
        "do soon action equip upgrades",
        "require equip main hand=4575",
        "observe",
        gmVisible
    });

    // With the axe broken the mace will do for now, but the axe is repaired and goes back on.
    RegisterTest("gear_fury_warrior_repairs_two_hander", {
        gmInvisible,
        needAlive,
        "monitor time > 600 => fail \"It does not wield the axe again, it is at <current position>\"",
        "require bot is level=32 class=warrior race=orc gear=empty",
        "talents 1",
        "learn 197",
        "learn 198",
        "take hearthstone", // It went to Orgrimmar for the repair
        "nc -bg,-grind,-gather,-travel,-rpg",
        "money 50000",
        "teleport 1;-362;-2572;96.5;0", // By the smiths of the Crossroads: from farther off it may pick one a long walk away
        "give 12249",
        "do equip upgrades",
        "wait 3",
        "require equip main hand=12249",
        "break weapon",
        "give 1815",
        "do equip upgrades",
        "wait 3",
        "require equip main hand=1815",
        "nc +travel,+rpg",
        "monitor has item 12249 < 1 => fail \"It got rid of the broken axe\"",
        "monitor wears 12249 => pass \"It wields the repaired axe after <time elapsed>\"",
        "observe",
        gmVisible
    });

    // A weapon it has no skill for is worth a visit to the weapon master, and goes on after the lesson (Drugthima, 2026-12-24).
    RegisterTest("hunter_learns_to_use_better_weapon", {
        needAlive,
        "monitor has item 3201 < 1 => fail \"The hunter got rid of the axe\"",
        "monitor wears 3201 => pass \"The hunter wields the axe after <time elapsed>, at <current position>\"",
        "monitor time > 240 => fail \"The hunter does not wield the axe, it is at <current position>\"",
        "require bot is level=23 class=hunter race=troll gear=empty",
        "learn 196",
        "equip 790", // Forester's Axe
        "unlearn 197", // Two-Handed Axes
        "give 3201", // Barbarian War Axe
        // A hungry pet comes first, and what it eats differs: meat, fish, bread, cheese, fruit and mushrooms
        "give 3770 20", "give 4593 20", "give 4542 20", "give 422 20", "give 4538 20", "give 4606 20",
        "money 20000",
        "nc -bg,-travel,-rpg,-grind,-wander,-loot,-gather",
        "teleport 1;2050;-4790;24;0",
        "wait 35",
        "nc +travel,+rpg",
        "observe"
    });

    // Neither has agility or stamina: the damage and the strength tell a hunter which is better (Kronurn, 2026-12-24).
    RegisterTest("gear_hunter_drops_grey_sword", {
        gmInvisible,
        needAlive,
        "require bot is level=24 class=hunter race=orc gear=empty",
        "monitor time > 20 => pass \"It wields the Executioner's Sword\"",
        "learn 202", // Two-Handed Swords
        "learn 201", // One-Handed Swords
        "give 1817", // Stock Shortsword
        "do equip upgrades",
        "wait 3",
        "require equip main hand=1817",
        "give 4818", // Executioner's Sword
        "do equip upgrades",
        "wait 3",
        "require equip main hand=4818",
        "give 922", // Dacian Falx: the same damage, but no strength
        "do equip upgrades",
        "wait 3",
        "require equip main hand=4818",
        "observe",
        gmVisible
    });

    // Four intellect and two stamina are more to a mage of level 20 than five intellect (the belts Wise Man's Belt and Jewel-encrusted Sash).
    RegisterTest("gear_levelling_mage_wants_stamina", {
        gmInvisible,
        needAlive,
        "require bot is level=20 class=mage gear=empty",
        "monitor time > 25 => pass \"It wears what suits it\"",
        "give 4786",
        "do equip upgrades",
        "wait 3",
        "require equip waist=4786",
        "give 4436",
        "do equip upgrades",
        "wait 3",
        "require equip waist=4436",
        "observe",
        gmVisible
    });

    // Four strength and four stamina rather than six strength.
    RegisterTest("gear_levelling_warrior_wants_stamina", {
        gmInvisible,
        needAlive,
        "require bot is level=20 class=warrior gear=empty",
        "monitor time > 25 => pass \"It wears what suits it\"",
        "give 5975",
        "do equip upgrades",
        "wait 3",
        "require equip waist=5975",
        "give 6382",
        "do equip upgrades",
        "wait 3",
        "require equip waist=6382",
        "observe",
        gmVisible
    });

    // At level 60 the weights for raids hold: intellect only.
    RegisterTest("gear_top_level_mage_wants_intellect", {
        gmInvisible,
        needAlive,
        "require bot is level=60 class=mage gear=empty",
        "monitor time > 25 => pass \"It wears what suits it\"",
        "give 4786",
        "do equip upgrades",
        "wait 3",
        "require equip waist=4786",
        "give 4436",
        "do equip upgrades",
        "wait 3",
        "require equip waist=4786",
        "observe",
        gmVisible
    });

    // With little on, a priest keeps three intellect and two stamina against six spirit and three intellect.
    RegisterTest("gear_levelling_priest_first_stamina_and_intellect", {
        gmInvisible,
        needAlive,
        "require bot is level=20 class=priest gear=empty",
        "monitor time > 25 => pass \"It wears what suits it\"",
        "give 2970",
        "do equip upgrades",
        "wait 3",
        "require equip legs=2970",
        "give 4316",
        "do equip upgrades",
        "wait 3",
        "require equip legs=2970",
        "observe",
        gmVisible
    });

    // With enough intellect and stamina on, the spirit counts as well.
    RegisterTest("gear_levelling_priest_then_other_stats", {
        gmInvisible,
        needAlive,
        "require bot is level=20 class=priest gear=empty",
        "monitor time > 25 => pass \"It wears what suits it\"",
        "give 2911",
        "give 1974",
        "give 2970",
        "do equip upgrades",
        "wait 3",
        "require equip legs=2970",
        "require equip waist=2911",
        "require equip wrist=1974",
        "give 4316",
        "do equip upgrades",
        "wait 3",
        "require equip legs=4316",
        "observe",
        gmVisible
    });

    // Six spirit and three intellect against five spirit and three stamina: a gain of a twentieth is not worth a change.
    RegisterTest("gear_levelling_small_gain_is_no_change", {
        gmInvisible,
        needAlive,
        "require bot is level=20 class=priest gear=empty",
        "monitor time > 25 => pass \"It wears what suits it\"",
        "give 2982",
        "do equip upgrades",
        "wait 3",
        "require equip legs=2982",
        "give 4316",
        "do equip upgrades",
        "wait 3",
        "require equip legs=2982",
        "observe",
        gmVisible
    });

    RegisterTest("scenario_follow_cross_zone_default", {
        gmInvisible,
        needAlive,
        "monitor spawn distance < 40 => pass \"Follower caught up\"",
        "monitor time > 1800 => fail \"Timeout waiting for follower catch-up\"",
        "spawn level=60 temporary=1 login=1",
        "wait 5",
        "form party",
        "wait 5",
        "teleport ironforge_outside",
        "set destination ironforge",
        "wait destination 600",
        "set destination coldridge",
        "wait destination 600",
        "set destination ironforge",
        "wait destination 600",
        "set destination ironforge",
        "observe",
        gmVisible
    });

    RegisterTest("scenario_pull_while_traveling_default", {
        "monitor dead mobs > 0 => pass \"Killed mobs while traveling\"",
        "monitor time > 600 => fail \"Timeout while traversing mob route after <time elapsed> (mobs <mobs killed>, traveled <distance traveled> / wanted <distance wanted>)\"",
        "teleport westfall",
        "set destination elwynn",
        "observe"
    });

    GenerateMovementTests(1000, 5.0f, 100000.0f);

    // Down from Thunder Bluff by the lift on its eastern side (Mesa Elevator 47297, top stop -1037;-49;140). Minme, a world
    // bot, walked to the lift again and again on 2026-12-21, stood in the air where the car stops, gave up and walked off.
    const std::string putAcross = "monitor put across => fail \"The bot was put aboard or ashore after <time elapsed>, at <current position>\"";
    RegisterTest("movement_thunder_bluff_down_by_lift", {
        needAlive,
        putAcross,
        "set transport mode 0",
        "monitor distance to 1;-1587.8;-481.5;-38;0 < 50 => pass \"The bot got down to Mulgore after <time elapsed>\"",
        "monitor time > 420 => fail \"The bot did not get down from Thunder Bluff, it is at <current position>\"",
        "require bot is level=12 class=hunter race=tauren",
        "nc -rpg,-grind,-wander",
        "teleport 1;-1070;-20;141;0",
        "set destination 1;-1587.8;-481.5;-38;0",
        "observe",
        "cleanup set transport mode default"
    });

    // Aboard without a plan, as after a restart of the server: off at the next stop. Bots went up and down (2026-12-29).
    RegisterTest("strays_off_lift_after_login", {
        needAlive,
        "monitor distance to 0;1596.2;197.1;55.5;0 < 3 => pass \"The bot got off at the top after <time elapsed>\"",
        "monitor distance to 0;1595.2;178.7;-40.5;0 < 3 => pass \"The bot got off at the bottom after <time elapsed>\"",
        "monitor time > 90 => fail \"The bot is still on the lift, at <current position>\"",
        "require bot is level=16 class=warrior race=undead",
        "nc -rpg,-grind,-wander,-travel",
        "teleport 0;1595.2;178.7;-40.5;0",
        "board transport 20652",
        "observe"
    });

    // The three lifts of the Undercity (Undervator 20655, 20652 and 20649), which the generator below passes over. Ishko, a world
    // bot, was seen stuck at one of them (2026-12-24).
    const std::vector<std::vector<std::string>> undercityLifts = {
        { "west", "0;1566;241;55.7;0", "0;1523;241;-42.5;0" },
        { "south", "0;1595;215;57.6;0", "0;1595;168;-42.5;0" },
        { "north", "0;1596;270;55.9;0", "0;1596;313;-42.5;0" }
    };
    for (auto const& lift : undercityLifts)
        for (bool down : { true, false })
            RegisterTest("movement_undercity_" + lift[0] + "_lift_" + (down ? "down" : "up"), {
                needAlive,
                putAcross,
                "set transport mode 0",
                "monitor distance to " + std::string(down ? "0;1635.0;223.0;-43.0;0" : "0;1642.0;239.0;62.6;0") + " < 10 => pass \"The bot got there after <time elapsed>\"",
                "monitor time > 120 => fail \"The bot did not take the lift, it is at <current position>\"",
                "require bot is level=16 class=warrior race=undead",
                "nc -rpg,-grind,-wander",
                "teleport " + (down ? lift[1] : lift[2]),
                "set destination " + std::string(down ? "0;1635.0;223.0;-43.0;0" : "0;1642.0;239.0;62.6;0"),
                "observe",
                "cleanup set transport mode default"
            });

    // Off the lift and on to another ride: the way from the landing into the hall. Ten world bots stood in the doors (2026-12-30).
    for (auto const& [name, landing] : std::vector<std::pair<std::string, std::string>>{
        { "north", "0;1596.04;282.74;60.05;0" }, { "south", "0;1595.38;197.71;60.05;0" } })
        RegisterTest("movement_undercity_" + name + "_landing_to_kalimdor", {
            needAlive,
            "monitor distance to 0;2066;288;97;0 < 60 => pass \"The bot walked on to the zeppelins after <time elapsed>\"",
            "monitor time > 180 => fail \"The bot did not get away from the lift, it is at <current position>\"",
            "require bot is level=30 class=warrior race=undead",
            "nc -rpg,-grind,-wander",
            "teleport " + landing,
            "set destination orgrimmar",
            "observe"
        });

    // Down the ramp to the rogue trainers under Darnassus' Cenarion Enclave, and back up. The navigation mesh was cut on the
    // ramp, so no route led to the trainers: Kittleblezz, a world bot, gave up on the way on 2026-12-22. Tile 27,13
    // has its own step height for this in mangos-classic's contrib/extractor_scripts/config.json. Without it bots going
    // down end up on the floor above the trainer; the way up worked before too.
    RegisterTest("movement_darnassus_down_to_rogue_trainer", {
        needAlive,
        "monitor distance to 1;10083.7;2546.9;1295.1;0 < 10 => pass \"The bot got to the rogue trainer after <time elapsed>\"",
        "monitor time > 240 => fail \"The bot did not get to the rogue trainer, it is at <current position>\"",
        "require bot is level=15 class=rogue race=gnome",
        "nc -rpg,-grind,-wander",
        "teleport 1;9999.1;2327.9;1331.3;0",
        "set destination 1;10083.7;2546.9;1295.1;0",
        "observe"
    });

    RegisterTest("movement_darnassus_up_from_rogue_trainer", {
        needAlive,
        "monitor distance to 1;9999.1;2327.9;1331.3;0 < 10 => pass \"The bot got up to the city after <time elapsed>\"",
        "monitor time > 240 => fail \"The bot did not get up to the city, it is at <current position>\"",
        "require bot is level=15 class=rogue race=gnome",
        "nc -rpg,-grind,-wander",
        "teleport 1;10083.7;2546.9;1295.1;0",
        "set destination 1;9999.1;2327.9;1331.3;0",
        "observe"
    });

    //Special movement: transport rides (boats/zeppelins/elevators/trams). One test per ride edge:
    //teleport to one dock, send the bot to the other side, it must wait/board/ride/disembark.
    GenerateTransportTests(100);
}
