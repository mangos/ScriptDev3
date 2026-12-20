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
 * SDName:      Hillsbrad_Foothills
 * SD%Complete: 90
 * SDComment:   The Abominable Greench (Feast of Winter Veil). The Cleave timer is an estimate.
 * SDCategory:  Hillsbrad Foothills
 * EndScriptData
 */

/**
 * ContentData
 * boss_abominable_greench
 * npc_greench_strange_snowman
 * EndContentData
 */

#include "precompiled.h"

#if defined (CATA) || defined (MISTS)
#include "Vehicle.h"

/*######
## boss_abominable_greench
######*/

// The Greench's two riders throw snowmen and trees at a random player. His
// spells reach the riders and the players through force-cast effects that
// the core does not handle, so the script casts what they would:
// - his throw triggers (101942, 101945) make a rider cast a targeting spell
//   (101915, 101912) that picks a player and throws at them; here the rider
//   throws at a random player itself;
// - Shrink Heart's debuff on each player it hits;
// - the spell that kills the tree under Abominable Crush.
enum
{
    SPELL_SHRINK_HEART          = 101873,   // 1 sec stun around him, force-casts 101860 on everyone hit
    SPELL_SHRINK_HEART_DEBUFF   = 101860,   // stacks every 2 sec, moving removes it
    SPELL_CLEAVE                = 40504,
    SPELL_THROW_SNOWMAN         = 101910,   // the missile; 101909 summons the snowman where it lands
    SPELL_THROW_TREE            = 101938,   // the missile; 101911 summons the tree where it lands
    SPELL_ABOMINABLE_CRUSH      = 101885,   // 1 sec cast on the tree's spot, force-casts 101886 on himself
    SPELL_CRUSH_TREE            = 101886,   // kills the tree

    SPELL_SNOW_CRASH            = 101907,   // the snowman's 5 sec cast: damage and a 6 sec stun

    NPC_WINTER_VEIL_TREE        = 54519,
    NPC_STRANGE_SNOWMAN         = 54523,

    SEAT_SNOWMAN_THROWER        = 0,
    SEAT_TREE_THROWER           = 1,

    POINT_TREE                  = 1,

    // DBM-WorldEvents Greench.lua: a throw every 10 sec, snowman first, then
    // the tree; the Crush lands 5 sec after the tree; Shrink Heart every 32.5 sec
    THROW_INTERVAL              = 10 * IN_MILLISECONDS,
    SHRINK_HEART_INTERVAL       = 32500,
    TREE_SEARCH_DELAY           = 2 * IN_MILLISECONDS,  // the missile flies at 15 yards a second
    TREE_SEARCH_RETRY           = 500,
    TREE_SEARCH_ATTEMPTS        = 8,
    CRUSH_RUN_TIMEOUT           = 4 * IN_MILLISECONDS,
    CRUSH_CAST_TIME             = 1500,                  // the 1 sec cast and a little margin

    // 101909's duration. The core counts it down only out of combat, and Snow
    // Crash puts the snowman in combat, so the script ends it.
    SNOWMAN_DURATION            = 15 * IN_MILLISECONDS,
};

// Counts a timer down; true once it has run out
static bool TimerDone(uint32& uiTimer, const uint32 uiDiff)
{
    if (uiTimer <= uiDiff)
    {
        uiTimer = 0;
        return true;
    }

    uiTimer -= uiDiff;
    return false;
}

static const float THROWN_SEARCH_RANGE = 100.0f;
static const float CRUSH_RANGE         = 60.0f;

struct boss_abominable_greench : public CreatureScript
{
    boss_abominable_greench() : CreatureScript("boss_abominable_greench") {}

    struct boss_abominable_greenchAI : public ScriptedAI
    {
        boss_abominable_greenchAI(Creature* pCreature) : ScriptedAI(pCreature),
            m_uiShrinkHeartTimer(0),
            m_uiCleaveTimer(0),
            m_uiThrowTimer(0),
            m_uiTreeSearchTimer(0),
            m_uiTreeSearchAttempts(0),
            m_uiCrushRunTimer(0),
            m_uiCrushEndTimer(0),
            m_bThrowTreeNext(false),
            m_fTreeX(0.0f),
            m_fTreeY(0.0f),
            m_fTreeZ(0.0f)
        {}

        uint32 m_uiShrinkHeartTimer;
        uint32 m_uiCleaveTimer;
        uint32 m_uiThrowTimer;
        uint32 m_uiTreeSearchTimer;
        uint32 m_uiTreeSearchAttempts;
        uint32 m_uiCrushRunTimer;
        uint32 m_uiCrushEndTimer;
        bool m_bThrowTreeNext;
        float m_fTreeX;
        float m_fTreeY;
        float m_fTreeZ;
        ObjectGuid m_treeGuid;

