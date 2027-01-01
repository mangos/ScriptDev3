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
 * SDName:      Wandering_Isle
 * SD%Complete: 100
 * SDComment:   Quest support: 29409, 31450.
 * SDCategory:  The Wandering Isle
 * EndScriptData
 */

/**
 * ContentData
 * npc_spirit_of_master_shang_xi
 * npc_jaomin_ro
 * EndContentData
 */

#include "precompiled.h"
#include "wandering_isle.h"
#include "movement/MoveSpline.h"
#include "movement/MoveSplineInit.h"
#include "ObjectMgr.h"
#include "Opcodes.h"
#include "TemporarySummon.h"
#include "WorldPacket.h"

/*######
## Helpers of the island's scenes
######*/

bool IsOnIsleQuest(Player* pPlayer, uint32 uiQuest)
{
    return pPlayer && pPlayer->IsAlive() &&
           pPlayer->GetQuestStatus(uiQuest) == QUEST_STATUS_INCOMPLETE;
}

bool NeedsIsleCredit(Player* pPlayer, uint32 uiQuest, uint32 uiCredit)
{
    if (!IsOnIsleQuest(pPlayer, uiQuest))
    {
        return false;
    }

    Quest const* pQuest = sObjectMgr.GetQuestTemplate(uiQuest);
    for (uint32 i = 0; pQuest && i < QUEST_OBJECTIVES_COUNT; ++i)
    {
        if (pQuest->ReqCreatureOrGOId[i] == int32(uiCredit))
        {
            return pPlayer->GetReqKillOrCastCurrentCount(uiQuest, int32(uiCredit)) <
                   pQuest->ReqCreatureOrGOCount[i];
        }
    }
    return false;
}

std::list<Player*> GetIslePlayers(WorldObject* pSource, float fX, float fY, float fZ,
                                  float fRange, float fRangeZ)
{
    std::list<Player*> lPlayers;
    Map::PlayerList const& players = pSource->GetMap()->GetPlayers();
    for (Map::PlayerList::const_iterator itr = players.begin(); itr != players.end(); ++itr)
    {
        Player* pPlayer = itr->getSource();
        if (pPlayer && pPlayer->IsInWorld() && pPlayer->IsAlive() &&
            pPlayer->GetDistance2d(fX, fY) <= fRange &&
            std::fabs(pPlayer->GetPositionZ() - fZ) <= fRangeZ)
        {
            lPlayers.push_back(pPlayer);
        }
    }
    return lPlayers;
}

bool CreditIslePlayers(WorldObject* pSource, uint32 uiQuest, uint32 uiCredit,
                       float fRange, float fRangeZ)
{
    bool bCredited = false;
    std::list<Player*> lPlayers = GetIslePlayers(pSource, pSource->GetPositionX(),
        pSource->GetPositionY(), pSource->GetPositionZ(), fRange, fRangeZ);
    for (Player* pPlayer : lPlayers)
    {
        if (NeedsIsleCredit(pPlayer, uiQuest, uiCredit))
        {
            pPlayer->KilledMonsterCredit(uiCredit);
            bCredited = true;
        }
    }
    return bCredited;
}

void MoveAlongPoints(Unit* pUnit, ScenePoint const* pPoints, uint32 uiCount,
                     float fSpeed, bool bFly)
{
    Movement::PointsArray path;
    path.push_back(G3D::Vector3(pUnit->GetPositionX(), pUnit->GetPositionY(),
                                pUnit->GetPositionZ()));
    for (uint32 i = 0; i < uiCount; ++i)
    {
        path.push_back(G3D::Vector3(pPoints[i].fX, pPoints[i].fY, pPoints[i].fZ));
    }

    Movement::MoveSplineInit init(*pUnit);
    init.MovebyPath(path);
    init.SetWalk(false);
    init.SetVelocity(fSpeed);
    if (bFly)
    {
        init.SetFly();
    }
    init.Launch();
}

void SetIsleProgress(Player* pPlayer, uint32 uiProgress, uint32 uiMax)
{
    if (pPlayer->GetMaxPower(POWER_ALTERNATIVE) != uiMax)
    {
        pPlayer->SetMaxPower(POWER_ALTERNATIVE, uiMax);
    }
    pPlayer->SetPower(POWER_ALTERNATIVE, uiProgress);
}

