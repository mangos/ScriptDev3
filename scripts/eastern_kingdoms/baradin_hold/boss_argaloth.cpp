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
SDName: boss_argaloth
SD%Complete: 90
SDComment: Consuming Darkness is applied by the script to 3 (25: 8) players, the core has no target cap for it. Fel Firestorm's player flames are summoned by the script, the core does not handle their force-cast.
SDCategory: Baradin Hold
EndScriptData */

#include "precompiled.h"
#include "baradin_hold.h"
#include <cmath>

enum
{
    SPELL_METEOR_SLASH          = 88942,                    // damage split in the core
    SPELL_METEOR_SLASH_25       = 95172,
    SPELL_METEOR_SLASH_VISUAL   = 88949,
    SPELL_CONSUMING_DARKNESS    = 88954,
    SPELL_CONSUMING_DARKNESS_25 = 95173,
    SPELL_FEL_FIRESTORM         = 88972,                    // 3 sec cast, 15 sec aura: random Fel Flames every 0.3 sec
    SPELL_BERSERK               = 47008,

    // Fel Flames
    SPELL_FEL_FLAMES            = 88999,                    // periodic 89000 (25: 95177)

    FEL_FLAMES_DURATION         = 30 * IN_MILLISECONDS,     // as the 88996 summon
    MAX_TARGETS_10              = 3,
    MAX_TARGETS_25              = 8,
};

static const float CONSUMING_DARKNESS_RAMP = 1.1f;          // each tick hits 10% harder than the last
static const float FEL_FIRESTORM_RANGE = 100.0f;

enum FirestormStep
{
    FIRESTORM_NONE,
    FIRESTORM_CASTING,
    FIRESTORM_ACTIVE,
};

/*######
## boss_argaloth
######*/

struct boss_argaloth : public CreatureScript
{
    boss_argaloth() : CreatureScript("boss_argaloth") {}

    struct boss_argalothAI : public ScriptedAI
    {
        boss_argalothAI(Creature* pCreature) : ScriptedAI(pCreature),
            m_bIs25Man(false),
            m_uiMeteorSlashTimer(0),
            m_uiConsumingDarknessTimer(0),
            m_uiFelFlamesTimer(0),
            m_uiBerserkTimer(0),
            m_uiFirestormCount(0),
            m_firestormStep(FIRESTORM_NONE)
        {
            Difficulty difficulty = m_creature->GetMap()->GetDifficulty();
            m_bIs25Man = difficulty == RAID_DIFFICULTY_25MAN_NORMAL || difficulty == RAID_DIFFICULTY_25MAN_HEROIC;
        }

        bool m_bIs25Man;
        uint32 m_uiMeteorSlashTimer;
        uint32 m_uiConsumingDarknessTimer;
        uint32 m_uiFelFlamesTimer;
        uint32 m_uiBerserkTimer;
        uint8 m_uiFirestormCount;
        FirestormStep m_firestormStep;
        GuidList m_lFelFlames;
        std::map<ObjectGuid, int32> m_mDarknessBaseDamage;  // per player, the first tick's damage

        void Reset() override
        {
            m_uiMeteorSlashTimer = 10800;
            m_uiConsumingDarknessTimer = 6 * IN_MILLISECONDS;
            m_uiFelFlamesTimer = 0;
            m_uiBerserkTimer = 5 * MINUTE * IN_MILLISECONDS;
            m_uiFirestormCount = 0;
            m_firestormStep = FIRESTORM_NONE;

            SetCombatMovement(true);
        }

        void Aggro(Unit* /*pWho*/) override
        {
            m_creature->SetInCombatWithZone();
        }

        void JustDied(Unit* /*pKiller*/) override
        {
            CleanUp();
        }

        void EnterEvadeMode() override
        {
            CleanUp();
            ScriptedAI::EnterEvadeMode();
        }

        void JustSummoned(Creature* pSummoned) override
        {
            if (pSummoned->GetEntry() == NPC_FEL_FLAMES)
            {
                m_lFelFlames.push_back(pSummoned->GetObjectGuid());
            }
        }

        void CleanUp()
        {
            DespawnFelFlames();
            RemoveAuraFromInstancePlayers(m_creature->GetMap(), GetConsumingDarknessId());
            RemoveAuraFromInstancePlayers(m_creature->GetMap(), m_bIs25Man ? SPELL_METEOR_SLASH_25 : SPELL_METEOR_SLASH);
            m_mDarknessBaseDamage.clear();
        }

