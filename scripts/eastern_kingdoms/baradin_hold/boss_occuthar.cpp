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
SDName: boss_occuthar
SD%Complete: 90
SDComment: Focused Fire and Eyes of Occu'thar are started by the script, the core does not handle their force-cast spells.
SDCategory: Baradin Hold
EndScriptData */

#include "precompiled.h"
#include "baradin_hold.h"
#include "Vehicle.h"

enum
{
    // Occu'thar
    SPELL_SEARING_SHADOWS       = 96913,
    SPELL_SEARING_SHADOWS_25    = 101007,
    SPELL_EYES_OF_OCCUTHAR      = 96920,
    SPELL_EYES_OF_OCCUTHAR_25   = 101006,
    SPELL_BERSERK               = 47008,

    // Eyestalk
    SPELL_FOCUSED_FIRE_VISUAL   = 96886,
    SPELL_EYES_VEHICLE          = 96932,                    // makes the player a one-seat vehicle for an Eye

    // Focused Fire dummy
    SPELL_FOCUSED_FIRE          = 96884,                    // the marked spot, 2.5 sec
    SPELL_FOCUSED_FIRE_WARNING  = 97212,                    // twice, 1 sec apart, before the fire starts
    SPELL_FOCUSED_FIRE_BURN     = 96882,                    // then the ground burns (96883 every sec)

    // Eye of Occu'thar
    SPELL_GAZE_OF_OCCUTHAR      = 96942,                    // boards the Eye onto the player
    SPELL_GAZE_OF_OCCUTHAR_25   = 101009,
    SPELL_OCCUTHARS_DESTRUCTION = 96968,                    // the Eye was not killed in time
    SPELL_EYE_VISUAL            = 96995,

    MAX_EYESTALKS               = 7,
    FOCUSED_FIRE_DURATION       = 20 * IN_MILLISECONDS,     // as the 96873 summon
    EYE_BOARD_TIMEOUT           = 3 * IN_MILLISECONDS,
    FOCUSED_FIRE_BURN_DELAY     = 2500,                     // as the 96884 tick
    EYE_EXPLODE_TIME            = 9500,                     // just before the 10 sec Gaze and vehicle auras run out
    EYE_VEHICLE_MARGIN          = 1000,                     // the Eye is gone this long before the player stops being its vehicle
};

/*######
## boss_occuthar
######*/

struct boss_occuthar : public CreatureScript
{
    boss_occuthar() : CreatureScript("boss_occuthar") {}

    struct boss_occutharAI : public ScriptedAI
    {
        boss_occutharAI(Creature* pCreature) : ScriptedAI(pCreature),
            m_uiSearingShadowsTimer(0),
            m_uiFocusedFireTimer(0),
            m_uiEyesTimer(0),
            m_uiBerserkTimer(0)
        {}

        uint32 m_uiSearingShadowsTimer;
        uint32 m_uiFocusedFireTimer;
        uint32 m_uiEyesTimer;
        uint32 m_uiBerserkTimer;
        GuidList m_lSummons;

        void Reset() override
        {
            m_uiSearingShadowsTimer = 6 * IN_MILLISECONDS;
            m_uiFocusedFireTimer = 16 * IN_MILLISECONDS;
            m_uiEyesTimer = 23 * IN_MILLISECONDS;
            m_uiBerserkTimer = 5 * MINUTE * IN_MILLISECONDS;
        }

        void Aggro(Unit* /*pWho*/) override
        {
            m_creature->SetInCombatWithZone();
        }

        void JustSummoned(Creature* pSummoned) override
        {
            // The Eyestalks are his vehicle accessories and stay on his back
            if (pSummoned->GetEntry() != NPC_EYESTALK)
            {
                m_lSummons.push_back(pSummoned->GetObjectGuid());
            }
        }

        void JustDied(Unit* /*pKiller*/) override
        {
            CleanUp();

            for (uint8 i = 0; i < MAX_EYESTALKS; ++i)
            {
                if (Creature* pEyestalk = GetEyestalk(i))
                {
                    pEyestalk->ForcedDespawn();
                }
            }
        }