Creature* GetIsleCompanion(Player* pPlayer, uint32 uiEntry, float fRange)
{
    std::list<Creature*> lCreatures;
    GetCreatureListWithEntryInGrid(lCreatures, pPlayer, uiEntry, fRange);
    for (Creature* pCreature : lCreatures)
    {
        if (pCreature->IsAlive() && GetIsleSummoner(pCreature) == pPlayer)
        {
            return pCreature;
        }
    }
    return nullptr;
}

Player* GetIsleSummoner(Creature* pCreature)
{
    if (!pCreature->IsTemporarySummon())
    {
        return nullptr;
    }
    return pCreature->GetMap()->GetPlayer(
        static_cast<TemporarySummon*>(pCreature)->GetSummonerGuid());
}

void isle_actorAI::UpdateAI(const uint32 uiDiff)
{
    if (m_pCues)
    {
        m_uiSceneTime += uiDiff;

        // A cue may stop the scene or start another one
        while (m_pCues && m_uiNextCue < m_uiCueCount &&
               m_uiSceneTime >= m_pCues[m_uiNextCue].uiTime)
        {
            DoCue(m_pCues[m_uiNextCue++].uiAction);
        }

        if (m_pCues && m_uiNextCue >= m_uiCueCount)
        {
            StopScene();
        }
    }

    UpdateActor(uiDiff);
}

/*######
## npc_spirit_of_master_shang_xi
######*/

enum
{
    QUEST_A_NEW_FATE = 31450,
};

struct npc_spirit_of_master_shang_xi : public CreatureScript
{
    npc_spirit_of_master_shang_xi() : CreatureScript("npc_spirit_of_master_shang_xi") {}

    static bool CanChoose(Player* pPlayer)
    {
        return pPlayer->getRace() == RACE_PANDAREN_NEUTRAL &&
               pPlayer->GetQuestStatus(QUEST_A_NEW_FATE) == QUEST_STATUS_INCOMPLETE;
    }

    bool OnGossipHello(Player* pPlayer, Creature* pCreature) override
    {
        if (!CanChoose(pPlayer))
        {
            return false;
        }

        pPlayer->PrepareQuestMenu(pCreature->GetObjectGuid());
        pPlayer->ADD_GOSSIP_ITEM(GOSSIP_ICON_CHAT, "I'm ready to decide.",
                                 GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 1);
        pPlayer->SEND_GOSSIP_MENU(pPlayer->GetGossipTextId(pCreature),
                                  pCreature->GetObjectGuid());
        return true;
    }

    // The core takes the answer: see HandleNeutralPlayerSelectFactionOpcode
    bool OnGossipSelect(Player* pPlayer, Creature* /*pCreature*/,
                        uint32 /*uiSender*/, uint32 uiAction) override
    {
        pPlayer->CLOSE_GOSSIP_MENU();

        if (uiAction == GOSSIP_ACTION_INFO_DEF + 1 && CanChoose(pPlayer))
        {
            WorldPacket data(SMSG_SHOW_NEURTRAL_PLAYER_FACTION_SELECT_UI, 0);
            pPlayer->GetSession()->SendPacket(&data);
        }
        return true;
    }
};

/*######
## npc_jaomin_ro: 29409 The Disciple's Challenge
######*/

enum
{
    QUEST_THE_DISCIPLES_CHALLENGE   = 29409,

    NPC_JAOMIN_RO                   = 54611,
    NPC_JAOMIN_HAWK                 = 57750,
    MODEL_JAOMIN_HAWK               = 39796,

    SPELL_BABY_ELEPHANT             = 108938,               // the leap
    SPELL_BABY_ELEPHANT_LANDING     = 108937,
    SPELL_HAWK_DIVING               = 108955,               // calls the hawk
    SPELL_HAWK_DIVING_PATH          = 108971,               // strikes whoever is in the way
    SPELL_RIDE_HAWK                 = 46598,

    SAY_JAOMIN_CHALLENGER           = -1860069,
    SAY_JAOMIN_WELL_FOUGHT          = -1860070,

    FACTION_JAOMIN_BEATEN           = 35,
    POINT_JAOMIN_LANDING            = 1,

    JAOMIN_FIRST_LEAP_TIME          = 2000,
    JAOMIN_NEXT_MOVE_TIME           = 10000,
    JAOMIN_MOVE_LIMIT               = 4000,
    JAOMIN_BOW_TIME                 = 1000,
};

