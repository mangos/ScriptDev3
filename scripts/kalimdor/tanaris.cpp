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
 * SDName:      Tanaris
 * SD%Complete: 80
 * SDComment:   Quest support: 648, 1560, 2954, 4005, 10277.
 * SDCategory:  Tanaris
 * EndScriptData
 */

/**
 * ContentData
 * mob_aquementas
 * npc_custodian_of_time
 * npc_oox17tn
 * npc_stone_watcher_of_norgannon
 * npc_tooga
 * EndContentData
 */

#include "precompiled.h"
#include "escort_ai.h"
#include "follower_ai.h"
#include "TemporarySummon.h"
#include "movement/MoveSpline.h"
#include "movement/MoveSplineInit.h"

/*######
## mob_aquementas
######*/

enum
{
    AGGRO_YELL_AQUE         = -1000168,

    SPELL_AQUA_JET          = 13586,
    SPELL_FROST_SHOCK       = 15089,

    ITEM_SILVER_TOTEM       = 11522,
    ITEM_BOOK_AQUOR         = 11169,
    ITEM_SILVERY_CLAWS      = 11172,
    ITEM_IRONTREE_HEART     = 11173,

    FACTION_FRIENDLY        = 35,
    FACTION_ELEMENTAL       = 91,
};

struct mob_aquementas : public CreatureScript
{
    mob_aquementas() : CreatureScript("mob_aquementas") {}

    struct mob_aquementasAI : public ScriptedAI
    {
        mob_aquementasAI(Creature* pCreature) : ScriptedAI(pCreature) {}

        uint32 m_uiSwitchFactionTimer;
        uint32 m_uiFrostShockTimer;
        uint32 m_uiAquaJetTimer;

        void Reset() override
        {
            m_uiSwitchFactionTimer = 10000;
            m_uiAquaJetTimer = 5000;
            m_uiFrostShockTimer = 1000;

            m_creature->setFaction(FACTION_FRIENDLY);           // TODO: Either do this way, or might require a DB change
        }

        void SendItem(Player* pReceiver)
        {
            if (pReceiver->HasItemCount(ITEM_BOOK_AQUOR, 1) &&
                pReceiver->HasItemCount(ITEM_SILVERY_CLAWS, 11) &&
                pReceiver->HasItemCount(ITEM_IRONTREE_HEART, 1) &&
                !pReceiver->HasItemCount(ITEM_SILVER_TOTEM, 1))
            {
                if (Item* pItem = pReceiver->StoreNewItemInInventorySlot(ITEM_SILVER_TOTEM, 1))
                {
                    pReceiver->SendNewItem(pItem, 1, true, false);
                }
            }
        }

        void Aggro(Unit* pWho) override
        {
            DoScriptText(AGGRO_YELL_AQUE, m_creature, pWho);

            Player* pInvokedPlayer = pWho->GetCharmerOrOwnerPlayerOrPlayerItself();
            if (pInvokedPlayer)
            {
                SendItem(pInvokedPlayer);
            }
        }

        void UpdateAI(const uint32 uiDiff) override
        {
            if (m_uiSwitchFactionTimer)
            {
                if (m_uiSwitchFactionTimer <= uiDiff)
                {
                    m_creature->setFaction(FACTION_ELEMENTAL);
                    m_uiSwitchFactionTimer = 0;
                }
                else
                {
                    m_uiSwitchFactionTimer -= uiDiff;
                }
            }

            if (!m_creature->SelectHostileTarget() || !m_creature->getVictim())
            {
                return;
            }

            if (m_uiFrostShockTimer < uiDiff)
            {
                DoCastSpellIfCan(m_creature->getVictim(), SPELL_FROST_SHOCK);
                m_uiFrostShockTimer = 15000;
            }
            else
            {
                m_uiFrostShockTimer -= uiDiff;
            }

            if (m_uiAquaJetTimer < uiDiff)
            {
                DoCastSpellIfCan(m_creature, SPELL_AQUA_JET);
                m_uiAquaJetTimer = 15000;
            }
            else
            {
                m_uiAquaJetTimer -= uiDiff;
            }

            DoMeleeAttackIfReady();
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new mob_aquementasAI(pCreature);
    }
};

#if defined(TBC) || defined (WOTLK) || defined (CATA) || defined(MISTS)
/*######
## npc_custodian_of_time
######*/

enum
{
    WHISPER_CUSTODIAN_1         = -1000217,
    WHISPER_CUSTODIAN_2         = -1000218,
    WHISPER_CUSTODIAN_3         = -1000219,
    WHISPER_CUSTODIAN_4         = -1000220,
    WHISPER_CUSTODIAN_5         = -1000221,
    WHISPER_CUSTODIAN_6         = -1000222,
    WHISPER_CUSTODIAN_7         = -1000223,
    WHISPER_CUSTODIAN_8         = -1000224,
    WHISPER_CUSTODIAN_9         = -1000225,
    WHISPER_CUSTODIAN_10        = -1000226,
    WHISPER_CUSTODIAN_11        = -1000227,
    WHISPER_CUSTODIAN_12        = -1000228,
    WHISPER_CUSTODIAN_13        = -1000229,
    WHISPER_CUSTODIAN_14        = -1000230,

