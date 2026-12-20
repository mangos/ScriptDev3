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
 * SDName:      Boss_Ossirian
 * SD%Complete: 80
 * SDComment:   Weather missing
 * SDCategory:  Ruins of Ahn'Qiraj
 * EndScriptData
 */

#include "precompiled.h"
#include "ruins_of_ahnqiraj.h"

enum
{
    SAY_SUPREME_1           = -1509018,
    SAY_SUPREME_2           = -1509019,
    SAY_SUPREME_3           = -1509020,
    SAY_RAND_INTRO_1        = -1509021,
    SAY_RAND_INTRO_2        = -1509023,
    SAY_RAND_INTRO_3        = -1509024,
    SAY_AGGRO               = -1509025,
    SAY_SLAY                = -1509026,
    SAY_DEATH               = -1509027,

    SPELL_SILENCE           = 25195,
    SPELL_CYCLONE           = 25189,
    SPELL_STOMP             = 25188,
    SPELL_SUPREME           = 25176,
    SPELL_SUMMON_CRYSTAL    = 25192,
    SPELL_SAND_STORM        = 25160,                        // tornado spell
    SPELL_SUMMON            = 20477,                        // TODO NYI

    MAX_CRYSTAL_POSITIONS   = 11,
    MAX_SUMMONED_CRYSTALS   = 2,                            // Summoned crystals up at the same time (VMaNGOS keeps 2 active)
    USED_TRIGGER_DESPAWN    = 6000,                         // A used trigger stays for its 5 s weakness cast

    SPELL_WEAKNESS_FIRE     = 25177,
    SPELL_WEAKNESS_FROST    = 25178,
    SPELL_WEAKNESS_NATURE   = 25180,
    SPELL_WEAKNESS_ARCANE   = 25181,
    SPELL_WEAKNESS_SHADOW   = 25183,

    NPC_SAND_VORTEX         = 15428,                        // tornado npc
};

static const float aSandVortexSpawnPos[2][4] =
{
    { -9523.482f, 1880.435f, 85.645f, 5.08f},
    { -9321.39f,  1822.968f, 84.266f, 3.16f},
};

static const float aCrystalSpawnPos[3] = { -9355.75f, 1905.43f, 85.55f};

// Crystal positions, taken from VMaNGOS. The first one is the crystal in the
// centre of the room, which is spawned from the database. The others are
// summoned during the fight.
static const float aCrystalPositions[MAX_CRYSTAL_POSITIONS][3] =
{
    { -9407.164f, 1959.241f, 85.559f},
    { -9357.932f, 1930.597f, 85.556f},
    { -9383.113f, 2011.043f, 85.556f},
    { -9243.36f,  1979.04f,  85.556f},
    { -9281.68f,  1886.66f,  85.556f},
    { -9241.8f,   1806.39f,  85.556f},
    { -9366.78f,  1781.76f,  85.556f},
    { -9297.669f, 1747.256f, 85.557f},
    { -9430.37f,  1786.86f,  85.557f},
    { -9187.088f, 1940.501f, 85.556f},
    { -9406.73f,  1863.13f,  85.556f},
};

static const uint32 aWeaknessSpell[] = {SPELL_WEAKNESS_FIRE, SPELL_WEAKNESS_FROST, SPELL_WEAKNESS_NATURE, SPELL_WEAKNESS_ARCANE, SPELL_WEAKNESS_SHADOW};

struct boss_ossirian : public CreatureScript
{
    boss_ossirian() : CreatureScript("boss_ossirian") {}

    struct boss_ossirianAI : public ScriptedAI
    {

        boss_ossirianAI(Creature* pCreature) : ScriptedAI(pCreature)
        {
            m_pInstance = (ScriptedInstance*)m_creature->GetInstanceData();
            m_bSaidIntro = false;
        }

        ScriptedInstance* m_pInstance;

        uint32 m_uiSupremeTimer;
        uint32 m_uiCycloneTimer;
        uint32 m_uiStompTimer;
        uint32 m_uiSilenceTimer;
        uint8 m_uiLastCrystalPosition;
        uint8 m_uiPrevCrystalPosition;

        // Summoned crystal triggers, by position
        ObjectGuid m_aCrystalTriggerGuids[MAX_CRYSTAL_POSITIONS];

        bool m_bSaidIntro;

        void Reset() override
        {
            m_uiLastCrystalPosition = 0;
            m_uiPrevCrystalPosition = 0;
            m_uiCycloneTimer = 20000;
            m_uiStompTimer = 30000;
            m_uiSilenceTimer = 30000;
            m_uiSupremeTimer = 45000;

            DespawnCrystals();
        }

