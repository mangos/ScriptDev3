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
#include "Opcodes.h"
#include "WorldPacket.h"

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
