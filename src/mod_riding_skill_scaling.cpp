#include "ScriptMgr.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "SpellMgr.h"
#include "SpellInfo.h"
#include "SpellAuras.h"
#include "SpellAuraEffects.h"
#include "ItemTemplate.h"
#include "Config.h"
#include "Chat.h"
#include "Trainer.h"
#include "NPCPackets.h"

namespace
{
    // Standard WotLK riding skill rank thresholds
    constexpr uint32 SKILL_TIER_APPRENTICE = 75;
    constexpr uint32 SKILL_TIER_JOURNEYMAN = 150;
    constexpr uint32 SKILL_TIER_EXPERT     = 225;
    constexpr uint32 SKILL_TIER_ARTISAN    = 300;

    constexpr uint32 SPELL_RIDING_APPRENTICE = 33388;
    constexpr uint32 SPELL_RIDING_JOURNEYMAN = 33391;

    // Returns true if the aura belongs to a ground or flying mount
    bool IsMountAura(Aura const* aura)
    {
        return aura &&
            (aura->HasEffectType(SPELL_AURA_MOD_INCREASE_MOUNTED_SPEED) ||
             aura->HasEffectType(SPELL_AURA_MOD_INCREASE_MOUNTED_FLIGHT_SPEED));
    }

    // Checks if the module is enabled and allowed for this player
    bool CanScaleForPlayer(Player const* player)
    {
        if (!player)
            return false;

        if (!sConfigMgr->GetOption<bool>("ModRidingSkillScaling.Enable", true))
            return false;

        if (sConfigMgr->GetOption<bool>("ModRidingSkillScaling.GMsOnly", false) && !player->IsGameMaster())
            return false;

        return true;
    }
}

// ============================================================================
// 1. World Script: Lower mount item required levels in memory on startup
// ============================================================================
class ModRidingSkillScalingWorld : public WorldScript
{
public:
    ModRidingSkillScalingWorld() : WorldScript("ModRidingSkillScalingWorld") { }

    void OnStartup() override
    {
        if (!sConfigMgr->GetOption<bool>("ModRidingSkillScaling.Enable", true))
            return;

        if (!sConfigMgr->GetOption<bool>("ModRidingSkillScaling.Level10Unlock", true))
            return;

        // Lower mount item required levels in memory (Level 20 -> 10, Level 40 -> 20)
        std::vector<ItemTemplate*> const* itemStore = sObjectMgr->GetItemTemplateStoreFast();
        if (!itemStore)
            return;

        for (ItemTemplate* itemProto : *itemStore)
        {
            if (!itemProto)
                continue;

            if (itemProto->Class != ITEM_CLASS_MISC || itemProto->SubClass != ITEM_SUBCLASS_JUNK_MOUNT)
                continue;

            if (itemProto->RequiredSkill != SKILL_RIDING)
                continue;

            if (itemProto->RequiredSkillRank == SKILL_TIER_APPRENTICE && itemProto->RequiredLevel == 20)
                itemProto->RequiredLevel = 10;
            else if (itemProto->RequiredSkillRank == SKILL_TIER_JOURNEYMAN && itemProto->RequiredLevel == 40)
                itemProto->RequiredLevel = 20;
        }
    }
};

// ============================================================================
// 2. Unit Script: Scale ground and flying mount speeds based on riding skill
// ============================================================================
class ModRidingSkillScalingUnit : public UnitScript
{
public:
    ModRidingSkillScalingUnit() : UnitScript("ModRidingSkillScalingUnit", true) { }

