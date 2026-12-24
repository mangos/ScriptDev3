/**
 * ScriptDev3 is an extension for mangos providing enhanced features for
 * area triggers, creatures, game objects, instances, items, and spells beyond
 * the default database scripting in mangos.
 *
 * Copyright (C) 2006-2013 ScriptDev2 <http://www.scriptdev2.com/>
 * Copyright (C) 2014-2026 MaNGOS <https://www.getmangos.eu>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 * World of Warcraft, and all World of Warcraft or Warcraft art, images,
 * and lore are copyrighted by Blizzard Entertainment, Inc.
 */

/**
 * ScriptData
 * SDName:      Alterac_Valley
 * SD%Complete: 90
 * SDComment:   The generals and captains of Alterac Valley, and the side
 *              objectives of 1.12 (air strikes, cavalry, ground assault,
 *              world bosses), Classic only. Spells, timers and texts follow
 *              VMaNGOS (battleground_alterac.cpp); the 1.12 patch notes win
 *              where the two differ. The marshals, warmasters and Drek'Thar's
 *              wolves join their general through creature_linking_template.
 * SDCategory:  Battlegrounds
 * EndScriptData
 */

/**
 * ContentData
 * boss_vanndar_stormpike
 * boss_drekthar
 * boss_balinda_stonehearth
 * boss_galvangar
 * npc_av_trooper
 * npc_av_wing_commander
 * event_av_beacon_planted
 * go_av_beacon
 * npc_av_war_rider
 * npc_av_rider_commander
 * npc_av_troops_chief
 * npc_av_orders_giver
 * npc_av_quartermaster
 * npc_av_smith
 * npc_av_summoner_helper
 * npc_av_summoner
 * event_av_world_boss_summoned
 * npc_av_world_boss
 * EndContentData
 */

#include "precompiled.h"

#if defined (CLASSIC)

#include "escort_ai.h"
#include "system/system.h"
#include "BattleGroundAV.h"

/**
 * The four leaders fight in their room. Pulled further than the leash range
 * from their spawn point, they go back, heal up and say so.
 */

enum
{
    // Vanndar Stormpike
    SAY_VANNDAR_AGGRO           = -1030000,
    SAY_VANNDAR_LEASH           = -1030001,
    SAY_VANNDAR_EVADE           = -1030002,
    SAY_VANNDAR_FIGHT_1         = -1030003,                 // -1030003 to -1030008

    SPELL_AVATAR                = 19135,
    SPELL_STORMBOLT             = 19136,
    SPELL_THUNDERCLAP           = 15588,

    // Drek'Thar
    SAY_DREKTHAR_AGGRO          = -1030009,
    SAY_DREKTHAR_LEASH          = -1030010,
    SAY_DREKTHAR_EVADE          = -1030011,
    SAY_DREKTHAR_FIGHT_1        = -1030012,                 // -1030012 to -1030017

    SPELL_WHIRLWIND             = 13736,
    SPELL_KNOCKDOWN             = 19128,
    SPELL_FRENZY                = 28747,

    // Captain Balinda Stonehearth
    SAY_BALINDA_AGGRO           = -1030018,
    SAY_BALINDA_HALF_HEALTH     = -1030019,
    SAY_BALINDA_LEASH           = -1030020,

    SPELL_FIREBALL              = 20420,
    SPELL_FROSTBOLT             = 17503,
    SPELL_CONE_OF_COLD          = 22746,
    SPELL_ARCANE_EXPLOSION      = 19712,
    SPELL_POLYMORPH             = 15534,

    // Captain Galvangar
    SAY_GALVANGAR_AGGRO         = -1030021,
    SAY_GALVANGAR_HALF_HEALTH   = -1030022,
    SAY_GALVANGAR_LEASH         = -1030023,

    SPELL_MORTAL_STRIKE         = 16856,
    SPELL_CLEAVE                = 15284,
    SPELL_FRIGHTENING_SHOUT     = 19134,                    // and Drek'Thar's SPELL_WHIRLWIND

    MAX_FIGHT_TEXTS             = 6,
    MAX_HEALTH_STEPS            = 5,
};

/// How far from their spawn point the leaders may be pulled.
static const float LEASH_VANNDAR    = 35.0f;
static const float LEASH_DREKTHAR   = 33.0f;
static const float LEASH_CAPTAIN    = 45.0f;

/// How close an enemy in sight may come before the leaders attack.
static const float AGGRO_VANNDAR    = 23.0f;
static const float AGGRO_DREKTHAR   = 22.0f;
static const float AGGRO_CAPTAIN    = 28.0f;

/// The generals shout one of their fight texts when they fall below each of these.
static const float FIGHT_TEXT_HEALTH[MAX_HEALTH_STEPS] = { 80.0f, 60.0f, 40.0f, 20.0f, 5.0f };

/// Arcane Explosion and Galvangar's Whirlwind wait for this many enemies close by.
static const uint32 AOE_MIN_TARGETS = 3;
static const float AOE_RANGE        = 6.0f;

/**
 * @brief Shared part of the four leaders: their aggro radius, the leash, a
 * short global cooldown between spells and the count of enemies in melee range.
 */
struct npc_alterac_leaderAI : public ScriptedAI
{
    npc_alterac_leaderAI(Creature* pCreature, float fAggroRange, float fLeashRange) : ScriptedAI(pCreature),
        m_fAggroRange(fAggroRange),
        m_fLeashRange(fLeashRange),
        m_uiGlobalCooldown(0),
        m_bLeashed(false)
    {
    }

    float m_fAggroRange;
    float m_fLeashRange;
    uint32 m_uiGlobalCooldown;
    bool m_bLeashed;

    void Reset() override
    {
        m_uiGlobalCooldown = 0;
    }

    /**
     * @brief Attacks an enemy that comes within the leader's own aggro radius;
     * the other checks are those of ScriptedAI::MoveInLineOfSight.
     */
    void MoveInLineOfSight(Unit* pWho) override
    {
        if (m_creature->getVictim() || !m_creature->CanInitiateAttack() || !pWho->IsTargetableForAttack() ||
            !m_creature->IsHostileTo(pWho) || !pWho->isInAccessablePlaceFor(m_creature))
        {
            return;
        }

        if (m_creature->Where().HeightGapTo(pWho->Where()) > CREATURE_Z_ATTACK_RANGE)
        {
            return;
        }

        if (InReach(*m_creature, *pWho, m_fAggroRange) && HasLineOfSight(*m_creature, *pWho))
        {
            pWho->RemoveSpellsCausingAura(SPELL_AURA_MOD_STEALTH);
            AttackStart(pWho);
        }
    }

    /**
     * @brief Sends the leader home when pulled out of the room.
     *
     * @return true if the leader went back (the caller returns from UpdateAI).
     */
    bool CheckLeash()
    {
        float fX, fY, fZ;
        m_creature->GetRespawnCoord(fX, fY, fZ);
        if (m_creature->IsWithinDist2d(fX, fY, m_fLeashRange))
        {
            return false;
        }

        m_bLeashed = true;
        m_creature->SetHealth(m_creature->GetMaxHealth());
        EnterEvadeMode();
        return true;
    }

    /**
     * @brief Counts the global cooldown down; a spell being cast keeps it up.
     *
     * @param uiDiff Time since the last update.
     * @return true if a spell may be cast now.
     */
    bool UpdateGlobalCooldown(const uint32 uiDiff)
    {
        if (m_uiGlobalCooldown > uiDiff)
        {
            m_uiGlobalCooldown -= uiDiff;
        }
        else
        {
            m_uiGlobalCooldown = m_creature->IsNonMeleeSpellCasted(false) ? 1 : 0;
        }

        return m_uiGlobalCooldown == 0;
    }

    /**
     * @brief Counts the enemies on the threat list within AOE_RANGE.
     */
    uint32 CountEnemiesInMelee() const
    {
        uint32 uiCount = 0;
        ThreatList const& tList = m_creature->GetThreatManager().getThreatList();
        for (ThreatList::const_iterator itr = tList.begin(); itr != tList.end(); ++itr)
        {
            Unit* pTarget = m_creature->GetMap()->GetUnit((*itr)->getUnitGuid());
            if (pTarget && m_creature->IsWithinDistInMap(pTarget, AOE_RANGE))
            {
                ++uiCount;
            }
        }

        return uiCount;
    }
};

/**
 * @brief The two generals: a random fight text at 80, 60, 40, 20 and 5 percent
 * health, a text when they evade (wipe) and another when they are leashed.
 */
struct npc_alterac_generalAI : public npc_alterac_leaderAI
{
    npc_alterac_generalAI(Creature* pCreature, float fAggroRange, float fLeashRange,
                          int32 iSayLeash, int32 iSayEvade, int32 iSayFight) :
        npc_alterac_leaderAI(pCreature, fAggroRange, fLeashRange),
        m_iSayLeash(iSayLeash),
        m_iSayEvade(iSayEvade),
        m_iSayFight(iSayFight),
        m_uiHealthStep(0)
    {
    }

    int32 m_iSayLeash;
    int32 m_iSayEvade;
    int32 m_iSayFight;
    uint8 m_uiHealthStep;

    void Reset() override
    {
        npc_alterac_leaderAI::Reset();
        m_uiHealthStep = 0;
    }

    void EnterEvadeMode() override
    {
        if (m_bLeashed)
        {
            DoScriptText(m_iSayLeash, m_creature);
        }
        else if (m_creature->IsInCombat())
        {
            DoScriptText(m_iSayEvade, m_creature);
        }

        m_bLeashed = false;
        ScriptedAI::EnterEvadeMode();
    }

    /**
     * @brief Says a random fight text for each health step passed.
     */
    void UpdateFightTexts()
    {
        if (m_uiHealthStep < MAX_HEALTH_STEPS && m_creature->GetHealthPercent() < FIGHT_TEXT_HEALTH[m_uiHealthStep])
        {
            DoScriptText(m_iSayFight - int32(urand(0, MAX_FIGHT_TEXTS - 1)), m_creature);
            ++m_uiHealthStep;
        }
    }
};

/**
 * @class boss_vanndar_stormpike
 * @brief Vanndar Stormpike, general of the Stormpike Guard (Alliance).
 */
struct boss_vanndar_stormpike : public CreatureScript
{
    boss_vanndar_stormpike() : CreatureScript("boss_vanndar_stormpike") {}

    struct boss_vanndar_stormpikeAI : public npc_alterac_generalAI
    {
        boss_vanndar_stormpikeAI(Creature* pCreature) :
            npc_alterac_generalAI(pCreature, AGGRO_VANNDAR, LEASH_VANNDAR,
                                  SAY_VANNDAR_LEASH, SAY_VANNDAR_EVADE, SAY_VANNDAR_FIGHT_1),
            m_uiAvatarTimer(0),
            m_uiStormboltTimer(0),
            m_uiThunderclapTimer(0)
        {
            Reset();
        }

        uint32 m_uiAvatarTimer;
        uint32 m_uiStormboltTimer;
        uint32 m_uiThunderclapTimer;

        void Reset() override
        {
            npc_alterac_generalAI::Reset();
            m_uiAvatarTimer = urand(12000, 20000);
            m_uiStormboltTimer = 8000;
            m_uiThunderclapTimer = 5000;
        }

        void Aggro(Unit* /*pWho*/) override
        {
            DoScriptText(SAY_VANNDAR_AGGRO, m_creature);
        }

        void UpdateAI(const uint32 uiDiff) override
        {
            if (!m_creature->SelectHostileTarget() || !m_creature->getVictim())
            {
                return;
            }

            if (CheckLeash())
            {
                return;
            }

            bool bCanCast = UpdateGlobalCooldown(uiDiff);

            if (m_uiAvatarTimer < uiDiff)
            {
                if (bCanCast && DoCastSpellIfCan(m_creature, SPELL_AVATAR) == CAST_OK)
                {
                    m_uiAvatarTimer = urand(20000, 30000);
                    m_uiGlobalCooldown = 1000;
                    bCanCast = false;
                }
            }
            else
            {
                m_uiAvatarTimer -= uiDiff;
            }

            if (m_uiStormboltTimer < uiDiff)
            {
                if (bCanCast && DoCastSpellIfCan(m_creature->getVictim(), SPELL_STORMBOLT) == CAST_OK)
                {
                    m_uiStormboltTimer = urand(8000, 10000);
                    m_uiGlobalCooldown = 1000;
                    bCanCast = false;
                }
            }
            else
            {
                m_uiStormboltTimer -= uiDiff;
            }

            if (m_uiThunderclapTimer < uiDiff)
            {
                if (bCanCast && DoCastSpellIfCan(m_creature, SPELL_THUNDERCLAP) == CAST_OK)
                {
                    m_uiThunderclapTimer = urand(5000, 8000);
                    m_uiGlobalCooldown = 1000;
                }
            }
            else
            {
                m_uiThunderclapTimer -= uiDiff;
            }

            UpdateFightTexts();
            DoMeleeAttackIfReady();
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new boss_vanndar_stormpikeAI(pCreature);
    }
};

/**
 * @class boss_drekthar
 * @brief Drek'Thar, general of the Frostwolf Clan (Horde).
 */
struct boss_drekthar : public CreatureScript
{
    boss_drekthar() : CreatureScript("boss_drekthar") {}

    struct boss_drektharAI : public npc_alterac_generalAI
    {
        boss_drektharAI(Creature* pCreature) :
            npc_alterac_generalAI(pCreature, AGGRO_DREKTHAR, LEASH_DREKTHAR,
                                  SAY_DREKTHAR_LEASH, SAY_DREKTHAR_EVADE, SAY_DREKTHAR_FIGHT_1),
            m_uiWhirlwindTimer(0),
            m_uiKnockdownTimer(0),
            m_uiFrenzyTimer(0)
        {
            Reset();
        }

        uint32 m_uiWhirlwindTimer;
        uint32 m_uiKnockdownTimer;
        uint32 m_uiFrenzyTimer;

        void Reset() override
        {
            npc_alterac_generalAI::Reset();
            m_uiWhirlwindTimer = urand(8000, 12000);
            m_uiKnockdownTimer = 18000;
            m_uiFrenzyTimer = 1000;
        }

        void Aggro(Unit* /*pWho*/) override
        {
            DoScriptText(SAY_DREKTHAR_AGGRO, m_creature);
        }

        void UpdateAI(const uint32 uiDiff) override
        {
            if (!m_creature->SelectHostileTarget() || !m_creature->getVictim())
            {
                return;
            }

            if (CheckLeash())
            {
                return;
            }

            bool bCanCast = UpdateGlobalCooldown(uiDiff);

            if (m_uiWhirlwindTimer < uiDiff)
            {
                if (bCanCast && DoCastSpellIfCan(m_creature, SPELL_WHIRLWIND) == CAST_OK)
                {
                    m_uiWhirlwindTimer = urand(12000, 16000);
                    m_uiGlobalCooldown = 2000;
                    bCanCast = false;
                }
            }
            else
            {
                m_uiWhirlwindTimer -= uiDiff;
            }

            if (m_uiKnockdownTimer < uiDiff)
            {
                if (bCanCast && DoCastSpellIfCan(m_creature->getVictim(), SPELL_KNOCKDOWN) == CAST_OK)
                {
                    m_uiKnockdownTimer = urand(16000, 24000);
                    m_uiGlobalCooldown = 1000;
                    bCanCast = false;
                }
            }
            else
            {
                m_uiKnockdownTimer -= uiDiff;
            }

            // Frenzy at 30% health, again whenever it has run out
            if (m_uiFrenzyTimer < uiDiff)
            {
                if (bCanCast && m_creature->GetHealthPercent() <= 30.0f &&
                    DoCastSpellIfCan(m_creature, SPELL_FRENZY) == CAST_OK)
                {
                    m_uiFrenzyTimer = 120000;
                    m_uiGlobalCooldown = 1000;
                }
            }
            else
            {
                m_uiFrenzyTimer -= uiDiff;
            }

            UpdateFightTexts();
            DoMeleeAttackIfReady();
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new boss_drektharAI(pCreature);
    }
};

/**
 * @brief The two captains: a text at half health, and one when leashed.
 */
struct npc_alterac_captainAI : public npc_alterac_leaderAI
{
    npc_alterac_captainAI(Creature* pCreature, int32 iSayLeash, int32 iSayHalfHealth) :
        npc_alterac_leaderAI(pCreature, AGGRO_CAPTAIN, LEASH_CAPTAIN),
        m_iSayLeash(iSayLeash),
        m_iSayHalfHealth(iSayHalfHealth),
        m_bSaidHalfHealth(false)
    {
    }

    int32 m_iSayLeash;
    int32 m_iSayHalfHealth;
    bool m_bSaidHalfHealth;

    void Reset() override
    {
        npc_alterac_leaderAI::Reset();
        m_bSaidHalfHealth = false;
    }

    void EnterEvadeMode() override
    {
        if (m_bLeashed)
        {
            DoScriptText(m_iSayLeash, m_creature);
        }

        m_bLeashed = false;
        ScriptedAI::EnterEvadeMode();
    }

    void UpdateHalfHealthText()
    {
        if (!m_bSaidHalfHealth && m_creature->GetHealthPercent() < 50.0f)
        {
            DoScriptText(m_iSayHalfHealth, m_creature);
            m_bSaidHalfHealth = true;
        }
    }
};

/**
 * @class boss_balinda_stonehearth
 * @brief Captain Balinda Stonehearth, Stonehearth Outpost (Alliance). A mage:
 * she stands and casts while her target is 5 to 25 yards away and in sight.
 */
struct boss_balinda_stonehearth : public CreatureScript
{
    boss_balinda_stonehearth() : CreatureScript("boss_balinda_stonehearth") {}