    SPELL_CUSTODIAN_OF_TIME     = 34877,
    SPELL_QID_10277             = 34883,

    QUEST_ID_CAVERNS_OF_TIME    = 10277,

    POINT_TOUR_START            = 0,                        // where she is summoned
    POINT_TOUR_END              = 26,

    // What she does besides talking
    TOUR_ACTION_NONE            = 0,
    TOUR_ACTION_FACE_PLAYER     = 1,
    TOUR_ACTION_FACE_ANGLE      = 2,
    TOUR_ACTION_WALK_ON         = 3,
    TOUR_ACTION_CREDIT          = 4,
    TOUR_ACTION_LEAVE           = 5,
};

struct CustodianTourPoint
{
    float fX, fY, fZ;
};

// Point 1 is the first entry; places as in the CMaNGOS TBC database
static const CustodianTourPoint aCustodianPath[POINT_TOUR_END] =
{
    { -8383.02f, -4244.39f, -206.64f },
    { -8401.54f, -4229.18f, -206.69f },
    { -8431.32f, -4205.24f, -209.30f },
    { -8446.20f, -4199.22f, -211.24f },                     // 4: Old Hillsbrad
    { -8458.11f, -4211.28f, -213.50f },
    { -8474.04f, -4211.07f, -214.74f },
    { -8496.17f, -4213.95f, -214.26f },
    { -8535.09f, -4218.92f, -212.53f },
    { -8570.05f, -4231.13f, -211.27f },
    { -8598.16f, -4247.17f, -210.47f },
    { -8627.35f, -4268.63f, -210.48f },                     // 11: The Black Morass
    { -8621.25f, -4292.46f, -210.91f },
    { -8607.38f, -4337.51f, -212.13f },                     // 13: the collapsing timeway
    { -8577.15f, -4359.43f, -214.55f },
    { -8561.28f, -4380.34f, -215.38f },
    { -8540.86f, -4399.46f, -216.25f },
    { -8523.85f, -4407.74f, -216.45f },                     // 17: about the ranking
    { -8488.36f, -4429.71f, -215.94f },
    { -8443.82f, -4427.04f, -213.42f },
    { -8409.72f, -4412.88f, -211.17f },
    { -8379.64f, -4393.75f, -208.47f },
    { -8359.08f, -4369.81f, -208.17f },
    { -8358.58f, -4360.84f, -208.15f },                     // 23: Mount Hyjal
    { -8363.00f, -4342.10f, -208.68f },
    { -8367.57f, -4306.75f, -209.52f },
    { -8374.00f, -4286.13f, -208.73f },                     // 26: back at Andormu
};

struct CustodianTourStep
{
    uint32 uiPoint;                                         // the stop it belongs to
    uint32 uiTime;                                          // milliseconds after the arrival there
    int32 iText;
    uint32 uiEmote;
    uint32 uiAction;
    float fAngle;
};

static const CustodianTourStep aCustodianSteps[] =
{
    { POINT_TOUR_START, 0,     WHISPER_CUSTODIAN_1,  EMOTE_ONESHOT_TALK,  TOUR_ACTION_NONE,        0.0f },
    { POINT_TOUR_START, 11000, WHISPER_CUSTODIAN_2,  EMOTE_ONESHOT_TALK,  TOUR_ACTION_NONE,        0.0f },
    { POINT_TOUR_START, 26000, WHISPER_CUSTODIAN_3,  EMOTE_ONESHOT_TALK,  TOUR_ACTION_NONE,        0.0f },
    { POINT_TOUR_START, 38000, WHISPER_CUSTODIAN_4,  EMOTE_ONESHOT_YES,   TOUR_ACTION_NONE,        0.0f },
    { POINT_TOUR_START, 39000, 0,                    0,                   TOUR_ACTION_WALK_ON,     0.0f },

    { 4,                0,     0,                    0,                   TOUR_ACTION_FACE_PLAYER, 0.0f },
    { 4,                2000,  WHISPER_CUSTODIAN_5,  EMOTE_ONESHOT_TALK,  TOUR_ACTION_NONE,        0.0f },
    { 4,                11000, WHISPER_CUSTODIAN_6,  EMOTE_ONESHOT_TALK,  TOUR_ACTION_NONE,        0.0f },
    { 4,                26000, WHISPER_CUSTODIAN_7,  EMOTE_ONESHOT_TALK,  TOUR_ACTION_NONE,        0.0f },
    { 4,                40000, 0,                    0,                   TOUR_ACTION_FACE_ANGLE,  1.466f },
    { 4,                41000, WHISPER_CUSTODIAN_8,  EMOTE_ONESHOT_TALK,  TOUR_ACTION_NONE,        0.0f },
    { 4,                47000, 0,                    EMOTE_ONESHOT_POINT, TOUR_ACTION_NONE,        0.0f },
    { 4,                54000, WHISPER_CUSTODIAN_9,  EMOTE_ONESHOT_POINT, TOUR_ACTION_NONE,        0.0f },
    { 4,                59000, 0,                    0,                   TOUR_ACTION_FACE_PLAYER, 0.0f },
    { 4,                60000, 0,                    EMOTE_ONESHOT_TALK,  TOUR_ACTION_NONE,        0.0f },
    { 4,                75000, WHISPER_CUSTODIAN_4,  EMOTE_ONESHOT_YES,   TOUR_ACTION_NONE,        0.0f },
    { 4,                80000, 0,                    0,                   TOUR_ACTION_WALK_ON,     0.0f },

    { 11,               0,     0,                    EMOTE_ONESHOT_POINT, TOUR_ACTION_FACE_ANGLE,  2.583f },
    { 11,               1000,  0,                    0,                   TOUR_ACTION_FACE_PLAYER, 0.0f },
    { 11,               2000,  WHISPER_CUSTODIAN_10, EMOTE_ONESHOT_TALK,  TOUR_ACTION_NONE,        0.0f },
    { 11,               23000, WHISPER_CUSTODIAN_4,  EMOTE_ONESHOT_YES,   TOUR_ACTION_NONE,        0.0f },
    { 11,               29000, 0,                    0,                   TOUR_ACTION_WALK_ON,     0.0f },

    { 13,               0,     0,                    0,                   TOUR_ACTION_FACE_PLAYER, 0.0f },
    { 13,               1000,  WHISPER_CUSTODIAN_11, EMOTE_ONESHOT_TALK,  TOUR_ACTION_NONE,        0.0f },
    { 13,               4000,  0,                    EMOTE_ONESHOT_TALK,  TOUR_ACTION_NONE,        0.0f },
    { 13,               10000, 0,                    0,                   TOUR_ACTION_WALK_ON,     0.0f },

    { 17,               0,     0,                    0,                   TOUR_ACTION_FACE_PLAYER, 0.0f },
    { 17,               1000,  WHISPER_CUSTODIAN_12, EMOTE_ONESHOT_TALK,  TOUR_ACTION_NONE,        0.0f },
    { 17,               22000, WHISPER_CUSTODIAN_4,  EMOTE_ONESHOT_YES,   TOUR_ACTION_NONE,        0.0f },
    { 17,               27000, 0,                    0,                   TOUR_ACTION_WALK_ON,     0.0f },

    { 23,               0,     0,                    0,                   TOUR_ACTION_FACE_ANGLE,  0.192f },
    { 23,               1000,  WHISPER_CUSTODIAN_13, EMOTE_ONESHOT_POINT, TOUR_ACTION_NONE,        0.0f },
    { 23,               22000, WHISPER_CUSTODIAN_4,  EMOTE_ONESHOT_YES,   TOUR_ACTION_NONE,        0.0f },
    { 23,               26000, 0,                    0,                   TOUR_ACTION_WALK_ON,     0.0f },

    { POINT_TOUR_END,   0,     0,                    0,                   TOUR_ACTION_FACE_PLAYER, 0.0f },
    { POINT_TOUR_END,   1000,  WHISPER_CUSTODIAN_14, EMOTE_ONESHOT_TALK,  TOUR_ACTION_CREDIT,      0.0f },
    { POINT_TOUR_END,   7000,  0,                    0,                   TOUR_ACTION_LEAVE,       0.0f },
};

static const uint32 CUSTODIAN_STEP_COUNT = sizeof(aCustodianSteps) / sizeof(aCustodianSteps[0]);
static const float CUSTODIAN_START_RADIUS = 10.0f;
static const float CUSTODIAN_LOST_RADIUS = 100.0f;

struct npc_custodian_of_time : public CreatureScript
{
    npc_custodian_of_time() : CreatureScript("npc_custodian_of_time") {}

