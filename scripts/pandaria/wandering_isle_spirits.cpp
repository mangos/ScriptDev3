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
 * SDName:      Wandering_Isle_Spirits
 * SD%Complete: 100
 * SDComment:   Quest support: 29678, 29679, 29774, 29785.
 * SDCategory:  The Wandering Isle
 * EndScriptData
 */

/**
 * ContentData
 * at_pool_of_reflection
 * npc_shu_pool
 * npc_shu_farmstead
 * npc_dafeng
 * npc_frightened_winds
 * EndContentData
 */

// Places, times and lines of the scenes: ProjectSkyfire's scripts of the
// island, which were made from recordings of the 5.4 servers.

#include "precompiled.h"
#include "wandering_isle.h"

/*######
## at_pool_of_reflection: 29678 Shu, the Spirit of Water
######*/

enum
{
    QUEST_SHU                   = 29678,
    NPC_CROSSING_ROCKS_CREDIT   = 57476,
};

struct at_pool_of_reflection : public AreaTriggerScript
{
    at_pool_of_reflection() : AreaTriggerScript("at_pool_of_reflection") {}

    bool OnTrigger(Player* pPlayer, AreaTriggerEntry const* /*pAt*/) override
    {
        if (NeedsIsleCredit(pPlayer, QUEST_SHU, NPC_CROSSING_ROCKS_CREDIT))
        {
            pPlayer->KilledMonsterCredit(NPC_CROSSING_ROCKS_CREDIT);
        }
        return false;
    }
};

/*######
## npc_shu_pool: 29679 A New Friend
## Shu lets a water spout rise somewhere in the pool, again and again
######*/

enum
{
    QUEST_A_NEW_FRIEND          = 29679,

    NPC_WATER_SPOUT             = 60488,
    NPC_AYSA_POOL               = 54975,
    NPC_WATER_SPOUT_CREDIT      = 55212,

    SPELL_SPOUT_WARNING         = 116695,
    SPELL_SPOUT_CAST            = 117063,
    SPELL_SPOUT_GEYSER          = 117057,

    SAY_AYSA_PRETTY_FUN         = -1860025,

    CUE_SHU_SPOUT               = 1,
    CUE_SHU_CAST                = 2,
    CUE_SHU_BURST               = 3,
    CUE_SHU_JUMP                = 4,
    CUE_SHU_AGAIN               = 5,
};

static const SceneCue aSpoutCues[] =
{
    {    0, CUE_SHU_SPOUT },
    { 4000, CUE_SHU_CAST },
    { 4800, CUE_SHU_BURST },
    { 6000, CUE_SHU_JUMP },
    { 9000, CUE_SHU_AGAIN },
};

static const ScenePoint aSpouts[] =
{
    { 1125.67f, 2851.84f, 92.14f }, { 1100.08f, 2888.36f, 92.14f },
    { 1131.86f, 2852.78f, 92.14f }, { 1132.91f, 2864.38f, 92.14f },
    { 1123.70f, 2876.58f, 92.14f }, { 1118.22f, 2875.43f, 92.14f },
    { 1105.92f, 2853.43f, 92.14f }, { 1106.74f, 2879.54f, 92.14f },
    { 1113.27f, 2879.23f, 92.14f }, { 1109.56f, 2843.26f, 92.14f },
    { 1134.37f, 2858.65f, 92.14f }, { 1126.36f, 2881.01f, 92.14f },
};

static const ScenePoint aShuRocks[] =
{
    { 1111.13f, 2850.21f, 94.69f }, { 1100.83f, 2881.36f, 94.04f },
    { 1127.26f, 2859.80f, 97.28f }, { 1120.16f, 2882.66f, 96.35f },
};

struct npc_shu_pool : public CreatureScript
{
    npc_shu_pool() : CreatureScript("npc_shu_pool") {}

    struct npc_shu_poolAI : public isle_actorAI
    {
        explicit npc_shu_poolAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiRock(2), m_uiAysaTimer(0), m_uiCheckTimer(1000)
        {
        }