    struct boss_balinda_stonehearthAI : public npc_alterac_captainAI
    {
        boss_balinda_stonehearthAI(Creature* pCreature) :
            npc_alterac_captainAI(pCreature, SAY_BALINDA_LEASH, SAY_BALINDA_HALF_HEALTH),
            m_uiFireballTimer(0),
            m_uiFrostboltTimer(0),
            m_uiConeOfColdTimer(0),
            m_uiArcaneExplosionTimer(0),
            m_uiPolymorphTimer(0)
        {
            Reset();
        }

        uint32 m_uiFireballTimer;
        uint32 m_uiFrostboltTimer;
        uint32 m_uiConeOfColdTimer;
        uint32 m_uiArcaneExplosionTimer;
        uint32 m_uiPolymorphTimer;

        void Reset() override
        {
            npc_alterac_captainAI::Reset();
            m_uiFireballTimer = 0;
            m_uiFrostboltTimer = 0;
            m_uiConeOfColdTimer = 1500;
            m_uiArcaneExplosionTimer = 2000;
            m_uiPolymorphTimer = 1750;
            SetCombatMovement(true);
        }

        void Aggro(Unit* /*pWho*/) override
        {
            DoScriptText(SAY_BALINDA_AGGRO, m_creature);
        }

        void UpdateAI(const uint32 uiDiff) override
        {
            if (!m_creature->SelectHostileTarget() || !m_creature->getVictim())
            {
                return;
            }

            if (CheckLeash())
            {
                return;
            }

            UpdateHalfHealthText();

            Unit* pVictim = m_creature->getVictim();
            float fDistance = m_creature->GetDistance(pVictim);

            // stand and cast in spell range, else close in
            bool bStand = fDistance >= 5.0f && fDistance <= 25.0f && m_creature->IsWithinLOSInMap(pVictim);
            if (bStand == IsCombatMovement())
            {
                SetCombatMovement(!bStand, true);
            }

            bool bCanCast = UpdateGlobalCooldown(uiDiff);

            if (m_uiArcaneExplosionTimer < uiDiff)
            {
                if (bCanCast)
                {
                    if (CountEnemiesInMelee() < AOE_MIN_TARGETS)
                    {
                        m_uiArcaneExplosionTimer = 1000;
                    }
                    else if (DoCastSpellIfCan(m_creature, SPELL_ARCANE_EXPLOSION) == CAST_OK)
                    {
                        m_uiArcaneExplosionTimer = urand(6000, 9000);
                        m_uiGlobalCooldown = 1000;
                        bCanCast = false;
                    }
                }
            }
            else
            {
                m_uiArcaneExplosionTimer -= uiDiff;
            }

            if (m_uiConeOfColdTimer < uiDiff)
            {
                if (bCanCast)
                {
                    if (fDistance >= 10.0f)
                    {
                        m_uiConeOfColdTimer = 2000;
                    }
                    else if (DoCastSpellIfCan(pVictim, SPELL_CONE_OF_COLD) == CAST_OK)
                    {
                        m_uiConeOfColdTimer = urand(12000, 16000);
                        m_uiGlobalCooldown = 1000;
                        bCanCast = false;
                    }
                }
            }
            else
            {
                m_uiConeOfColdTimer -= uiDiff;
            }

            // on the second on the threat list
            if (m_uiPolymorphTimer < uiDiff)
            {
                if (bCanCast)
                {
                    Unit* pTarget = m_creature->SelectAttackingTarget(ATTACKING_TARGET_TOPAGGRO, 1);
                    if (!pTarget)
                    {
                        m_uiPolymorphTimer = 2000;
                    }
                    else if (DoCastSpellIfCan(pTarget, SPELL_POLYMORPH) == CAST_OK)
                    {
                        m_uiPolymorphTimer = urand(16000, 20000);
                        m_uiGlobalCooldown = 1000;
                        bCanCast = false;
                    }
                }
            }
            else
            {
                m_uiPolymorphTimer -= uiDiff;
            }

            if (m_uiFrostboltTimer < uiDiff)
            {
                if (bCanCast)
                {
                    if (fDistance <= 15.0f)
                    {
                        m_uiFrostboltTimer = 2000;
                    }
                    else if (DoCastSpellIfCan(pVictim, SPELL_FROSTBOLT) == CAST_OK)
                    {
                        m_uiFrostboltTimer = urand(8000, 12000);
                        m_uiGlobalCooldown = 1000;
                        bCanCast = false;
                    }
                }
            }
            else
            {
                m_uiFrostboltTimer -= uiDiff;
            }

            if (m_uiFireballTimer < uiDiff)
            {
                if (bCanCast && DoCastSpellIfCan(pVictim, SPELL_FIREBALL) == CAST_OK)
                {
                    m_uiFireballTimer = urand(2500, 3000);
                    m_uiGlobalCooldown = 1000;
                }
            }
            else
            {
                m_uiFireballTimer -= uiDiff;
            }

            DoMeleeAttackIfReady();
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new boss_balinda_stonehearthAI(pCreature);
    }
};

/**
 * @class boss_galvangar
 * @brief Captain Galvangar, Iceblood Garrison (Horde).
 */
struct boss_galvangar : public CreatureScript
{
    boss_galvangar() : CreatureScript("boss_galvangar") {}

    struct boss_galvangarAI : public npc_alterac_captainAI
    {
        boss_galvangarAI(Creature* pCreature) :
            npc_alterac_captainAI(pCreature, SAY_GALVANGAR_LEASH, SAY_GALVANGAR_HALF_HEALTH),
            m_uiWhirlwindTimer(0),
            m_uiMortalStrikeTimer(0),
            m_uiCleaveTimer(0),
            m_uiFrighteningShoutTimer(0)
        {
            Reset();
        }

        uint32 m_uiWhirlwindTimer;
        uint32 m_uiMortalStrikeTimer;
        uint32 m_uiCleaveTimer;
        uint32 m_uiFrighteningShoutTimer;

        void Reset() override
        {
            npc_alterac_captainAI::Reset();
            m_uiWhirlwindTimer = urand(8000, 12000);
            m_uiMortalStrikeTimer = 7000;
            m_uiCleaveTimer = 4000;
            m_uiFrighteningShoutTimer = m_uiWhirlwindTimer + urand(1000, 5000);
        }

        void Aggro(Unit* /*pWho*/) override
        {
            DoScriptText(SAY_GALVANGAR_AGGRO, m_creature);
        }

        void UpdateAI(const uint32 uiDiff) override
        {
            if (!m_creature->SelectHostileTarget() || !m_creature->getVictim())
            {
                return;
            }

            if (CheckLeash())
            {
                return;
            }

            UpdateHalfHealthText();

            bool bCanCast = UpdateGlobalCooldown(uiDiff);

            if (m_uiWhirlwindTimer < uiDiff)
            {
                if (bCanCast)
                {
                    if (CountEnemiesInMelee() < AOE_MIN_TARGETS)
                    {
                        m_uiWhirlwindTimer = 1000;
                    }
                    else if (DoCastSpellIfCan(m_creature, SPELL_WHIRLWIND) == CAST_OK)
                    {
                        m_uiWhirlwindTimer = urand(10000, 16000);
                        m_uiGlobalCooldown = 2000;
                        bCanCast = false;
                    }
                }
            }
            else
            {
                m_uiWhirlwindTimer -= uiDiff;
            }

            if (m_uiFrighteningShoutTimer < uiDiff)
            {
                if (bCanCast && DoCastSpellIfCan(m_creature->getVictim(), SPELL_FRIGHTENING_SHOUT) == CAST_OK)
                {
                    m_uiFrighteningShoutTimer = urand(24000, 32000);
                    m_uiGlobalCooldown = 1000;
                    bCanCast = false;
                }
            }
            else
            {
                m_uiFrighteningShoutTimer -= uiDiff;
            }

            if (m_uiCleaveTimer < uiDiff)
            {
                if (bCanCast && DoCastSpellIfCan(m_creature->getVictim(), SPELL_CLEAVE) == CAST_OK)
                {
                    m_uiCleaveTimer = urand(7000, 9000);
                    m_uiGlobalCooldown = 1000;
                    bCanCast = false;
                }
            }
            else
            {
                m_uiCleaveTimer -= uiDiff;
            }

            if (m_uiMortalStrikeTimer < uiDiff)
            {
                if (bCanCast && DoCastSpellIfCan(m_creature->getVictim(), SPELL_MORTAL_STRIKE) == CAST_OK)
                {
                    m_uiMortalStrikeTimer = urand(9000, 13000);
                    m_uiGlobalCooldown = 1000;
                }
            }
            else
            {
                m_uiMortalStrikeTimer -= uiDiff;
            }

            DoMeleeAttackIfReady();
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new boss_galvangarAI(pCreature);
    }
};

/*
 * ===========================================================================
 * The side objectives of 1.12: air strikes, the cavalry, the ground assault
 * and the world bosses.
 *
 * BattleGroundAV counts the turn-ins and decides when each assault may be
 * launched; the scripts below run the assaults. Ported from VMaNGOS
 * (battleground_alterac.cpp at 6ac8a74f11dbb246c2a2a53d67ebc37ea56b129e,
 * GPL-2.0-or-later); where VMaNGOS and the 1.12 patch notes differ, the
 * patch notes win (see BattleGroundAV::GetAssaultReputation).
 * ===========================================================================
 */

enum
{
    // Reputation factions of the two sides
    FACTION_STORMPIKE_GUARD         = 730,
    FACTION_FROSTWOLF_CLAN          = 729,

    // Faction templates of the Horde and of the Alliance: a game object of
    // one of them can only be used by that side
    FACTION_TEMPLATE_HORDE          = 83,
    FACTION_TEMPLATE_ALLIANCE       = 84,

    // Wing commanders
    NPC_GUSE                        = 13179,
    NPC_JEZTOR                      = 13180,
    NPC_MULVERICK                   = 13181,
    NPC_ICHMAN                      = 13437,
    NPC_SLIDORE                     = 13438,
    NPC_VIPORE                      = 13439,

    // The fliers of the air strikes
    NPC_WAR_RIDER                   = 13178,
    NPC_AERIE_GRYPHON               = 13161,
    NPC_GUSE_WAR_RIDER              = 14943,
    NPC_JEZTOR_WAR_RIDER            = 14944,
    NPC_MULVERICK_WAR_RIDER         = 14945,
    NPC_SLIDORE_GRYPHON             = 14946,
    NPC_ICHMAN_GRYPHON              = 14947,
    NPC_VIPORE_GRYPHON              = 14948,

    // The cavalry
    NPC_WOLF_RIDER                  = 13440,
    NPC_WOLF_RIDER_COMMANDER        = 13441,
    NPC_RAM_RIDER                   = 13576,
    NPC_RAM_RIDER_COMMANDER         = 13577,

    // The ground assault
    NPC_TERAVAINE                   = 13446,
    NPC_NOREG                       = 13447,
    NPC_YAZRA                       = 13448,
    NPC_GARRICK                     = 13449,
    NPC_STORMPIKE_COMMANDO          = 13524,    // 13525-13527 for each troop level
    NPC_FROSTWOLF_REAVER            = 13528,    // 13529-13531 for each troop level

    // Supplies
    NPC_STORMPIKE_QUARTERMASTER     = 12096,
    NPC_FROSTWOLF_QUARTERMASTER     = 12097,
    NPC_SMITH_REGZAR                = 13176,
    NPC_MURGOT_DEEPFORGE            = 13257,

    // The world bosses
    NPC_THURLOGA                    = 13236,
    NPC_LOKHOLAR                    = 13256,
    NPC_FROSTWOLF_SHAMAN            = 13284,
    NPC_IVUS                        = 13419,
    NPC_RENFERAL                    = 13442,
    NPC_DRUID_OF_THE_GROVE          = 13443,
    NPC_EARTHBIND_TOTEM             = 2630,

    GO_ALTAR_OF_SUMMONING           = 178465,
    GO_CIRCLE_OF_CALLING            = 178670,
    GO_GUSE_BEACON                  = 178545,
    GO_JEZTOR_BEACON                = 178547,
    GO_MULVERICK_BEACON             = 178549,
    GO_VIPORE_BEACON                = 178724,
    GO_SLIDORE_BEACON               = 178725,
    GO_ICHMAN_BEACON                = 178726,

    ITEM_MULVERICK_BEACON           = 17323,
    ITEM_GUSE_BEACON                = 17324,
    ITEM_JEZTOR_BEACON              = 17325,
    ITEM_ICHMAN_BEACON              = 17505,
    ITEM_VIPORE_BEACON              = 17506,
    ITEM_SLIDORE_BEACON             = 17507,
    ITEM_STORMPIKE_ASSAULT_ORDERS   = 17353,
    ITEM_FROSTWOLF_ASSAULT_ORDERS   = 17442,

    QUEST_BEGIN_THE_ATTACK          = 6846,     // Teravaine
    QUEST_LAUNCH_THE_ATTACK         = 6901,     // Garrick

    // A beacon is planted (the SEND_EVENT of the beacon items)
    EVENT_GUSE_BEACON               = 7143,
    EVENT_JEZTOR_BEACON             = 7150,
    EVENT_MULVERICK_BEACON          = 7158,
    EVENT_ICHMAN_BEACON             = 7319,
    EVENT_SLIDORE_BEACON            = 7323,
    EVENT_VIPORE_BEACON             = 7327,

    // The summoning ritual is complete
    EVENT_LOKHOLAR_SUMMONED         = 7060,
    EVENT_IVUS_SUMMONED             = 7268,

    SPELL_CAT_FORM                  = 5759,     // Vipore runs home in cat form
    SPELL_TRANSFORM_VISUAL          = 24085,
    SPELL_RITUAL_CHANNEL            = 11206,

    // Thurloga
    SPELL_CHAIN_LIGHTNING           = 16006,
    SPELL_FLAME_SHOCK               = 15616,
    SPELL_LIGHTNING_BOLT            = 15234,
    SPELL_HEALING_WAVE              = 12492,
    SPELL_EARTHBIND_TOTEM           = 15786,

    // Renferal and the Druids of the Grove
    SPELL_ENTANGLING_ROOTS          = 22127,
    SPELL_STARFIRE                  = 21668,
    SPELL_REJUVENATION              = 15981,
    SPELL_THORNS                    = 22128,

    // Frostwolf Shaman
    SPELL_FROST_SHOCK               = 21401,
    SPELL_LIGHTNING_SHIELD          = 12550,

    // War riders and gryphons
    SPELL_FIREBALL_WAR_RIDER        = 22088,
    SPELL_FIREBALL_VOLLEY           = 15285,
    SPELL_STUN_BOMB_ATTACK          = 21188,

    // Lokholar the Ice Lord
    SPELL_BLIZZARD                  = 21367,
    SPELL_LOKHOLAR_FROSTBOLT        = 21369,
    SPELL_FROST_NOVA                = 14907,
    SPELL_LOKHOLAR_FROST_SHOCK      = 19133,
    SPELL_ICE_BLAST                 = 15878,
    SPELL_ICE_TOMB                  = 16869,
    SPELL_SWELL_OF_SOULS            = 21307,

    // Ivus the Forest Lord
    SPELL_IVUS_ROOTS                = 20654,
    SPELL_FAERIE_FIRE               = 21670,
    SPELL_MOONFIRE                  = 21669,
    SPELL_IVUS_STARFIRE             = 21668,
    SPELL_WRATH                     = 21667,

    DISPLAY_WAR_RIDER               = 11012,
    DISPLAY_AERIE_GRYPHON           = 1148,
    MOUNT_FROSTWOLF                 = 1166,
    MOUNT_RAM                       = 2786,
    MOUNT_THURLOGA                  = 12242,
    MOUNT_RENFERAL                  = 9695,

    // script_texts
    SAY_GUSE_RESCUE                 = -1030024,
    SAY_JEZTOR_RESCUE               = -1030025,
    SAY_MULVERICK_RESCUE            = -1030026,
    SAY_ICHMAN_RESCUE               = -1030027,
    SAY_VIPORE_RESCUE               = -1030028,
    SAY_SLIDORE_RESCUE              = -1030029,
    SAY_GUSE_HOME                   = -1030030,
    SAY_JEZTOR_HOME                 = -1030031,
    SAY_MULVERICK_HOME              = -1030032,
    SAY_SLIDORE_TELEPORT            = -1030033,
    YELL_GUSE_READY                 = -1030034,
    YELL_JEZTOR_READY               = -1030035,
    YELL_MULVERICK_READY            = -1030036,
    YELL_ICHMAN_READY               = -1030037,
    YELL_VIPORE_READY               = -1030038,
    YELL_SLIDORE_READY              = -1030039,
    YELL_GUSE_FLEET                 = -1030040,
    YELL_JEZTOR_FLEET               = -1030041,
    YELL_MULVERICK_FLEET            = -1030042,
    YELL_ICHMAN_FLEET               = -1030043,
    YELL_VIPORE_FLEET               = -1030044,
    YELL_SLIDORE_FLEET              = -1030045,
    SAY_BEACON_PLANTED              = -1030046,     // Horde beacons
    SAY_BEACON_LOCKED               = -1030047,
    SAY_BEACON_DESTROYED            = -1030048,
    EMOTE_BEACON_ARMED              = -1030049,     // Alliance beacons
    EMOTE_BEACON_DESTROYED          = -1030050,
    YELL_WOLF_RIDERS_ORDER          = -1030051,
    YELL_RAM_RIDERS_ORDER           = -1030052,
    SAY_WOLF_RIDERS_SPEECH          = -1030053,
    SAY_RAM_RIDERS_SPEECH           = -1030054,
    SAY_FOR_THE_WARCHIEF            = -1030055,
    SAY_FOR_THE_KING                = -1030056,
    SAY_WOLF_COMMANDER_SLAIN        = -1030057,
    SAY_RAM_COMMANDER_SLAIN         = -1030058,
    YELL_GARRICK_ORDERS             = -1030059,
    YELL_TERAVAINE_ORDERS           = -1030060,
    YELL_THURLOGA_START             = -1030061,
    YELL_RENFERAL_START             = -1030062,
    SAY_THURLOGA_RITUAL             = -1030063,
    SAY_RENFERAL_RITUAL             = -1030064,
    YELL_THURLOGA_DONE              = -1030065,
    YELL_LOKHOLAR_SUMMONED          = -1030066,
    YELL_LOKHOLAR_SUMMONED_2        = -1030067,
    YELL_LOKHOLAR_KILL              = -1030068,
    YELL_LOKHOLAR_BASE              = -1030069,
    YELL_IVUS_SUMMONED              = -1030070,
    YELL_IVUS_FIELD                 = -1030071,
    YELL_IVUS_BASE                  = -1030072,

