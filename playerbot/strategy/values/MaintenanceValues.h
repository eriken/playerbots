#pragma once
#include "playerbot/strategy/Value.h"
#include "ItemUsageValue.h"
#include "BudgetValues.h"
#include "GroupValues.h"

namespace ai
{
    class CanMoveAroundValue : public BoolCalculatedValue
    {
    public:
        CanMoveAroundValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "can move around", 2) {}
        virtual bool Calculate() override
        {
            if (bot->GetTradeData())
                return false;

            // On the way to the others of a help party, each on its own: they are anywhere on the continent.
            const bool gathers = AI_VALUE(bool, "help party gathers");

            if (!gathers && !AI_VALUE(bool, "group ready"))
                return false;

            if (AI_VALUE2(bool, "trigger active", "castnc"))
                return false;

            if (!gathers && ai->HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT))
            {
                float dist = AI_VALUE2(float, "distance", "master target");
                bool wanderTooFar = dist > ai->GetRange("wandermax");

                if (wanderTooFar)
                    return false;
            }

            return true;
        }

#ifdef GenerateBotHelp
        virtual std::string GetHelpName() { return "can move around"; } //Must equal iternal name
        virtual std::string GetHelpTypeName() { return "movement"; }
        virtual std::string GetHelpDescription() { return "This value indicates whether the bot should wait for a trade to complete, a crafting cast or for the group to have enough health/mana before moving to rpg, grind or travel targets."; }
        virtual std::vector<std::string> GetUsedValues() { return {"group ready", "trigger active"}; }
