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
 * SDComment:   Quest support: 31450.
 * SDCategory:  The Wandering Isle
 * EndScriptData
 */

/**
 * ContentData
 * npc_spirit_of_master_shang_xi
 * EndContentData
 */

#include "precompiled.h"
#include "wandering_isle.h"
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

void AddSC_wandering_isle()
{
    Script* s;

    s = new npc_spirit_of_master_shang_xi();
    s->RegisterSelf();
}