static const float JAOMIN_GREET_RANGE = 15.0f;
static const float JAOMIN_LEAP_HEIGHT = 10.0f;
static const float JAOMIN_LEAP_SECONDS = 1.2f;
static const float JAOMIN_LANDING_RANGE = 5.0f;
static const float JAOMIN_DIVE_DISTANCE = 20.0f;
static const float JAOMIN_DIVE_SPEED = 20.0f;
static const float JAOMIN_DIVE_CLEARANCE = 2.0f;

struct npc_jaomin_ro : public CreatureScript
{
    npc_jaomin_ro() : CreatureScript("npc_jaomin_ro") {}

    struct npc_jaomin_roAI : public ScriptedAI
    {
        explicit npc_jaomin_roAI(Creature* pCreature) : ScriptedAI(pCreature),
            m_uiMove(MOVE_NONE), m_uiMoveTimer(JAOMIN_FIRST_LEAP_TIME), m_uiBowTimer(0),
            m_uiSitTimer(JAOMIN_NEXT_MOVE_TIME), m_bHawkNext(false), m_bBeaten(false)
        {
        }

        enum Move
        {
            MOVE_NONE,
            MOVE_LEAP_CAST,
            MOVE_LEAP,
            MOVE_LANDED,
            MOVE_HAWK_CAST,
            MOVE_HAWK_DIVE,
        };

        uint32 m_uiMove;
        uint32 m_uiMoveTimer;                               // until the next move, or the time this one may take
        uint32 m_uiBowTimer;
        uint32 m_uiSitTimer;
        bool m_bHawkNext;
        bool m_bBeaten;
        ObjectGuid m_hawkGuid;

        void Reset() override
        {
            m_uiMove = MOVE_NONE;
            m_uiMoveTimer = JAOMIN_FIRST_LEAP_TIME;
            m_uiBowTimer = 0;
            m_uiSitTimer = JAOMIN_NEXT_MOVE_TIME;
            m_bHawkNext = false;
            m_bBeaten = false;
        }

        void Greet()
        {
            if (m_creature->getStandState() != UNIT_STAND_STATE_STAND)
            {
                m_creature->SetStandState(UNIT_STAND_STATE_STAND);
                DoScriptText(SAY_JAOMIN_CHALLENGER, m_creature);
            }
        }

        // He waits for the first blow
        void MoveInLineOfSight(Unit* pWho) override
        {
            if (!m_creature->IsInCombat() && !m_creature->IsInEvadeMode() &&
                pWho->GetTypeId() == TYPEID_PLAYER &&
                m_creature->IsWithinDistInMap(pWho, JAOMIN_GREET_RANGE) &&
                NeedsIsleCredit(pWho->ToPlayer(), QUEST_THE_DISCIPLES_CHALLENGE, NPC_JAOMIN_RO))
            {
                Greet();
            }
        }

        void Aggro(Unit* /*pWho*/) override
        {
            Greet();
        }

        // He yields before he dies; UpdateAI ends the fight
        void DamageTaken(Unit* /*pDealer*/, uint32& uiDamage) override
        {
            uint32 const uiHealth = m_creature->GetHealth();
            if (m_bBeaten)
            {
                uiDamage = 0;
            }
            else if (uiDamage >= uiHealth ||
                     (uiHealth - uiDamage) * 10 < m_creature->GetMaxHealth())
            {
                m_bBeaten = true;
                uiDamage = std::min(uiDamage, uiHealth - 1);
            }
        }

        void JustSummoned(Creature* pSummoned) override
        {
            if (pSummoned->GetEntry() == NPC_JAOMIN_HAWK)
            {
                pSummoned->SetDisplayId(MODEL_JAOMIN_HAWK);
                m_hawkGuid = pSummoned->GetObjectGuid();
            }
        }

        void MovementInform(uint32 uiType, uint32 uiPointId) override
        {
            if (uiType == EFFECT_MOTION_TYPE && uiPointId == POINT_JAOMIN_LANDING &&
                m_uiMove == MOVE_LEAP)
            {
                m_uiMove = MOVE_LANDED;
            }
        }

        void EnterEvadeMode() override
        {
            DismissHawk();
            ScriptedAI::EnterEvadeMode();
        }

        void JustDied(Unit* /*pKiller*/) override
        {
            DismissHawk();
        }