    struct npc_custodian_of_timeAI : public ScriptedAI
    {
        npc_custodian_of_timeAI(Creature* pCreature) : ScriptedAI(pCreature),
            m_uiPoint(POINT_TOUR_START),
            m_uiStep(0),
            m_uiStopTimer(0),
            m_uiPlayerCheckTimer(1000),
            m_bIsWalking(false)
        {
        }

        ObjectGuid m_playerGuid;

        uint32 m_uiPoint;                                   // last point reached, or the next one while walking
        uint32 m_uiStep;
        uint32 m_uiStopTimer;
        uint32 m_uiPlayerCheckTimer;
        bool m_bIsWalking;

        void Reset() override {}
        void AttackStart(Unit* /*pWho*/) override {}

        void MoveInLineOfSight(Unit* pWho) override
        {
            if (m_playerGuid || pWho->GetTypeId() != TYPEID_PLAYER)
            {
                return;
            }

            // Every player has a guide of their own
            if (m_creature->IsTemporarySummon())
            {
                ObjectGuid const& summonerGuid = static_cast<TemporarySummon*>(m_creature)->GetSummonerGuid();
                if (summonerGuid.IsPlayer() && summonerGuid != pWho->GetObjectGuid())
                {
                    return;
                }
            }

            if (pWho->HasAura(SPELL_CUSTODIAN_OF_TIME) && IsOnTour(static_cast<Player*>(pWho)) && InReach(*m_creature, *pWho, CUSTODIAN_START_RADIUS))
            {
                m_playerGuid = pWho->GetObjectGuid();

                // No strolling around while she talks
                m_creature->GetMotionMaster()->Clear(false, true);
                m_creature->GetMotionMaster()->MoveIdle();
                m_creature->StopMoving();
                m_creature->SetWalk(true);
            }
        }