    // gossip_texts
    GOSSIP_ITEM_RESCUE_GUSE         = -3030000,
    GOSSIP_ITEM_RESCUE_JEZTOR       = -3030001,
    GOSSIP_ITEM_RESCUE_MULVERICK    = -3030002,
    GOSSIP_ITEM_RESCUE_ICHMAN       = -3030003,
    GOSSIP_ITEM_RESCUE_VIPORE       = -3030004,
    GOSSIP_ITEM_RESCUE_SLIDORE      = -3030005,
    GOSSIP_ITEM_BEACON_GUSE         = -3030006,
    GOSSIP_ITEM_BEACON_JEZTOR       = -3030007,
    GOSSIP_ITEM_BEACON_MULVERICK    = -3030008,
    GOSSIP_ITEM_BEACON_ICHMAN       = -3030009,
    GOSSIP_ITEM_BEACON_VIPORE       = -3030010,
    GOSSIP_ITEM_BEACON_SLIDORE      = -3030011,
    GOSSIP_ITEM_FLEET_GUSE          = -3030012,
    GOSSIP_ITEM_FLEET_JEZTOR        = -3030013,
    GOSSIP_ITEM_FLEET_MULVERICK     = -3030014,
    GOSSIP_ITEM_FLEET_ICHMAN        = -3030015,
    GOSSIP_ITEM_FLEET_VIPORE        = -3030016,
    GOSSIP_ITEM_FLEET_SLIDORE       = -3030017,
    GOSSIP_ITEM_WOLF_RIDERS         = -3030018,
    GOSSIP_ITEM_RAM_RIDERS          = -3030019,
    GOSSIP_ITEM_ORDERS_NOREG        = -3030020,
    GOSSIP_ITEM_ORDERS_YAZRA        = -3030021,
    GOSSIP_ITEM_SUPPLIES_STATUS     = -3030022,
    GOSSIP_ITEM_UPGRADE_STATUS      = -3030023,
    GOSSIP_ITEM_UPGRADE_SEASONED    = -3030024,     // -3030025 veteran, -3030026 champion
    GOSSIP_ITEM_THURLOGA_STATUS     = -3030027,     // to -3030029, as the blood comes in
    GOSSIP_ITEM_RENFERAL_STATUS     = -3030030,     // to -3030032, as the crystals come in

    // npc_text
    TEXT_ID_NOREG_READY             = 6276,
    TEXT_ID_NOREG_READY_LOW_REP     = 6278,
    TEXT_ID_NOREG_NOT_READY         = 6288,
    TEXT_ID_NOREG_NOT_READY_LOW_REP = 6284,
    TEXT_ID_NOREG_ORDERS_GIVEN      = 6134,
    TEXT_ID_YAZRA_READY             = 6193,
    TEXT_ID_SUPPLIES_PLENTY         = 6731,
    TEXT_ID_SUPPLIES_SOME           = 6732,
    TEXT_ID_SUPPLIES_FEW            = 6733,
    TEXT_ID_UPGRADE_READY           = 6788,     // 6789 veteran, 6790 champion
    TEXT_ID_UPGRADE_DONE            = 6791,
    TEXT_ID_UPGRADE_BARELY          = 6784,

    // Gossip actions
    ACTION_AV_RESCUE                = GOSSIP_ACTION_INFO_DEF + 1,
    ACTION_AV_BEACON                = GOSSIP_ACTION_INFO_DEF + 2,
    ACTION_AV_FLEET                 = GOSSIP_ACTION_INFO_DEF + 3,
    ACTION_AV_CAVALRY               = GOSSIP_ACTION_INFO_DEF + 4,
    ACTION_AV_ORDERS                = GOSSIP_ACTION_INFO_DEF + 5,
    ACTION_AV_UPGRADE               = GOSSIP_ACTION_INFO_DEF + 6,
    ACTION_AV_STATUS                = GOSSIP_ACTION_INFO_DEF + 10,  // + the status step
};

/// How long summoned soldiers and fliers stay as corpses.
static const uint32 AV_CORPSE_DESPAWN       = 30 * IN_MILLISECONDS;

/**
 * @brief Returns the Alterac Valley battleground an object is in, if any.
 */
static BattleGroundAV* GetAlteracValley(WorldObject* pObject)
{
    Map* pMap = pObject ? pObject->GetMap() : nullptr;
    if (!pMap || !pMap->IsBattleGround())
    {
        return nullptr;
    }

    BattleGround* pBg = static_cast<BattleGroundMap*>(pMap)->GetBG();
    if (!pBg || pBg->GetTypeID() != BATTLEGROUND_AV)
    {
        return nullptr;
    }

    return static_cast<BattleGroundAV*>(pBg);
}

/**
 * @brief True if the assault can be launched now: the battle is on and the
 * team has done what the assault asks for.
 */
static bool IsAssaultOpen(BattleGroundAV* pBg, Team team, BG_AV_Assaults assault)
{
    return pBg && pBg->GetStatus() == STATUS_IN_PROGRESS && pBg->IsAssaultReady(team, assault);
}

/**
 * @brief True if the player fights for the team and has the reputation the
 * assault asks for.
 */
static bool CanOrderAssault(Player* pPlayer, Team team, BG_AV_Assaults assault)
{
    if (pPlayer->GetTeam() != team)
    {
        return false;
    }

    uint32 uiFaction = team == ALLIANCE ? FACTION_STORMPIKE_GUARD : FACTION_FROSTWOLF_CLAN;
    return pPlayer->GetReputationRank(uiFaction) >= BattleGroundAV::GetAssaultReputation(assault);
}

/**
 * @brief True if the player is at least Honored with the faction of the
 * team.
 */
static bool IsHonored(Player* pPlayer, Team team)
{
    uint32 uiFaction = team == ALLIANCE ? FACTION_STORMPIKE_GUARD : FACTION_FROSTWOLF_CLAN;
    return pPlayer->GetReputationRank(uiFaction) >= REP_HONORED;
}

/**
 * @brief Checks that the player has room for one of the item; tells the
 * player if not.
 */
static bool CanReceiveItem(Player* pPlayer, uint32 uiItemId, ItemPosCountVec& dest)
{
    InventoryResult msg = pPlayer->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, uiItemId, 1);
    if (msg != EQUIP_ERR_OK)
    {
        pPlayer->SendEquipError(msg, nullptr, nullptr, uiItemId);
        return false;
    }

    return true;
}

/**
 * @brief Gives the player the item CanReceiveItem found room for.
 */
static void GiveItem(Player* pPlayer, uint32 uiItemId, ItemPosCountVec const& dest)
{
    if (Item* pItem = pPlayer->StoreNewItem(dest, uiItemId, true, Item::GenerateItemRandomPropertyId(uiItemId)))
    {
        pPlayer->SendNewItem(pItem, 1, true, false);
    }
}

/**
 * @brief The id of the point of the creature's script_waypoint path nearest
 * to it, and of the last point of the path.
 *
 * @return false if the creature has no path.
 */
static bool FindNearestWaypoint(Creature* pCreature, uint32& uiNearest, uint32& uiLast)
{
    std::vector<ScriptPointMove> const& lPoints = pSystemMgr.GetPointMoveList(pCreature->GetEntry());
    if (lPoints.empty())
    {
        return false;
    }

    float fNearest = 0.0f;
    uiNearest = lPoints.front().uiPointId;
    for (std::vector<ScriptPointMove>::const_iterator itr = lPoints.begin(); itr != lPoints.end(); ++itr)
    {
        float fDist = pCreature->Where().DistanceTo(Geometry::Vector3(itr->fX, itr->fY, itr->fZ), false);
        if (itr == lPoints.begin() || fDist < fNearest)
        {
            uiNearest = itr->uiPointId;
            fNearest = fDist;
        }
    }

    uiLast = lPoints.back().uiPointId;
    return true;
}

/**
 * @brief Ends a creature's combat for a scripted evade that does not send it
 * home: it drops its targets and its chase.
 */
static void StopCombat(Creature* pCreature)
{
    pCreature->RemoveAllAurasOnEvade();
    pCreature->DeleteThreatList();
    pCreature->CombatStop(true);
    pCreature->SetLootRecipient(nullptr);
    pCreature->GetMotionMaster()->Clear(false);
}

/* ---------------------------------------------------------------------------
 * The soldiers of an assault
 * ------------------------------------------------------------------------- */

/**
 * @brief The soldiers of an assault: the wolf and ram riders, the commandos
 * and the reavers. They follow their leader in formation, and if it falls,
 * charge on along their own route.
 */
struct npc_av_trooperAI : public npc_escortAI
{
    explicit npc_av_trooperAI(Creature* pCreature) : npc_escortAI(pCreature),
        m_uiMount(0),
        m_uiLastPoint(0),
        m_uiLeaderCheckTimer(1000),
        m_fFollowDist(0.0f),
        m_fFollowAngle(0.0f),
        m_bLeaderFell(false)
    {
        if (pCreature->GetEntry() == NPC_WOLF_RIDER)
        {
            m_uiMount = MOUNT_FROSTWOLF;
        }
        else if (pCreature->GetEntry() == NPC_RAM_RIDER)
        {
            m_uiMount = MOUNT_RAM;
        }

        Reset();
    }

    uint32 m_uiMount;                   ///< The riders' mount (0: on foot)
    uint32 m_uiLastPoint;               ///< The end of its own route
    uint32 m_uiLeaderCheckTimer;
    float m_fFollowDist;                ///< Its place in the column
    float m_fFollowAngle;
    bool m_bLeaderFell;                 ///< Charges on alone once out of combat
    ObjectGuid m_leaderGuid;

    /// The soldier itself, for the column's leader.
    Creature* GetCreature() const
    {
        return m_creature;
    }

    void Reset() override
    {
        if (m_uiMount && !m_creature->IsMounted())
        {
            m_creature->Mount(m_uiMount);
        }
    }

    void Aggro(Unit* /*pWho*/) override
    {
        if (m_creature->IsMounted())
        {
            m_creature->Unmount();
        }
    }

    Creature* GetLeader() const
    {
        if (m_leaderGuid.IsEmpty())
        {
            return nullptr;
        }

        Creature* pLeader = m_creature->GetMap()->GetCreature(m_leaderGuid);
        return pLeader && pLeader->IsAlive() ? pLeader : nullptr;
    }

    /**
     * @brief Falls in behind the leader, keeping its place in the column.
     *
     * @param pLeader The leader.
     * @param iWarcry Said as it falls in (0: nothing).
     */
    void FollowLeader(Creature* pLeader, int32 iWarcry)
    {
        m_leaderGuid = pLeader->GetObjectGuid();
        m_fFollowDist = pLeader->Where().DistanceTo(m_creature->Where(), false);
        m_fFollowAngle = pLeader->Where().RelativeBearingTo(m_creature->Where());
        if (iWarcry)
        {
            DoScriptText(iWarcry, m_creature);
        }

        if (!m_creature->IsInCombat())
        {
            m_creature->SetWalk(false);
            m_creature->GetMotionMaster()->Clear(false);
            m_creature->GetMotionMaster()->MoveFollow(pLeader, m_fFollowDist, m_fFollowAngle);
        }
    }

    /**
     * @brief The leader is dead: the soldier charges on along its own route.
     *
     * @param iSay Said now (0: nothing).
     */
    void LeaderFell(int32 iSay)
    {
        m_leaderGuid.Clear();
        m_bLeaderFell = true;
        if (iSay)
        {
            DoScriptText(iSay, m_creature);
        }
    }

    /**
     * @brief Takes up its route at the point nearest to it.
     */
    void ChargeOn()
    {
        m_bLeaderFell = false;

        uint32 uiNearest = 0;
        if (!FindNearestWaypoint(m_creature, uiNearest, m_uiLastPoint))
        {
            return;
        }

        m_creature->GetMotionMaster()->Clear(false);
        Start(true);
        if (!HasEscortState(STATE_ESCORT_ESCORTING))
        {
            return;
        }

        SetEscortPaused(true);
        SetCurrentWaypoint(uiNearest);
        SetEscortPaused(false);
    }

    void WaypointReached(uint32 uiPointId) override
    {
        if (uiPointId == m_uiLastPoint)
        {
            SetEscortPaused(true);
        }
    }

    void EnterEvadeMode() override
    {
        if (HasEscortState(STATE_ESCORT_ESCORTING))
        {
            npc_escortAI::EnterEvadeMode();
            return;
        }

        StopCombat(m_creature);
        Reset();
        if (Creature* pLeader = GetLeader())
        {
            m_creature->GetMotionMaster()->MoveFollow(pLeader, m_fFollowDist, m_fFollowAngle);
        }
        else if (!m_bLeaderFell)
        {
            m_creature->GetMotionMaster()->MoveTargetedHome();
        }
    }

    void UpdateEscortAI(const uint32 uiDiff) override
    {
        if (!m_leaderGuid.IsEmpty())
        {
            if (m_uiLeaderCheckTimer <= uiDiff)
            {
                m_uiLeaderCheckTimer = 1000;
                if (!GetLeader())
                {
                    LeaderFell(0);
                }
            }
            else
            {
                m_uiLeaderCheckTimer -= uiDiff;
            }
        }

        if (m_bLeaderFell && !m_creature->IsInCombat() && !HasEscortState(STATE_ESCORT_ESCORTING))
        {
            ChargeOn();
        }

        npc_escortAI::UpdateEscortAI(uiDiff);
    }
};

struct npc_av_trooper : public CreatureScript
{
    npc_av_trooper() : CreatureScript("npc_av_trooper") {}

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_av_trooperAI(pCreature);
    }
};

/**
 * @brief The leader of a column (a cavalry commander or a ground-assault
 * chief): it halts to have its soldiers fall in, leads them along its route
 * and, if it falls, leaves the charge to them.
 */
struct npc_av_column_leaderAI : public npc_escortAI
{
    npc_av_column_leaderAI(Creature* pCreature, uint32 uiFallInPoint, uint32 uiLastPoint,
                           int32 iSpeech, int32 iWarcry, int32 iSlain) :
        npc_escortAI(pCreature),
        m_uiFallInPoint(uiFallInPoint),
        m_uiLastPoint(uiLastPoint),
        m_iSpeech(iSpeech),
        m_iWarcry(iWarcry),
        m_iSlain(iSlain),
        m_uiFallInTimer(0)
    {
    }

    uint32 m_uiFallInPoint;             ///< Where the column forms up
    uint32 m_uiLastPoint;               ///< Where the march ends
    int32 m_iSpeech;                    ///< Said as the column forms up (0: nothing)
    int32 m_iWarcry;                    ///< The soldiers' cry as they fall in
    int32 m_iSlain;                     ///< A soldier's cry when the leader falls
    uint32 m_uiFallInTimer;
    GuidList m_lFollowerGuids;

    void AddFollower(Creature* pFollower)
    {
        m_lFollowerGuids.push_back(pFollower->GetObjectGuid());
    }

    /**
     * @brief The living soldiers of the column.
     */
    std::list<npc_av_trooperAI*> GetFollowers() const
    {
        std::list<npc_av_trooperAI*> lFollowers;
        for (GuidList::const_iterator itr = m_lFollowerGuids.begin(); itr != m_lFollowerGuids.end(); ++itr)
        {
            Creature* pFollower = m_creature->GetMap()->GetCreature(*itr);
            if (pFollower && pFollower->IsAlive())
            {
                if (npc_av_trooperAI* pAI = dynamic_cast<npc_av_trooperAI*>(pFollower->AI()))
                {
                    lFollowers.push_back(pAI);
                }
            }
        }

        return lFollowers;
    }

    /**
     * @brief Sets off with the column.
     *
     * @param bRun Runs from the start (else walks to the point where the
     * column forms up).
     */
    void March(bool bRun)
    {
        Start(bRun);
        if (HasEscortState(STATE_ESCORT_ESCORTING))
        {
            m_creature->SetActiveObjectState(true);
        }
    }

    /// True while the leader is on its way.
    bool IsMarching()
    {
        return HasEscortState(STATE_ESCORT_ESCORTING) && !HasEscortState(STATE_ESCORT_PAUSED);
    }

    void WaypointReached(uint32 uiPointId) override
    {
        if (uiPointId == m_uiFallInPoint)
        {
            SetEscortPaused(true);
            if (m_iSpeech)
            {
                DoScriptText(m_iSpeech, m_creature);
            }

            m_uiFallInTimer = 6000;
        }
        else if (uiPointId == m_uiLastPoint)
        {
            SetEscortPaused(true);
        }
    }

    void Aggro(Unit* pWho) override
    {
        // The column fights together.
        std::list<npc_av_trooperAI*> lFollowers = GetFollowers();
        for (std::list<npc_av_trooperAI*>::iterator itr = lFollowers.begin(); itr != lFollowers.end(); ++itr)
        {
            if (!(*itr)->GetCreature()->IsInCombat())
            {
                (*itr)->AttackStart(pWho);
            }
        }
    }

    void JustDied(Unit* pKiller) override
    {
        std::list<npc_av_trooperAI*> lFollowers = GetFollowers();
        bool bCried = false;
        for (std::list<npc_av_trooperAI*>::iterator itr = lFollowers.begin(); itr != lFollowers.end(); ++itr)
        {
            (*itr)->LeaderFell(bCried ? 0 : m_iSlain);
            bCried = true;
        }

        npc_escortAI::JustDied(pKiller);
    }

