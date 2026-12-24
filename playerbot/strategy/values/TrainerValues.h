#pragma once
#include "playerbot/ServerFacade.h"

namespace ai
{
    // trainableSpellMap[TrainerType][required class/race/skill][TrainerSpell] = {trainer entry};
    typedef std::unordered_map<TrainerSpell const*, std::vector<int32>>  spellTrainerMap;
    typedef std::unordered_map<uint32, spellTrainerMap>          trainableSpellList;
    typedef std::unordered_map<TrainerType, trainableSpellList>         trainableSpellMap;

    // Rogues and warriors shoot with a bow, gun or crossbow to pull. Throwing weapons are not for them (2026-12-22).
    inline bool IsMeleeShooter(Player const* bot) { return bot->getClass() == CLASS_ROGUE || bot->getClass() == CLASS_WARRIOR; }
    // The weapon master's lessons in bows, guns and crossbows, and in throwing weapons.
    inline bool IsRangedLesson(uint32 spell) { return spell == 15994 || spell == 15995 || spell == 15996; }
    inline bool IsThrownLesson(uint32 spell) { return spell == 15997; }

    // First Aid and the bandages of it, but not the anti-venom. Every bot needs those since its bandages are real (2026-12-23).
    inline bool IsFirstAidLesson(TrainerSpell const* lesson) { return (lesson->reqSkill == SKILL_FIRST_AID && lesson->spell != 7936) || lesson->spell == 3279; }

    // Lessons worth a trip of their own: those in First Aid, and from the weapon masters who can teach a rogue or warrior its first bow, gun or crossbow, once it can pay for the lesson.
    // Any bot also goes for the skill of a better weapon that waits in its bags.
    class RangedTrainersValue : public CalculatedValue<std::vector<int32>>
    {
    public:
        RangedTrainersValue(PlayerbotAI* ai) : CalculatedValue<std::vector<int32>>(ai, "ranged trainers", 30) {}

        virtual std::vector<int32> Calculate() override;
    };

    class TrainableSpellMapValue : public SingleCalculatedValue<trainableSpellMap*>
    {
    public:
        TrainableSpellMapValue(PlayerbotAI* ai) : SingleCalculatedValue<trainableSpellMap*>(ai, "trainable spell map") {}

        virtual trainableSpellMap* Calculate() override;
        virtual ~TrainableSpellMapValue() override { delete value; }
    };

    class TrainableSpellsValue : public CalculatedValue<std::vector< TrainerSpell const*>>, public Qualified
    {
    public:
        TrainableSpellsValue(PlayerbotAI* ai, std::string name = "trainable spells", int checkInterval = 5) : CalculatedValue<std::vector<TrainerSpell const*>>(ai, name, checkInterval), Qualified(){}

        virtual std::vector<TrainerSpell const*> Calculate() override;

        virtual std::string Format() override;
    };

    class AvailableTrainersValue : public CalculatedValue<std::vector<int32>>, public Qualified
    {
    public:
        AvailableTrainersValue(PlayerbotAI* ai, std::string name = "available trainers", int checkInterval = 5) : CalculatedValue<std::vector<int32>>(ai, name, checkInterval), Qualified() {}

        virtual std::vector<int32> Calculate() override;
    };

    class TrainCostValue : public Uint32CalculatedValue, public Qualified
    {
    public:
        TrainCostValue(PlayerbotAI* ai) : Uint32CalculatedValue(ai, "train cost", 60), Qualified() {}

        virtual uint32 Calculate() override;
    };
}