        void DismissHawk()
        {
            m_creature->RemoveAurasDueToSpell(SPELL_HAWK_DIVING_PATH);
            if (Creature* pHawk = m_creature->GetMap()->GetCreature(m_hawkGuid))
            {
                pHawk->RemoveSpellsCausingAura(SPELL_AURA_CONTROL_VEHICLE, m_creature->GetObjectGuid());
                pHawk->ForcedDespawn();
            }
            m_hawkGuid.Clear();
        }

        void EndMove()
        {
            m_uiMove = MOVE_NONE;
            m_uiMoveTimer = JAOMIN_NEXT_MOVE_TIME;
            m_bHawkNext = !m_bHawkNext;
            DoStartMovement(m_creature->getVictim());
        }

        void Land()
        {
            m_creature->CastSpell(m_creature, SPELL_BABY_ELEPHANT_LANDING, true);

            // The spell has no speeds of its own for the knock back
            ThreatList const& threatList = m_creature->GetThreatManager().getThreatList();
            for (HostileReference const* pReference : threatList)
            {
                Player* pPlayer = m_creature->GetMap()->GetPlayer(pReference->getUnitGuid());
                if (pPlayer && pPlayer->IsAlive() &&
                    m_creature->IsWithinDistInMap(pPlayer, JAOMIN_LANDING_RANGE))
                {
                    pPlayer->KnockBackFrom(m_creature, 10.0f, 8.0f);
                }
            }
        }

        // Straight through the opponent, as far as the ground allows
        void Dive(Creature* pHawk)
        {
            int32 iBasePoints = 1;                          // the first seat
            m_creature->CastCustomSpell(pHawk, SPELL_RIDE_HAWK, &iBasePoints, nullptr, nullptr, true);

            Unit* pVictim = m_creature->getVictim();
            float const fAngle = m_creature->GetAngle(pVictim);
            float const fX = m_creature->GetPositionX();
            float const fY = m_creature->GetPositionY();
            float const fZ = m_creature->GetPositionZ();
            float fDestX = fX + JAOMIN_DIVE_DISTANCE * std::cos(fAngle);
            float fDestY = fY + JAOMIN_DIVE_DISTANCE * std::sin(fAngle);
            float fDestZ = fZ + JAOMIN_DIVE_CLEARANCE;      // over the steps
            m_creature->GetMap()->GetHitPosition(fX, fY, fZ + JAOMIN_DIVE_CLEARANCE, fDestX, fDestY, fDestZ,
                                                 m_creature->GetPhaseMask(), -0.5f);
            m_creature->UpdateAllowedPositionZ(fDestX, fDestY, fDestZ);
            if (std::fabs(fDestZ - fZ) > 5.0f ||            // not down the cliff
                m_creature->GetDistance2d(fDestX, fDestY) < m_creature->GetDistance2d(pVictim))
            {
                pVictim->GetPosition(fDestX, fDestY, fDestZ);
            }

            ScenePoint const dest = { fDestX, fDestY, fDestZ };
            MoveAlongPoints(pHawk, &dest, 1, JAOMIN_DIVE_SPEED);
            m_creature->CastSpell(m_creature, SPELL_HAWK_DIVING_PATH, true);
        }

        void GiveUp()
        {
            DismissHawk();
            m_creature->InterruptNonMeleeSpells(false);
            m_creature->AttackStop();
            m_creature->GetMotionMaster()->Clear(false);
            m_creature->GetMotionMaster()->MoveIdle();

            // Everybody who has fought him, not whoever is watching
            std::vector<ObjectGuid> vFighters;
            for (HostileReference const* pReference : m_creature->GetThreatManager().getThreatList())
            {
                vFighters.push_back(pReference->getUnitGuid());
            }
            for (ObjectGuid const& guid : vFighters)
            {
                Unit* pFighter = m_creature->GetMap()->GetUnit(guid);
                Player* pPlayer = pFighter ? pFighter->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
                if (pPlayer && NeedsIsleCredit(pPlayer, QUEST_THE_DISCIPLES_CHALLENGE, NPC_JAOMIN_RO))
                {
                    pPlayer->RewardPlayerAndGroupAtEvent(NPC_JAOMIN_RO, m_creature);
                }
            }

            m_creature->SetFactionTemporary(FACTION_JAOMIN_BEATEN,
                TEMPFACTION_RESTORE_RESPAWN | TEMPFACTION_RESTORE_REACH_HOME);
            m_creature->HandleEmote(EMOTE_ONESHOT_SALUTE);
            DoScriptText(SAY_JAOMIN_WELL_FOUGHT, m_creature);
            m_uiBowTimer = JAOMIN_BOW_TIME;
        }