    void UpdateEscortAI(const uint32 uiDiff) override
    {
        if (m_uiFallInTimer)
        {
            if (m_uiFallInTimer <= uiDiff)
            {
                m_uiFallInTimer = 0;
                std::list<npc_av_trooperAI*> lFollowers = GetFollowers();
                for (std::list<npc_av_trooperAI*>::iterator itr = lFollowers.begin(); itr != lFollowers.end(); ++itr)
                {
                    (*itr)->FollowLeader(m_creature, m_iWarcry);
                }

                SetRun(true);
                SetEscortPaused(false);
            }
            else
            {
                m_uiFallInTimer -= uiDiff;
            }
        }

        npc_escortAI::UpdateEscortAI(uiDiff);
    }
};

/* ---------------------------------------------------------------------------
 * Air strikes
 * ------------------------------------------------------------------------- */

/**
 * @brief What sets the six wing commanders apart. Each is held prisoner on
 * the enemy's side; rescued and home, he hands out his beacon and, in the
 * end, leads the air strike himself.
 */
struct WingCommanderInfo
{
    uint32 uiEntry;
    Team team;
    BG_AV_TurnIns turnIn;               ///< The medals or flesh turned in to him
    BG_AV_Assaults beacon;              ///< The strike called by his beacon
    BG_AV_Assaults fleet;               ///< The strike he leads himself
    uint32 uiBeaconItem;
    uint32 uiFleetEntry;                ///< The flier he becomes
    uint32 uiHomePoint;                 ///< His waypoint at his base
    uint32 uiPrisonTextId;              ///< npc_text while a prisoner
    uint32 uiBeaconTextId;              ///< npc_text when his beacon is ready
    uint32 uiFleetTextId;               ///< npc_text when he can lead the strike
    int32 iSayRescue;
    int32 iSayHome;                     ///< 0: says nothing
    int32 iYellReady;                   ///< His beacon is ready
    int32 iYellFleet;                   ///< He takes to the air
    int32 iGossipRescue;
    int32 iGossipBeacon;
    int32 iGossipFleet;
};

static const WingCommanderInfo aWingCommanders[] =
{
    {
        NPC_GUSE, HORDE, BG_AV_TURNIN_AIR_SOLDIER,
        BG_AV_ASSAULT_BEACON_SOLDIER, BG_AV_ASSAULT_FLEET_SOLDIER,
        ITEM_GUSE_BEACON, NPC_GUSE_WAR_RIDER, 74, 6095, 6107, 7475,
        SAY_GUSE_RESCUE, SAY_GUSE_HOME, YELL_GUSE_READY, YELL_GUSE_FLEET,
        GOSSIP_ITEM_RESCUE_GUSE, GOSSIP_ITEM_BEACON_GUSE, GOSSIP_ITEM_FLEET_GUSE
    },
    {
        NPC_JEZTOR, HORDE, BG_AV_TURNIN_AIR_LIEUTENANT,
        BG_AV_ASSAULT_BEACON_LIEUTENANT, BG_AV_ASSAULT_FLEET_LIEUTENANT,
        ITEM_JEZTOR_BEACON, NPC_JEZTOR_WAR_RIDER, 84, 6096, 6110, 7476,
        SAY_JEZTOR_RESCUE, SAY_JEZTOR_HOME, YELL_JEZTOR_READY, YELL_JEZTOR_FLEET,
        GOSSIP_ITEM_RESCUE_JEZTOR, GOSSIP_ITEM_BEACON_JEZTOR, GOSSIP_ITEM_FLEET_JEZTOR
    },
    {
        NPC_MULVERICK, HORDE, BG_AV_TURNIN_AIR_COMMANDER,
        BG_AV_ASSAULT_BEACON_COMMANDER, BG_AV_ASSAULT_FLEET_COMMANDER,
        ITEM_MULVERICK_BEACON, NPC_MULVERICK_WAR_RIDER, 97, 6101, 6111, 7477,
        SAY_MULVERICK_RESCUE, SAY_MULVERICK_HOME, YELL_MULVERICK_READY, YELL_MULVERICK_FLEET,
        GOSSIP_ITEM_RESCUE_MULVERICK, GOSSIP_ITEM_BEACON_MULVERICK, GOSSIP_ITEM_FLEET_MULVERICK
    },
    {
        NPC_ICHMAN, ALLIANCE, BG_AV_TURNIN_AIR_COMMANDER,
        BG_AV_ASSAULT_BEACON_COMMANDER, BG_AV_ASSAULT_FLEET_COMMANDER,
        ITEM_ICHMAN_BEACON, NPC_ICHMAN_GRYPHON, 92, 6178, 6213, 7478,
        SAY_ICHMAN_RESCUE, 0, YELL_ICHMAN_READY, YELL_ICHMAN_FLEET,
        GOSSIP_ITEM_RESCUE_ICHMAN, GOSSIP_ITEM_BEACON_ICHMAN, GOSSIP_ITEM_FLEET_ICHMAN
    },
    {
        NPC_VIPORE, ALLIANCE, BG_AV_TURNIN_AIR_LIEUTENANT,
        BG_AV_ASSAULT_BEACON_LIEUTENANT, BG_AV_ASSAULT_FLEET_LIEUTENANT,
        ITEM_VIPORE_BEACON, NPC_VIPORE_GRYPHON, 76, 6179, 6215, 7480,
        SAY_VIPORE_RESCUE, 0, YELL_VIPORE_READY, YELL_VIPORE_FLEET,
        GOSSIP_ITEM_RESCUE_VIPORE, GOSSIP_ITEM_BEACON_VIPORE, GOSSIP_ITEM_FLEET_VIPORE
    },
    {
        NPC_SLIDORE, ALLIANCE, BG_AV_TURNIN_AIR_SOLDIER,
        BG_AV_ASSAULT_BEACON_SOLDIER, BG_AV_ASSAULT_FLEET_SOLDIER,
        ITEM_SLIDORE_BEACON, NPC_SLIDORE_GRYPHON, 66, 6180, 6214, 7479,
        SAY_SLIDORE_RESCUE, 0, YELL_SLIDORE_READY, YELL_SLIDORE_FLEET,
        GOSSIP_ITEM_RESCUE_SLIDORE, GOSSIP_ITEM_BEACON_SLIDORE, GOSSIP_ITEM_FLEET_SLIDORE
    }
};

static WingCommanderInfo const* GetWingCommanderInfo(uint32 uiEntry)
{
    for (WingCommanderInfo const& info : aWingCommanders)
    {
        if (info.uiEntry == uiEntry)
        {
            return &info;
        }
    }

    return nullptr;
}

/// The bases the wing commanders return to: the Horde's, then the Alliance's.
static const float aCommanderHome[2][3] =
{
    { -1338.6f, -328.16f, 90.8f },
    { 575.116f, -51.90f, 37.62f }
};
static const float COMMANDER_HOME_RANGE     = 15.0f;

/// "This is far enough!": where Slidore channels his teleport home.
static const uint32 SLIDORE_TELEPORT_POINT  = 32;

enum WingCommanderState
{
    COMMANDER_UNKNOWN,                  ///< Not looked at yet
    COMMANDER_PRISON,
    COMMANDER_ESCORTED,
    COMMANDER_HOME,
    COMMANDER_TAKING_OFF
};

/**
 * @class npc_av_wing_commander
 * @brief Guse, Jeztor and Mulverick (Horde), Ichman, Vipore and Slidore
 * (Alliance).
 *
 * Patch 1.6.0: a beacon (an air strike) takes Revered with the side's
 * faction and a rescued wing commander.
 */
struct npc_av_wing_commander : public CreatureScript
{
    npc_av_wing_commander() : CreatureScript("npc_av_wing_commander") {}

    struct npc_av_wing_commanderAI : public npc_escortAI
    {
        explicit npc_av_wing_commanderAI(Creature* pCreature) : npc_escortAI(pCreature),
            m_pInfo(GetWingCommanderInfo(pCreature->GetEntry())),
            m_uiState(COMMANDER_UNKNOWN),
            m_uiTeleportTimer(0),
            m_uiTakeOffTimer(0),
            m_bTransformed(false)
        {
            Reset();
        }

        WingCommanderInfo const* m_pInfo;
        uint8 m_uiState;
        uint32 m_uiTeleportTimer;
        uint32 m_uiTakeOffTimer;
        bool m_bTransformed;

        void Reset() override {}

        void JustRespawned() override
        {
            m_uiState = COMMANDER_UNKNOWN;
            m_uiTeleportTimer = 0;
            m_uiTakeOffTimer = 0;
            m_bTransformed = false;
            npc_escortAI::JustRespawned();
        }

        /**
         * @brief The commander's state. The first time, decides from where
         * he stands whether he is at home or a prisoner.
         */
        uint8 GetState()
        {
            if (m_uiState != COMMANDER_UNKNOWN || !m_pInfo)
            {
                return m_uiState;
            }

            float const* pHome = aCommanderHome[m_pInfo->team == HORDE ? 0 : 1];
            if (m_creature->IsWithinDist2d(pHome[0], pHome[1], COMMANDER_HOME_RANGE))
            {
                m_uiState = COMMANDER_HOME;
                return m_uiState;
            }

            // A prisoner takes no medals, and neither guards nor players harm him.
            m_uiState = COMMANDER_PRISON;
            m_creature->RemoveFlag(UNIT_NPC_FLAGS, UNIT_NPC_FLAG_QUESTGIVER);
            m_creature->SetFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_PASSIVE);
            if (m_pInfo->uiEntry == NPC_ICHMAN || m_pInfo->uiEntry == NPC_VIPORE)
            {
                m_creature->SetStandState(UNIT_STAND_STATE_SIT);
            }

            return m_uiState;
        }

        /**
         * @brief Freed: runs home, and his rescuers cover him.
         */
        void Rescue()
        {
            m_creature->RemoveFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_PASSIVE);
            m_creature->SetStandState(UNIT_STAND_STATE_STAND);
            Start(true);
            if (!HasEscortState(STATE_ESCORT_ESCORTING))
            {
                // No path in script_waypoint: he stays a prisoner.
                m_creature->SetFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_PASSIVE);
                return;
            }

            m_uiState = COMMANDER_ESCORTED;
            m_creature->SetActiveObjectState(true);
            DoScriptText(m_pInfo->iSayRescue, m_creature);
            if (m_pInfo->uiEntry == NPC_VIPORE)
            {
                DoCastSpellIfCan(m_creature, SPELL_CAT_FORM, CAST_TRIGGERED);
            }
        }

        /**
         * @brief Back at his base: he takes medals again and his side earns
         * the honor for a returned wing commander.
         */
        void ReachHome()
        {
            SetEscortPaused(true);
            m_uiState = COMMANDER_HOME;
            m_creature->RemoveAurasDueToSpell(SPELL_CAT_FORM);
            m_creature->SetUInt32Value(UNIT_NPC_FLAGS, m_creature->GetCreatureInfo()->NpcFlags);
            m_creature->SetActiveObjectState(false);
            if (m_pInfo->iSayHome)
            {
                DoScriptText(m_pInfo->iSayHome, m_creature);
            }

            if (BattleGroundAV* pBg = GetAlteracValley(m_creature))
            {
                pBg->HandleWingCommanderRescued(m_pInfo->team);
            }
        }

        /**
         * @brief Slidore's teleport to the last point of his path, at his base.
         */
        void TeleportHome()
        {
            float const* pHome = aCommanderHome[m_pInfo->team == HORDE ? 0 : 1];
            float fX = pHome[0];
            float fY = pHome[1];
            float fZ = pHome[2];
            std::vector<ScriptPointMove> const& lPoints = pSystemMgr.GetPointMoveList(m_creature->GetEntry());
            for (std::vector<ScriptPointMove>::const_iterator itr = lPoints.begin(); itr != lPoints.end(); ++itr)
            {
                if (itr->uiPointId == m_pInfo->uiHomePoint)
                {
                    fX = itr->fX;
                    fY = itr->fY;
                    fZ = itr->fZ;
                    break;
                }
            }

            m_creature->NearTeleportTo(fX, fY, fZ, m_creature->Where().Facing());
            ReachHome();
        }

        /**
         * @brief Leads the air strike himself: becomes his war rider or
         * gryphon and leaves the battle to it.
         */
        void TakeOff()
        {
            m_uiState = COMMANDER_TAKING_OFF;
            m_creature->SetUInt32Value(UNIT_NPC_FLAGS, UNIT_NPC_FLAG_NONE);
            m_creature->HandleEmote(EMOTE_ONESHOT_SHOUT);
            DoScriptText(m_pInfo->iYellFleet, m_creature);
            m_uiTakeOffTimer = 5000;
        }

        void WaypointReached(uint32 uiPointId) override
        {
            if (!m_pInfo)
            {
                return;
            }

            if (uiPointId == m_pInfo->uiHomePoint)
            {
                ReachHome();
            }
            else if (m_pInfo->uiEntry == NPC_SLIDORE && uiPointId == SLIDORE_TELEPORT_POINT)
            {
                SetEscortPaused(true);
                DoScriptText(SAY_SLIDORE_TELEPORT, m_creature);
                m_uiTeleportTimer = 2000;
            }
        }

        void UpdateEscortAI(const uint32 uiDiff) override
        {
            if (m_uiState == COMMANDER_UNKNOWN)
            {
                GetState();
            }

            if (m_uiTeleportTimer && !m_creature->IsInCombat())
            {
                if (m_uiTeleportTimer <= uiDiff)
                {
                    m_uiTeleportTimer = 0;
                    TeleportHome();
                }
                else
                {
                    m_uiTeleportTimer -= uiDiff;
                }
            }

            if (m_uiTakeOffTimer)
            {
                if (m_uiTakeOffTimer <= uiDiff)
                {
                    if (!m_bTransformed)
                    {
                        m_bTransformed = true;
                        m_creature->CastSpell(m_creature, SPELL_TRANSFORM_VISUAL, true);
                        m_creature->SetDisplayId(m_pInfo->team == HORDE ? DISPLAY_WAR_RIDER : DISPLAY_AERIE_GRYPHON);
                        m_uiTakeOffTimer = 5000;
                    }
                    else
                    {
                        m_uiTakeOffTimer = 0;
                        m_creature->SummonCreature(m_pInfo->uiFleetEntry, m_creature->Where().X(),
                                                   m_creature->Where().Y(), m_creature->Where().Z() + 15.0f,
                                                   m_creature->Where().Facing(), TEMPSPAWN_CORPSE_TIMED_DESPAWN,
                                                   AV_CORPSE_DESPAWN, true);
                        m_creature->ForcedDespawn();
                        return;
                    }
                }
                else
                {
                    m_uiTakeOffTimer -= uiDiff;
                }
            }

            npc_escortAI::UpdateEscortAI(uiDiff);
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_av_wing_commanderAI(pCreature);
    }

    bool OnGossipHello(Player* pPlayer, Creature* pCreature) override
    {
        npc_av_wing_commanderAI* pAI = dynamic_cast<npc_av_wing_commanderAI*>(pCreature->AI());
        BattleGroundAV* pBg = GetAlteracValley(pCreature);
        if (!pAI || !pAI->m_pInfo || !pBg)
        {
            return false;
        }

        // SD3 hands the gossip over without clearing the menu: start an empty
        // one, or the options of the last scripted NPC talked to show again.
        pPlayer->CLEAR_GOSSIP_MENU();

        WingCommanderInfo const* pInfo = pAI->m_pInfo;
        switch (pAI->GetState())
        {
            case COMMANDER_PRISON:
            {
                if (pPlayer->GetTeam() == pInfo->team)
                {
                    pPlayer->ADD_GOSSIP_ITEM_ID(GOSSIP_ICON_CHAT, pInfo->iGossipRescue, GOSSIP_SENDER_MAIN,
                                                ACTION_AV_RESCUE);
                }

                pPlayer->SEND_GOSSIP_MENU(pInfo->uiPrisonTextId, pCreature->GetObjectGuid());
                return true;
            }
            case COMMANDER_HOME:
            {
                if (pCreature->IsQuestGiver())
                {
                    pPlayer->PrepareQuestMenu(pCreature->GetObjectGuid());
                }

                uint32 uiTextId = 0;
                if (CanOrderAssault(pPlayer, pInfo->team, pInfo->beacon) &&
                    IsAssaultOpen(pBg, pInfo->team, pInfo->beacon))
                {
                    pPlayer->ADD_GOSSIP_ITEM_ID(GOSSIP_ICON_CHAT, pInfo->iGossipBeacon, GOSSIP_SENDER_MAIN,
                                                ACTION_AV_BEACON);
                    uiTextId = pInfo->uiBeaconTextId;
                }

                if (CanOrderAssault(pPlayer, pInfo->team, pInfo->fleet) &&
                    IsAssaultOpen(pBg, pInfo->team, pInfo->fleet))
                {
                    pPlayer->ADD_GOSSIP_ITEM_ID(GOSSIP_ICON_CHAT, pInfo->iGossipFleet, GOSSIP_SENDER_MAIN,
                                                ACTION_AV_FLEET);
                    if (!uiTextId)
                    {
                        uiTextId = pInfo->uiFleetTextId;
                    }
                }

                pPlayer->SEND_GOSSIP_MENU(uiTextId ? uiTextId : pPlayer->GetGossipTextId(pCreature),
                                          pCreature->GetObjectGuid());
                return true;
            }
            default:
                // On his way home, or taking off
                return true;
        }
    }