        void EnterEvadeMode() override
        {
            CleanUp();
            ScriptedAI::EnterEvadeMode();
        }

        void CleanUp()
        {
            for (GuidList::const_iterator itr = m_lSummons.begin(); itr != m_lSummons.end(); ++itr)
            {
                if (Creature* pSummon = m_creature->GetMap()->GetCreature(*itr))
                {
                    pSummon->ForcedDespawn();
                }
            }

            m_lSummons.clear();

            Map* pMap = m_creature->GetMap();
            RemoveAuraFromInstancePlayers(pMap, SPELL_SEARING_SHADOWS);
            RemoveAuraFromInstancePlayers(pMap, SPELL_SEARING_SHADOWS_25);
            RemoveAuraFromInstancePlayers(pMap, SPELL_GAZE_OF_OCCUTHAR);
            RemoveAuraFromInstancePlayers(pMap, SPELL_GAZE_OF_OCCUTHAR_25);
            RemoveAuraFromInstancePlayers(pMap, SPELL_EYES_VEHICLE);
        }

        Creature* GetEyestalk(uint8 uiSeat)
        {
            VehicleInfo* pVehicle = m_creature->GetVehicleInfo();
            if (!pVehicle)
            {
                return nullptr;
            }

            Unit* pPassenger = pVehicle->GetPassenger(uiSeat);
            return pPassenger && pPassenger->GetTypeId() == TYPEID_UNIT ? (Creature*)pPassenger : nullptr;
        }

        // A random player other than the tank gets the fire; the Eyestalks all stare at the spot
        void DoFocusedFire()
        {
            Unit* pTarget = m_creature->SelectAttackingTarget(ATTACKING_TARGET_RANDOM, 1, uint32(0), SELECT_FLAG_PLAYER);
            if (!pTarget)
            {
                pTarget = m_creature->getVictim();
            }

            Creature* pDummy = m_creature->SummonCreature(NPC_FOCUS_FIRE_DUMMY, pTarget->GetPositionX(), pTarget->GetPositionY(), pTarget->GetPositionZ(), 0.0f,
                                                          TEMPSPAWN_TIMED_OR_DEAD_DESPAWN, FOCUSED_FIRE_DURATION);
            if (!pDummy)
            {
                return;
            }

            for (uint8 i = 0; i < MAX_EYESTALKS; ++i)
            {
                if (Creature* pEyestalk = GetEyestalk(i))
                {
                    pEyestalk->CastSpell(pDummy, SPELL_FOCUSED_FIRE_VISUAL, true);
                }
            }
        }

