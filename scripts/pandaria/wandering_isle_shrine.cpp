/**
 * ScriptDev3 is an extension for mangos providing enhanced features for
 * area triggers, creatures, game objects, instances, items, and spells beyond
 * the default database scripting in mangos.
 *
 * Copyright (C) 2026 MaNGOS <https://www.getmangos.eu>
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
 * SDName:      Wandering_Isle_Shrine
 * SD%Complete: 100
 * SDComment:   The gauntlet of fire in the Shrine of Inner-Light (quest 29420)
 * SDCategory:  The Wandering Isle
 * EndScriptData
 */

/**
 * ContentData
 * npc_flame_spout
 * npc_huojin_monk_shrine
 * EndContentData
 */

#include "precompiled.h"
#include "wandering_isle.h"

/*######
## npc_flame_spout: the ground lights up, then fire shoots up from it
######*/

enum
{
    SPELL_SHRINK                = 96112,                    // while the spout rests
    SPELL_SPOUT_WARNING         = 114686,                   // the ground lights up
    SPELL_SPOUT_FIRE            = 114684,                   // five seconds of fire

    TIME_SPOUT_WARNING          = 2400,
    TIME_SPOUT_FIRE             = 5000,

    SPOUT_RESTS                 = 0,
    SPOUT_WARNS                 = 1,
    SPOUT_BURNS                 = 2,
};

struct npc_flame_spout : public CreatureScript
{
    npc_flame_spout() : CreatureScript("npc_flame_spout") {}

    struct npc_flame_spoutAI : public ScriptedAI
    {
        explicit npc_flame_spoutAI(Creature* pCreature) : ScriptedAI(pCreature),
            m_uiState(SPOUT_RESTS), m_uiTimer(urand(2000, 8000))
        {
            DoCastSpellIfCan(m_creature, SPELL_SHRINK, CAST_TRIGGERED);
        }

        uint8 m_uiState;
        uint32 m_uiTimer;

        void Reset() override {}

        // It burns whoever stands there, but it never fights
        void MoveInLineOfSight(Unit* /*pWho*/) override {}
        void AttackStart(Unit* /*pWho*/) override {}
        void EnterEvadeMode() override {}

        void UpdateAI(const uint32 uiDiff) override
        {
            // Else a player could not leave combat after a burn
            if (m_creature->IsInCombat())
            {
                m_creature->DeleteThreatList();
                m_creature->CombatStop();
            }

            if (m_uiTimer > uiDiff)
            {
                m_uiTimer -= uiDiff;
                return;
            }

            switch (m_uiState)
            {
                case SPOUT_RESTS:
                    m_creature->RemoveAurasDueToSpell(SPELL_SHRINK);
                    DoCastSpellIfCan(m_creature, SPELL_SPOUT_WARNING, CAST_TRIGGERED);
                    m_uiState = SPOUT_WARNS;
                    m_uiTimer = TIME_SPOUT_WARNING;
                    break;
                case SPOUT_WARNS:
                    DoCastSpellIfCan(m_creature, SPELL_SPOUT_FIRE);
                    m_uiState = SPOUT_BURNS;
                    m_uiTimer = TIME_SPOUT_FIRE;
                    break;
                default:
                    m_creature->RemoveAurasDueToSpell(SPELL_SPOUT_WARNING);
                    DoCastSpellIfCan(m_creature, SPELL_SHRINK, CAST_TRIGGERED);
                    m_uiState = SPOUT_RESTS;
                    m_uiTimer = urand(9000, 18000);
                    break;
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_flame_spoutAI(pCreature);
    }
};

/*######
## npc_huojin_monk_shrine: warns every player who comes to the tunnel
######*/

enum
{
    SAY_MONK_WARNING            = -1860071,

    SPELL_WARNED                = 92571,                    // one minute, nothing to see
};

struct npc_huojin_monk_shrine : public CreatureScript
{
    npc_huojin_monk_shrine() : CreatureScript("npc_huojin_monk_shrine") {}

    struct npc_huojin_monk_shrineAI : public ScriptedAI
    {
        explicit npc_huojin_monk_shrineAI(Creature* pCreature) : ScriptedAI(pCreature) {}

        void Reset() override {}

        void MoveInLineOfSight(Unit* pWho) override
        {
            if (pWho->GetTypeId() != TYPEID_PLAYER || !pWho->IsAlive() || pWho->HasAura(SPELL_WARNED) ||
                !m_creature->IsWithinDistInMap(pWho, 15.0f) || !m_creature->IsWithinLOSInMap(pWho))
            {
                return;
            }

            m_creature->CastSpell(pWho, SPELL_WARNED, true);
            DoScriptText(SAY_MONK_WARNING, m_creature, pWho);
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_huojin_monk_shrineAI(pCreature);
    }
};

void AddSC_wandering_isle_shrine()
{
    Script* s;

    s = new npc_flame_spout();
    s->RegisterSelf();
    s = new npc_huojin_monk_shrine();
    s->RegisterSelf();
}