    bool OnGossipSelect(Player* pPlayer, Creature* pCreature, uint32 /*uiSender*/, uint32 uiAction) override
    {
        pPlayer->CLOSE_GOSSIP_MENU();

        npc_av_wing_commanderAI* pAI = dynamic_cast<npc_av_wing_commanderAI*>(pCreature->AI());
        BattleGroundAV* pBg = GetAlteracValley(pCreature);
        if (!pAI || !pAI->m_pInfo || !pBg)
        {
            return true;
        }

        WingCommanderInfo const* pInfo = pAI->m_pInfo;
        switch (uiAction)
        {
            case ACTION_AV_RESCUE:
            {
                if (pAI->GetState() == COMMANDER_PRISON && pPlayer->GetTeam() == pInfo->team)
                {
                    pAI->Rescue();
                }

                break;
            }
            case ACTION_AV_BEACON:
            {
                if (pAI->GetState() != COMMANDER_HOME || !CanOrderAssault(pPlayer, pInfo->team, pInfo->beacon) ||
                    !IsAssaultOpen(pBg, pInfo->team, pInfo->beacon) ||
                    pPlayer->HasItemCount(pInfo->uiBeaconItem, 1, true))
                {
                    break;
                }

                ItemPosCountVec dest;
                if (CanReceiveItem(pPlayer, pInfo->uiBeaconItem, dest) &&
                    pBg->LaunchAssault(pInfo->team, pInfo->beacon))
                {
                    GiveItem(pPlayer, pInfo->uiBeaconItem, dest);
                }

                break;
            }
            case ACTION_AV_FLEET:
            {
                if (pAI->GetState() == COMMANDER_HOME && CanOrderAssault(pPlayer, pInfo->team, pInfo->fleet) &&
                    IsAssaultOpen(pBg, pInfo->team, pInfo->fleet) && pBg->LaunchAssault(pInfo->team, pInfo->fleet))
                {
                    pAI->TakeOff();
                }

                break;
            }
            default:
                break;
        }

        return true;
    }

    bool OnQuestRewarded(Player* /*pPlayer*/, Creature* pCreature, Quest const* /*pQuest*/) override
    {
        // The battleground has counted the turn-in already.
        WingCommanderInfo const* pInfo = GetWingCommanderInfo(pCreature->GetEntry());
        BattleGroundAV* pBg = GetAlteracValley(pCreature);
        if (pInfo && pBg &&
            pBg->GetTurnInCount(pInfo->team, pInfo->turnIn) == BattleGroundAV::GetTurnInGoal(pInfo->turnIn) &&
            IsAssaultOpen(pBg, pInfo->team, pInfo->beacon))
        {
            DoScriptText(pInfo->iYellReady, pCreature);
        }

        return false;
    }
};

/// The beacon each planting event places.
struct BeaconInfo
{
    uint32 uiEventId;
    uint32 uiGoEntry;
};

static const BeaconInfo aBeacons[] =
{
    { EVENT_GUSE_BEACON,        GO_GUSE_BEACON },
    { EVENT_JEZTOR_BEACON,      GO_JEZTOR_BEACON },
    { EVENT_MULVERICK_BEACON,   GO_MULVERICK_BEACON },
    { EVENT_ICHMAN_BEACON,      GO_ICHMAN_BEACON },
    { EVENT_SLIDORE_BEACON,     GO_SLIDORE_BEACON },
    { EVENT_VIPORE_BEACON,      GO_VIPORE_BEACON }
};

static bool IsAllianceBeacon(uint32 uiEntry)
{
    return uiEntry == GO_ICHMAN_BEACON || uiEntry == GO_SLIDORE_BEACON || uiEntry == GO_VIPORE_BEACON;
}

/// The strike comes this long after the beacon is planted.
static const uint32 BEACON_STRIKE_DELAY     = 60 * IN_MILLISECONDS;

/**
 * @class event_av_beacon_planted
 * @brief A beacon item was used at its strike point: the beacon is planted.
 */
struct event_av_beacon_planted : public MapEventScript
{
    event_av_beacon_planted() : MapEventScript("event_av_beacon_planted") {}

    bool OnReceived(uint32 uiEventId, Object* pSource, Object* /*pTarget*/, bool /*bIsStart*/) override
    {
        if (!pSource || pSource->GetTypeId() != TYPEID_PLAYER)
        {
            return false;
        }

        Player* pPlayer = static_cast<Player*>(pSource);
        for (BeaconInfo const& beacon : aBeacons)
        {
            if (beacon.uiEventId != uiEventId)
            {
                continue;
            }

            if (GameObject* pBeacon = pPlayer->SummonGameObject(beacon.uiGoEntry, pPlayer->Where().X(),
                                                                pPlayer->Where().Y(), pPlayer->Where().Z(),
                                                                pPlayer->Where().Facing(), 0))
            {
                DoScriptText(IsAllianceBeacon(beacon.uiGoEntry) ? EMOTE_BEACON_ARMED : SAY_BEACON_PLANTED, pBeacon);
            }

            return true;
        }

        return false;
    }
};

/**
 * @class go_av_beacon
 * @brief A planted beacon: a minute later it calls a war rider or a gryphon
 * down on the spot, unless the enemy destroys it first.
 */
struct go_av_beacon : public GameObjectScript
{
    go_av_beacon() : GameObjectScript("go_av_beacon") {}

    struct go_av_beaconAI : public GameObjectAI
    {
        explicit go_av_beaconAI(GameObject* pGo) : GameObjectAI(pGo),
            m_bAllianceBeacon(IsAllianceBeacon(pGo->GetEntry())),
            m_uiStrikeTimer(BEACON_STRIKE_DELAY)
        {
            // Only the enemy can use a beacon: to destroy it.
            pGo->SetUInt32Value(GAMEOBJECT_FACTION,
                                m_bAllianceBeacon ? FACTION_TEMPLATE_HORDE : FACTION_TEMPLATE_ALLIANCE);
        }

        bool m_bAllianceBeacon;
        uint32 m_uiStrikeTimer;

        void Destroy()
        {
            if (!m_uiStrikeTimer)
            {
                return;
            }

            m_uiStrikeTimer = 0;
            DoScriptText(m_bAllianceBeacon ? EMOTE_BEACON_DESTROYED : SAY_BEACON_DESTROYED, m_go);
            m_go->Delete();
        }

        void UpdateAI(const uint32 uiDiff) override
        {
            if (!m_uiStrikeTimer)
            {
                return;
            }

            if (m_uiStrikeTimer > uiDiff)
            {
                m_uiStrikeTimer -= uiDiff;
                return;
            }

            m_uiStrikeTimer = 0;
            if (!m_bAllianceBeacon)
            {
                DoScriptText(SAY_BEACON_LOCKED, m_go);
            }

            m_go->SummonCreature(m_bAllianceBeacon ? NPC_AERIE_GRYPHON : NPC_WAR_RIDER, m_go->Where().X(),
                                 m_go->Where().Y(), m_go->Where().Z() + 30.0f, m_go->Where().Facing(),
                                 TEMPSPAWN_CORPSE_TIMED_DESPAWN, AV_CORPSE_DESPAWN, true);
            m_go->Delete();
        }
    };

    GameObjectAI* GetAI(GameObject* pGo) override
    {
        return new go_av_beaconAI(pGo);
    }

    bool OnUse(Player* pPlayer, GameObject* pGo) override
    {
        go_av_beaconAI* pAI = dynamic_cast<go_av_beaconAI*>(pGo->AI());
        if (pAI && pPlayer->GetTeam() == (pAI->m_bAllianceBeacon ? HORDE : ALLIANCE))
        {
            pAI->Destroy();
        }

        return true;
    }
};

/// Where the fleets patrol: over Dun Baldar, and over Frostwolf Keep.
static const float aFleetPatrol[2][3] =
{
    { 618.4f, -87.97f, 85.77f },
    { -1311.53f, -355.28f, 130.93f }
};
static const float WAR_RIDER_PATROL_RADIUS  = 20.0f;
static const float WAR_RIDER_PATROL_HEIGHT  = 5.0f;
static const float WAR_RIDER_AGGRO_RANGE    = 50.0f;
static const float WAR_RIDER_CHASE_RANGE    = 20.0f;
static const float WAR_RIDER_SPELL_RANGE    = 30.0f;
static const uint32 POINT_WAR_RIDER_PATROL  = 1;

/**
 * @class npc_av_war_rider
 * @brief The fliers of the air strikes. A beacon's war rider or gryphon
 * circles the beacon; a wing commander's circles the enemy base. They strike
 * at anything hostile below.
 */
struct npc_av_war_rider : public CreatureScript
{
    npc_av_war_rider() : CreatureScript("npc_av_war_rider") {}

    struct npc_av_war_riderAI : public ScriptedAI
    {
        explicit npc_av_war_riderAI(Creature* pCreature) : ScriptedAI(pCreature),
            m_fPatrolX(0.0f),
            m_fPatrolY(0.0f),
            m_fPatrolZ(0.0f),
            m_bPatrolling(false),
            m_uiFireballTimer(0),
            m_uiVolleyTimer(0),
            m_uiStunBombTimer(0)
        {
            m_creature->SetLevitate(true);
            Reset();
        }

        float m_fPatrolX;
        float m_fPatrolY;
        float m_fPatrolZ;
        bool m_bPatrolling;
        uint32 m_uiFireballTimer;
        uint32 m_uiVolleyTimer;
        uint32 m_uiStunBombTimer;

        void Reset() override
        {
            m_uiFireballTimer = 0;
            m_uiVolleyTimer = 8000;
            m_uiStunBombTimer = 13000;
        }

        /**
         * @brief Picks the point to circle: the enemy base for a fleet, the
         * spot it appeared over for a beacon's flier.
         */
        void StartPatrol()
        {
            m_bPatrolling = true;
            switch (m_creature->GetEntry())
            {
                case NPC_GUSE_WAR_RIDER:
                case NPC_JEZTOR_WAR_RIDER:
                case NPC_MULVERICK_WAR_RIDER:
                    m_fPatrolX = aFleetPatrol[0][0];
                    m_fPatrolY = aFleetPatrol[0][1];
                    m_fPatrolZ = aFleetPatrol[0][2];
                    break;
                case NPC_SLIDORE_GRYPHON:
                case NPC_ICHMAN_GRYPHON:
                case NPC_VIPORE_GRYPHON:
                    m_fPatrolX = aFleetPatrol[1][0];
                    m_fPatrolY = aFleetPatrol[1][1];
                    m_fPatrolZ = aFleetPatrol[1][2];
                    break;
                default:
                    m_fPatrolX = m_creature->Where().X();
                    m_fPatrolY = m_creature->Where().Y();
                    m_fPatrolZ = m_creature->Where().Z();
                    break;
            }

            MoveToPatrol();
        }

        void MoveToPatrol()
        {
            m_creature->SetWalk(false);
            m_creature->GetMotionMaster()->MovePoint(POINT_WAR_RIDER_PATROL, m_fPatrolX, m_fPatrolY, m_fPatrolZ, false);
        }

        void MovementInform(uint32 uiMoveType, uint32 uiPointId) override
        {
            if (uiMoveType == POINT_MOTION_TYPE && uiPointId == POINT_WAR_RIDER_PATROL)
            {
                m_creature->GetMotionMaster()->MoveRandomAroundPoint(m_fPatrolX, m_fPatrolY, m_fPatrolZ,
                                                                     WAR_RIDER_PATROL_RADIUS, WAR_RIDER_PATROL_HEIGHT);
            }
        }

        /**
         * @brief Spots enemies far below: no height limit.
         */
        void MoveInLineOfSight(Unit* pWho) override
        {
            if (m_creature->getVictim() || !m_creature->CanInitiateAttack() || !pWho->IsTargetableForAttack() ||
                !m_creature->IsHostileTo(pWho))
            {
                return;
            }

            if (InReach(*m_creature, *pWho, WAR_RIDER_AGGRO_RANGE) && HasLineOfSight(*m_creature, *pWho))
            {
                AttackStart(pWho);
            }
        }

        /**
         * @brief Keeps its distance to bomb its target.
         */
        void AttackStart(Unit* pWho) override
        {
            if (pWho && m_creature->Attack(pWho, true))
            {
                m_creature->AddThreat(pWho);
                m_creature->SetInCombatWith(pWho);
                pWho->SetInCombatWith(m_creature);
                m_creature->GetMotionMaster()->MoveChase(pWho, WAR_RIDER_CHASE_RANGE);
            }
        }

        void EnterEvadeMode() override
        {
            StopCombat(m_creature);
            Reset();
            if (m_creature->IsAlive())
            {
                MoveToPatrol();
            }
        }

        void UpdateAI(const uint32 uiDiff) override
        {
            if (!m_bPatrolling)
            {
                StartPatrol();
                return;
            }

            if (!m_creature->SelectHostileTarget() || !m_creature->getVictim())
            {
                return;
            }

            Unit* pVictim = m_creature->getVictim();
            if (m_creature->IsWithinDistInMap(pVictim, WAR_RIDER_SPELL_RANGE))
            {
                if (m_uiFireballTimer < uiDiff)
                {
                    if (DoCastSpellIfCan(pVictim, SPELL_FIREBALL_WAR_RIDER) == CAST_OK)
                    {
                        m_uiFireballTimer = 5000;
                    }
                }
                else
                {
                    m_uiFireballTimer -= uiDiff;
                }

                if (m_uiVolleyTimer < uiDiff)
                {
                    if (DoCastSpellIfCan(pVictim, SPELL_FIREBALL_VOLLEY) == CAST_OK)
                    {
                        m_uiVolleyTimer = 7500;
                    }
                }
                else
                {
                    m_uiVolleyTimer -= uiDiff;
                }

                if (m_uiStunBombTimer < uiDiff)
                {
                    if (DoCastSpellIfCan(pVictim, SPELL_STUN_BOMB_ATTACK) == CAST_OK)
                    {
                        m_uiStunBombTimer = 9000;
                    }
                }
                else
                {
                    m_uiStunBombTimer -= uiDiff;
                }
            }

            DoMeleeAttackIfReady();
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_av_war_riderAI(pCreature);
    }
};

/* ---------------------------------------------------------------------------
 * The cavalry
 * ------------------------------------------------------------------------- */

static const uint8 CAVALRY_RIDERS           = 8;

/**
 * @class npc_av_rider_commander
 * @brief The Frostwolf Wolf Rider Commander and the Stormpike Ram Rider
 * Commander: given the order (Honored, patch 1.6.0), they lead eight riders
 * across the valley.
 */
struct npc_av_rider_commander : public CreatureScript
{
    npc_av_rider_commander() : CreatureScript("npc_av_rider_commander") {}

    struct npc_av_rider_commanderAI : public npc_av_column_leaderAI
    {
        explicit npc_av_rider_commanderAI(Creature* pCreature) :
            npc_av_column_leaderAI(
                pCreature,
                pCreature->GetEntry() == NPC_WOLF_RIDER_COMMANDER ? 2 : 5,
                pCreature->GetEntry() == NPC_WOLF_RIDER_COMMANDER ? 81 : 92,
                pCreature->GetEntry() == NPC_WOLF_RIDER_COMMANDER ? SAY_WOLF_RIDERS_SPEECH : SAY_RAM_RIDERS_SPEECH,
                pCreature->GetEntry() == NPC_WOLF_RIDER_COMMANDER ? SAY_FOR_THE_WARCHIEF : SAY_FOR_THE_KING,
                pCreature->GetEntry() == NPC_WOLF_RIDER_COMMANDER ? SAY_WOLF_COMMANDER_SLAIN : SAY_RAM_COMMANDER_SLAIN),
            m_bHorde(pCreature->GetEntry() == NPC_WOLF_RIDER_COMMANDER)
        {
            Reset();
        }

        bool m_bHorde;

        void Reset() override
        {
            if (!m_creature->IsMounted())
            {
                m_creature->Mount(m_bHorde ? MOUNT_FROSTWOLF : MOUNT_RAM);
            }
        }

        void Aggro(Unit* pWho) override
        {
            m_creature->Unmount();
            npc_av_column_leaderAI::Aggro(pWho);
        }

        /**
         * @brief Calls up the riders and leads the charge.
         */
        void Charge()
        {
            DoScriptText(m_bHorde ? YELL_WOLF_RIDERS_ORDER : YELL_RAM_RIDERS_ORDER, m_creature);
            m_creature->HandleEmote(EMOTE_ONESHOT_SHOUT);

            for (uint8 i = 0; i < CAVALRY_RIDERS; ++i)
            {
                float fX, fY, fZ, fO;
                if (m_bHorde)
                {
                    fX = (i < 4 ? -1230.0f : -1223.0f) - 4.0f * (i % 5);
                    fY = (i < 4 ? -611.0f : -619.0f) - 3.0f * (i % 5);
                    fZ = 54.0f;
                    fO = i < 4 ? 5.4f : 2.22f;
                }
                else
                {
                    fX = (i < 4 ? 610.0f : 607.0f) + 2.0f * (i % 5);
                    fY = (i < 4 ? -35.0f : -37.0f) - 3.0f * (i % 5);
                    fZ = 45.0f;
                    fO = 0.6f;
                }

                Creature* pRider = m_creature->SummonCreature(m_bHorde ? NPC_WOLF_RIDER : NPC_RAM_RIDER,
                                                              fX, fY, fZ, fO, TEMPSPAWN_CORPSE_TIMED_DESPAWN,
                                                              AV_CORPSE_DESPAWN, true);
                if (pRider)
                {
                    AddFollower(pRider);
                }
            }

            March(true);
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_av_rider_commanderAI(pCreature);
    }

    /// True if the commander is at hand to lead a charge.
    static bool CanCharge(Creature* pCreature)
    {
        npc_av_rider_commanderAI* pAI = dynamic_cast<npc_av_rider_commanderAI*>(pCreature->AI());
        return pAI && !pAI->HasEscortState(STATE_ESCORT_ESCORTING) && !pCreature->IsInCombat();
    }