        uint32 m_uiRock;
        uint32 m_uiAysaTimer;
        uint32 m_uiCheckTimer;
        ObjectGuid m_spoutGuid;

        bool HasPlayers()
        {
            std::list<Player*> lPlayers = GetIslePlayers(m_creature, 1117.3f, 2868.5f, 92.0f, 60.0f, 30.0f);
            for (Player* pPlayer : lPlayers)
            {
                if (IsOnIsleQuest(pPlayer, QUEST_A_NEW_FRIEND))
                {
                    return true;
                }
            }
            return false;
        }

        void Burst()
        {
            Creature* pSpout = m_creature->GetMap()->GetCreature(m_spoutGuid);
            if (!pSpout)
            {
                return;
            }
            pSpout->RemoveAurasDueToSpell(SPELL_SPOUT_WARNING);
            pSpout->CastSpell(pSpout, SPELL_SPOUT_GEYSER, true);

            // The burst (116696) has a radius of 4 yards and throws straight up
            bool bThrown = false;
            std::list<Player*> lPlayers = GetIslePlayers(pSpout, pSpout->GetPositionX(),
                pSpout->GetPositionY(), pSpout->GetPositionZ(), 4.0f, 8.0f);
            for (Player* pPlayer : lPlayers)
            {
                pPlayer->KnockBackFrom(pSpout, 0.1f, 35.0f);
                if (NeedsIsleCredit(pPlayer, QUEST_A_NEW_FRIEND, NPC_WATER_SPOUT_CREDIT))
                {
                    pPlayer->KilledMonsterCredit(NPC_WATER_SPOUT_CREDIT);
                    bThrown = true;
                }
            }

            if (bThrown && !m_uiAysaTimer)
            {
                if (Creature* pAysa = GetClosestCreatureWithEntry(m_creature, NPC_AYSA_POOL, 80.0f))
                {
                    DoScriptText(SAY_AYSA_PRETTY_FUN, pAysa);
                    m_uiAysaTimer = 60000;
                }
            }
        }

        void DoCue(uint32 uiAction) override
        {
            switch (uiAction)
            {
                case CUE_SHU_SPOUT:
                {
                    ScenePoint const& at = aSpouts[urand(0, countof(aSpouts) - 1)];
                    if (Creature* pSpout = m_creature->SummonCreature(NPC_WATER_SPOUT,
                            at.fX, at.fY, at.fZ, 0.0f, TEMPSPAWN_TIMED_OR_DEAD_DESPAWN, 8000))
                    {
                        m_spoutGuid = pSpout->GetObjectGuid();
                        pSpout->CastSpell(pSpout, SPELL_SPOUT_WARNING, true);
                        m_creature->SetFacingToObject(pSpout);
                    }
                    break;
                }
                case CUE_SHU_CAST:
                    m_creature->CastSpell(m_creature, SPELL_SPOUT_CAST, true);
                    break;
                case CUE_SHU_BURST:
                    Burst();
                    break;
                case CUE_SHU_JUMP:
                {
                    m_uiRock = (m_uiRock + urand(1, countof(aShuRocks) - 1)) % countof(aShuRocks);
                    ScenePoint const& to = aShuRocks[m_uiRock];
                    m_creature->GetMotionMaster()->MoveJump(to.fX, to.fY, to.fZ, 15.0f, 6.0f);
                    break;
                }
                case CUE_SHU_AGAIN:
                    StopScene();
                    break;
            }
        }

        void UpdateActor(uint32 uiDiff) override
        {
            m_uiAysaTimer -= std::min(m_uiAysaTimer, uiDiff);
            if (IsInScene())
            {
                return;
            }
            if (m_uiCheckTimer > uiDiff)
            {
                m_uiCheckTimer -= uiDiff;
                return;
            }
            m_uiCheckTimer = 500;
            if (HasPlayers())
            {
                StartScene(aSpoutCues, countof(aSpoutCues));
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_shu_poolAI(pCreature);
    }
};

/*######
## npc_shu_farmstead: 29774 Not In the Face!
## Shu goes over to Wugou and wakes him with a splash of water
######*/

enum
{
    QUEST_NOT_IN_THE_FACE       = 29774,

