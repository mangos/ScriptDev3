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
 * SDName:      Boss_Buru
 * SD%Complete: 75
 * SDComment:   Timers; Buru stun is missing
 * SDCategory:  Ruins of Ahn'Qiraj
 * EndScriptData
 */

#include "precompiled.h"
#include "ruins_of_ahnqiraj.h"

enum
{
    EMOTE_TARGET            = -1509002,

    // boss spells
    SPELL_CREEPING_PLAGUE   = 20512,
    SPELL_DISMEMBER         = 96,
    SPELL_GATHERING_SPEED   = 1834,
    SPELL_FULL_SPEED        = 1557,
    SPELL_THORNS            = 25640,
    SPELL_BURU_TRANSFORM    = 24721,

    // egg spells
    SPELL_SUMMON_HATCHLING  = 1881,
    SPELL_EXPLODE           = 19593,                    // Dummy, 25 yard radius
    SPELL_EXPLOSION         = 5255,                     // The damage of the explosion, cast with a custom value on players
    SPELL_BURU_EGG_TRIGGER  = 26646,

    EXPLODE_DAMAGE_BURU     = 45000,                    // Warcraft Wiki; CMaNGOS and VMaNGOS use 15% of his health

    // npcs
    NPC_BURU_EGG_TRIGGER    = 15964,
    NPC_BURU_EGG            = 15514,
    NPC_HATCHLING           = 15521,

    PHASE_EGG               = 1,
    PHASE_TRANSFORM         = 2,
};

static const float fExplodeRadius = 25.0f;              // Radius of SPELL_EXPLODE

struct boss_buru : public CreatureScript
{
    boss_buru() : CreatureScript("boss_buru") {}

    struct boss_buruAI : public ScriptedAI
    {
        boss_buruAI(Creature* pCreature) : ScriptedAI(pCreature) {}

        uint8 m_uiPhase;
        uint32 m_uiDismemberTimer;
        uint32 m_uiCreepingPlagueTimer;
        uint32 m_uiGatheringSpeedTimer;
        uint32 m_uiFullSpeedTimer;

        void Reset() override
        {
            m_uiDismemberTimer = 5000;
            m_uiGatheringSpeedTimer = 9000;
            m_uiCreepingPlagueTimer = 0;
            m_uiFullSpeedTimer = 60000;
            m_uiPhase = PHASE_EGG;
        }

        void Aggro(Unit* pWho) override
        {
            DoScriptText(EMOTE_TARGET, m_creature, pWho);
            DoCastSpellIfCan(m_creature, SPELL_THORNS);
            m_creature->FixateTarget(pWho);
        }

        void KilledUnit(Unit* pVictim) override
        {
            // Attack a new random target when a player is killed
            if (pVictim->GetTypeId() == TYPEID_PLAYER)
            {
                DoAttackNewTarget();
            }
        }

        void ReceiveAIEvent(AIEventType eventType, Creature* pSender, Unit* /*pInvoker*/, uint32 /*uiMiscValue*/) override
        {
            if (eventType == AI_EVENT_CUSTOM_A && pSender->GetEntry() == NPC_BURU_EGG)
            {
                DoAttackNewTarget();
            }
        }

        // Wrapper to attack a new target and remove the speed gathering buff
        void DoAttackNewTarget()
        {
            if (m_uiPhase == PHASE_TRANSFORM)
            {
                return;
            }

            m_creature->RemoveAurasDueToSpell(SPELL_FULL_SPEED);
            m_creature->RemoveAurasDueToSpell(SPELL_GATHERING_SPEED);

            if (Unit* pTarget = m_creature->SelectAttackingTarget(ATTACKING_TARGET_RANDOM, 0, uint32(0), SELECT_FLAG_PLAYER))
            {
                m_creature->FixateTarget(pTarget);
                DoScriptText(EMOTE_TARGET, m_creature, pTarget);
            }

            m_uiFullSpeedTimer = 60000;
            m_uiGatheringSpeedTimer = 9000;
        }

        void UpdateAI(const uint32 uiDiff) override
        {
            if (!m_creature->SelectHostileTarget() || !m_creature->getVictim())
            {
                return;
            }

            switch (m_uiPhase)
            {
                case PHASE_EGG:

                    if (m_uiDismemberTimer < uiDiff)
                    {
                        if (DoCastSpellIfCan(m_creature->getVictim(), SPELL_DISMEMBER) == CAST_OK)
                        {
                            m_uiDismemberTimer = 5000;
                        }
                    }
                    else
                    {
                        m_uiDismemberTimer -= uiDiff;
                    }

                    if (m_uiFullSpeedTimer)
                    {
                        if (m_uiGatheringSpeedTimer < uiDiff)
                        {
                            if (DoCastSpellIfCan(m_creature, SPELL_GATHERING_SPEED) == CAST_OK)
                            {
                                m_uiGatheringSpeedTimer = 9000;
                            }
                        }
                        else
                        {
                            m_uiGatheringSpeedTimer -= uiDiff;
                        }

                        if (m_uiFullSpeedTimer <= uiDiff)
                        {
                            if (DoCastSpellIfCan(m_creature, SPELL_FULL_SPEED) == CAST_OK)
                            {
                                m_uiFullSpeedTimer = 0;
                            }
                        }
                        else
                        {
                            m_uiFullSpeedTimer -= uiDiff;
                        }
                    }

                    if (m_creature->GetHealthPercent() < 20.0f)
                    {
                        if (DoCastSpellIfCan(m_creature, SPELL_BURU_TRANSFORM) == CAST_OK)
                        {
                            // Not sure of this but the boss should gain full speed in phase II
                            DoCastSpellIfCan(m_creature, SPELL_FULL_SPEED, CAST_TRIGGERED);
                            m_creature->RemoveAurasDueToSpell(SPELL_THORNS);
                            m_creature->FixateTarget(nullptr);
                            m_uiPhase = PHASE_TRANSFORM;
                        }
                    }

                    break;
                case PHASE_TRANSFORM:

                    if (m_uiCreepingPlagueTimer < uiDiff)
                    {
                        if (DoCastSpellIfCan(m_creature, SPELL_CREEPING_PLAGUE) == CAST_OK)
                        {
                            m_uiCreepingPlagueTimer = 6000;
                        }
                    }
                    else
                    {
                        m_uiCreepingPlagueTimer -= uiDiff;
                    }

                    break;
            }

            DoMeleeAttackIfReady();
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new boss_buruAI(pCreature);
    }
};

struct npc_buru_egg : public CreatureScript
{
    npc_buru_egg() : CreatureScript("npc_buru_egg") {}