    bool OnGossipHello(Player* pPlayer, Creature* pCreature) override
    {
        pPlayer->CLEAR_GOSSIP_MENU();
        if (pCreature->IsQuestGiver())
        {
            pPlayer->PrepareQuestMenu(pCreature->GetObjectGuid());
        }

        Team team = pCreature->GetEntry() == NPC_WOLF_RIDER_COMMANDER ? HORDE : ALLIANCE;
        if (CanCharge(pCreature) && CanOrderAssault(pPlayer, team, BG_AV_ASSAULT_CAVALRY) &&
            IsAssaultOpen(GetAlteracValley(pCreature), team, BG_AV_ASSAULT_CAVALRY))
        {
            pPlayer->ADD_GOSSIP_ITEM_ID(GOSSIP_ICON_CHAT,
                                        team == HORDE ? GOSSIP_ITEM_WOLF_RIDERS : GOSSIP_ITEM_RAM_RIDERS,
                                        GOSSIP_SENDER_MAIN, ACTION_AV_CAVALRY);
        }

        pPlayer->SEND_GOSSIP_MENU(pPlayer->GetGossipTextId(pCreature), pCreature->GetObjectGuid());
        return true;
    }

    bool OnGossipSelect(Player* pPlayer, Creature* pCreature, uint32 /*uiSender*/, uint32 uiAction) override
    {
        pPlayer->CLOSE_GOSSIP_MENU();
        if (uiAction != ACTION_AV_CAVALRY)
        {
            return true;
        }

        Team team = pCreature->GetEntry() == NPC_WOLF_RIDER_COMMANDER ? HORDE : ALLIANCE;
        BattleGroundAV* pBg = GetAlteracValley(pCreature);
        if (CanCharge(pCreature) && CanOrderAssault(pPlayer, team, BG_AV_ASSAULT_CAVALRY) &&
            IsAssaultOpen(pBg, team, BG_AV_ASSAULT_CAVALRY) && pBg->LaunchAssault(team, BG_AV_ASSAULT_CAVALRY))
        {
            if (npc_av_rider_commanderAI* pAI = dynamic_cast<npc_av_rider_commanderAI*>(pCreature->AI()))
            {
                pAI->Charge();
            }
        }

        return true;
    }
};

/* ---------------------------------------------------------------------------
 * The ground assault
 * ------------------------------------------------------------------------- */

static const uint8 GROUND_ASSAULT_TROOPS    = 10;

/**
 * @class npc_av_troops_chief
 * @brief Field Marshal Teravaine and Warmaster Garrick wait in the Field of
 * Strife with their troops for the assault orders, then lead the attack.
 */
struct npc_av_troops_chief : public CreatureScript
{
    npc_av_troops_chief() : CreatureScript("npc_av_troops_chief") {}

    struct npc_av_troops_chiefAI : public npc_av_column_leaderAI
    {
        explicit npc_av_troops_chiefAI(Creature* pCreature) :
            npc_av_column_leaderAI(pCreature, 2,
                                   pCreature->GetEntry() == NPC_TERAVAINE ? 48 : 53, 0,
                                   pCreature->GetEntry() == NPC_TERAVAINE ? SAY_FOR_THE_KING : SAY_FOR_THE_WARCHIEF, 0)
        {
            Reset();
        }

        void Reset() override {}
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_av_troops_chiefAI(pCreature);
    }

    bool OnQuestRewarded(Player* /*pPlayer*/, Creature* pCreature, Quest const* pQuest) override
    {
        if (pQuest->GetQuestId() != QUEST_BEGIN_THE_ATTACK && pQuest->GetQuestId() != QUEST_LAUNCH_THE_ATTACK)
        {
            return false;
        }

        npc_av_troops_chiefAI* pAI = dynamic_cast<npc_av_troops_chiefAI*>(pCreature->AI());
        if (pAI && !pAI->HasEscortState(STATE_ESCORT_ESCORTING) && !pCreature->IsInCombat())
        {
            pCreature->HandleEmote(EMOTE_ONESHOT_SHOUT);
            DoScriptText(pCreature->GetEntry() == NPC_TERAVAINE ? YELL_TERAVAINE_ORDERS : YELL_GARRICK_ORDERS,
                         pCreature);
            pAI->March(false);
        }

        return false;
    }
};

/**
 * @class npc_av_orders_giver
 * @brief Corporal Noreg Stormpike and Sergeant Yazra Bloodsnarl. With the
 * mines' supplies in, they hand out the assault orders and call the troops,
 * of the level the smith has upgraded them to, to the Field of Strife.
 */
struct npc_av_orders_giver : public CreatureScript
{
    npc_av_orders_giver() : CreatureScript("npc_av_orders_giver") {}

    struct npc_av_orders_giverAI : public ScriptedAI
    {
        explicit npc_av_orders_giverAI(Creature* pCreature) : ScriptedAI(pCreature)
        {
            Reset();
        }

        ObjectGuid m_chiefGuid;

        void Reset() override {}

        /// True while the chief of the last assault still waits for his orders.
        bool IsChiefWaiting() const
        {
            Creature* pChief = m_creature->GetMap()->GetCreature(m_chiefGuid);
            if (!pChief || !pChief->IsAlive())
            {
                return false;
            }

            npc_escortAI* pChiefAI = dynamic_cast<npc_escortAI*>(pChief->AI());
            return pChiefAI && !pChiefAI->HasEscortState(STATE_ESCORT_ESCORTING);
        }

        /**
         * @brief Calls the chief and his troops to the edge of the Field of
         * Strife.
         */
        void SummonAssault(BattleGroundAV* pBg)
        {
            bool bAlliance = m_creature->GetEntry() == NPC_NOREG;
            Creature* pChief = bAlliance ?
                m_creature->SummonCreature(NPC_TERAVAINE, -243.75f, -431.32f, 20.0f, 2.59f,
                                           TEMPSPAWN_CORPSE_TIMED_DESPAWN, AV_CORPSE_DESPAWN, true) :
                m_creature->SummonCreature(NPC_GARRICK, -470.38f, -51.84f, 41.0f, 5.93f,
                                           TEMPSPAWN_CORPSE_TIMED_DESPAWN, AV_CORPSE_DESPAWN, true);
            if (!pChief)
            {
                return;
            }

            m_chiefGuid = pChief->GetObjectGuid();
            npc_av_column_leaderAI* pChiefAI = dynamic_cast<npc_av_column_leaderAI*>(pChief->AI());
            uint32 uiTroops = (bAlliance ? NPC_STORMPIKE_COMMANDO : NPC_FROSTWOLF_REAVER) +
                              pBg->GetTroopLevel(bAlliance ? ALLIANCE : HORDE);

            for (uint8 i = 0; i < GROUND_ASSAULT_TROOPS; ++i)
            {
                float fX, fY, fZ, fO;
                if (bAlliance)
                {
                    fX = (i < 5 ? -240.9f : -238.35f) - float(i % 5);
                    fY = (i < 5 ? -431.11f : -432.42f) - float(i % 5);
                    fZ = 20.2f;
                    fO = 2.59f;
                }
                else
                {
                    fX = (i < 5 ? -472.2f : -474.8f) - 0.4f * (i % 5);
                    fY = (i < 5 ? -48.4f : -48.7f) - 1.6f * (i % 5);
                    fZ = 41.3f;
                    fO = 5.93f;
                }

                Creature* pTroop = m_creature->SummonCreature(uiTroops, fX, fY, fZ, fO, TEMPSPAWN_CORPSE_TIMED_DESPAWN,
                                                              AV_CORPSE_DESPAWN, true);
                if (pTroop && pChiefAI)
                {
                    pChiefAI->AddFollower(pTroop);
                }
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_av_orders_giverAI(pCreature);
    }

    /// True if the player can be given the orders now.
    static bool CanGiveOrders(Player* pPlayer, Creature* pCreature, BattleGroundAV* pBg, Team team)
    {
        npc_av_orders_giverAI* pAI = dynamic_cast<npc_av_orders_giverAI*>(pCreature->AI());
        return pAI && !pAI->IsChiefWaiting() && CanOrderAssault(pPlayer, team, BG_AV_ASSAULT_GROUND) &&
               IsAssaultOpen(pBg, team, BG_AV_ASSAULT_GROUND);
    }

    bool OnGossipHello(Player* pPlayer, Creature* pCreature) override
    {
        pPlayer->CLEAR_GOSSIP_MENU();
        if (pCreature->IsQuestGiver())
        {
            pPlayer->PrepareQuestMenu(pCreature->GetObjectGuid());
        }

        bool bAlliance = pCreature->GetEntry() == NPC_NOREG;
        Team team = bAlliance ? ALLIANCE : HORDE;
        BattleGroundAV* pBg = GetAlteracValley(pCreature);
        uint32 uiTextId = pPlayer->GetGossipTextId(pCreature);
        if (pBg && pPlayer->GetTeam() == team)
        {
            bool bReady = IsAssaultOpen(pBg, team, BG_AV_ASSAULT_GROUND);
            bool bRank = CanOrderAssault(pPlayer, team, BG_AV_ASSAULT_GROUND);
            if (CanGiveOrders(pPlayer, pCreature, pBg, team))
            {
                pPlayer->ADD_GOSSIP_ITEM_ID(GOSSIP_ICON_CHAT,
                                            bAlliance ? GOSSIP_ITEM_ORDERS_NOREG : GOSSIP_ITEM_ORDERS_YAZRA,
                                            GOSSIP_SENDER_MAIN, ACTION_AV_ORDERS);
                uiTextId = bAlliance ? TEXT_ID_NOREG_READY : TEXT_ID_YAZRA_READY;
            }
            else if (bAlliance)
            {
                if (bReady)
                {
                    uiTextId = bRank ? TEXT_ID_NOREG_READY : TEXT_ID_NOREG_READY_LOW_REP;
                }
                else
                {
                    uiTextId = bRank ? TEXT_ID_NOREG_NOT_READY : TEXT_ID_NOREG_NOT_READY_LOW_REP;
                }
            }
        }

        pPlayer->SEND_GOSSIP_MENU(uiTextId, pCreature->GetObjectGuid());
        return true;
    }

    bool OnGossipSelect(Player* pPlayer, Creature* pCreature, uint32 /*uiSender*/, uint32 uiAction) override
    {
        if (uiAction != ACTION_AV_ORDERS)
        {
            pPlayer->CLOSE_GOSSIP_MENU();
            return true;
        }

        bool bAlliance = pCreature->GetEntry() == NPC_NOREG;
        Team team = bAlliance ? ALLIANCE : HORDE;
        uint32 uiOrders = bAlliance ? ITEM_STORMPIKE_ASSAULT_ORDERS : ITEM_FROSTWOLF_ASSAULT_ORDERS;
        BattleGroundAV* pBg = GetAlteracValley(pCreature);
        ItemPosCountVec dest;
        if (pBg && CanGiveOrders(pPlayer, pCreature, pBg, team) && !pPlayer->HasItemCount(uiOrders, 1, true) &&
            CanReceiveItem(pPlayer, uiOrders, dest) && pBg->LaunchAssault(team, BG_AV_ASSAULT_GROUND))
        {
            GiveItem(pPlayer, uiOrders, dest);
            if (npc_av_orders_giverAI* pAI = dynamic_cast<npc_av_orders_giverAI*>(pCreature->AI()))
            {
                pAI->SummonAssault(pBg);
            }

            if (bAlliance)
            {
                pPlayer->CLEAR_GOSSIP_MENU();
                pPlayer->SEND_GOSSIP_MENU(TEXT_ID_NOREG_ORDERS_GIVEN, pCreature->GetObjectGuid());
                return true;
            }
        }

        pPlayer->CLOSE_GOSSIP_MENU();
        return true;
    }
};

/* ---------------------------------------------------------------------------
 * Supplies
 * ------------------------------------------------------------------------- */

/**
 * @class npc_av_quartermaster
 * @brief The quartermasters take the mines' supplies and tell how close the
 * next ground assault is.
 */
struct npc_av_quartermaster : public CreatureScript
{
    npc_av_quartermaster() : CreatureScript("npc_av_quartermaster") {}

    bool OnGossipHello(Player* pPlayer, Creature* pCreature) override
    {
        pPlayer->CLEAR_GOSSIP_MENU();
        if (pCreature->IsQuestGiver())
        {
            pPlayer->PrepareQuestMenu(pCreature->GetObjectGuid());
        }

        if (pCreature->IsVendor())
        {
            pPlayer->ADD_GOSSIP_ITEM(GOSSIP_ICON_VENDOR, GOSSIP_TEXT_BROWSE_GOODS, GOSSIP_SENDER_MAIN,
                                     GOSSIP_ACTION_TRADE);
        }

        Team team = pCreature->GetEntry() == NPC_STORMPIKE_QUARTERMASTER ? ALLIANCE : HORDE;
        if (GetAlteracValley(pCreature) && pPlayer->GetTeam() == team)
        {
            pPlayer->ADD_GOSSIP_ITEM_ID(GOSSIP_ICON_CHAT, GOSSIP_ITEM_SUPPLIES_STATUS, GOSSIP_SENDER_MAIN,
                                        ACTION_AV_STATUS);
        }

        pPlayer->SEND_GOSSIP_MENU(pPlayer->GetGossipTextId(pCreature), pCreature->GetObjectGuid());
        return true;
    }

    bool OnGossipSelect(Player* pPlayer, Creature* pCreature, uint32 /*uiSender*/, uint32 uiAction) override
    {
        if (uiAction == GOSSIP_ACTION_TRADE)
        {
            pPlayer->SEND_VENDORLIST(pCreature->GetObjectGuid());
            return true;
        }

        BattleGroundAV* pBg = GetAlteracValley(pCreature);
        if (uiAction != ACTION_AV_STATUS || !pBg)
        {
            pPlayer->CLOSE_GOSSIP_MENU();
            return true;
        }

        // How far the nearer of the two mines' goals is
        Team team = pCreature->GetEntry() == NPC_STORMPIKE_QUARTERMASTER ? ALLIANCE : HORDE;
        float fNear = float(pBg->GetTurnInCount(team, BG_AV_TURNIN_NEAR_MINE)) /
                      BattleGroundAV::GetTurnInGoal(BG_AV_TURNIN_NEAR_MINE);
        float fFar = float(pBg->GetTurnInCount(team, BG_AV_TURNIN_FAR_MINE)) /
                     BattleGroundAV::GetTurnInGoal(BG_AV_TURNIN_FAR_MINE);
        float fProgress = std::max(fNear, fFar);

        uint32 uiTextId = TEXT_ID_SUPPLIES_FEW;
        if (fProgress >= 0.8f)
        {
            uiTextId = TEXT_ID_SUPPLIES_PLENTY;
        }
        else if (fProgress >= 0.5f)
        {
            uiTextId = TEXT_ID_SUPPLIES_SOME;
        }

        pPlayer->CLEAR_GOSSIP_MENU();
        pPlayer->SEND_GOSSIP_MENU(uiTextId, pCreature->GetObjectGuid());
        return true;
    }
};

/// The smiths' main text by troop level: Alliance, then Horde.
static const uint32 aSmithTextId[2][BG_AV_TROOPS_CHAMPION] =
{
    { 6073, 6217, 6218 },
    { 6785, 6786, 6787 }
};

/// The smiths' report on the next upgrade, by troop level: halfway, and almost there.
static const uint32 aUpgradeHalfwayTextId[BG_AV_TROOPS_CHAMPION] = { 6780, 6781, 6783 };
static const uint32 aUpgradeAlmostTextId[BG_AV_TROOPS_CHAMPION] = { 6778, 6779, 6782 };

/**
 * @class npc_av_smith
 * @brief Murgot Deepforge and Smith Regzar take the armor scraps and, asked
 * by a player Honored with the side, upgrade its troops: Seasoned, Veteran
 * and Champion, each 500 scraps on.
 */
struct npc_av_smith : public CreatureScript
{
    npc_av_smith() : CreatureScript("npc_av_smith") {}

    bool OnGossipHello(Player* pPlayer, Creature* pCreature) override
    {
        pPlayer->CLEAR_GOSSIP_MENU();
        if (pCreature->IsQuestGiver())
        {
            pPlayer->PrepareQuestMenu(pCreature->GetObjectGuid());
        }

        Team team = pCreature->GetEntry() == NPC_MURGOT_DEEPFORGE ? ALLIANCE : HORDE;
        BattleGroundAV* pBg = GetAlteracValley(pCreature);
        if (!pBg || pPlayer->GetTeam() != team)
        {
            pPlayer->SEND_GOSSIP_MENU(pPlayer->GetGossipTextId(pCreature), pCreature->GetObjectGuid());
            return true;
        }

        BG_AV_TroopLevels level = pBg->GetTroopLevel(team);
        uint32 uiTextId = 0;
        if (level == BG_AV_TROOPS_CHAMPION)
        {
            uiTextId = TEXT_ID_UPGRADE_DONE;
        }
        else
        {
            pPlayer->ADD_GOSSIP_ITEM_ID(GOSSIP_ICON_CHAT, GOSSIP_ITEM_UPGRADE_STATUS, GOSSIP_SENDER_MAIN,
                                        ACTION_AV_STATUS);
            if (pBg->CanUpgradeTroops(team))
            {
                uiTextId = TEXT_ID_UPGRADE_READY + level;
                if (pBg->GetStatus() == STATUS_IN_PROGRESS && IsHonored(pPlayer, team))
                {
                    pPlayer->ADD_GOSSIP_ITEM_ID(GOSSIP_ICON_CHAT, GOSSIP_ITEM_UPGRADE_SEASONED - int32(level),
                                                GOSSIP_SENDER_MAIN, ACTION_AV_UPGRADE);
                }
            }
            else
            {
                uiTextId = aSmithTextId[team == ALLIANCE ? 0 : 1][level];
            }
        }

        pPlayer->SEND_GOSSIP_MENU(uiTextId, pCreature->GetObjectGuid());
        return true;
    }

