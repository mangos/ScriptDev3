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

/* ScriptData
SDName: boss_alizabal
SD%Complete: 95
SDComment: Seething Hate and Blade Dance pick their targets in the script, the core has no target filters for them.
SDCategory: Baradin Hold
EndScriptData */

#include "precompiled.h"
#include "baradin_hold.h"
#include "movement/MoveSpline.h"

enum
{
    SAY_AGGRO                   = -1757001,
    SAY_SEETHING_HATE_1         = -1757002,
    SAY_SEETHING_HATE_2         = -1757003,
    SAY_SEETHING_HATE_3         = -1757004,
    EMOTE_SKEWER                = -1757005,
    SAY_SKEWER_1                = -1757006,
    SAY_SKEWER_2                = -1757007,
    SAY_BLADE_DANCE_1           = -1757008,
    SAY_BLADE_DANCE_2           = -1757009,
    SAY_SLAY_1                  = -1757010,
    SAY_SLAY_2                  = -1757011,
    SAY_SLAY_3                  = -1757012,
    SAY_SLAY_4                  = -1757013,
    SAY_DEATH                   = -1757014,
    SAY_WIPE                    = -1757015,

    SPELL_SKEWER                = 104936,                   // the tank: stun, bleed, +damage taken
    SPELL_SEETHING_HATE         = 105067,                   // periodic 105069 (25: 108094), damage split in the core
    SPELL_BLADE_DANCE           = 105828,                   // spin and pacify; its force-cast of 105738 is not handled by the core
    SPELL_BLADE_DANCE_DEFLECT   = 105738,                   // all incoming attacks deflected
    SPELL_BLADE_DANCE_CHARGE    = 105726,
    SPELL_BLADE_DANCE_ROOT      = 105784,                   // 4 sec root, ticks 104995 (stacking 104994 damage)
    SPELL_BERSERK               = 47008,

    MAX_BLADE_DANCE_CHARGES     = 3,
};

enum BladeDanceStep
{
    BLADE_DANCE_NONE,
    BLADE_DANCE_CHARGING,                                   // charge spline running, root when it lands
    BLADE_DANCE_ROOTED,                                     // spinning in place until the next charge
};

// Skewer and Seething Hate alternate: whichever opens a cycle repeats 20.5 sec later,
// the other follows each of them by 8 sec. Times are the gap before each special (DBM).
static const uint32 aSpecialDelays[] = { 8000, 12500, 8000 };

/*######
## boss_alizabal
######*/

struct boss_alizabal : public CreatureScript
{
    boss_alizabal() : CreatureScript("boss_alizabal") {}

    struct boss_alizabalAI : public ScriptedAI
    {
        boss_alizabalAI(Creature* pCreature) : ScriptedAI(pCreature),
            m_uiBerserkTimer(0),
            m_uiBladeDanceTimer(0),
            m_uiBladeDanceStepTimer(0),
            m_uiSpecialTimer(0),
            m_uiSpecialCount(0),
            m_uiChargeCount(0),
            m_bladeDanceStep(BLADE_DANCE_NONE),
            m_bSkewerFirst(false)
        {}

        uint32 m_uiBerserkTimer;
        uint32 m_uiBladeDanceTimer;
        uint32 m_uiBladeDanceStepTimer;
        uint32 m_uiSpecialTimer;
        uint8 m_uiSpecialCount;                             // specials cast this cycle
        uint8 m_uiChargeCount;
        BladeDanceStep m_bladeDanceStep;
        bool m_bSkewerFirst;                                // which special opens the cycle

        void Reset() override
        {
            m_uiBerserkTimer = 5 * MINUTE * IN_MILLISECONDS;
            m_uiBladeDanceTimer = 35 * IN_MILLISECONDS;
            m_uiBladeDanceStepTimer = 0;
            m_uiChargeCount = 0;
            m_bladeDanceStep = BLADE_DANCE_NONE;

            StartSpecialCycle(5500);
            SetCombatMovement(true);
        }