        void Aggro(Unit* /*pWho*/) override
        {
            DoCastSpellIfCan(m_creature, SPELL_SUPREME, CAST_TRIGGERED);
            DoScriptText(SAY_AGGRO, m_creature);
            DoRespawnCentralCrystal();
            DoSpawnCrystals();

            for (uint8 i = 0; i < countof(aSandVortexSpawnPos); ++i)
            {
                m_creature->SummonCreature(NPC_SAND_VORTEX, aSandVortexSpawnPos[i][0], aSandVortexSpawnPos[i][1], aSandVortexSpawnPos[i][2], aSandVortexSpawnPos[i][3], TEMPSPAWN_CORPSE_DESPAWN, 0);
            }
        }

        void JustDied(Unit* /*pKiller*/) override
        {
            DoScriptText(SAY_DEATH, m_creature);
            DespawnCrystals();
        }

        void KilledUnit(Unit* /*pVictim*/) override
        {
            DoScriptText(SAY_SLAY, m_creature);
        }

        // The crystal in the centre of the room is spawned from the database
        void DoRespawnCentralCrystal()
        {
            if (!m_pInstance)
            {
                return;
            }

            Creature* pOssirianTrigger = m_pInstance->GetSingleCreatureFromStorage(NPC_OSSIRIAN_TRIGGER);
            if (!pOssirianTrigger)
            {
                return;
            }

            if (!pOssirianTrigger->IsAlive())
            {
                pOssirianTrigger->Respawn();
            }

            // Bring the crystal back now if it was used. The database spawns
            // it by default, so DoRespawnGameObject() would only set a timer.
            // A copy that is not spawned by default is left alone.
            std::list<GameObject*> lCrystals;
            GetGameObjectListWithEntryInGrid(lCrystals, pOssirianTrigger, GO_OSSIRIAN_CRYSTAL, 10.0f);
            for (std::list<GameObject*>::const_iterator itr = lCrystals.begin(); itr != lCrystals.end(); ++itr)
            {
                if ((*itr)->isSpawnedByDefault() && !(*itr)->isSpawned())
                {
                    (*itr)->Respawn();
                }
            }
        }

        // Picks the position of the next crystal, simplified from VMaNGOS: 40
        // to 80 yards from the last used crystal, widening the range until a
        // free position is found. The last two used positions are skipped.
        // Returns 0 if no position is free.
        uint8 SelectCrystalPosition() const
        {
            const float* pLastPos = aCrystalPositions[m_uiLastCrystalPosition];
            float fMinDist = 40.0f;
            float fMaxDist = 80.0f;

            for (uint8 uiTry = 0; uiTry < 20; ++uiTry)
            {
                std::vector<uint8> vCandidates;

                // Position 0 is the crystal spawned from the database
                for (uint8 i = 1; i < MAX_CRYSTAL_POSITIONS; ++i)
                {
                    if (i == m_uiLastCrystalPosition || i == m_uiPrevCrystalPosition || !m_aCrystalTriggerGuids[i].IsEmpty())
                    {
                        continue;
                    }

                    float fDx = aCrystalPositions[i][0] - pLastPos[0];
                    float fDy = aCrystalPositions[i][1] - pLastPos[1];
                    float fDist = std::sqrt(fDx * fDx + fDy * fDy);

                    if (fDist >= fMinDist && fDist <= fMaxDist)
                    {
                        vCandidates.push_back(i);
                    }
                }

                if (!vCandidates.empty())
                {
                    return vCandidates[urand(0, uint32(vCandidates.size() - 1))];
                }

                fMinDist *= 0.9f;
                fMaxDist *= 1.1f;
            }

            return 0;
        }

        // Summons crystals until MAX_SUMMONED_CRYSTALS of them are up. Each
        // trigger summons its crystal in JustSummoned.
        void DoSpawnCrystals()
        {
            uint8 uiActive = 0;
            for (uint8 i = 1; i < MAX_CRYSTAL_POSITIONS; ++i)
            {
                if (!m_aCrystalTriggerGuids[i].IsEmpty())
                {
                    ++uiActive;
                }
            }

            while (uiActive < MAX_SUMMONED_CRYSTALS)
            {
                uint8 uiPos = SelectCrystalPosition();
                if (!uiPos)
                {
                    return;
                }

                // Dead despawn: a manual despawn summon comes back to life
                // 25 s after it is despawned
                Creature* pTrigger = m_creature->SummonCreature(NPC_OSSIRIAN_TRIGGER, aCrystalPositions[uiPos][0], aCrystalPositions[uiPos][1], aCrystalPositions[uiPos][2], 0, TEMPSPAWN_DEAD_DESPAWN, 0);
                if (!pTrigger)
                {
                    return;
                }

                m_aCrystalTriggerGuids[uiPos] = pTrigger->GetObjectGuid();
                ++uiActive;
            }
        }