        // Eyes of Occu'thar hits every player: each gets an Eye from a random Eyestalk
        void SpellHitTarget(Unit* pTarget, const SpellEntry* pSpell) override
        {
            if ((pSpell->ID != SPELL_EYES_OF_OCCUTHAR && pSpell->ID != SPELL_EYES_OF_OCCUTHAR_25) || pTarget->GetTypeId() != TYPEID_PLAYER)
            {
                return;
            }

            if (Creature* pEyestalk = GetEyestalk(urand(0, MAX_EYESTALKS - 1)))
            {
                pEyestalk->CastSpell(pTarget, SPELL_EYES_VEHICLE, true);
            }
            else
            {
                m_creature->CastSpell(pTarget, SPELL_EYES_VEHICLE, true);
            }

            if (Creature* pEye = m_creature->SummonCreature(NPC_EYE_OF_OCCUTHAR, pTarget->GetPositionX(), pTarget->GetPositionY(), pTarget->GetPositionZ(),
                                                            pTarget->GetOrientation(), TEMPSPAWN_TIMED_OR_CORPSE_DESPAWN, 15 * IN_MILLISECONDS))
            {
                if (pEye->AI())
                {
                    pEye->AI()->ReceiveAIEvent(AI_EVENT_CUSTOM_A, m_creature, pTarget, 0);
                }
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

            if (m_uiEyesTimer <= uiDiff)
            {
                if (DoCastSpellIfCan(m_creature, SPELL_EYES_OF_OCCUTHAR) == CAST_OK)
                {
                    m_uiEyesTimer = 57500;
                    m_uiFocusedFireTimer = 16 * IN_MILLISECONDS;
                }
            }
            else
            {
                m_uiEyesTimer -= uiDiff;
            }

            if (m_uiSearingShadowsTimer <= uiDiff)
            {
                if (DoCastSpellIfCan(m_creature->getVictim(), SPELL_SEARING_SHADOWS) == CAST_OK)
                {
                    m_uiSearingShadowsTimer = 24 * IN_MILLISECONDS;
                }
            }
            else
            {
                m_uiSearingShadowsTimer -= uiDiff;
            }

            if (m_uiFocusedFireTimer <= uiDiff)
            {
                if (!m_creature->IsNonMeleeSpellCasted(false))
                {
                    DoFocusedFire();
                    m_uiFocusedFireTimer = 16 * IN_MILLISECONDS;
                }
            }
            else
            {
                m_uiFocusedFireTimer -= uiDiff;
            }

            DoMeleeAttackIfReady();
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new boss_occutharAI(pCreature);
    }
};

/*######
## npc_occuthar_focus_fire
######*/

// Where Focused Fire lands: the spot is marked, two warning bursts follow, then the ground burns.
// The spot burns itself: the mark is a channel, and its only tick (at its end) is lost when the
// channel ends first.
struct npc_occuthar_focus_fire : public CreatureScript
{
    npc_occuthar_focus_fire() : CreatureScript("npc_occuthar_focus_fire") {}

    struct npc_occuthar_focus_fireAI : public Scripted_NoMovementAI
    {
        npc_occuthar_focus_fireAI(Creature* pCreature) : Scripted_NoMovementAI(pCreature),
            m_uiWarningTimer(0),
            m_uiBurnTimer(0),
            m_uiWarningCount(0)
        {}

        uint32 m_uiWarningTimer;
        uint32 m_uiBurnTimer;
        uint8 m_uiWarningCount;

        void Reset() override
        {
            m_uiWarningTimer = 0;
            m_uiBurnTimer = FOCUSED_FIRE_BURN_DELAY;
            m_uiWarningCount = 0;
        }

        void MoveInLineOfSight(Unit* /*pWho*/) override {}
        void AttackStart(Unit* /*pWho*/) override {}

        void UpdateAI(const uint32 uiDiff) override
        {
            if (!m_uiBurnTimer || !m_creature->IsTemporarySummon())
            {
                return;
            }

            if (m_uiWarningCount == 0)
            {
                DoCastSpellIfCan(m_creature, SPELL_FOCUSED_FIRE, CAST_TRIGGERED | CAST_AURA_NOT_PRESENT);
            }

            if (m_uiWarningCount < 2)
            {
                if (m_uiWarningTimer <= uiDiff)
                {
                    if (DoCastSpellIfCan(m_creature, SPELL_FOCUSED_FIRE_WARNING, CAST_TRIGGERED) == CAST_OK)
                    {
                        ++m_uiWarningCount;
                        m_uiWarningTimer = 1 * IN_MILLISECONDS;
                    }
                }
                else
                {
                    m_uiWarningTimer -= uiDiff;
                }
            }

            if (m_uiBurnTimer <= uiDiff)
            {
                // Already burning if the mark's own tick did come through
                CanCastResult result = DoCastSpellIfCan(m_creature, SPELL_FOCUSED_FIRE_BURN, CAST_TRIGGERED | CAST_AURA_NOT_PRESENT);
                if (result == CAST_OK || result == CAST_FAIL_TARGET_AURA)
                {
                    m_uiBurnTimer = 0;
                }
            }
            else
            {
                m_uiBurnTimer -= uiDiff;
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_occuthar_focus_fireAI(pCreature);
    }
};

/*######
## npc_eye_of_occuthar
######*/

// An Eye rides the player it was sent at and burns them (the Gaze's own tick) until it is
// killed. If it lives for 10 sec it explodes on the whole raid.
struct npc_eye_of_occuthar : public CreatureScript
{
    npc_eye_of_occuthar() : CreatureScript("npc_eye_of_occuthar") {}