    NPC_WUGOU                   = 55539,
    NPC_SPOKEN_TO_SHU_CREDIT    = 55548,
    NPC_WUGOU_AWAKE_CREDIT      = 55547,

    SPELL_SHU_SPLASH            = 118027,
    SPELL_SHU_LAUGH             = 118035,
    SPELL_WUGOU_SPLASHED        = 118034,
    SPELL_WUGOU_SLEEP           = 107022,

    CUE_FARM_WALK               = 1,
    CUE_FARM_SPLASH             = 2,
    CUE_FARM_WAKE               = 3,
    CUE_FARM_CREDIT             = 4,
    CUE_FARM_ROAR               = 5,
    CUE_FARM_LAUGH              = 6,
    CUE_FARM_GO_HOME            = 7,
    CUE_FARM_HOME               = 8,
};

static const SceneCue aFarmCues[] =
{
    {  1623, CUE_FARM_WALK },
    { 10062, CUE_FARM_SPLASH },
    { 15133, CUE_FARM_WAKE },
    { 15367, CUE_FARM_CREDIT },
    { 16162, CUE_FARM_ROAR },
    { 16958, CUE_FARM_LAUGH },
    { 30000, CUE_FARM_GO_HOME },
    { 39000, CUE_FARM_HOME },
};

static const ScenePoint aFarmRoute[] =
{
    { 661.73f, 3133.72f, 88.82f }, { 655.54f, 3129.22f, 89.53f },
    { 648.65f, 3124.19f, 90.41f }, { 638.93f, 3120.20f, 89.72f },
    { 632.59f, 3120.97f, 88.96f }, { 626.75f, 3122.76f, 88.40f },
    { 623.25f, 3125.77f, 88.12f }, { 620.50f, 3134.77f, 88.12f },
    { 621.75f, 3140.77f, 87.84f },
};

struct npc_shu_farmstead : public CreatureScript
{
    npc_shu_farmstead() : CreatureScript("npc_shu_farmstead") {}

    struct npc_shu_farmsteadAI : public isle_actorAI
    {
        explicit npc_shu_farmsteadAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiCheckTimer(1000)
        {
        }

        uint32 m_uiCheckTimer;

        Creature* GetWugou()
        {
            return GetClosestCreatureWithEntry(m_creature, NPC_WUGOU, 60.0f);
        }

        // For everybody who has asked Shu, also those who came a little late
        static bool IsWaiting(Player* pPlayer)
        {
            return NeedsIsleCredit(pPlayer, QUEST_NOT_IN_THE_FACE, NPC_WUGOU_AWAKE_CREDIT) &&
                   !NeedsIsleCredit(pPlayer, QUEST_NOT_IN_THE_FACE, NPC_SPOKEN_TO_SHU_CREDIT);
        }