        // Removes a crystal trigger. The crystal of a summoned trigger has no
        // owner, so it is deleted here; the central one is left to the database.
        void DespawnCrystal(Creature* pTrigger)
        {
            if (pTrigger->IsTemporarySummon())
            {
                if (GameObject* pCrystal = GetClosestGameObjectWithEntry(pTrigger, GO_OSSIRIAN_CRYSTAL, 5.0f))
                {
                    pCrystal->Delete();
                }
            }

            pTrigger->ForcedDespawn();
        }

        void DespawnCrystals()
        {
            for (uint8 i = 0; i < MAX_CRYSTAL_POSITIONS; ++i)
            {
                if (Creature* pTrigger = m_creature->GetMap()->GetCreature(m_aCrystalTriggerGuids[i]))
                {
                    DespawnCrystal(pTrigger);
                }

                m_aCrystalTriggerGuids[i].Clear();
            }
        }

        void JustSummoned(Creature* pSummoned) override
        {
            if (pSummoned->GetEntry() == NPC_OSSIRIAN_TRIGGER)
            {
                pSummoned->CastSpell(pSummoned, SPELL_SUMMON_CRYSTAL, true);
            }
            else if (pSummoned->GetEntry() == NPC_SAND_VORTEX)
            {
                // The movement of this isn't very clear - may require additional research
                pSummoned->CastSpell(pSummoned, SPELL_SAND_STORM, true);
                pSummoned->GetMotionMaster()->MoveRandomAroundPoint(aCrystalSpawnPos[0], aCrystalSpawnPos[1], aCrystalSpawnPos[2], 100.0f);
            }
        }

        void SpellHit(Unit* pCaster, const SpellEntry* pSpell) override
        {
            if (pCaster->GetTypeId() == TYPEID_UNIT && pCaster->GetEntry() == NPC_OSSIRIAN_TRIGGER)
            {
                // Check for proper spell id
                bool bIsWeaknessSpell = false;
                for (uint8 i = 0; i < countof(aWeaknessSpell); ++i)
                {
                    if (SD3_SpellId(pSpell) == aWeaknessSpell[i])
                    {
                        bIsWeaknessSpell = true;
                        break;
                    }
                }
                if (!bIsWeaknessSpell)
                {
                    return;
                }

                // The crystal was replaced when it was used
                m_creature->RemoveAurasDueToSpell(SPELL_SUPREME);
                m_uiSupremeTimer = 45000;
            }
        }

        void ReceiveAIEvent(AIEventType eventType, Creature* pSender, Unit* /*pInvoker*/, uint32 /*uiMiscValue*/) override
        {
            // Sent by go_ossirian_crystal when a crystal is used
            if (eventType == AI_EVENT_CUSTOM_A && pSender->GetEntry() == NPC_OSSIRIAN_TRIGGER)
            {
                DoReplaceCrystal(pSender);
            }
        }

        // A crystal was used: summon its replacement now, as its weakness may
        // not reach Ossirian (VMaNGOS does the same). A trigger that was not
        // summoned is the central crystal (position 0).
        void DoReplaceCrystal(Creature* pTrigger)
        {
            if (!m_creature->IsInCombat())
            {
                return;
            }

            uint8 uiUsedPosition = 0;
            for (uint8 i = 1; i < MAX_CRYSTAL_POSITIONS; ++i)
            {
                if (m_aCrystalTriggerGuids[i] == pTrigger->GetObjectGuid())
                {
                    uiUsedPosition = i;
                    m_aCrystalTriggerGuids[i].Clear();
                    break;
                }
            }

            if (pTrigger->IsTemporarySummon())
            {
                // Not one of the current crystals
                if (!uiUsedPosition)
                {
                    return;
                }

                // Its crystal is gone; the trigger goes after its cast
                pTrigger->ForcedDespawn(USED_TRIGGER_DESPAWN);
            }

            m_uiPrevCrystalPosition = m_uiLastCrystalPosition;
            m_uiLastCrystalPosition = uiUsedPosition;

            DoSpawnCrystals();
        }