    bool OnGossipSelect(Player* pPlayer, Creature* pCreature, uint32 /*uiSender*/, uint32 uiAction) override
    {
        Team team = pCreature->GetEntry() == NPC_MURGOT_DEEPFORGE ? ALLIANCE : HORDE;
        BattleGroundAV* pBg = GetAlteracValley(pCreature);
        if (!pBg || pPlayer->GetTeam() != team)
        {
            pPlayer->CLOSE_GOSSIP_MENU();
            return true;
        }

        BG_AV_TroopLevels level = pBg->GetTroopLevel(team);
        if (uiAction == ACTION_AV_STATUS && level != BG_AV_TROOPS_CHAMPION)
        {
            // The scraps gathered towards the next upgrade
            uint32 uiScraps = pBg->GetTurnInCount(team, BG_AV_TURNIN_SCRAPS);
            uint32 uiProgress = uiScraps - std::min(uiScraps, BattleGroundAV::GetTroopUpgradeScraps(level));
            uint32 uiTextId = aUpgradeAlmostTextId[level];
            if (pBg->CanUpgradeTroops(team))
            {
                uiTextId = TEXT_ID_UPGRADE_READY + level;
            }
            else if (uiProgress <= 200)
            {
                uiTextId = TEXT_ID_UPGRADE_BARELY;
            }
            else if (uiProgress < 400)
            {
                uiTextId = aUpgradeHalfwayTextId[level];
            }

            pPlayer->CLEAR_GOSSIP_MENU();
            pPlayer->SEND_GOSSIP_MENU(uiTextId, pCreature->GetObjectGuid());
            return true;
        }

        if (uiAction == ACTION_AV_UPGRADE && pBg->GetStatus() == STATUS_IN_PROGRESS && IsHonored(pPlayer, team))
        {
            pBg->UpgradeTroops(team);
        }

        pPlayer->CLOSE_GOSSIP_MENU();
        return true;
    }
};

/* ---------------------------------------------------------------------------
 * The world bosses
 * ------------------------------------------------------------------------- */

enum SummonerPhase
{
    SUMMONER_IDLE,
    SUMMONER_WALKING,                   ///< On the way to the summoning circle
    SUMMONER_RITUAL,                    ///< Waiting at the circle for the players
    SUMMONER_DONE
};

/// Where the summoners raise the altar and the circle.
static const float aAltarOfSummoning[4]     = { -360.139f, -133.403f, 26.4856f, 4.41568f };
static const float aCircleOfCalling[4]      = { -199.993f, -343.217f, 6.77662f, 3.68265f };
static const uint32 SUMMONER_RETURN_DELAY   = 60 * IN_MILLISECONDS;
static const uint32 SUMMONER_RESPAWN_DELAY  = 60;   // seconds

/**
 * @class npc_av_summoner_helper
 * @brief The Frostwolf Shamans with Thurloga and the Druids of the Grove
 * with Renferal: they ride with her to the circle and channel the ritual.
 */
struct npc_av_summoner_helperAI : public ScriptedAI
{
    explicit npc_av_summoner_helperAI(Creature* pCreature) : ScriptedAI(pCreature),
        m_bShaman(pCreature->GetEntry() == NPC_FROSTWOLF_SHAMAN),
        m_fFollowDist(0.0f),
        m_fFollowAngle(0.0f),
        m_uiSpellTimer(0),
        m_uiHealTimer(0),
        m_uiBuffTimer(0)
    {
        Reset();
    }

    bool m_bShaman;
    float m_fFollowDist;
    float m_fFollowAngle;
    uint32 m_uiSpellTimer;              ///< Frost Shock, or Entangling Roots
    uint32 m_uiHealTimer;               ///< Healing Wave, or Starfire
    uint32 m_uiBuffTimer;               ///< Lightning Shield
    ObjectGuid m_summonerGuid;

    /// The helper itself, for its summoner.
    Creature* GetCreature() const
    {
        return m_creature;
    }

    void Reset() override
    {
        m_uiSpellTimer = m_bShaman ? 5000 : 3000;
        m_uiHealTimer = m_bShaman ? 0 : 7000;
        m_uiBuffTimer = 0;
        if (!m_bShaman)
        {
            DoCastSpellIfCan(m_creature, SPELL_THORNS, CAST_TRIGGERED | CAST_AURA_NOT_PRESENT);
        }
    }

    Creature* GetSummoner() const
    {
        if (m_summonerGuid.IsEmpty())
        {
            return nullptr;
        }

        Creature* pSummoner = m_creature->GetMap()->GetCreature(m_summonerGuid);
        return pSummoner && pSummoner->IsAlive() ? pSummoner : nullptr;
    }

    void FollowSummoner(Creature* pSummoner)
    {
        m_summonerGuid = pSummoner->GetObjectGuid();
        m_fFollowDist = pSummoner->Where().DistanceTo(m_creature->Where(), false);
        m_fFollowAngle = pSummoner->Where().RelativeBearingTo(m_creature->Where());
        m_creature->SetActiveObjectState(true);
        m_creature->GetMotionMaster()->Clear(false);
        m_creature->GetMotionMaster()->MoveFollow(pSummoner, m_fFollowDist, m_fFollowAngle);
    }

    void Aggro(Unit* /*pWho*/) override
    {
        if (m_creature->IsMounted())
        {
            m_creature->Unmount();
        }
    }

    void EnterEvadeMode() override
    {
        Creature* pSummoner = GetSummoner();
        if (!pSummoner)
        {
            ScriptedAI::EnterEvadeMode();
            return;
        }

        StopCombat(m_creature);
        Reset();
        if (pSummoner->IsMounted())
        {
            m_creature->Mount(m_bShaman ? MOUNT_FROSTWOLF : MOUNT_RENFERAL);
        }

        m_creature->GetMotionMaster()->MoveFollow(pSummoner, m_fFollowDist, m_fFollowAngle);
    }

    void UpdateAI(const uint32 uiDiff) override
    {
        if (!m_creature->SelectHostileTarget() || !m_creature->getVictim())
        {
            return;
        }

        if (m_uiSpellTimer < uiDiff)
        {
            uint32 uiSpell = m_bShaman ? SPELL_FROST_SHOCK : SPELL_ENTANGLING_ROOTS;
            if (DoCastSpellIfCan(m_creature->getVictim(), uiSpell) == CAST_OK)
            {
                m_uiSpellTimer = m_bShaman ? urand(5000, 6000) : urand(9000, 13000);
            }
        }
        else
        {
            m_uiSpellTimer -= uiDiff;
        }

        if (m_uiHealTimer < uiDiff)
        {
            if (m_bShaman)
            {
                if (m_creature->GetHealthPercent() < 70.0f &&
                    DoCastSpellIfCan(m_creature, SPELL_HEALING_WAVE) == CAST_OK)
                {
                    m_uiHealTimer = 7000;
                }
            }
            else if (DoCastSpellIfCan(m_creature->getVictim(), SPELL_STARFIRE) == CAST_OK)
            {
                m_uiHealTimer = urand(7000, 9500);
            }
        }
        else
        {
            m_uiHealTimer -= uiDiff;
        }

        if (m_bShaman)
        {
            if (m_uiBuffTimer < uiDiff)
            {
                if (DoCastSpellIfCan(m_creature, SPELL_LIGHTNING_SHIELD, CAST_AURA_NOT_PRESENT) == CAST_OK)
                {
                    m_uiBuffTimer = urand(9000, 11000);
                }
            }
            else
            {
                m_uiBuffTimer -= uiDiff;
            }
        }

        DoMeleeAttackIfReady();
    }
};

struct npc_av_summoner_helper : public CreatureScript
{
    npc_av_summoner_helper() : CreatureScript("npc_av_summoner_helper") {}

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_av_summoner_helperAI(pCreature);
    }
};

/**
 * @brief Primalist Thurloga and Arch Druid Renferal. With 200 soldiers'
 * blood or storm crystals turned in, they lead their helpers to the Field of
 * Strife and raise the altar where the players summon Lokholar or Ivus.
 */
struct npc_av_summonerAI : public npc_escortAI
{
    explicit npc_av_summonerAI(Creature* pCreature) : npc_escortAI(pCreature),
        m_bHorde(pCreature->GetEntry() == NPC_THURLOGA),
        m_bRiding(false),
        m_uiPhase(SUMMONER_IDLE),
        m_uiReturnTimer(0),
        m_uiSpell1Timer(0),
        m_uiSpell2Timer(0),
        m_uiSpell3Timer(0),
        m_uiHealTimer(0),
        m_uiTotemTimer(0)
    {
        Reset();
    }

    bool m_bHorde;
    bool m_bRiding;
    uint8 m_uiPhase;
    uint32 m_uiReturnTimer;
    uint32 m_uiSpell1Timer;             ///< Chain Lightning, or Entangling Roots
    uint32 m_uiSpell2Timer;             ///< Flame Shock, or Starfire
    uint32 m_uiSpell3Timer;             ///< Lightning Bolt, or Rejuvenation
    uint32 m_uiHealTimer;
    uint32 m_uiTotemTimer;
    GuidList m_lHelperGuids;

    void Reset() override
    {
        m_uiSpell1Timer = m_bHorde ? 10000 : 3000;
        m_uiSpell2Timer = m_bHorde ? 5000 : 0;
        m_uiSpell3Timer = m_bHorde ? 7500 : 10000;
        m_uiHealTimer = 0;
        m_uiTotemTimer = 0;
        if (m_bRiding && !m_creature->IsMounted())
        {
            m_creature->Mount(m_bHorde ? MOUNT_THURLOGA : MOUNT_RENFERAL);
        }
    }

    void JustRespawned() override
    {
        m_bRiding = false;
        m_uiPhase = SUMMONER_IDLE;
        m_uiReturnTimer = 0;
        m_lHelperGuids.clear();
        npc_escortAI::JustRespawned();
    }

    std::list<npc_av_summoner_helperAI*> GetHelpers() const
    {
        std::list<npc_av_summoner_helperAI*> lHelpers;
        for (GuidList::const_iterator itr = m_lHelperGuids.begin(); itr != m_lHelperGuids.end(); ++itr)
        {
            Creature* pHelper = m_creature->GetMap()->GetCreature(*itr);
            if (pHelper && pHelper->IsAlive())
            {
                if (npc_av_summoner_helperAI* pAI = dynamic_cast<npc_av_summoner_helperAI*>(pHelper->AI()))
                {
                    lHelpers.push_back(pAI);
                }
            }
        }

        return lHelpers;
    }

    /**
     * @brief Sets off for the summoning circle with the helpers around her.
     */
    void SetOff()
    {
        Start(false);
        if (!HasEscortState(STATE_ESCORT_ESCORTING))
        {
            return;
        }

        m_uiPhase = SUMMONER_WALKING;
        m_creature->SetActiveObjectState(true);
        DoScriptText(m_bHorde ? YELL_THURLOGA_START : YELL_RENFERAL_START, m_creature);

        std::list<Creature*> lHelpers;
        GetCreatureListWithEntryInGrid(lHelpers, m_creature, m_bHorde ? NPC_FROSTWOLF_SHAMAN : NPC_DRUID_OF_THE_GROVE,
                                       20.0f);
        for (std::list<Creature*>::iterator itr = lHelpers.begin(); itr != lHelpers.end(); ++itr)
        {
            if ((*itr)->IsAlive())
            {
                if (npc_av_summoner_helperAI* pAI = dynamic_cast<npc_av_summoner_helperAI*>((*itr)->AI()))
                {
                    pAI->FollowSummoner(m_creature);
                    m_lHelperGuids.push_back((*itr)->GetObjectGuid());
                }
            }
        }
    }

    /**
     * @brief The boss has come: the ritual ends, and she soon goes home.
     */
    void BossSummoned()
    {
        if (m_uiPhase != SUMMONER_RITUAL)
        {
            return;
        }

        m_uiPhase = SUMMONER_DONE;
        m_creature->InterruptNonMeleeSpells(true);
        m_creature->RemoveAurasDueToSpell(SPELL_RITUAL_CHANNEL);
        std::list<npc_av_summoner_helperAI*> lHelpers = GetHelpers();
        for (std::list<npc_av_summoner_helperAI*>::iterator itr = lHelpers.begin(); itr != lHelpers.end(); ++itr)
        {
            (*itr)->GetCreature()->InterruptNonMeleeSpells(true);
            (*itr)->GetCreature()->RemoveAurasDueToSpell(SPELL_RITUAL_CHANNEL);
        }

        if (m_bHorde)
        {
            DoScriptText(YELL_THURLOGA_DONE, m_creature);
        }

        m_uiReturnTimer = SUMMONER_RETURN_DELAY;
    }

    void SetRiding(bool bRiding)
    {
        m_bRiding = bRiding;
        if (bRiding)
        {
            m_creature->Mount(m_bHorde ? MOUNT_THURLOGA : MOUNT_RENFERAL);
        }
        else
        {
            m_creature->Unmount();
        }

        std::list<npc_av_summoner_helperAI*> lHelpers = GetHelpers();
        for (std::list<npc_av_summoner_helperAI*>::iterator itr = lHelpers.begin(); itr != lHelpers.end(); ++itr)
        {
            if (bRiding)
            {
                (*itr)->GetCreature()->Mount(m_bHorde ? MOUNT_FROSTWOLF : MOUNT_RENFERAL);
            }
            else
            {
                (*itr)->GetCreature()->Unmount();
            }
        }

        SetRun(bRiding);
    }

    void WaypointReached(uint32 uiPointId) override
    {
        if (uiPointId == (m_bHorde ? 6u : 3u))
        {
            SetRiding(true);
        }
        else if (uiPointId == (m_bHorde ? 42u : 48u))
        {
            SetRiding(false);
        }
        else if (uiPointId == (m_bHorde ? 43u : 49u))
        {
            // At the circle: raise the altar and channel until the players come.
            SetEscortPaused(true);
            m_uiPhase = SUMMONER_RITUAL;
            DoScriptText(m_bHorde ? SAY_THURLOGA_RITUAL : SAY_RENFERAL_RITUAL, m_creature);
            m_creature->CastSpell(m_creature, SPELL_RITUAL_CHANNEL, false);
            std::list<npc_av_summoner_helperAI*> lHelpers = GetHelpers();
            for (std::list<npc_av_summoner_helperAI*>::iterator itr = lHelpers.begin(); itr != lHelpers.end(); ++itr)
            {
                (*itr)->GetCreature()->CastSpell(m_creature, SPELL_RITUAL_CHANNEL, false);
            }

            float const* pPos = m_bHorde ? aAltarOfSummoning : aCircleOfCalling;
            uint32 uiRitual = m_bHorde ? GO_ALTAR_OF_SUMMONING : GO_CIRCLE_OF_CALLING;
            if (GameObject* pRitual = m_creature->SummonGameObject(uiRitual, pPos[0], pPos[1], pPos[2], pPos[3], 0))
            {
                // Only the summoner's side can join the ritual.
                pRitual->SetUInt32Value(GAMEOBJECT_FACTION,
                                        m_bHorde ? FACTION_TEMPLATE_HORDE : FACTION_TEMPLATE_ALLIANCE);
            }
        }
    }

    void Aggro(Unit* /*pWho*/) override
    {
        if (m_creature->IsMounted())
        {
            m_creature->Unmount();
        }

        if (m_bHorde)
        {
            DoCastSpellIfCan(m_creature, SPELL_EARTHBIND_TOTEM);
            m_uiTotemTimer = 14000;
        }
    }

    void UpdateEscortAI(const uint32 uiDiff) override
    {
        if (m_uiReturnTimer)
        {
            if (m_uiReturnTimer <= uiDiff)
            {
                // Back to her post, with her helpers.
                m_uiReturnTimer = 0;
                std::list<npc_av_summoner_helperAI*> lHelpers = GetHelpers();
                for (npc_av_summoner_helperAI* pHelper : lHelpers)
                {
                    pHelper->GetCreature()->SetRespawnDelay(SUMMONER_RESPAWN_DELAY);
                    pHelper->GetCreature()->ForcedDespawn();
                }

                m_creature->SetRespawnDelay(SUMMONER_RESPAWN_DELAY);
                m_creature->ForcedDespawn();
                return;
            }

            m_uiReturnTimer -= uiDiff;
        }

        if (!m_creature->SelectHostileTarget() || !m_creature->getVictim())
        {
            return;
        }

        Unit* pVictim = m_creature->getVictim();
        if (m_bHorde)
        {
            UpdateThurloga(uiDiff, pVictim);
        }
        else
        {
            UpdateRenferal(uiDiff, pVictim);
        }

        DoMeleeAttackIfReady();
    }

    void UpdateThurloga(const uint32 uiDiff, Unit* pVictim)
    {
        if (m_uiSpell1Timer < uiDiff)
        {
            if (DoCastSpellIfCan(pVictim, SPELL_CHAIN_LIGHTNING) == CAST_OK)
            {
                m_uiSpell1Timer = urand(15000, 18000);
            }
        }
        else
        {
            m_uiSpell1Timer -= uiDiff;
        }

        if (m_uiSpell2Timer < uiDiff)
        {
            if (DoCastSpellIfCan(pVictim, SPELL_FLAME_SHOCK) == CAST_OK)
            {
                m_uiSpell2Timer = urand(8000, 9000);
            }
        }
        else
        {
            m_uiSpell2Timer -= uiDiff;
        }

        if (m_uiSpell3Timer < uiDiff)
        {
            if (DoCastSpellIfCan(pVictim, SPELL_LIGHTNING_BOLT) == CAST_OK)
            {
                m_uiSpell3Timer = urand(11000, 12000);
            }
        }
        else
        {
            m_uiSpell3Timer -= uiDiff;
        }

        if (m_uiHealTimer < uiDiff)
        {
            if (m_creature->GetHealthPercent() < 70.0f && DoCastSpellIfCan(m_creature, SPELL_HEALING_WAVE) == CAST_OK)
            {
                m_uiHealTimer = 7000;
            }
        }
        else
        {
            m_uiHealTimer -= uiDiff;
        }

        if (m_uiTotemTimer < uiDiff)
        {
            if (!GetClosestCreatureWithEntry(m_creature, NPC_EARTHBIND_TOTEM, 30.0f) &&
                DoCastSpellIfCan(m_creature, SPELL_EARTHBIND_TOTEM) == CAST_OK)
            {
                m_uiTotemTimer = 14000;
            }
        }
        else
        {
            m_uiTotemTimer -= uiDiff;
        }
    }