        void DoCue(uint32 uiAction) override
        {
            Creature* pWugou = GetWugou();
            switch (uiAction)
            {
                case CUE_FARM_WALK:
                    MoveAlongPoints(m_creature, aFarmRoute, countof(aFarmRoute), 8.0f);
                    break;
                case CUE_FARM_SPLASH:
                    if (pWugou)
                    {
                        m_creature->SetFacingToObject(pWugou);
                        m_creature->CastSpell(pWugou, SPELL_SHU_SPLASH, true);
                    }
                    break;
                case CUE_FARM_WAKE:
                    if (pWugou)
                    {
                        pWugou->RemoveAurasDueToSpell(SPELL_WUGOU_SLEEP);
                        pWugou->CastSpell(pWugou, SPELL_WUGOU_SPLASHED, true);
                    }
                    break;
                case CUE_FARM_CREDIT:
                {
                    std::list<Player*> lPlayers = GetIslePlayers(m_creature, m_creature->GetPositionX(),
                        m_creature->GetPositionY(), m_creature->GetPositionZ(), 60.0f, 15.0f);
                    for (Player* pPlayer : lPlayers)
                    {
                        if (IsWaiting(pPlayer))
                        {
                            pPlayer->KilledMonsterCredit(NPC_WUGOU_AWAKE_CREDIT);
                        }
                    }
                    break;
                }
                case CUE_FARM_ROAR:
                    if (pWugou)
                    {
                        pWugou->HandleEmoteCommand(EMOTE_ONESHOT_ROAR);
                    }
                    break;
                case CUE_FARM_LAUGH:
                    m_creature->CastSpell(m_creature, SPELL_SHU_LAUGH, true);
                    break;
                case CUE_FARM_GO_HOME:
                {
                    if (pWugou)
                    {
                        pWugou->CastSpell(pWugou, SPELL_WUGOU_SLEEP, true);
                    }
                    ScenePoint aBack[countof(aFarmRoute)];
                    std::reverse_copy(aFarmRoute, aFarmRoute + countof(aFarmRoute), aBack);
                    m_creature->GetRespawnCoord(aBack[0].fX, aBack[0].fY, aBack[0].fZ);
                    std::rotate(aBack, aBack + 1, aBack + countof(aBack));
                    MoveAlongPoints(m_creature, aBack, countof(aBack), 8.0f);
                    break;
                }
                case CUE_FARM_HOME:
                {
                    float fX, fY, fZ, fO;
                    m_creature->GetRespawnCoord(fX, fY, fZ, &fO);
                    m_creature->SetFacingTo(fO);
                    break;
                }
            }
        }

        void UpdateActor(uint32 uiDiff) override
        {
            if (IsInScene())
            {
                return;
            }
            if (m_uiCheckTimer > uiDiff)
            {
                m_uiCheckTimer -= uiDiff;
                return;
            }
            m_uiCheckTimer = 500;

            std::list<Player*> lPlayers = GetIslePlayers(m_creature, m_creature->GetPositionX(),
                m_creature->GetPositionY(), m_creature->GetPositionZ(), 40.0f, 15.0f);
            for (Player* pPlayer : lPlayers)
            {
                if (IsWaiting(pPlayer))
                {
                    StartScene(aFarmCues, countof(aFarmCues));
                    return;
                }
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_shu_farmsteadAI(pCreature);
    }

    bool OnGossipHello(Player* pPlayer, Creature* pCreature) override
    {
        if (!NeedsIsleCredit(pPlayer, QUEST_NOT_IN_THE_FACE, NPC_SPOKEN_TO_SHU_CREDIT))
        {
            return false;
        }

        pPlayer->ADD_GOSSIP_ITEM(GOSSIP_ICON_CHAT, "Shu, can you wake up Wugou for me?",
                                 GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 1);
        pPlayer->SEND_GOSSIP_MENU(pPlayer->GetGossipTextId(pCreature),
                                  pCreature->GetObjectGuid());
        return true;
    }

    // The scene begins as soon as Shu sees somebody who has asked
    bool OnGossipSelect(Player* pPlayer, Creature* /*pCreature*/,
                        uint32 /*uiSender*/, uint32 uiAction) override
    {
        pPlayer->CLOSE_GOSSIP_MENU();
        if (uiAction == GOSSIP_ACTION_INFO_DEF + 1 &&
            NeedsIsleCredit(pPlayer, QUEST_NOT_IN_THE_FACE, NPC_SPOKEN_TO_SHU_CREDIT))
        {
            pPlayer->KilledMonsterCredit(NPC_SPOKEN_TO_SHU_CREDIT);
        }
        return true;
    }
};

/*######
## 29785 Dafeng, the Spirit of Air
######*/

enum
{
    QUEST_DAFENG                = 29785,

    NPC_AYSA_DAFENG             = 55595,
    NPC_AIR_CHAMBER_CREDIT      = 55666,

    SPELL_WINDS                 = 104333,
    SPELL_WINDS_CALM            = 105678,