    struct npc_eye_of_occutharAI : public Scripted_NoMovementAI
    {
        npc_eye_of_occutharAI(Creature* pCreature) : Scripted_NoMovementAI(pCreature),
            m_uiBoardTimer(0),
            m_uiExplodeTimer(0),
            m_bGazing(false)
        {}

        ObjectGuid m_targetGuid;
        uint32 m_uiBoardTimer;
        uint32 m_uiExplodeTimer;
        bool m_bGazing;

        void Reset() override
        {
            m_uiBoardTimer = EYE_BOARD_TIMEOUT;
            m_uiExplodeTimer = EYE_EXPLODE_TIME;
            m_bGazing = false;

            DoCastSpellIfCan(m_creature, SPELL_EYE_VISUAL, CAST_TRIGGERED | CAST_AURA_NOT_PRESENT);
        }

        void MoveInLineOfSight(Unit* /*pWho*/) override {}
        void AttackStart(Unit* /*pWho*/) override {}

        void ReceiveAIEvent(AIEventType eventType, Creature* /*pSender*/, Unit* pInvoker, uint32 /*uiMiscValue*/) override
        {
            if (eventType == AI_EVENT_CUSTOM_A && pInvoker)
            {
                m_targetGuid = pInvoker->GetObjectGuid();
            }
        }

        void UpdateAI(const uint32 uiDiff) override
        {
            if (!m_targetGuid)
            {
                return;
            }

            Player* pTarget = m_creature->GetMap()->GetPlayer(m_targetGuid);

            if (!m_bGazing)
            {
                // Board as soon as the Eyestalk's bolt has made the player a vehicle
                if (pTarget && pTarget->IsAlive() && pTarget->IsVehicle())
                {
                    if (DoCastSpellIfCan(pTarget, SPELL_GAZE_OF_OCCUTHAR, CAST_TRIGGERED) == CAST_OK)
                    {
                        m_bGazing = true;

                        // Gone before the player stops being a vehicle: the Eye must not
                        // still be seated when the seat goes away
                        if (SpellAuraHolder* pVehicle = pTarget->GetSpellAuraHolder(SPELL_EYES_VEHICLE))
                        {
                            int32 iLeft = pVehicle->GetAuraDuration() - EYE_VEHICLE_MARGIN;
                            m_uiExplodeTimer = std::min<uint32>(EYE_EXPLODE_TIME, iLeft > 0 ? uint32(iLeft) : 0);
                        }
                    }
                }
                else if (m_uiBoardTimer <= uiDiff)
                {
                    m_creature->ForcedDespawn();
                }
                else
                {
                    m_uiBoardTimer -= uiDiff;
                }

                return;
            }

            // The player died or got rid of it some other way: no explosion
            if (!pTarget || !pTarget->IsAlive() || !m_creature->IsBoarded())
            {
                m_creature->ForcedDespawn();
                return;
            }

            if (m_uiExplodeTimer <= uiDiff)
            {
                DoCastSpellIfCan(m_creature, SPELL_OCCUTHARS_DESTRUCTION, CAST_TRIGGERED);
                m_creature->ForcedDespawn(500);
                m_targetGuid.Clear();
                return;
            }

            m_uiExplodeTimer -= uiDiff;
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_eye_of_occutharAI(pCreature);
    }
};

/**
 * Registers the Occu'thar encounter scripts.
 */
void AddSC_boss_occuthar()
{
    Script* s;

    s = new boss_occuthar();
    s->RegisterSelf();
    s = new npc_occuthar_focus_fire();
    s->RegisterSelf();
    s = new npc_eye_of_occuthar();
    s->RegisterSelf();
}