        void UpdateAI(const uint32 uiDiff) override
        {
            if (!m_playerGuid)
            {
                return;
            }

            Player* pPlayer = m_creature->GetMap()->GetPlayer(m_playerGuid);

            if (m_uiPlayerCheckTimer <= uiDiff)
            {
                // The credit is the last thing but one, so afterwards the quest is not looked at any more
                const bool bIsCredited = m_uiStep + 1 >= CUSTODIAN_STEP_COUNT;
                if (!pPlayer || !InReach(*m_creature, *pPlayer, CUSTODIAN_LOST_RADIUS) || (!bIsCredited && !IsOnTour(pPlayer)))
                {
                    m_creature->ForcedDespawn();
                    return;
                }
                m_uiPlayerCheckTimer = 1000;
            }
            else
            {
                m_uiPlayerCheckTimer -= uiDiff;
            }

            if (m_bIsWalking)
            {
                if (!m_creature->movespline->Finalized())
                {
                    return;
                }

                m_bIsWalking = false;
                m_uiStopTimer = 0;

                // Nothing to do here
                if (m_uiStep >= CUSTODIAN_STEP_COUNT || aCustodianSteps[m_uiStep].uiPoint != m_uiPoint)
                {
                    WalkOn();
                    return;
                }
            }
            else
            {
                m_uiStopTimer += uiDiff;
            }

            while (!m_bIsWalking && m_uiStep < CUSTODIAN_STEP_COUNT && m_uiStopTimer >= aCustodianSteps[m_uiStep].uiTime)
            {
                if (!DoStep(aCustodianSteps[m_uiStep++], pPlayer))
                {
                    return;
                }
            }
        }

    private:
        static bool IsOnTour(Player* pPlayer)
        {
            return pPlayer->GetQuestStatus(QUEST_ID_CAVERNS_OF_TIME) == QUEST_STATUS_INCOMPLETE;
        }

        void WalkOn()
        {
            if (m_uiPoint >= POINT_TOUR_END)
            {
                return;
            }

            CustodianTourPoint const& next = aCustodianPath[m_uiPoint++];
            m_bIsWalking = true;

            // MovePoint always runs, and the players could not keep up
            Movement::MoveSplineInit init(*m_creature);
            init.MoveTo(next.fX, next.fY, next.fZ, true);
            init.SetWalk(true);
            init.Launch();
        }

        // Returns false when she has left
        bool DoStep(CustodianTourStep const& step, Player* pPlayer)
        {
            if (step.uiAction == TOUR_ACTION_LEAVE)
            {
                m_creature->ForcedDespawn();
                return false;
            }

            if (step.uiAction == TOUR_ACTION_FACE_ANGLE)
            {
                m_creature->SetFacingTo(step.fAngle);
            }
            else if (step.uiAction == TOUR_ACTION_FACE_PLAYER && pPlayer)
            {
                m_creature->SetFacingToObject(pPlayer);
            }

            if (step.iText && pPlayer)
            {
                DoScriptText(step.iText, m_creature, pPlayer);
            }

            if (step.uiEmote)
            {
                m_creature->HandleEmote(step.uiEmote);
            }

            if (step.uiAction == TOUR_ACTION_CREDIT && pPlayer)
            {
                m_creature->CastSpell(pPlayer, SPELL_QID_10277, true);
            }
            else if (step.uiAction == TOUR_ACTION_WALK_ON)
            {
                WalkOn();
            }

            return true;
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_custodian_of_timeAI(pCreature);
    }
};
#endif

/*######
## npc_oox17tn
######*/

enum
{
    SAY_OOX_START           = -1000287,
    SAY_OOX_AGGRO1          = -1000288,
    SAY_OOX_AGGRO2          = -1000289,
    SAY_OOX_AMBUSH          = -1000290,
    SAY_OOX17_AMBUSH_REPLY  = -1000291,
    SAY_OOX_END             = -1000292,