        void Reset() override
        {
            m_uiShrinkHeartTimer = 5 * IN_MILLISECONDS;
            m_uiCleaveTimer = 8 * IN_MILLISECONDS;
            m_uiThrowTimer = THROW_INTERVAL;
            m_uiTreeSearchTimer = 0;
            m_uiTreeSearchAttempts = 0;
            m_uiCrushRunTimer = 0;
            m_uiCrushEndTimer = 0;
            m_bThrowTreeNext = false;
            m_treeGuid.Clear();

            SetCombatMovement(true);
        }

        void JustDied(Unit* /*pKiller*/) override
        {
            DespawnThrownObjects();
        }

        void EnterEvadeMode() override
        {
            DespawnThrownObjects();
            ScriptedAI::EnterEvadeMode();
        }

        void DespawnThrownObjects()
        {
            std::list<Creature*> lThrown;
            GetCreatureListWithEntryInGrid(lThrown, m_creature, NPC_WINTER_VEIL_TREE, THROWN_SEARCH_RANGE);
            GetCreatureListWithEntryInGrid(lThrown, m_creature, NPC_STRANGE_SNOWMAN, THROWN_SEARCH_RANGE);

            for (std::list<Creature*>::const_iterator itr = lThrown.begin(); itr != lThrown.end(); ++itr)
            {
                (*itr)->ForcedDespawn();
            }
        }

        Creature* GetRider(uint8 uiSeat)
        {
            VehicleInfo* pVehicle = m_creature->GetVehicleInfo();
            if (!pVehicle)
            {
                return nullptr;
            }

            Unit* pPassenger = pVehicle->GetPassenger(uiSeat);
            return pPassenger && pPassenger->GetTypeId() == TYPEID_UNIT ? (Creature*)pPassenger : nullptr;
        }

        // A rider throws at a random player, the tank only when nobody else is there
        bool DoThrow(uint8 uiSeat, uint32 uiThrowSpell)
        {
            Creature* pRider = GetRider(uiSeat);
            if (!pRider || !pRider->IsAlive())
            {
                return false;
            }

            Unit* pTarget = m_creature->SelectAttackingTarget(ATTACKING_TARGET_RANDOM, 1, uint32(0), SELECT_FLAG_PLAYER);
            if (!pTarget)
            {
                pTarget = m_creature->getVictim();
            }

            if (!pTarget)
            {
                return false;
            }

            pRider->CastSpell(pTarget, uiThrowSpell, true);
            return true;
        }

        void SpellHitTarget(Unit* pTarget, const SpellEntry* pSpell) override
        {
            if (pSpell->ID == SPELL_SHRINK_HEART && pTarget->GetTypeId() == TYPEID_PLAYER)
            {
                pTarget->CastSpell(pTarget, SPELL_SHRINK_HEART_DEBUFF, true, nullptr, nullptr, m_creature->GetObjectGuid());
            }
            else if (pSpell->ID == SPELL_ABOMINABLE_CRUSH && pTarget == m_creature)
            {
                if (Creature* pTree = m_creature->GetMap()->GetCreature(m_treeGuid))
                {
                    m_creature->CastSpell(pTree, SPELL_CRUSH_TREE, true);
                }
            }
        }

        // He runs to the tree and stomps on it
        void StartCrush(Creature* pTree)
        {
            m_treeGuid = pTree->GetObjectGuid();
            pTree->GetPosition(m_fTreeX, m_fTreeY, m_fTreeZ);

            SetCombatMovement(false, true);
            m_creature->GetMotionMaster()->MovePoint(POINT_TREE, m_fTreeX, m_fTreeY, m_fTreeZ);
            m_uiCrushRunTimer = CRUSH_RUN_TIMEOUT;
        }

        void DoCrush()
        {
            m_uiCrushRunTimer = 0;

            if (m_creature->IsWithinDist3d(m_fTreeX, m_fTreeY, m_fTreeZ, CRUSH_RANGE))
            {
                m_creature->StopMoving();
                m_creature->CastSpell(m_fTreeX, m_fTreeY, m_fTreeZ, SPELL_ABOMINABLE_CRUSH, false);
            }

            m_uiCrushEndTimer = CRUSH_CAST_TIME;
        }

        void EndCrush()
        {
            m_uiCrushEndTimer = 0;
            m_treeGuid.Clear();
            SetCombatMovement(true, true);
        }