        void Aggro(Unit* /*pWho*/) override
        {
            DoScriptText(SAY_AGGRO, m_creature);
            m_creature->SetInCombatWithZone();
        }

        void KilledUnit(Unit* pVictim) override
        {
            if (pVictim->GetTypeId() != TYPEID_PLAYER)
            {
                return;
            }

            switch (urand(0, 3))
            {
                case 0: DoScriptText(SAY_SLAY_1, m_creature); break;
                case 1: DoScriptText(SAY_SLAY_2, m_creature); break;
                case 2: DoScriptText(SAY_SLAY_3, m_creature); break;
                case 3: DoScriptText(SAY_SLAY_4, m_creature); break;
            }
        }

        void JustDied(Unit* /*pKiller*/) override
        {
            DoScriptText(SAY_DEATH, m_creature);
            RemovePlayerAuras();
        }

        void EnterEvadeMode() override
        {
            if (m_creature->IsAlive() && m_creature->IsInCombat())
            {
                DoScriptText(SAY_WIPE, m_creature);
            }

            RemovePlayerAuras();
            ScriptedAI::EnterEvadeMode();
        }

        void RemovePlayerAuras()
        {
            RemoveAuraFromInstancePlayers(m_creature->GetMap(), SPELL_SKEWER);
            RemoveAuraFromInstancePlayers(m_creature->GetMap(), SPELL_SEETHING_HATE);
        }

        void StartSpecialCycle(uint32 uiDelay)
        {
            m_uiSpecialTimer = uiDelay;
            m_uiSpecialCount = 0;
            m_bSkewerFirst = urand(0, 1) != 0;
        }

        bool DoSkewer()
        {
            Unit* pVictim = m_creature->getVictim();
            if (DoCastSpellIfCan(pVictim, SPELL_SKEWER) != CAST_OK)
            {
                return false;
            }

            DoScriptText(EMOTE_SKEWER, m_creature, pVictim);
            DoScriptText(urand(0, 1) ? SAY_SKEWER_1 : SAY_SKEWER_2, m_creature);
            return true;
        }

        bool DoSeethingHate()
        {
            // Never the tank, unless the tank is the only one left
            Unit* pTarget = m_creature->SelectAttackingTarget(ATTACKING_TARGET_RANDOM, 1, SPELL_SEETHING_HATE, SELECT_FLAG_PLAYER);
            if (!pTarget)
            {
                pTarget = m_creature->getVictim();
            }

            if (DoCastSpellIfCan(pTarget, SPELL_SEETHING_HATE) != CAST_OK)
            {
                return false;
            }

            switch (urand(0, 2))
            {
                case 0: DoScriptText(SAY_SEETHING_HATE_1, m_creature); break;
                case 1: DoScriptText(SAY_SEETHING_HATE_2, m_creature); break;
                case 2: DoScriptText(SAY_SEETHING_HATE_3, m_creature); break;
            }
            return true;
        }

        void DoBladeDanceCharge()
        {
            // Each charge goes for someone other than the tank when there is anyone
            Unit* pTarget = m_creature->SelectAttackingTarget(ATTACKING_TARGET_RANDOM, 1, SPELL_BLADE_DANCE_CHARGE, SELECT_FLAG_PLAYER);
            if (!pTarget)
            {
                pTarget = m_creature->getVictim();
            }

            m_creature->RemoveAurasDueToSpell(SPELL_BLADE_DANCE_ROOT);
            DoCastSpellIfCan(pTarget, SPELL_BLADE_DANCE_CHARGE, CAST_TRIGGERED);

            ++m_uiChargeCount;
            m_bladeDanceStep = BLADE_DANCE_CHARGING;
            m_uiBladeDanceStepTimer = 3 * IN_MILLISECONDS;  // land even if the spline never reports in
        }