    QUEST_RESCUE_OOX_17TN   = 648,

    NPC_SCORPION            = 7803,
    NPC_SCOFFLAW            = 7805,
    NPC_SHADOW_MAGE         = 5617
};

struct npc_oox17tn : public CreatureScript
{
    npc_oox17tn() : CreatureScript("npc_oox17tn") {}

    struct npc_oox17tnAI : public npc_escortAI
    {
        npc_oox17tnAI(Creature* pCreature) : npc_escortAI(pCreature) {}

        void WaypointReached(uint32 i) override
        {
            Player* pPlayer = GetPlayerForEscort();

            if (!pPlayer)
            {
                return;
            }

            switch (i)
            {
                // 1. Ambush: 3 scorpions
                case 22:
                    DoScriptText(SAY_OOX_AMBUSH, m_creature);
                    m_creature->SummonCreature(NPC_SCORPION, -8340.70f, -4448.17f, 9.17f, 3.10f, TEMPSPAWN_CORPSE_TIMED_DESPAWN, 30000);
                    m_creature->SummonCreature(NPC_SCORPION, -8343.18f, -4444.35f, 9.44f, 2.35f, TEMPSPAWN_CORPSE_TIMED_DESPAWN, 30000);
                    m_creature->SummonCreature(NPC_SCORPION, -8348.70f, -4457.80f, 9.58f, 2.02f, TEMPSPAWN_CORPSE_TIMED_DESPAWN, 30000);
                    break;
                // 2. Ambush: 2 Rogues & 1 Shadow Mage
                case 28:
                    DoScriptText(SAY_OOX_AMBUSH, m_creature);

                    m_creature->SummonCreature(NPC_SCOFFLAW, -7488.02f, -4786.56f, 10.67f, 3.74f, TEMPSPAWN_CORPSE_TIMED_DESPAWN, 10000);
                    m_creature->SummonCreature(NPC_SHADOW_MAGE, -7486.41f, -4791.55f, 10.54f, 3.26f, TEMPSPAWN_CORPSE_TIMED_DESPAWN, 30000);

                    if (Creature* pCreature = m_creature->SummonCreature(NPC_SCOFFLAW, -7488.47f, -4800.77f, 9.77f, 2.50f, TEMPSPAWN_CORPSE_TIMED_DESPAWN, 30000))
                    {
                        DoScriptText(SAY_OOX17_AMBUSH_REPLY, pCreature);
                    }

                    break;
                case 34:
                    DoScriptText(SAY_OOX_END, m_creature);
                    // Award quest credit
                    pPlayer->GroupEventHappens(QUEST_RESCUE_OOX_17TN, m_creature);
                    break;
            }
        }

        void Aggro(Unit* /*who*/) override
        {
            // For an small probability he say something when it aggros
            switch (urand(0, 9))
            {
                case 0:
                    DoScriptText(SAY_OOX_AGGRO1, m_creature);
                    break;
                case 1:
                    DoScriptText(SAY_OOX_AGGRO2, m_creature);
                    break;
            }
        }

        void JustSummoned(Creature* summoned) override
        {
            summoned->AI()->AttackStart(m_creature);
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_oox17tnAI(pCreature);
    }

    bool OnQuestAccept(Player* pPlayer, Creature* pCreature, const Quest* pQuest) override
    {
        if (pQuest->GetQuestId() == QUEST_RESCUE_OOX_17TN)
        {
            DoScriptText(SAY_OOX_START, pCreature);

            pCreature->SetStandState(UNIT_STAND_STATE_STAND);

            if (pPlayer->GetTeam() == ALLIANCE)
            {
                pCreature->SetFactionTemporary(FACTION_ESCORT_A_PASSIVE, TEMPFACTION_RESTORE_RESPAWN);
            }

            if (pPlayer->GetTeam() == HORDE)
            {
                pCreature->SetFactionTemporary(FACTION_ESCORT_H_PASSIVE, TEMPFACTION_RESTORE_RESPAWN);
            }

            if (npc_oox17tnAI* pEscortAI = dynamic_cast<npc_oox17tnAI*>(pCreature->AI()))
            {
                pEscortAI->Start(false, pPlayer, pQuest);
            }
        }
        return true;
    }
};

/** ######
 *  ## npc_stone_watcher_of_norgannon
 *  ######*/
//TODO localise
#define GOSSIP_ITEM_NORGANNON_1     "What function do you serve?"
#define GOSSIP_ITEM_NORGANNON_2     "What are the Plates of Uldum?"
#define GOSSIP_ITEM_NORGANNON_3     "Where are the Plates of Uldum?"
#define GOSSIP_ITEM_NORGANNON_4     "Excuse me? We've been \"reschedueled for visitations\"? What does that mean?!"
#define GOSSIP_ITEM_NORGANNON_5     "So, what's inside Uldum?"
#define GOSSIP_ITEM_NORGANNON_6     "I will return when i have the Plates of Uldum."

struct npc_stone_watcher_of_norgannon : public CreatureScript
{
    npc_stone_watcher_of_norgannon() : CreatureScript("npc_stone_watcher_of_norgannon") {}