        void MoveInLineOfSight(Unit* pWho) override
        {
            // TODO: Range guesswork
            if (!m_bSaidIntro && pWho->GetTypeId() == TYPEID_PLAYER && InReach(*m_creature, *pWho, 75.0f, false))
            {
                switch (urand(0, 2))
                {
                    case 0:
                        DoScriptText(SAY_RAND_INTRO_1, m_creature);
                        break;
                    case 1:
                        DoScriptText(SAY_RAND_INTRO_2, m_creature);
                        break;
                    case 2:
                        DoScriptText(SAY_RAND_INTRO_3, m_creature);
                        break;
                }
                m_bSaidIntro = true;
            }
        }

        void UpdateAI(const uint32 uiDiff) override
        {
            if (!m_creature->SelectHostileTarget() || !m_creature->getVictim())
            {
                return;
            }

            // Supreme
            if (m_uiSupremeTimer <= uiDiff)
            {
                if (DoCastSpellIfCan(m_creature, SPELL_SUPREME, CAST_AURA_NOT_PRESENT) == CAST_OK)
                {
                    switch (urand(0, 2))
                    {
                        case 0:
                            DoScriptText(SAY_SUPREME_1, m_creature);
                            break;
                        case 1:
                            DoScriptText(SAY_SUPREME_2, m_creature);
                            break;
                        case 2:
                            DoScriptText(SAY_SUPREME_3, m_creature);
                            break;
                    }
                    m_uiSupremeTimer = 45000;
                }
                else
                {
                    m_uiSupremeTimer = 5000;
                }
            }
            else
            {
                m_uiSupremeTimer -= uiDiff;
            }

            // Stomp
            if (m_uiStompTimer < uiDiff)
            {
                if (DoCastSpellIfCan(m_creature, SPELL_STOMP) == CAST_OK)
                {
                    m_uiStompTimer = 30000;
                }
            }
            else
            {
                m_uiStompTimer -= uiDiff;
            }

            // Cyclone
            if (m_uiCycloneTimer < uiDiff)
            {
                if (DoCastSpellIfCan(m_creature->getVictim(), SPELL_CYCLONE) == CAST_OK)
                {
                    m_uiCycloneTimer = 20000;
                }
            }
            else
            {
                m_uiCycloneTimer -= uiDiff;
            }

            // Silence
            if (m_uiSilenceTimer < uiDiff)
            {
                if (DoCastSpellIfCan(m_creature, SPELL_SILENCE) == CAST_OK)
                {
                    m_uiSilenceTimer = urand(20000, 30000);
                }
            }
            else
            {
                m_uiSilenceTimer -= uiDiff;
            }

            DoMeleeAttackIfReady();
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new boss_ossirianAI(pCreature);
    }
};

// This is actually a hack for a server-side spell
struct go_ossirian_crystal : public GameObjectScript
{
    go_ossirian_crystal() : GameObjectScript("go_ossirian_crystal") {}

    bool OnUse(Player* pPlayer, GameObject* pGo) override
    {
        Creature* pOssirianTrigger = GetClosestCreatureWithEntry(pGo, NPC_OSSIRIAN_TRIGGER, 10.0f);

        // A trigger that is casting was already used
        if (!pOssirianTrigger || pOssirianTrigger->IsNonMeleeSpellCasted(false))
        {
            return true;
        }

        pOssirianTrigger->CastSpell(pOssirianTrigger, aWeaknessSpell[urand(0, 4)], false);

        // Tell Ossirian, who replaces the crystal
        if (ScriptedInstance* pInstance = (ScriptedInstance*)pGo->GetInstanceData())
        {
            Creature* pOssirian = pInstance->GetSingleCreatureFromStorage(NPC_OSSIRIAN);
            if (pOssirian && pOssirian->IsAlive() && pOssirian->AI())
            {
                pOssirian->AI()->ReceiveAIEvent(AI_EVENT_CUSTOM_A, pOssirianTrigger, pPlayer, 0);
            }
        }

        return true;
    }
};

void AddSC_boss_ossirian()
{
    Script* s;
    s = new boss_ossirian();
    s->RegisterSelf();
    s = new go_ossirian_crystal();
    s->RegisterSelf();

    //pNewScript = new Script;
    //pNewScript->Name = "boss_ossirian";
    //pNewScript->GetAI = &GetAI_boss_ossirian;
    //pNewScript->RegisterSelf();

    //pNewScript = new Script;
    //pNewScript->Name = "go_ossirian_crystal";
    //pNewScript->pGOUse = &GOUse_go_ossirian_crystal;
    //pNewScript->RegisterSelf();
}
