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
 * SD%Complete: 80
 * SDComment:   The generals and captains of Alterac Valley, Classic only.
 *              Spells, timers and texts follow VMaNGOS (battleground_alterac.cpp).
 *              The marshals, warmasters and Drek'Thar's wolves join their general
 *              through creature_linking_template.
 * SDCategory:  Battlegrounds
 * EndScriptData
 */

/**
 * ContentData
 * boss_vanndar_stormpike
 * boss_drekthar
 * boss_balinda_stonehearth
 * boss_galvangar
 * EndContentData
 */

#include "precompiled.h"

#if defined (CLASSIC)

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
}

#endif