    void OnAuraApply(Unit* unit, Aura* aura) override
    {
        if (!unit || !IsMountAura(aura))
            return;

        Player* player = unit->ToPlayer();
        if (!CanScaleForPlayer(player))
            return;

        // Read trained riding skill and configured speed multipliers
        uint32 ridingSkill     = player->GetSkillValue(SKILL_RIDING);
        float  untrainedSpeed  = sConfigMgr->GetOption<float>("ModRidingSkillScaling.Speed.Untrained", 1.00f);
        float  apprenticeSpeed = sConfigMgr->GetOption<float>("ModRidingSkillScaling.Speed.Ground.Apprentice", 1.60f);
        float  journeymanSpeed = sConfigMgr->GetOption<float>("ModRidingSkillScaling.Speed.Ground.Journeyman", 2.00f);
        float  expertSpeed     = sConfigMgr->GetOption<float>("ModRidingSkillScaling.Speed.Fly.Expert", 3.20f);
        float  artisanSpeed    = sConfigMgr->GetOption<float>("ModRidingSkillScaling.Speed.Fly.Artisan", 5.20f);

        // Pick ground speed based on trained riding tier
        float targetGroundMult = untrainedSpeed;
        if (ridingSkill >= SKILL_TIER_JOURNEYMAN)
            targetGroundMult = journeymanSpeed;
        else if (ridingSkill >= SKILL_TIER_APPRENTICE)
            targetGroundMult = apprenticeSpeed;

        // Pick flying speed based on trained riding tier
        float targetFlightMult = targetGroundMult;
        if (ridingSkill >= SKILL_TIER_ARTISAN)
            targetFlightMult = artisanSpeed;
        else if (ridingSkill >= SKILL_TIER_EXPERT)
            targetFlightMult = expertSpeed;

        bool hasFlightEffect  = aura->HasEffectType(SPELL_AURA_MOD_INCREASE_MOUNTED_FLIGHT_SPEED);
        bool scaleGround      = sConfigMgr->GetOption<bool>("ModRidingSkillScaling.ScaleGroundMounts", true);
        bool scaleFlying      = sConfigMgr->GetOption<bool>("ModRidingSkillScaling.ScaleFlyingMounts", true);
        bool scaleFlyOnGround = sConfigMgr->GetOption<bool>("ModRidingSkillScaling.FlyingMountGroundSpeed", true);

        bool updatedGround = false;
        bool updatedFlight = false;

        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        {
            AuraEffect* aurEff = aura->GetEffect(i);
            if (!aurEff)
                continue;

            switch (aurEff->GetAuraType())
            {
                case SPELL_AURA_MOD_INCREASE_MOUNTED_SPEED:
                    // Apply ground speed bonus
                    if (scaleGround && (!hasFlightEffect || scaleFlyOnGround))
                    {
                        int32 groundBonusPct = static_cast<int32>((targetGroundMult - 1.0f) * 100.0f);
                        aurEff->ChangeAmount(groundBonusPct);
                        updatedGround = true;
                    }
                    break;

                case SPELL_AURA_MOD_INCREASE_MOUNTED_FLIGHT_SPEED:
                    // Apply air speed bonus
                    if (scaleFlying)
                    {
                        int32 flightBonusPct = static_cast<int32>((targetFlightMult - 1.0f) * 100.0f);
                        aurEff->ChangeAmount(flightBonusPct);
                        updatedFlight = true;
                    }
                    break;

                default:
                    break;
            }
        }

        // Refresh movement speeds immediately
        if (updatedGround)
            player->UpdateSpeed(MOVE_RUN, true);

        if (updatedFlight)
            player->UpdateSpeed(MOVE_FLIGHT, true);

        // Optional debug readout in chat
        if (sConfigMgr->GetOption<bool>("ModRidingSkillScaling.Debug", false) && (updatedGround || updatedFlight))
        {
            ChatHandler(player->GetSession()).PSendSysMessage(
                "[RidingScaling] Skill: %u | Ground: %.2fx | Air: %.2fx",
                ridingSkill, targetGroundMult, hasFlightEffect ? targetFlightMult : 0.0f);
        }
    }
};

// ============================================================================
// 3. Player Script: Unlock Apprentice at Level 10 and Journeyman at Level 20
// ============================================================================
class ModRidingSkillScalingPlayer : public PlayerScript
{
public:
    ModRidingSkillScalingPlayer() : PlayerScript("ModRidingSkillScalingPlayer") { }

    void OnPlayerLevelChanged(Player* player, uint8 oldLevel) override
    {
        if (!CanScaleForPlayer(player))
            return;

        if (!sConfigMgr->GetOption<bool>("ModRidingSkillScaling.Level10Unlock", true))
            return;

        uint8 newLevel = player->GetLevel();

        if (oldLevel < 10 && newLevel >= 10)
        {
            ChatHandler(player->GetSession()).SendSysMessage(
                "|cff00ff00[Riding]|r You have reached Level 10! Visit a Riding Trainer to learn Apprentice Riding (+60% speed) and purchase your first mount.");
        }
        else if (oldLevel < 20 && newLevel >= 20)
        {
            ChatHandler(player->GetSession()).SendSysMessage(
                "|cff00ff00[Riding]|r You have reached Level 20! Visit a Riding Trainer to upgrade to Journeyman Riding (+100% speed).");
        }
    }

    void OnPlayerBeforeReceiveSpellListFromTrainer(Player* player, Creature* /*trainer*/, WorldPackets::NPC::TrainerList& trainerList) override
    {
        if (!CanScaleForPlayer(player))
            return;

        if (!sConfigMgr->GetOption<bool>("ModRidingSkillScaling.Level10Unlock", true))
            return;

        for (WorldPackets::NPC::TrainerListSpell& spell : trainerList.Spells)
        {
            if (spell.SpellID == SPELL_RIDING_APPRENTICE && spell.ReqLevel == 20)
                spell.ReqLevel = 10;
            else if (spell.SpellID == SPELL_RIDING_JOURNEYMAN && spell.ReqLevel == 40)
                spell.ReqLevel = 20;
        }
    }

    void OnPlayerGetTrainerSpellState(Player const* player, uint32 /*trainerId*/, uint32 spellId, Trainer::SpellState& state) override
    {
        if (!CanScaleForPlayer(player))
            return;

        if (!sConfigMgr->GetOption<bool>("ModRidingSkillScaling.Level10Unlock", true))
            return;

        if (state != Trainer::SpellState::Unavailable)
            return;

        if (spellId == SPELL_RIDING_APPRENTICE && player->GetLevel() >= 10 && !player->HasSpell(SPELL_RIDING_APPRENTICE))
        {
            state = Trainer::SpellState::Available;
        }
        else if (spellId == SPELL_RIDING_JOURNEYMAN && player->GetLevel() >= 20 && player->HasSpell(SPELL_RIDING_APPRENTICE) && !player->HasSpell(SPELL_RIDING_JOURNEYMAN))
        {
            state = Trainer::SpellState::Available;
        }
    }
};

// Register all scripts with AzerothCore
void AddSC_mod_riding_skill_scaling()
{
new ModRidingSkillScalingWorld();
new ModRidingSkillScalingUnit();
new ModRidingSkillScalingPlayer();
}