        void DespawnFelFlames()
        {
            for (GuidList::const_iterator itr = m_lFelFlames.begin(); itr != m_lFelFlames.end(); ++itr)
            {
                if (Creature* pFlames = m_creature->GetMap()->GetCreature(*itr))
                {
                    pFlames->ForcedDespawn();
                }
            }

            m_lFelFlames.clear();
        }

        uint32 GetConsumingDarknessId() const
        {
            return m_bIs25Man ? SPELL_CONSUMING_DARKNESS_25 : SPELL_CONSUMING_DARKNESS;
        }

        // Up to 3 (25: 8) random living players near Argaloth
        void SelectRandomPlayers(std::vector<Player*>& vTargets)
        {
            Map::PlayerList const& lPlayers = m_creature->GetMap()->GetPlayers();
            for (Map::PlayerList::const_iterator itr = lPlayers.begin(); itr != lPlayers.end(); ++itr)
            {
                Player* pPlayer = itr->getSource();
                if (pPlayer && pPlayer->IsAlive() && !pPlayer->isGameMaster() && m_creature->IsWithinDistInMap(pPlayer, FEL_FIRESTORM_RANGE))
                {
                    vTargets.push_back(pPlayer);
                }
            }

            size_t uiCount = std::min<size_t>(vTargets.size(), m_bIs25Man ? MAX_TARGETS_25 : MAX_TARGETS_10);
            for (size_t i = 0; i < uiCount; ++i)
            {
                std::swap(vTargets[i], vTargets[urand(uint32(i), uint32(vTargets.size() - 1))]);
            }

            vTargets.resize(uiCount);
        }

        // The spell itself would hit the whole room, so the debuff is put on the chosen players directly
        bool DoConsumingDarkness()
        {
            SpellEntry const* pSpell = GetSpellStore()->LookupEntry(GetConsumingDarknessId());
            if (!pSpell)
            {
                return false;
            }

            std::vector<Player*> vTargets;
            SelectRandomPlayers(vTargets);

            for (std::vector<Player*>::const_iterator itr = vTargets.begin(); itr != vTargets.end(); ++itr)
            {
                Player* pPlayer = *itr;
                if (pPlayer->IsImmuneToSpell(pSpell, false))
                {
                    continue;
                }

                SpellAuraHolder* pHolder = CreateSpellAuraHolder(pSpell, pPlayer, m_creature);
                Aura* pAura = CreateAura(pSpell, EFFECT_INDEX_0, nullptr, pHolder, pPlayer, m_creature);
                pHolder->AddAura(pAura, EFFECT_INDEX_0);
                if (!pPlayer->AddSpellAuraHolder(pHolder))
                {
                    continue;
                }

                if (Aura* pApplied = pPlayer->GetAura(pSpell->ID, EFFECT_INDEX_0))
                {
                    m_mDarknessBaseDamage[pPlayer->GetObjectGuid()] = pApplied->GetModifier()->m_amount;
                }
            }

            return !vTargets.empty();
        }

        // Each Consuming Darkness tick hits 10% harder than the one before
        void UpdateConsumingDarkness()
        {
            for (std::map<ObjectGuid, int32>::iterator itr = m_mDarknessBaseDamage.begin(); itr != m_mDarknessBaseDamage.end();)
            {
                Player* pPlayer = m_creature->GetMap()->GetPlayer(itr->first);
                Aura* pAura = pPlayer ? pPlayer->GetAura(GetConsumingDarknessId(), EFFECT_INDEX_0) : nullptr;
                if (!pAura || pAura->GetCasterGuid() != m_creature->GetObjectGuid())
                {
                    m_mDarknessBaseDamage.erase(itr++);
                    continue;
                }

                pAura->GetModifier()->m_amount = int32(itr->second * std::pow(CONSUMING_DARKNESS_RAMP, float(pAura->GetAuraTicks() + 1)));
                ++itr;
            }
        }

        void SummonPlayerFelFlames()
        {
            std::vector<Player*> vTargets;
            SelectRandomPlayers(vTargets);

            for (std::vector<Player*>::const_iterator itr = vTargets.begin(); itr != vTargets.end(); ++itr)
            {
                m_creature->SummonCreature(NPC_FEL_FLAMES, (*itr)->GetPositionX(), (*itr)->GetPositionY(), (*itr)->GetPositionZ(), 0.0f,
                                           TEMPSPAWN_TIMED_OR_DEAD_DESPAWN, FEL_FLAMES_DURATION);
            }
        }

        void StartFelFirestorm()
        {
            ++m_uiFirestormCount;
            m_firestormStep = FIRESTORM_CASTING;
            SetCombatMovement(false, true);
        }