#endif 
    };

    class ShouldHomeBindValue : public BoolCalculatedValue
    {
    public:
        ShouldHomeBindValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "should home bind", 2) {}
        virtual bool Calculate() override { return AI_VALUE2(float, "distance", "home bind") > 1000.0f; };
    };


    class ShouldRepairValue : public BoolCalculatedValue
	{
	public:
        ShouldRepairValue(PlayerbotAI* ai) : BoolCalculatedValue(ai,"should repair",2) {}
        virtual bool Calculate() override { return AI_VALUE(uint8, "durability") < 30 || AI_VALUE(uint8, "lowest durability") < 10; };
    };

    class CanRepairValue : public BoolCalculatedValue
    {
    public:
        CanRepairValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "can repair",2) {}
        virtual bool Calculate() override { return  ai->HasStrategy("rpg maintenance", BotState::BOT_STATE_NON_COMBAT) && AI_VALUE(uint8, "durability inventory") < 100 && AI_VALUE(uint32, "min repair cost") < AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::repair); };
    };

    // The bot's gear is broken and it has the money to repair it: alone, it runs to a repairer rather than fight.
    class UnfitToFightValue : public BoolCalculatedValue
    {
    public:
        UnfitToFightValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "unfit to fight", 2) {}
        virtual bool Calculate() override;
    };

    // Brought back by a spirit healer, with a quarter of its strength left for up to ten minutes: wait for it to pass.
    // Bots walked off at once and died to creatures well below them, which began the sickness again (2026-12-22).
    class ShouldWaitOutSicknessValue : public BoolCalculatedValue
    {
    public:
        ShouldWaitOutSicknessValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "should wait out sickness", 2) {}
        virtual bool Calculate() override;
    };

    // Unfit to fight, out of combat, with the hearthstone ready and home far away: go home to repair. Iniand (level 17)
    // walked to the nearest repairer with broken gear, inside Moonbrook among Defias, and died 73 times (2026-12-21).
    class ShouldHearthToRepairValue : public BoolCalculatedValue
    {
    public:
        ShouldHearthToRepairValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "should hearth to repair", 2) {}
        virtual bool Calculate() override;
    };

    // Worn-out gear and not the money to mend it. Drergihr (level 20) had 43 copper and a broken axe, and died to creatures of level 14
    // for hours; Hochaaw did with 40 silver worth of loot in its bags, less than full and so not for sale (2026-12-24).
    class TooPoorToRepairValue : public BoolCalculatedValue
    {
    public:
        TooPoorToRepairValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "too poor to repair", 2) {}
        virtual bool Calculate() override { return AI_VALUE(bool, "should repair") && !ai->HasCheat(BotCheatMask::gold) && bot->GetMoney() <= AI_VALUE(uint32, "min repair cost"); };
    };

    class ShouldSellValue : public BoolCalculatedValue
    {
    public:
        ShouldSellValue(PlayerbotAI* ai, std::string name = "should sell", int checkInterval = 2) : BoolCalculatedValue(ai, name , checkInterval) {}
        virtual bool Calculate() override { return AI_VALUE(uint8, "bag space") > 80 || AI_VALUE(bool, "too poor to repair") || IsWorthATrip(); };
    protected:
        // With little money: what it could sell would add a good part to it.
        bool IsWorthATrip();
    };

    class CanSellValue : public BoolCalculatedValue
    {
    public:
        CanSellValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "can sell",2) {}
        virtual bool Calculate() override { return ai->HasStrategy("rpg vendor", BotState::BOT_STATE_NON_COMBAT) && AI_VALUE2(uint32, "item count", "usage " + std::to_string((uint8)ItemUsage::ITEM_USAGE_VENDOR)) > 0; };
    };

    class CanBuyValue : public BoolCalculatedValue
    {
    public:
        CanBuyValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "can buy", 2) {}
        virtual bool Calculate() override { return ai->HasStrategy("rpg vendor", BotState::BOT_STATE_NON_COMBAT) && !AI_VALUE(bool, "should repair") && AI_VALUE(uint8, "bag space") < 90 && (AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::ammo) || AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::consumables) || AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::gear) || AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::tradeskill)); };
    };

    class ShouldAHSellValue : public ShouldSellValue
    {
    public:
        ShouldAHSellValue(PlayerbotAI* ai) : ShouldSellValue(ai, "should ah sell", 2) {}
        virtual bool Calculate() override;
    };

    class CanAHSellValue : public BoolCalculatedValue
    {
    public:
        CanAHSellValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "can ah sell", 2) {}
        virtual bool Calculate() override { return ai->HasStrategy("rpg vendor", BotState::BOT_STATE_NON_COMBAT) && AI_VALUE2(uint32, "item count", "usage " + std::to_string((uint8)ItemUsage::ITEM_USAGE_AH)) > 1 && AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::ah) > GetAuctionDeposit(); };

        uint32 GetAuctionDeposit()
        {
            float minDeposit = 0;
            for (auto item : AI_VALUE2(std::list<Item*>, "inventory items", "usage " + std::to_string((uint8)ItemUsage::ITEM_USAGE_AH)))
            {
                uint32 deposit = ItemUsageValue::GetAhDepositCost(item->GetProto(), item->GetCount());

                if (minDeposit == 0 || deposit < minDeposit)
                    minDeposit = deposit;
            }

            return minDeposit;
        }
    };

    class CanAHBuyValue : public BoolCalculatedValue
    {
    public:
        CanAHBuyValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "can ah buy", 2) {}
        virtual bool Calculate() override { return ai->HasStrategy("rpg vendor", BotState::BOT_STATE_NON_COMBAT) && !AI_VALUE(bool, "should repair") && !AI_VALUE(bool, "should sell") && !AI_VALUE(bool, "can get mail") && AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::ah) > 0; };
    };


    // Out of healing potions, with one in the auction house of the bot's side that it can pay for.
    class ShouldBuyPotionsValue : public BoolCalculatedValue
    {
    public:
        ShouldBuyPotionsValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "should buy potions", 10) {}
        virtual bool Calculate() override;
    };

    // At an auction house anyway, with room for another stack or more: fills up, while it can pay for a full stack.
    class CanTopUpPotionsValue : public BoolCalculatedValue
    {
    public:
        CanTopUpPotionsValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "can top up potions", 10) {}
        virtual bool Calculate() override;
    };

    // Potions for its level, or gear won at an auction, are in the mail.
    class PotionsInMailValue : public BoolCalculatedValue
    {
    public:
        PotionsInMailValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "potions in mail", 5) {}
        virtual bool Calculate() override;
    
        // Worth a trip to the mailbox at once: such potions or gear.
        static bool IsWantedMail(Mail const* mail, Player const* bot);
        // Gear the bot bought at an auction, not its own that nobody wanted.
        static bool IsWonGear(Mail const* mail);
        static uint32 FreeSlots(Player const* bot);
        // Bag slots that potions leave free, for loot
        static constexpr uint32 SPARE_SLOTS = 5;
    };

    // Buying potions and fetching them are one errand: with some in the mail the bot gives up any other trip for the mailbox.
    // Only in the first ten minutes, so that one it can't reach doesn't hold the bot up.
    class LeaveForPotionsValue : public BoolCalculatedValue
    {
    public:
        LeaveForPotionsValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "leave for potions", 2) {}
        virtual bool Calculate() override;
    };

    // What the bot may spend on potions now: half of what it doesn't need for repairs.
    class PotionMoneyValue : public Uint32CalculatedValue
    {
    public:
        PotionMoneyValue(PlayerbotAI* ai) : Uint32CalculatedValue(ai, "potion money", 2) {}
        virtual uint32 Calculate() override { return AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::ammo) / 2; }
    };

    // And for more than the first stack: half of what is left after repairs, lessons and travel.
    class SparePotionMoneyValue : public Uint32CalculatedValue
    {
    public:
        SparePotionMoneyValue(PlayerbotAI* ai) : Uint32CalculatedValue(ai, "spare potion money", 2) {}
        virtual uint32 Calculate() override { return AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::consumables) / 2; }
    };

    class CanGetMailValue : public BoolCalculatedValue
    {
    public:
        CanGetMailValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "can get mail", 2) {}
        virtual bool Calculate() override;
    };

    class ShouldGetMailValue : public BoolCalculatedValue
    {
    public:
        ShouldGetMailValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "should get mail", 60) {}
        virtual bool Calculate() override;
    };

    class CanFightEqualValue: public BoolCalculatedValue
    {
    public:
        CanFightEqualValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "can fight equal",2) {}
        virtual bool Calculate() override { return AI_VALUE(uint8, "durability") > 20 && !ai->HasAura(SPELL_ID_PASSIVE_RESURRECTION_SICKNESS,bot); };
    };

    class CanFightEliteValue : public BoolCalculatedValue
    {
    public:
        CanFightEliteValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "can fight elite", 2) {}
        virtual bool Calculate() override { return bot->GetGroup() && AI_VALUE2(bool, "group and", "can fight equal") && AI_VALUE2(bool, "group and", "following party") && !AI_VALUE2(bool, "group or", "should sell,can sell"); };
    };

    class CanFightBossValue : public BoolCalculatedValue
    {
    public:
        CanFightBossValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "can fight boss", 2) {}
        virtual bool Calculate() override { return bot->GetGroup() && bot->GetGroup()->GetMembersCount() > 3 && AI_VALUE2(bool, "group and", "can fight equal") && AI_VALUE2(bool, "group and", "following party") && !AI_VALUE2(bool, "group or", "should sell,can sell"); };
    };        

    // In percent (the user's numbers, 2026-12-26).
    static constexpr uint8 EAT_BELOW_HEALTH = 75;
    static constexpr uint8 DRINK_BELOW_MANA = 60;

    class ShouldDrinkValue : public BoolCalculatedValue
    {
    public:
        ShouldDrinkValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "should drink", 2) {}
        virtual bool Calculate() override
        {
            // The mana the bot has, also as a bear or cat, who use rage or energy.
            if (!bot->GetMaxPower(POWER_MANA))
                return false;

            // A fight nearby comes first.
            if (bot->GetGroup() && !bot->InBattleGround() && IsGroupFighting(ai))
                return false;

            // While the group rests, everybody drinks until full. A leader who walks on is followed all the same, see below.
            const float enough = AI_VALUE(bool, "party recovering mana") ? PartyRecoveringManaValue::FULL_MANA : 85.0f;
            if (100.0f * bot->GetPower(POWER_MANA) / bot->GetMaxPower(POWER_MANA) >= enough)
                return false;

            Player* master = ai->GetMaster();
            if (!master)
                return true;

            if (!bot->GetGroup())
                return true;

            if (!(ai->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) ||
                ai->HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT)))
                return true;

            if (!bot->IsWithinDist(master, sPlayerbotAIConfig.EatDrinkMaxDistance))
                return true;

            if (!master->IsMoving())
                return true;

            float minDistance = sPlayerbotAIConfig.EatDrinkMinDistance;
            if (!bot->GetGroup()->IsRaidGroup())
                minDistance += sPlayerbotAIConfig.followDistance;
            else
                minDistance += sPlayerbotAIConfig.raidFollowDistance;
            
            if (bot->IsWithinDist(master, minDistance))
                return true;

            return false;
        }
    };

    class ShouldEatValue : public BoolCalculatedValue
    {
    public:
        ShouldEatValue(PlayerbotAI* ai) : BoolCalculatedValue(ai, "should eat", 2) {}
        virtual bool Calculate() override
        {
            // One that got away by Vanish stays hidden until it is well again.
            if (AI_VALUE2(uint8, "health", "self target") >= (ai->GetVanishEscape().active ? 90 : EAT_BELOW_HEALTH))
                return false;

            Player* master = ai->GetMaster();
            if (!master)
                return true;

            if (!bot->GetGroup())
                return true;

            if (!(ai->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) ||
                ai->HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT)))
                return true;

            if (!bot->IsWithinDist(master, sPlayerbotAIConfig.EatDrinkMaxDistance))
                return true;

            if (!master->IsMoving())
                return true;

            float minDistance = sPlayerbotAIConfig.EatDrinkMinDistance;
            if (!bot->GetGroup()->IsRaidGroup())
                minDistance += sPlayerbotAIConfig.followDistance;
            else
                minDistance += sPlayerbotAIConfig.raidFollowDistance;

            if (bot->IsWithinDist(master, minDistance))
                return true;

            return false;
        }
    };

    class DrinkDurationValue : public FloatCalculatedValue
    {
    public:
        DrinkDurationValue(PlayerbotAI* ai) : FloatCalculatedValue(ai, "drink duration") {}
        virtual float Calculate() override
        {
            // The free drink gives 2% a second. Any shorter and the bot keeps getting up before it is full.
            // Not with a player leading, who does not wait.
            Player* leader = ai->GetGroupMaster();
            if (leader && leader->GetPlayerbotAI() && !leader->GetPlayerbotAI()->IsRealPlayer() && AI_VALUE(bool, "party recovering mana"))
            {
                const float missing = 100.0f - 100.0f * bot->GetPower(POWER_MANA) / bot->GetMaxPower(POWER_MANA);
                return std::min(30000.0f, std::max(1000.0f, missing * 500.0f));
            }

            Player* master = ai->GetMaster();

            float mpMissingPct = 100.0f - bot->GetPowerPercent();
            float multiplier = bot->InBattleGround() ? 20000.0f : 27000.0f;
            float drinkDuration = multiplier * (mpMissingPct / 100.0f);

            if (!master)
                return drinkDuration;

            if (!bot->GetGroup())
                return drinkDuration;

            if (!(ai->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) ||
                ai->HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT)))
                return drinkDuration;

            float minDistance = sPlayerbotAIConfig.followDistance;

            if (bot->GetGroup()->IsRaidGroup())
                minDistance = sPlayerbotAIConfig.raidFollowDistance;

            if (!master->IsMoving())
                minDistance += sPlayerbotAIConfig.EatDrinkMinDistance;

            if (bot->IsWithinDist(master, minDistance))
                return drinkDuration;

            float masterOrientation = master->GetOrientation();
            float angleToBot = master->GetAngle(bot);
            float angleDiff = fabs(masterOrientation - angleToBot);

            if (angleDiff > M_PI / 2 && angleDiff < 3 * M_PI / 2)
            {
                drinkDuration *= 0.25f;
            }
            return drinkDuration;
        }
    };

    class EatDurationValue : public FloatCalculatedValue
    {
    public:
        EatDurationValue(PlayerbotAI* ai) : FloatCalculatedValue(ai, "eat duration") {}
        virtual float Calculate() override
        {
            Player* master = ai->GetMaster();

            float hpMissingPct = 100.0f - bot->GetHealthPercent();
            float multiplier = bot->InBattleGround() ? 20000.0f : 27000.0f;
            float eatDuration = multiplier * (hpMissingPct / 100.0f);
          
            if (!master)
                return eatDuration;

            if (!bot->GetGroup())
                return eatDuration;

            if (!(ai->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) ||
                ai->HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT)))
                return eatDuration;

            float minDistance = sPlayerbotAIConfig.followDistance;

            if (bot->GetGroup()->IsRaidGroup())
                minDistance = sPlayerbotAIConfig.raidFollowDistance;

            if (!master->IsMoving())
                minDistance += sPlayerbotAIConfig.EatDrinkMinDistance;

            if (bot->IsWithinDist(master, minDistance))
                return eatDuration;

            float masterOrientation = master->GetOrientation();
            float angleToBot = master->GetAngle(bot);
            float angleDiff = fabs(masterOrientation - angleToBot);

            if (angleDiff > M_PI / 2 && angleDiff < 3 * M_PI / 2)
            {
                eatDuration *= 0.25f;
            }
            return eatDuration;
        }
    };
}