        void MovementInform(uint32 uiMotionType, uint32 uiPointId) override
        {
            if (uiMotionType == POINT_MOTION_TYPE && uiPointId == POINT_TREE && m_uiCrushRunTimer)
            {
                DoCrush();
            }
        }

        void UpdateAI(const uint32 uiDiff) override
        {
            if (!m_creature->SelectHostileTarget() || !m_creature->getVictim())
            {
                return;
            }

            // The riders keep throwing while he runs to a tree
            if (TimerDone(m_uiThrowTimer, uiDiff))
            {
                if (m_bThrowTreeNext)
                {
                    if (DoThrow(SEAT_TREE_THROWER, SPELL_THROW_TREE))
                    {
                        m_uiTreeSearchTimer = TREE_SEARCH_DELAY;
                        m_uiTreeSearchAttempts = 0;
                    }
                }
                else
                {
                    DoThrow(SEAT_SNOWMAN_THROWER, SPELL_THROW_SNOWMAN);
                }

                m_bThrowTreeNext = !m_bThrowTreeNext;
                m_uiThrowTimer = THROW_INTERVAL;
            }

            // His own spells wait for the Crush to end
            const bool bShrinkHeartDue = TimerDone(m_uiShrinkHeartTimer, uiDiff);
            const bool bCleaveDue = TimerDone(m_uiCleaveTimer, uiDiff);

            // The Crush: find the tree once it has landed, run to it, stomp
            if (m_uiTreeSearchTimer && TimerDone(m_uiTreeSearchTimer, uiDiff))
            {
                if (Creature* pTree = GetClosestCreatureWithEntry(m_creature, NPC_WINTER_VEIL_TREE, THROWN_SEARCH_RANGE))
                {
                    StartCrush(pTree);
                }
                else if (++m_uiTreeSearchAttempts < TREE_SEARCH_ATTEMPTS)
                {
                    m_uiTreeSearchTimer = TREE_SEARCH_RETRY;
                }
            }

            if (m_uiCrushRunTimer)
            {
                if (TimerDone(m_uiCrushRunTimer, uiDiff))
                {
                    DoCrush();
                }

                return;
            }

            if (m_uiCrushEndTimer)
            {
                if (TimerDone(m_uiCrushEndTimer, uiDiff))
                {
                    EndCrush();
                }

                return;
            }

            if (bShrinkHeartDue && DoCastSpellIfCan(m_creature, SPELL_SHRINK_HEART) == CAST_OK)
            {
                m_uiShrinkHeartTimer = SHRINK_HEART_INTERVAL;
            }

            if (bCleaveDue && DoCastSpellIfCan(m_creature->getVictim(), SPELL_CLEAVE) == CAST_OK)
            {
                m_uiCleaveTimer = urand(8, 12) * IN_MILLISECONDS;
            }

            DoMeleeAttackIfReady();
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new boss_abominable_greenchAI(pCreature);
    }
};

/*######
## npc_greench_strange_snowman
######*/

// Lands where a rider threw it, starts Snow Crash at once and melts when its
// summon runs out
struct npc_greench_strange_snowman : public CreatureScript
{
    npc_greench_strange_snowman() : CreatureScript("npc_greench_strange_snowman") {}

    struct npc_greench_strange_snowmanAI : public Scripted_NoMovementAI
    {
        npc_greench_strange_snowmanAI(Creature* pCreature) : Scripted_NoMovementAI(pCreature),
            m_bSnowCrashDone(false),
            m_uiDespawnTimer(SNOWMAN_DURATION)
        {}

        bool m_bSnowCrashDone;
        uint32 m_uiDespawnTimer;

        void Reset() override {}

        void AttackStart(Unit* /*pWho*/) override {}

        void MoveInLineOfSight(Unit* /*pWho*/) override {}

        void UpdateAI(const uint32 uiDiff) override
        {
            if (TimerDone(m_uiDespawnTimer, uiDiff))
            {
                m_creature->ForcedDespawn();
                return;
            }

            if (!m_bSnowCrashDone && DoCastSpellIfCan(m_creature, SPELL_SNOW_CRASH) == CAST_OK)
            {
                m_bSnowCrashDone = true;
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_greench_strange_snowmanAI(pCreature);
    }
};
#endif

void AddSC_hillsbrad_foothills()
{
#if defined (CATA) || defined (MISTS)
    Script* s;

    s = new boss_abominable_greench();
    s->RegisterSelf();
    s = new npc_greench_strange_snowman();
    s->RegisterSelf();
#endif
}