    struct npc_buru_eggAI : public Scripted_NoMovementAI
    {
        npc_buru_eggAI(Creature* pCreature) : Scripted_NoMovementAI(pCreature)
        {
            m_pInstance = (ScriptedInstance*)pCreature->GetInstanceData();
        }

        ScriptedInstance* m_pInstance;

        void Reset() override {}

        void JustSummoned(Creature* pSummoned) override
        {
            // The purpose of this is unk for the moment
            if (pSummoned->GetEntry() == NPC_BURU_EGG_TRIGGER)
            {
                pSummoned->CastSpell(pSummoned, SPELL_BURU_EGG_TRIGGER, true);
            }
            // The Hatchling should attack a random target
            else if (pSummoned->GetEntry() == NPC_HATCHLING)
            {
                if (m_pInstance)
                {
                    if (Creature* pBuru = m_pInstance->GetSingleCreatureFromStorage(NPC_BURU))
                    {
                        if (Unit* pTarget = pBuru->SelectAttackingTarget(ATTACKING_TARGET_RANDOM, 0))
                        {
                            pSummoned->AI()->AttackStart(pTarget);
                        }
                    }
                }
            }
        }

        // The explosion hits the players within 25 yards of the egg. They take
        // 100 damage at the edge and up to 500 next to the egg. The formula is
        // the one CMaNGOS and VMaNGOS use.
        void SpellHitTarget(Unit* pTarget, const SpellEntry* pSpell) override
        {
            if (SD3_SpellId(pSpell) != SPELL_EXPLODE || pTarget->GetTypeId() != TYPEID_PLAYER)
            {
                return;
            }

            float fDistance = std::min(CombatDistanceBetween(*m_creature, *pTarget, false), fExplodeRadius);
            int32 iDamage = int32(100.0f + (fExplodeRadius - fDistance) / fExplodeRadius * 400.0f);
            m_creature->CastCustomSpell(pTarget, SPELL_EXPLOSION, &iDamage, nullptr, nullptr, true);
        }

        // Buru's transform also hits the eggs (spell_script_target). The eggs
        // that are left hatch and disappear without exploding, as in CMaNGOS.
        void SpellHit(Unit* /*pCaster*/, const SpellEntry* pSpell) override
        {
            if (SD3_SpellId(pSpell) == SPELL_BURU_TRANSFORM)
            {
                DoCastSpellIfCan(m_creature, SPELL_SUMMON_HATCHLING, CAST_TRIGGERED, m_creature->GetObjectGuid());
                m_creature->ForcedDespawn();
            }
        }

        void JustDied(Unit* /*pKiller*/) override
        {
            // Explode and Summon hatchling
            DoCastSpellIfCan(m_creature, SPELL_EXPLODE, CAST_TRIGGERED);
            DoCastSpellIfCan(m_creature, SPELL_SUMMON_HATCHLING, CAST_TRIGGERED, m_creature->GetObjectGuid());

            if (!m_pInstance)
            {
                return;
            }

            // The explosion only hits enemies of the egg, so Buru is handled here.
            // If he is caught in it he takes damage, loses his speed and
            // chases a new target. CMaNGOS and VMaNGOS also only retarget him
            // when the explosion hits him.
            if (Creature* pBuru = m_pInstance->GetSingleCreatureFromStorage(NPC_BURU))
            {
                if (pBuru->IsAlive() && m_creature->IsWithinDistInMap(pBuru, fExplodeRadius))
                {
                    // Explosion is physical: cast on Buru, his armor takes
                    // almost half of it. Deal the damage directly instead.
                    m_creature->SendSpellNonMeleeDamageLog(pBuru, SPELL_EXPLOSION, EXPLODE_DAMAGE_BURU, SPELL_SCHOOL_MASK_NORMAL, 0, 0, false, 0);
                    m_creature->DealDamage(pBuru, EXPLODE_DAMAGE_BURU, nullptr, SPELL_DIRECT_DAMAGE, SPELL_SCHOOL_MASK_NORMAL, nullptr, false);

                    if (pBuru->IsAlive())
                    {
                        SendAIEvent(AI_EVENT_CUSTOM_A, m_creature, pBuru);
                    }
                }
            }
        }

        void UpdateAI(const uint32 /*uiDiff*/) override {}
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_buru_eggAI(pCreature);
    }
};

void AddSC_boss_buru()
{
    Script* s;
    s = new boss_buru();
    s->RegisterSelf();
    s = new npc_buru_egg();
    s->RegisterSelf();

    //pNewScript = new Script;
    //pNewScript->Name = "boss_buru";
    //pNewScript->GetAI = &GetAI_boss_buru;
    //pNewScript->RegisterSelf();

    //pNewScript = new Script;
    //pNewScript->Name = "npc_buru_egg";
    //pNewScript->GetAI = &GetAI_npc_buru_egg;
    //pNewScript->RegisterSelf();
}