    bool OnGossipHello(Player* pPlayer, Creature* pCreature) override
    {
        if (pCreature->IsQuestGiver())
        {
            pPlayer->PrepareQuestMenu(pCreature->GetObjectGuid());
        }

        if (pPlayer->GetQuestStatus(2954) == QUEST_STATUS_INCOMPLETE)
        {
            pPlayer->ADD_GOSSIP_ITEM(GOSSIP_ICON_CHAT, GOSSIP_ITEM_NORGANNON_1, GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF);
        }

        pPlayer->SEND_GOSSIP_MENU(1674, pCreature->GetObjectGuid());

        return true;
    }

    bool OnGossipSelect(Player* pPlayer, Creature* pCreature, uint32 /*uiSender*/, uint32 uiAction) override
    {
        pPlayer->PlayerTalkClass->ClearMenus();
        switch (uiAction)
        {
            case GOSSIP_ACTION_INFO_DEF:
                pPlayer->ADD_GOSSIP_ITEM(GOSSIP_ICON_CHAT, GOSSIP_ITEM_NORGANNON_2, GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 1);
                pPlayer->SEND_GOSSIP_MENU(1675, pCreature->GetObjectGuid());
                break;
            case GOSSIP_ACTION_INFO_DEF + 1:
                pPlayer->ADD_GOSSIP_ITEM(GOSSIP_ICON_CHAT, GOSSIP_ITEM_NORGANNON_3, GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 2);
                pPlayer->SEND_GOSSIP_MENU(1676, pCreature->GetObjectGuid());
                break;
            case GOSSIP_ACTION_INFO_DEF + 2:
                pPlayer->ADD_GOSSIP_ITEM(GOSSIP_ICON_CHAT, GOSSIP_ITEM_NORGANNON_4, GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 3);
                pPlayer->SEND_GOSSIP_MENU(1677, pCreature->GetObjectGuid());
                break;
            case GOSSIP_ACTION_INFO_DEF + 3:
                pPlayer->ADD_GOSSIP_ITEM(GOSSIP_ICON_CHAT, GOSSIP_ITEM_NORGANNON_5, GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 4);
                pPlayer->SEND_GOSSIP_MENU(1678, pCreature->GetObjectGuid());
                break;
            case GOSSIP_ACTION_INFO_DEF + 4:
                pPlayer->ADD_GOSSIP_ITEM(GOSSIP_ICON_CHAT, GOSSIP_ITEM_NORGANNON_6, GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 5);
                pPlayer->SEND_GOSSIP_MENU(1679, pCreature->GetObjectGuid());
                break;
            case GOSSIP_ACTION_INFO_DEF + 5:
                pPlayer->CLOSE_GOSSIP_MENU();
                pPlayer->AreaExploredOrEventHappens(2954);
                break;
        }
        return true;
    }
};

/*####
# npc_tooga
####*/

enum
{
    SAY_TOOG_THIRST             = -1000391,
    SAY_TOOG_WORRIED            = -1000392,
    SAY_TOOG_POST_1             = -1000393,
    SAY_TORT_POST_2             = -1000394,
    SAY_TOOG_POST_3             = -1000395,
    SAY_TORT_POST_4             = -1000396,
    SAY_TOOG_POST_5             = -1000397,
    SAY_TORT_POST_6             = -1000398,

    QUEST_TOOGA                 = 1560,
    NPC_TORTA                   = 6015,

    POINT_ID_TO_WATER           = 1
};

const float m_afToWaterLoc[] = { -7032.664551f, -4906.199219f, -1.606446f};

struct npc_tooga : public CreatureScript
{
    npc_tooga() : CreatureScript("npc_tooga") {}

    struct npc_toogaAI : public FollowerAI
    {
        npc_toogaAI(Creature* pCreature) : FollowerAI(pCreature) {}

        uint32 m_uiCheckSpeechTimer;
        uint32 m_uiPostEventTimer;
        uint32 m_uiPhasePostEvent;

        Unit* pTorta;

        void Reset() override
        {
            m_uiCheckSpeechTimer = 2500;
            m_uiPostEventTimer = 1000;
            m_uiPhasePostEvent = 0;

            pTorta = nullptr;
        }