    void UpdateRenferal(const uint32 uiDiff, Unit* pVictim)
    {
        if (m_uiSpell1Timer < uiDiff)
        {
            if (DoCastSpellIfCan(pVictim, SPELL_ENTANGLING_ROOTS) == CAST_OK)
            {
                m_uiSpell1Timer = urand(9000, 13000);
            }
        }
        else
        {
            m_uiSpell1Timer -= uiDiff;
        }

        if (m_uiSpell2Timer < uiDiff)
        {
            if (DoCastSpellIfCan(pVictim, SPELL_STARFIRE) == CAST_OK)
            {
                m_uiSpell2Timer = 7000;
            }
        }
        else
        {
            m_uiSpell2Timer -= uiDiff;
        }

        if (m_uiSpell3Timer < uiDiff)
        {
            if (DoCastSpellIfCan(m_creature, SPELL_REJUVENATION) == CAST_OK)
            {
                m_uiSpell3Timer = 17000;
            }
        }
        else
        {
            m_uiSpell3Timer -= uiDiff;
        }
    }
};

/// The blood or crystals turned in that move the summoners' status text on.
static const uint32 SUMMONER_STATUS_STEPS[2] = { 100, 160 };

/// The summoners' status texts, by step: Thurloga, then Renferal.
static const uint32 aSummonerStatusTextId[2][3] =
{
    { 6098, 6099, 6100 },
    { 6175, 6176, 6177 }
};

/**
 * @class npc_av_summoner
 * @brief Primalist Thurloga and Arch Druid Renferal (see npc_av_summonerAI).
 */
struct npc_av_summoner : public CreatureScript
{
    npc_av_summoner() : CreatureScript("npc_av_summoner") {}

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_av_summonerAI(pCreature);
    }

    bool OnGossipHello(Player* pPlayer, Creature* pCreature) override
    {
        pPlayer->CLEAR_GOSSIP_MENU();
        if (pCreature->IsQuestGiver())
        {
            pPlayer->PrepareQuestMenu(pCreature->GetObjectGuid());
        }

        bool bHorde = pCreature->GetEntry() == NPC_THURLOGA;
        Team team = bHorde ? HORDE : ALLIANCE;
        BattleGroundAV* pBg = GetAlteracValley(pCreature);
        if (pBg && pPlayer->GetTeam() == team)
        {
            uint32 uiCount = pBg->GetTurnInCount(team, BG_AV_TURNIN_WORLD_BOSS);
            uint32 uiStep = uiCount < SUMMONER_STATUS_STEPS[0] ? 0 : (uiCount < SUMMONER_STATUS_STEPS[1] ? 1 : 2);
            int32 iStatus = (bHorde ? GOSSIP_ITEM_THURLOGA_STATUS : GOSSIP_ITEM_RENFERAL_STATUS) - int32(uiStep);
            pPlayer->ADD_GOSSIP_ITEM_ID(GOSSIP_ICON_CHAT, iStatus, GOSSIP_SENDER_MAIN, ACTION_AV_STATUS + uiStep);
        }

        pPlayer->SEND_GOSSIP_MENU(pPlayer->GetGossipTextId(pCreature), pCreature->GetObjectGuid());
        return true;
    }

    bool OnGossipSelect(Player* pPlayer, Creature* pCreature, uint32 /*uiSender*/, uint32 uiAction) override
    {
        if (uiAction < ACTION_AV_STATUS || uiAction > ACTION_AV_STATUS + 2)
        {
            pPlayer->CLOSE_GOSSIP_MENU();
            return true;
        }

        bool bHorde = pCreature->GetEntry() == NPC_THURLOGA;
        uint32 uiTextId = aSummonerStatusTextId[bHorde ? 0 : 1][uiAction - ACTION_AV_STATUS];
        pPlayer->CLEAR_GOSSIP_MENU();
        pPlayer->SEND_GOSSIP_MENU(uiTextId, pCreature->GetObjectGuid());
        return true;
    }

    bool OnQuestRewarded(Player* /*pPlayer*/, Creature* pCreature, Quest const* /*pQuest*/) override
    {
        // The battleground has counted the turn-in already.
        Team team = pCreature->GetEntry() == NPC_THURLOGA ? HORDE : ALLIANCE;
        BattleGroundAV* pBg = GetAlteracValley(pCreature);
        npc_av_summonerAI* pAI = dynamic_cast<npc_av_summonerAI*>(pCreature->AI());
        if (pAI && pAI->m_uiPhase == SUMMONER_IDLE && !pCreature->IsInCombat() &&
            IsAssaultOpen(pBg, team, BG_AV_ASSAULT_WORLD_BOSS) && pBg->LaunchAssault(team, BG_AV_ASSAULT_WORLD_BOSS))
        {
            pAI->SetOff();
        }

        return false;
    }
};

/**
 * @class event_av_world_boss_summoned
 * @brief The players completed the ritual at the altar or the circle:
 * Lokholar or Ivus comes.
 */
struct event_av_world_boss_summoned : public MapEventScript
{
    event_av_world_boss_summoned() : MapEventScript("event_av_world_boss_summoned") {}

    bool OnReceived(uint32 uiEventId, Object* pSource, Object* /*pTarget*/, bool /*bIsStart*/) override
    {
        if (!pSource || !pSource->isType(TYPEMASK_WORLDOBJECT) ||
            (uiEventId != EVENT_LOKHOLAR_SUMMONED && uiEventId != EVENT_IVUS_SUMMONED))
        {
            return false;
        }

        WorldObject* pCaster = static_cast<WorldObject*>(pSource);
        bool bLokholar = uiEventId == EVENT_LOKHOLAR_SUMMONED;
        float const* pPos = bLokholar ? aAltarOfSummoning : aCircleOfCalling;
        if (!pCaster->SummonCreature(bLokholar ? NPC_LOKHOLAR : NPC_IVUS, pPos[0], pPos[1], pPos[2], pPos[3],
                                     TEMPSPAWN_CORPSE_TIMED_DESPAWN, 5 * MINUTE * IN_MILLISECONDS, true))
        {
            return true;
        }

        // The ritual is over: nobody channels any more.
        Map::PlayerList const& lPlayers = pCaster->GetMap()->GetPlayers();
        for (Map::PlayerList::const_iterator itr = lPlayers.begin(); itr != lPlayers.end(); ++itr)
        {
            if (Player* pPlayer = itr->getSource())
            {
                pPlayer->RemoveAurasDueToSpell(SPELL_RITUAL_CHANNEL);
            }
        }

        if (Creature* pSummoner = GetClosestCreatureWithEntry(pCaster, bLokholar ? NPC_THURLOGA : NPC_RENFERAL, 100.0f))
        {
            if (npc_av_summonerAI* pAI = dynamic_cast<npc_av_summonerAI*>(pSummoner->AI()))
            {
                pAI->BossSummoned();
            }
        }

        return true;
    }
};

/// Where the world bosses roam before they march on the enemy base.
static const float aFieldOfStrife[3]        = { -260.0f, -290.0f, 6.7f };
static const float WORLD_BOSS_ROAM_RADIUS   = 55.0f;
static const uint32 WORLD_BOSS_ROAM_TIME    = 10 * MINUTE * IN_MILLISECONDS;

/**
 * @class npc_av_world_boss
 * @brief Lokholar the Ice Lord (Horde) and Ivus the Forest Lord (Alliance).
 * Summoned, they roam the Field of Strife for ten minutes, then march on the
 * enemy base. Patch 1.11.0: they target only enemy players, not NPCs. So
 * that NPCs cannot wear down a boss who does not fight back, only players
 * (and what they control) can hurt them.
 */
struct npc_av_world_boss : public CreatureScript
{
    npc_av_world_boss() : CreatureScript("npc_av_world_boss") {}

    struct npc_av_world_bossAI : public npc_escortAI
    {
        explicit npc_av_world_bossAI(Creature* pCreature) : npc_escortAI(pCreature),
            m_bLokholar(pCreature->GetEntry() == NPC_LOKHOLAR),
            m_bArrived(false),
            m_uiRoamTimer(WORLD_BOSS_ROAM_TIME),
            m_uiYellTimer(0),
            m_uiSpell1Timer(0),
            m_uiSpell2Timer(0),
            m_uiSpell3Timer(0),
            m_uiSpell4Timer(0),
            m_uiSpell5Timer(0),
            m_uiSpell6Timer(0)
        {
            Reset();
        }

        bool m_bLokholar;
        bool m_bArrived;                ///< Its summoning yell is done
        uint32 m_uiRoamTimer;
        uint32 m_uiYellTimer;
        uint32 m_uiSpell1Timer;         ///< Blizzard, or Entangling Roots
        uint32 m_uiSpell2Timer;         ///< Frostbolt, or Faerie Fire
        uint32 m_uiSpell3Timer;         ///< Frost Nova, or Moonfire
        uint32 m_uiSpell4Timer;         ///< Frost Shock, or Starfire
        uint32 m_uiSpell5Timer;         ///< Ice Blast, or Wrath
        uint32 m_uiSpell6Timer;         ///< Ice Tomb

        void Reset() override
        {
            if (m_bLokholar)
            {
                m_uiSpell1Timer = 10000;
                m_uiSpell2Timer = 1000;
                m_uiSpell3Timer = 8500;
                m_uiSpell4Timer = 4000;
                m_uiSpell5Timer = 9000;
                m_uiSpell6Timer = 5500;
            }
            else
            {
                m_uiSpell1Timer = 8500;
                m_uiSpell2Timer = 5500;
                m_uiSpell3Timer = 7000;
                m_uiSpell4Timer = 10000;
                m_uiSpell5Timer = 1000;
                m_uiSpell6Timer = 0;
            }
        }

        /// Players, and what they control.
        static bool IsPlayerSide(Unit* pUnit)
        {
            return pUnit && pUnit->GetCharmerOrOwnerPlayerOrPlayerItself();
        }

        void MoveInLineOfSight(Unit* pWho) override
        {
            if (IsPlayerSide(pWho))
            {
                npc_escortAI::MoveInLineOfSight(pWho);
            }
        }

        void AttackStart(Unit* pWho) override
        {
            if (IsPlayerSide(pWho))
            {
                npc_escortAI::AttackStart(pWho);
            }
        }

        void DamageTaken(Unit* pDealer, uint32& uiDamage) override
        {
            if (!IsPlayerSide(pDealer))
            {
                uiDamage = 0;
            }
        }

        void KilledUnit(Unit* pVictim) override
        {
            if (m_bLokholar && pVictim->GetTypeId() == TYPEID_PLAYER)
            {
                DoScriptText(YELL_LOKHOLAR_KILL, m_creature);
                DoCastSpellIfCan(m_creature, SPELL_SWELL_OF_SOULS, CAST_TRIGGERED);
            }
        }

        void Roam()
        {
            m_creature->SetWalk(false);
            m_creature->GetMotionMaster()->MoveRandomAroundPoint(aFieldOfStrife[0], aFieldOfStrife[1],
                                                                 aFieldOfStrife[2], WORLD_BOSS_ROAM_RADIUS);
        }

        void EnterEvadeMode() override
        {
            if (HasEscortState(STATE_ESCORT_ESCORTING))
            {
                npc_escortAI::EnterEvadeMode();
                return;
            }

            StopCombat(m_creature);
            Reset();
            if (m_creature->IsAlive())
            {
                Roam();
            }
        }

        void WaypointReached(uint32 uiPointId) override
        {
            if (m_bLokholar)
            {
                if (uiPointId == 30)
                {
                    DoScriptText(YELL_LOKHOLAR_BASE, m_creature);
                }
                else if (uiPointId == 31)
                {
                    SetEscortPaused(true);
                }
            }
            else if (uiPointId == 1)
            {
                DoScriptText(YELL_IVUS_FIELD, m_creature);
            }
            else if (uiPointId == 21)
            {
                DoScriptText(YELL_IVUS_BASE, m_creature);
                SetEscortPaused(true);
            }
        }

        /**
         * @brief Forgets the NPCs that hit it: it fights players only.
         */
        void DropNonPlayerThreat()
        {
            std::list<Unit*> lDrop;
            ThreatList const& tList = m_creature->GetThreatManager().getThreatList();
            for (ThreatList::const_iterator itr = tList.begin(); itr != tList.end(); ++itr)
            {
                Unit* pUnit = m_creature->GetMap()->GetUnit((*itr)->getUnitGuid());
                if (pUnit && !IsPlayerSide(pUnit))
                {
                    lDrop.push_back(pUnit);
                }
            }

            for (std::list<Unit*>::iterator itr = lDrop.begin(); itr != lDrop.end(); ++itr)
            {
                m_creature->GetThreatManager().modifyThreatPercent(*itr, -101);
            }
        }

        void UpdateEscortAI(const uint32 uiDiff) override
        {
            if (!m_bArrived)
            {
                m_bArrived = true;
                DoScriptText(m_bLokholar ? YELL_LOKHOLAR_SUMMONED : YELL_IVUS_SUMMONED, m_creature);
                m_uiYellTimer = m_bLokholar ? 3000 : 0;
                Roam();
            }

            if (m_uiYellTimer)
            {
                if (m_uiYellTimer <= uiDiff)
                {
                    m_uiYellTimer = 0;
                    DoScriptText(YELL_LOKHOLAR_SUMMONED_2, m_creature);
                }
                else
                {
                    m_uiYellTimer -= uiDiff;
                }
            }

            if (m_uiRoamTimer && !m_creature->IsInCombat())
            {
                if (m_uiRoamTimer <= uiDiff)
                {
                    m_uiRoamTimer = 0;
                    m_creature->GetMotionMaster()->Clear(false);
                    Start(false);
                }
                else
                {
                    m_uiRoamTimer -= uiDiff;
                }
            }

            DropNonPlayerThreat();
            if (!m_creature->SelectHostileTarget() || !m_creature->getVictim())
            {
                return;
            }

            if (m_bLokholar)
            {
                UpdateLokholar(uiDiff, m_creature->getVictim());
            }
            else
            {
                UpdateIvus(uiDiff, m_creature->getVictim());
            }

            DoMeleeAttackIfReady();
        }

        /**
         * @brief Casts the spell when its timer runs out.
         *
         * @return true if the timer was reset.
         */
        bool CastOnTimer(uint32& uiTimer, const uint32 uiDiff, Unit* pTarget, uint32 uiSpell, uint32 uiMin,
                         uint32 uiMax)
        {
            if (uiTimer > uiDiff)
            {
                uiTimer -= uiDiff;
                return false;
            }

            if (DoCastSpellIfCan(pTarget, uiSpell) != CAST_OK)
            {
                return false;
            }

            uiTimer = urand(uiMin, uiMax);
            return true;
        }

        void UpdateLokholar(const uint32 uiDiff, Unit* pVictim)
        {
            CastOnTimer(m_uiSpell1Timer, uiDiff, pVictim, SPELL_BLIZZARD, 10000, 12000);
            CastOnTimer(m_uiSpell2Timer, uiDiff, pVictim, SPELL_LOKHOLAR_FROSTBOLT, 4500, 6500);
            CastOnTimer(m_uiSpell3Timer, uiDiff, pVictim, SPELL_FROST_NOVA, 8000, 12000);
            CastOnTimer(m_uiSpell4Timer, uiDiff, pVictim, SPELL_LOKHOLAR_FROST_SHOCK, 3000, 5000);
            CastOnTimer(m_uiSpell5Timer, uiDiff, pVictim, SPELL_ICE_BLAST, 10000, 12000);
            CastOnTimer(m_uiSpell6Timer, uiDiff, pVictim, SPELL_ICE_TOMB, 8000, 12000);
        }

        void UpdateIvus(const uint32 uiDiff, Unit* pVictim)
        {
            CastOnTimer(m_uiSpell1Timer, uiDiff, m_creature, SPELL_IVUS_ROOTS, 6000, 8000);
            CastOnTimer(m_uiSpell2Timer, uiDiff, pVictim, SPELL_FAERIE_FIRE, 3000, 7000);
            CastOnTimer(m_uiSpell3Timer, uiDiff, pVictim, SPELL_MOONFIRE, 8000, 12000);
            CastOnTimer(m_uiSpell4Timer, uiDiff, pVictim, SPELL_IVUS_STARFIRE, 3000, 7000);
            CastOnTimer(m_uiSpell5Timer, uiDiff, pVictim, SPELL_WRATH, 1000, 3000);
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_av_world_bossAI(pCreature);
    }
};

/**
 * @brief Registers the Alterac Valley scripts (Classic only).
 */
void AddSC_alterac_valley()
{
    Script* s;
    s = new boss_vanndar_stormpike();
    s->RegisterSelf();
    s = new boss_drekthar();
    s->RegisterSelf();
    s = new boss_balinda_stonehearth();
    s->RegisterSelf();
    s = new boss_galvangar();
    s->RegisterSelf();

    s = new npc_av_trooper();
    s->RegisterSelf();
    s = new npc_av_wing_commander();
    s->RegisterSelf();
    s = new event_av_beacon_planted();
    s->RegisterSelf();
    s = new go_av_beacon();
    s->RegisterSelf();
    s = new npc_av_war_rider();
    s->RegisterSelf();
    s = new npc_av_rider_commander();
    s->RegisterSelf();
    s = new npc_av_troops_chief();
    s->RegisterSelf();
    s = new npc_av_orders_giver();
    s->RegisterSelf();
    s = new npc_av_quartermaster();
    s->RegisterSelf();
    s = new npc_av_smith();
    s->RegisterSelf();
    s = new npc_av_summoner_helper();
    s->RegisterSelf();
    s = new npc_av_summoner();
    s->RegisterSelf();
    s = new event_av_world_boss_summoned();
    s->RegisterSelf();
    s = new npc_av_world_boss();
    s->RegisterSelf();
}

#endif