    SAY_AYSA_DAFENG             = -1860026,

    WINDS_HALF_CYCLE            = 10850,

    CUE_DAFENG_AYSA             = 1,
    CUE_DAFENG_END              = 2,
};

static const SceneCue aDafengCues[] =
{
    {  1800, CUE_DAFENG_AYSA },
    { 15000, CUE_DAFENG_END },
};

struct npc_dafeng : public CreatureScript
{
    npc_dafeng() : CreatureScript("npc_dafeng") {}

    struct npc_dafengAI : public isle_actorAI
    {
        explicit npc_dafengAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiCheckTimer(500)
        {
        }

        uint32 m_uiCheckTimer;

        void DoCue(uint32 uiAction) override
        {
            if (uiAction == CUE_DAFENG_AYSA)
            {
                if (Creature* pAysa = GetClosestCreatureWithEntry(m_creature, NPC_AYSA_DAFENG, 10.0f))
                {
                    DoScriptText(SAY_AYSA_DAFENG, pAysa);
                }
            }
        }

        void UpdateActor(uint32 uiDiff) override
        {
            if (m_uiCheckTimer > uiDiff)
            {
                m_uiCheckTimer -= uiDiff;
                return;
            }
            m_uiCheckTimer = 500;

            if (CreditIslePlayers(m_creature, QUEST_DAFENG, NPC_AIR_CHAMBER_CREDIT, 9.0f, 4.0f) &&
                !IsInScene())
            {
                StartScene(aDafengCues, countof(aDafengCues));
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_dafengAI(pCreature);
    }
};

// The two halls before him: the winds blow for 10.85 seconds, then rest as long
struct npc_frightened_winds : public CreatureScript
{
    npc_frightened_winds() : CreatureScript("npc_frightened_winds") {}

    struct npc_frightened_windsAI : public isle_actorAI
    {
        explicit npc_frightened_windsAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiHitTimer(1000)
        {
        }

        uint32 m_uiHitTimer;

        void UpdateActor(uint32 uiDiff) override
        {
            // Both halls keep the same time
            bool bCalm = (GameTime::GetGameTimeMS() / WINDS_HALF_CYCLE) % 2 != 0;
            uint32 uiAura = bCalm ? SPELL_WINDS_CALM : SPELL_WINDS;
            if (!m_creature->HasAura(uiAura))
            {
                m_creature->RemoveAurasDueToSpell(bCalm ? SPELL_WINDS : SPELL_WINDS_CALM);
                m_creature->CastSpell(m_creature, uiAura, true);
                m_uiHitTimer = 1000;
            }

            if (bCalm)
            {
                return;
            }
            if (m_uiHitTimer > uiDiff)
            {
                m_uiHitTimer -= uiDiff;
                return;
            }
            m_uiHitTimer = 1000;

            // 104332: 23% of the health within 28 yards, not behind the walls
            std::list<Player*> lPlayers = GetIslePlayers(m_creature, m_creature->GetPositionX(),
                m_creature->GetPositionY(), m_creature->GetPositionZ(), 28.0f, 4.0f);
            for (Player* pPlayer : lPlayers)
            {
                if (!pPlayer->isGameMaster() && m_creature->IsWithinLOSInMap(pPlayer))
                {
                    m_creature->DealDamage(pPlayer, pPlayer->GetMaxHealth() * 23 / 100, nullptr,
                        DIRECT_DAMAGE, SPELL_SCHOOL_MASK_NATURE, nullptr, false);
                }
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_frightened_windsAI(pCreature);
    }
};

void AddSC_wandering_isle_spirits()
{
    Script* s;

    s = new at_pool_of_reflection();
    s->RegisterSelf();
    s = new npc_shu_pool();
    s->RegisterSelf();
    s = new npc_shu_farmstead();
    s->RegisterSelf();
    s = new npc_dafeng();
    s->RegisterSelf();
    s = new npc_frightened_winds();
    s->RegisterSelf();
}