        void UpdateMove(uint32 uiDiff)
        {
            bool const bTimeUp = m_uiMoveTimer <= uiDiff;
            m_uiMoveTimer -= std::min(m_uiMoveTimer, uiDiff);

            switch (m_uiMove)
            {
                case MOVE_NONE:
                    if (bTimeUp && DoCastSpellIfCan(m_creature, m_bHawkNext ?
                            SPELL_HAWK_DIVING : SPELL_BABY_ELEPHANT) == CAST_OK)
                    {
                        m_uiMove = m_bHawkNext ? MOVE_HAWK_CAST : MOVE_LEAP_CAST;
                        m_uiMoveTimer = JAOMIN_MOVE_LIMIT;
                    }
                    break;
                case MOVE_LEAP_CAST:
                    if (!m_creature->IsNonMeleeSpellCasted(false))
                    {
                        float fX, fY, fZ;
                        m_creature->getVictim()->GetPosition(fX, fY, fZ);
                        // As long in the air when the opponent is next to him
                        float const fDistance = std::max(m_creature->GetDistance(fX, fY, fZ), 1.0f);
                        m_uiMove = MOVE_LEAP;
                        // MoveJump would stop the leap together with the chase
                        m_creature->GetMotionMaster()->MoveIdle();
                        m_creature->GetMotionMaster()->MoveJump(fX, fY, fZ, fDistance / JAOMIN_LEAP_SECONDS,
                                                                JAOMIN_LEAP_HEIGHT, POINT_JAOMIN_LANDING);
                    }
                    break;
                case MOVE_LANDED:
                    Land();
                    EndMove();
                    break;
                case MOVE_HAWK_CAST:
                    if (Creature* pHawk = m_creature->GetMap()->GetCreature(m_hawkGuid))
                    {
                        m_uiMove = MOVE_HAWK_DIVE;
                        Dive(pHawk);
                    }
                    break;
                case MOVE_HAWK_DIVE:
                {
                    Creature* pHawk = m_creature->GetMap()->GetCreature(m_hawkGuid);
                    if (!pHawk || pHawk->movespline->Finalized())
                    {
                        DismissHawk();
                        EndMove();
                    }
                    break;
                }
                default:
                    break;
            }

            if (bTimeUp && m_uiMove != MOVE_NONE && !m_uiMoveTimer)
            {
                DismissHawk();
                EndMove();
            }
        }

        void UpdateAI(const uint32 uiDiff) override
        {
            if (m_uiBowTimer)
            {
                if (m_uiBowTimer <= uiDiff)
                {
                    EnterEvadeMode();
                }
                else
                {
                    m_uiBowTimer -= uiDiff;
                }
                return;
            }

            if (m_bBeaten)
            {
                GiveUp();
                return;
            }

            if (!m_creature->SelectHostileTarget() || !m_creature->getVictim())
            {
                UpdateWaiting(uiDiff);
                return;
            }

            UpdateMove(uiDiff);
            if (m_uiMove == MOVE_NONE)
            {
                DoMeleeAttackIfReady();
            }
        }

        // Sits down again when the challenger has gone
        void UpdateWaiting(uint32 uiDiff)
        {
            if (m_uiSitTimer > uiDiff)
            {
                m_uiSitTimer -= uiDiff;
                return;
            }

            m_uiSitTimer = JAOMIN_NEXT_MOVE_TIME;
            if (m_creature->IsInCombat() || m_creature->IsInEvadeMode() ||
                m_creature->getStandState() != UNIT_STAND_STATE_STAND)
            {
                return;
            }
            for (Player* pPlayer : GetIslePlayers(m_creature, m_creature->GetPositionX(),
                    m_creature->GetPositionY(), m_creature->GetPositionZ(), 2 * JAOMIN_GREET_RANGE, 15.0f))
            {
                if (NeedsIsleCredit(pPlayer, QUEST_THE_DISCIPLES_CHALLENGE, NPC_JAOMIN_RO))
                {
                    return;
                }
            }
            m_creature->SetStandState(UNIT_STAND_STATE_SIT);
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_jaomin_roAI(pCreature);
    }
};

void AddSC_wandering_isle()
{
    Script* s;

    s = new npc_spirit_of_master_shang_xi();
    s->RegisterSelf();
    s = new npc_jaomin_ro();
    s->RegisterSelf();
}