        void MoveInLineOfSight(Unit* pWho) override
        {
            FollowerAI::MoveInLineOfSight(pWho);

            if (!m_creature->getVictim() && !HasFollowState(STATE_FOLLOW_COMPLETE | STATE_FOLLOW_POSTEVENT) && pWho->GetEntry() == NPC_TORTA)
            {
                if (InReach(*m_creature, *pWho, INTERACTION_DISTANCE))
                {
                    if (Player* pPlayer = GetLeaderForFollower())
                    {
                        if (pPlayer->GetQuestStatus(QUEST_TOOGA) == QUEST_STATUS_INCOMPLETE)
                        {
                            pPlayer->GroupEventHappens(QUEST_TOOGA, m_creature);
                        }
                    }

                    pTorta = pWho;
                    SetFollowComplete(true);
                }
            }
        }

        void MovementInform(uint32 uiMotionType, uint32 uiPointId) override
        {
            FollowerAI::MovementInform(uiMotionType, uiPointId);

            if (uiMotionType != POINT_MOTION_TYPE)
            {
                return;
            }

            if (uiPointId == POINT_ID_TO_WATER)
            {
                SetFollowComplete();
            }
        }

        void UpdateFollowerAI(const uint32 uiDiff) override
        {
            if (!m_creature->SelectHostileTarget() || !m_creature->getVictim())
            {
                // we are doing the post-event, or...
                if (HasFollowState(STATE_FOLLOW_POSTEVENT))
                {
                    if (m_uiPostEventTimer < uiDiff)
                    {
                        m_uiPostEventTimer = 5000;

                        if (!pTorta || !pTorta->IsAlive())
                        {
                            // something happened, so just complete
                            SetFollowComplete();
                            return;
                        }

                        switch (m_uiPhasePostEvent)
                        {
                            case 1:
                                DoScriptText(SAY_TOOG_POST_1, m_creature);
                                break;
                            case 2:
                                DoScriptText(SAY_TORT_POST_2, pTorta);
                                break;
                            case 3:
                                DoScriptText(SAY_TOOG_POST_3, m_creature);
                                break;
                            case 4:
                                DoScriptText(SAY_TORT_POST_4, pTorta);
                                break;
                            case 5:
                                DoScriptText(SAY_TOOG_POST_5, m_creature);
                                break;
                            case 6:
                                DoScriptText(SAY_TORT_POST_6, pTorta);
                                m_creature->GetMotionMaster()->MovePoint(POINT_ID_TO_WATER, m_afToWaterLoc[0], m_afToWaterLoc[1], m_afToWaterLoc[2]);
                                break;
                        }

                        ++m_uiPhasePostEvent;
                    }
                    else
                    {
                        m_uiPostEventTimer -= uiDiff;
                    }
                }
                //...we are doing regular speech check
                else if (HasFollowState(STATE_FOLLOW_INPROGRESS))
                {
                    if (m_uiCheckSpeechTimer < uiDiff)
                    {
                        m_uiCheckSpeechTimer = 5000;

                        switch (urand(0, 50))
                        {
                            case 10:
                                DoScriptText(SAY_TOOG_THIRST, m_creature);
                                break;
                            case 25:
                                DoScriptText(SAY_TOOG_WORRIED, m_creature);
                                break;
                        }
                    }
                    else
                    {
                        m_uiCheckSpeechTimer -= uiDiff;
                    }
                }

                return;
            }

            DoMeleeAttackIfReady();
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_toogaAI(pCreature);
    }

    bool OnQuestAccept(Player* pPlayer, Creature* pCreature, const Quest* pQuest) override
    {
        if (pQuest->GetQuestId() == QUEST_TOOGA)
        {
            if (npc_toogaAI* pToogaAI = dynamic_cast<npc_toogaAI*>(pCreature->AI()))
            {
                pToogaAI->StartFollow(pPlayer, FACTION_ESCORT_N_FRIEND_PASSIVE, pQuest);
                return true;
            }
        }

        return false;
    }
};

/*######
## go_inconspicuous_landmark
## This is for Cuergo's Gold quest
######*/

enum
{
    NPC_TREASURE_HUNTING_PIRATE = 7899,
    NPC_TREASURE_HUNTING_SWASHBUCKLER = 7901,
    NPC_TREASURE_HUNTING_BUCCANEER = 7902,
    GO_PIRATE_TREASURE = 142194,
    SPAWN_DURATION = 300000 // pirates will exist in world for 3 minutes
};

struct go_pirate_treasure : public GameObjectScript
{
    go_pirate_treasure() : GameObjectScript("go_pirate_treasure") {}