        void UpdateFelFirestorm(const uint32 uiDiff)
        {
            switch (m_firestormStep)
            {
                case FIRESTORM_CASTING:
                    if (m_creature->HasAura(SPELL_FEL_FIRESTORM))
                    {
                        // Cast finished: flames under random players every 2 sec while the storm lasts
                        m_firestormStep = FIRESTORM_ACTIVE;
                        m_uiFelFlamesTimer = 2 * IN_MILLISECONDS;
                    }
                    else if (!m_creature->IsNonMeleeSpellCasted(false))
                    {
                        DoCastSpellIfCan(m_creature, SPELL_FEL_FIRESTORM);
                    }
                    break;
                case FIRESTORM_ACTIVE:
                    if (!m_creature->HasAura(SPELL_FEL_FIRESTORM))
                    {
                        // Storm over: the flames go out and Argaloth picks his fight up again
                        DespawnFelFlames();
                        m_firestormStep = FIRESTORM_NONE;
                        m_uiConsumingDarknessTimer = 9 * IN_MILLISECONDS;
                        m_uiMeteorSlashTimer = 13 * IN_MILLISECONDS;
                        SetCombatMovement(true, true);
                        break;
                    }

                    if (m_uiFelFlamesTimer <= uiDiff)
                    {
                        SummonPlayerFelFlames();
                        m_uiFelFlamesTimer = 2 * IN_MILLISECONDS;
                    }
                    else
                    {
                        m_uiFelFlamesTimer -= uiDiff;
                    }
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

            UpdateConsumingDarkness();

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

            if (m_firestormStep != FIRESTORM_NONE)
            {
                UpdateFelFirestorm(uiDiff);
                return;
            }

            // Fel Firestorm at 66% and 33%
            if (m_creature->GetHealthPercent() <= (m_uiFirestormCount == 0 ? 66.0f : 33.0f) && m_uiFirestormCount < 2)
            {
                StartFelFirestorm();
                return;
            }

            if (m_uiMeteorSlashTimer <= uiDiff)
            {
                if (DoCastSpellIfCan(m_creature->getVictim(), SPELL_METEOR_SLASH) == CAST_OK)
                {
                    DoCastSpellIfCan(m_creature, SPELL_METEOR_SLASH_VISUAL, CAST_TRIGGERED);
                    m_uiMeteorSlashTimer = 15 * IN_MILLISECONDS;
                }
            }
            else
            {
                m_uiMeteorSlashTimer -= uiDiff;
            }

            if (m_uiConsumingDarknessTimer <= uiDiff)
            {
                if (!m_creature->IsNonMeleeSpellCasted(false) && DoConsumingDarkness())
                {
                    m_uiConsumingDarknessTimer = 24 * IN_MILLISECONDS;
                }
            }
            else
            {
                m_uiConsumingDarknessTimer -= uiDiff;
            }

            DoMeleeAttackIfReady();
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new boss_argalothAI(pCreature);
    }
};

/*######
## npc_fel_flames
######*/

// A patch of fire left by Fel Firestorm: it never moves or fights, it only burns.
struct npc_fel_flames : public CreatureScript
{
    npc_fel_flames() : CreatureScript("npc_fel_flames") {}

    struct npc_fel_flamesAI : public Scripted_NoMovementAI
    {
        npc_fel_flamesAI(Creature* pCreature) : Scripted_NoMovementAI(pCreature),
            m_uiFlamesTimer(0)
        {}

        uint32 m_uiFlamesTimer;

        void Reset() override
        {
            m_uiFlamesTimer = 1100;
        }

        void MoveInLineOfSight(Unit* /*pWho*/) override {}
        void AttackStart(Unit* /*pWho*/) override {}

        void UpdateAI(const uint32 uiDiff) override
        {
            if (!m_uiFlamesTimer)
            {
                return;
            }

            if (m_uiFlamesTimer <= uiDiff)
            {
                if (DoCastSpellIfCan(m_creature, SPELL_FEL_FLAMES, CAST_TRIGGERED) == CAST_OK)
                {
                    m_uiFlamesTimer = 0;
                }
            }
            else
            {
                m_uiFlamesTimer -= uiDiff;
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_fel_flamesAI(pCreature);
    }
};

/**
 * Registers the Argaloth encounter scripts.
 */
void AddSC_boss_argaloth()
{
    Script* s;

    s = new boss_argaloth();
    s->RegisterSelf();
    s = new npc_fel_flames();
    s->RegisterSelf();
}