        void UpdateBladeDance(const uint32 uiDiff)
        {
            switch (m_bladeDanceStep)
            {
                case BLADE_DANCE_CHARGING:
                    // The charge effect is a plain spline here: it neither roots her on arrival
                    // nor tells the AI, so wait for the spline to finish.
                    if (m_creature->movespline->Finalized() || m_uiBladeDanceStepTimer <= uiDiff)
                    {
                        if (!m_creature->movespline->Finalized())
                        {
                            m_creature->StopMoving();
                        }

                        DoCastSpellIfCan(m_creature, SPELL_BLADE_DANCE_ROOT, CAST_TRIGGERED);
                        m_bladeDanceStep = BLADE_DANCE_ROOTED;
                        m_uiBladeDanceStepTimer = 4 * IN_MILLISECONDS;
                    }
                    else
                    {
                        m_uiBladeDanceStepTimer -= uiDiff;
                    }
                    break;
                case BLADE_DANCE_ROOTED:
                    if (m_uiBladeDanceStepTimer > uiDiff)
                    {
                        m_uiBladeDanceStepTimer -= uiDiff;
                        break;
                    }

                    if (m_uiChargeCount < MAX_BLADE_DANCE_CHARGES)
                    {
                        DoBladeDanceCharge();
                        break;
                    }

                    // Done: back to the tank, and a new round of specials 8 sec later
                    m_creature->RemoveAurasDueToSpell(SPELL_BLADE_DANCE_ROOT);
                    m_bladeDanceStep = BLADE_DANCE_NONE;
                    SetCombatMovement(true, true);
                    StartSpecialCycle(8 * IN_MILLISECONDS);
                    break;
                default:
                    break;
            }
        }

        void UpdateAI(const uint32 uiDiff) override
        {
            if (!m_creature->SelectHostileTarget() || !m_creature->getVictim())
            {
                return;
            }

            if (m_uiBerserkTimer)
            {
                if (m_uiBerserkTimer <= uiDiff)
                {
                    if (DoCastSpellIfCan(m_creature, SPELL_BERSERK, CAST_TRIGGERED) == CAST_OK)
                    {
                        m_uiBerserkTimer = 0;
                    }
                }
                else
                {
                    m_uiBerserkTimer -= uiDiff;
                }
            }

            // Blade Dance comes every minute, counted from the start of the last one
            if (m_uiBladeDanceTimer > uiDiff)
            {
                m_uiBladeDanceTimer -= uiDiff;
            }
            else
            {
                m_uiBladeDanceTimer = 0;
            }

            if (m_bladeDanceStep != BLADE_DANCE_NONE)
            {
                UpdateBladeDance(uiDiff);
                return;
            }

            if (!m_uiBladeDanceTimer)
            {
                if (DoCastSpellIfCan(m_creature, SPELL_BLADE_DANCE, CAST_INTERRUPT_PREVIOUS) == CAST_OK)
                {
                    DoCastSpellIfCan(m_creature, SPELL_BLADE_DANCE_DEFLECT, CAST_TRIGGERED);
                    DoScriptText(urand(0, 1) ? SAY_BLADE_DANCE_1 : SAY_BLADE_DANCE_2, m_creature);

                    SetCombatMovement(false, true);
                    m_uiChargeCount = 0;
                    m_uiSpecialTimer = 0;
                    m_uiBladeDanceTimer = 60 * IN_MILLISECONDS;
                    DoBladeDanceCharge();
                    return;
                }
            }

            if (m_uiSpecialTimer)
            {
                if (m_uiSpecialTimer <= uiDiff)
                {
                    bool bSkewer = (m_uiSpecialCount % 2 == 0) == m_bSkewerFirst;
                    if (bSkewer ? DoSkewer() : DoSeethingHate())
                    {
                        m_uiSpecialTimer = m_uiSpecialCount < countof(aSpecialDelays) ? aSpecialDelays[m_uiSpecialCount] : 0;
                        ++m_uiSpecialCount;
                    }
                }
                else
                {
                    m_uiSpecialTimer -= uiDiff;
                }
            }

            DoMeleeAttackIfReady();
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new boss_alizabalAI(pCreature);
    }
};

/**
 * Registers the Alizabal encounter script.
 */
void AddSC_boss_alizabal()
{
    Script* s;

    s = new boss_alizabal();
    s->RegisterSelf();
}