    bool OnUse(Player* /*pPlayer*/, GameObject* pGo)
    {
        // despawn chest
        pGo->SetSpawnedByDefault(false);
        pGo->SetRespawnTime(10);

        return true;
    }
};

struct go_inconspicuous_landmark : public GameObjectScript
{
    go_inconspicuous_landmark() : GameObjectScript("go_inconspicuous_landmark") {}

    void SpawnPirates(Player* pPlayer, int iTotalPirates)
    {
        Creature * pCreature;
        for (int i = 0; i < iTotalPirates; i++)
        {
            float fPlayerX = pPlayer->Where().X();
            float fPlayerY = pPlayer->Where().Y();
            float fPlayerZ = pPlayer->Where().Z();
            // Pirate's spawn location
            float fX = fPlayerX + rand() % 30 + 8;
            float fY = fPlayerY + rand() % 30 + 8;
            // spawn 4 or 5 sailor boys
            switch (rand() % 3)
            {
                case 0: // spawn treasure hunting pirate
                    pCreature = pPlayer->SummonCreature(NPC_TREASURE_HUNTING_PIRATE, fX, fY, fPlayerZ, 0.0f, TEMPSPAWN_TIMED_OOC_DESPAWN, SPAWN_DURATION);
                    break;
                case 1: // spawn treasure hunting swashbuckler
                    pCreature = pPlayer->SummonCreature(NPC_TREASURE_HUNTING_SWASHBUCKLER, fX, fY, fPlayerZ, 0.0f, TEMPSPAWN_TIMED_OOC_DESPAWN, SPAWN_DURATION);
                    break;
                default: // spawn treasure hunting buccaneer
                    pCreature = pPlayer->SummonCreature(NPC_TREASURE_HUNTING_BUCCANEER, fX, fY, fPlayerZ, 0.0f, TEMPSPAWN_TIMED_OOC_DESPAWN, SPAWN_DURATION);
                    break;
            }
            pCreature->SetWalk(false, true); // run, fat boy, RUN!!!!
            pCreature->GetMotionMaster()->MovePoint(0, fPlayerX, fPlayerY, fPlayerZ);
        }
    }

    bool OnUse(Player* pPlayer, GameObject* pGo) override
    {
        // spawn 4 or 5 sailor boys
        int iTotalPirates = rand() % 2 + 4;
        SpawnPirates(pPlayer, iTotalPirates);

        // spawn chest
        pGo->SummonGameObject(GO_PIRATE_TREASURE, -10117.715f, -4051.644f, 5.407f, 0.0f, 60);
        return true;
    }
};

void AddSC_tanaris()
{
    Script* s;
    s = new go_pirate_treasure();
    s->RegisterSelf();
    s = new go_inconspicuous_landmark();
    s->RegisterSelf();
    s = new mob_aquementas();
    s->RegisterSelf();
    s = new npc_oox17tn();
    s->RegisterSelf();
    s = new npc_stone_watcher_of_norgannon();
    s->RegisterSelf();
    s = new npc_tooga();
    s->RegisterSelf();

#if defined(TBC) || defined (WOTLK) || defined (CATA) || defined(MISTS)
    s = new npc_custodian_of_time();
    s->RegisterSelf();
#endif

    //pNewScript = new Script;
    //pNewScript->Name = "go_pirate_treasure";
    //pNewScript->pGOUse = &GOUse_go_pirate_treasure;
    //pNewScript->RegisterSelf();

    //pNewScript = new Script;
    //pNewScript->Name = "go_inconspicuous_landmark";
    //pNewScript->pGOUse = &GOUse_go_inconspicuous_landmark;
    //pNewScript->RegisterSelf();

    //pNewScript = new Script;
    //pNewScript->Name = "mob_aquementas";
    //pNewScript->GetAI = &GetAI_mob_aquementas;
    //pNewScript->RegisterSelf();

    //pNewScript = new Script;
    //pNewScript->Name = "npc_custodian_of_time";
    //pNewScript->GetAI = &GetAI_npc_custodian_of_time;

    //pNewScript = new Script;
    //pNewScript->Name = "npc_oox17tn";
    //pNewScript->GetAI = &GetAI_npc_oox17tn;
    //pNewScript->pQuestAcceptNPC = &QuestAccept_npc_oox17tn;
    //pNewScript->RegisterSelf();

    //pNewScript = new Script;
    //pNewScript->Name = "npc_stone_watcher_of_norgannon";
    //pNewScript->pGossipHello =  &GossipHello_npc_stone_watcher_of_norgannon;
    //pNewScript->pGossipSelect = &GossipSelect_npc_stone_watcher_of_norgannon;
    //pNewScript->RegisterSelf();

    //pNewScript = new Script;
    //pNewScript->Name = "npc_tooga";
    //pNewScript->GetAI = &GetAI_npc_tooga;
    //pNewScript->pQuestAcceptNPC = &QuestAccept_npc_tooga;
    //pNewScript->RegisterSelf();
}
