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
SDName: instance_baradin_hold
SD%Complete: 100
SDComment: Encounter states, doors, boss frames, Alizabal's intro and her Disciples of Hate.
SDCategory: Baradin Hold
EndScriptData */

#include "precompiled.h"
#include "baradin_hold.h"

enum
{
    SAY_ALIZABAL_INTRO          = -1757000,
};

static const uint32 aBossEntries[MAX_ENCOUNTER] = { NPC_ARGALOTH, NPC_OCCUTHAR, NPC_ALIZABAL };
static const uint32 aBossDoors[MAX_ENCOUNTER] = { GO_ARGALOTH_DOOR, GO_OCCUTHAR_DOOR, GO_ALIZABAL_DOOR };

struct is_baradin_hold : public InstanceScript
{
    is_baradin_hold() : InstanceScript("instance_baradin_hold") {}

    class instance_baradin_hold : public ScriptedInstance
    {
        public:
            instance_baradin_hold(Map* pMap) : ScriptedInstance(pMap)
            {
                Initialize();
            }

            ~instance_baradin_hold() {}

            void Initialize() override
            {
                memset(&m_auiEncounter, 0, sizeof(m_auiEncounter));
                m_uiAlizabalIntro = NOT_STARTED;
            }

            bool IsEncounterInProgress() const override
            {
                for (uint8 i = 0; i < MAX_ENCOUNTER; ++i)
                {
                    if (m_auiEncounter[i] == IN_PROGRESS)
                    {
                        return true;
                    }
                }

                return false;
            }

            void OnCreatureCreate(Creature* pCreature) override
            {
                switch (pCreature->GetEntry())
                {
                    case NPC_ARGALOTH:
                    case NPC_OCCUTHAR:
                    case NPC_ALIZABAL:
                        m_mNpcEntryGuidStore[pCreature->GetEntry()] = pCreature->GetObjectGuid();
                        break;
                    case NPC_DISCIPLE_OF_HATE:
                        if (m_auiEncounter[TYPE_ALIZABAL] == DONE)
                        {
                            pCreature->ForcedDespawn();
                        }
                        else
                        {
                            m_lDiscipleGuids.push_back(pCreature->GetObjectGuid());
                        }
                        break;
                }
            }

            void OnObjectCreate(GameObject* pGo) override
            {
                switch (pGo->GetEntry())
                {
                    case GO_ARGALOTH_DOOR:
                    case GO_OCCUTHAR_DOOR:
                    case GO_ALIZABAL_DOOR:
                        m_mGoEntryGuidStore[pGo->GetEntry()] = pGo->GetObjectGuid();
                        break;
                }
            }

            // The core reports every boss pull, wipe and kill here, so the
            // boss scripts never have to keep the encounter state themselves.
            void OnCreatureEnterCombat(Creature* pCreature) override
            {
                int32 iType = GetBossType(pCreature->GetEntry());
                if (iType >= 0)
                {
                    SetData(uint32(iType), IN_PROGRESS);
                }
            }

            void OnCreatureEvade(Creature* pCreature) override
            {
                int32 iType = GetBossType(pCreature->GetEntry());
                if (iType >= 0)
                {
                    SetData(uint32(iType), FAIL);
                }
            }

            void OnCreatureDeath(Creature* pCreature) override
            {
                int32 iType = GetBossType(pCreature->GetEntry());
                if (iType >= 0)
                {
                    SetData(uint32(iType), DONE);
                }
            }

            void SetData(uint32 uiType, uint32 uiData) override
            {
                switch (uiType)
                {
                    case TYPE_ARGALOTH:
                    case TYPE_OCCUTHAR:
                    case TYPE_ALIZABAL:
                        if (m_auiEncounter[uiType] == uiData)
                        {
                            return;
                        }

                        m_auiEncounter[uiType] = uiData;

                        // The door shuts the room for the fight and opens on a wipe or a kill
                        if (GameObject* pDoor = GetSingleGameObjectFromStorage(aBossDoors[uiType]))
                        {
                            pDoor->SetGoState(uiData == IN_PROGRESS ? GO_STATE_READY : GO_STATE_ACTIVE);
                        }

                        if (Creature* pBoss = GetSingleCreatureFromStorage(aBossEntries[uiType]))
                        {
                            SendEncounterFrame(uiData == IN_PROGRESS ? ENCOUNTER_FRAME_ENGAGE : ENCOUNTER_FRAME_DISENGAGE, pBoss->GetObjectGuid());
                        }

                        if (uiType == TYPE_ALIZABAL && uiData == DONE)
                        {
                            DespawnDisciples();
                        }
                        break;
                    case TYPE_ALIZABAL_INTRO:
                        m_uiAlizabalIntro = uiData;
                        break;
                    default:
                        return;
                }

                if (uiData == DONE)
                {
                    OUT_SAVE_INST_DATA;

                    std::ostringstream saveStream;
                    saveStream << m_auiEncounter[TYPE_ARGALOTH] << " " << m_auiEncounter[TYPE_OCCUTHAR] << " "
                               << m_auiEncounter[TYPE_ALIZABAL] << " " << m_uiAlizabalIntro;
                    m_strInstData = saveStream.str();

                    SaveToDB();
                    OUT_SAVE_INST_DATA_COMPLETE;
                }
            }

            uint32 GetData(uint32 uiType) const override
            {
                if (uiType < MAX_ENCOUNTER)
                {
                    return m_auiEncounter[uiType];
                }

                if (uiType == TYPE_ALIZABAL_INTRO)
                {
                    return m_uiAlizabalIntro;
                }

                return 0;
            }

            const char* Save() const override { return m_strInstData.c_str(); }

            void Load(const char* chrIn) override
            {
                if (!chrIn)
                {
                    OUT_LOAD_INST_DATA_FAIL;
                    return;
                }

                OUT_LOAD_INST_DATA(chrIn);

                std::istringstream loadStream(chrIn);
                loadStream >> m_auiEncounter[TYPE_ARGALOTH] >> m_auiEncounter[TYPE_OCCUTHAR] >> m_auiEncounter[TYPE_ALIZABAL]
                           >> m_uiAlizabalIntro;

                for (uint8 i = 0; i < MAX_ENCOUNTER; ++i)
                {
                    if (m_auiEncounter[i] == IN_PROGRESS)
                    {
                        m_auiEncounter[i] = NOT_STARTED;
                    }
                }

                m_strInstData = chrIn;
                OUT_LOAD_INST_DATA_COMPLETE;
            }

        private:
            static int32 GetBossType(uint32 uiEntry)
            {
                for (uint8 i = 0; i < MAX_ENCOUNTER; ++i)
                {
                    if (aBossEntries[i] == uiEntry)
                    {
                        return i;
                    }
                }

                return -1;
            }

            // The Disciples of Hate only guard a living Alizabal
            void DespawnDisciples()
            {
                for (GuidList::const_iterator itr = m_lDiscipleGuids.begin(); itr != m_lDiscipleGuids.end(); ++itr)
                {
                    if (Creature* pDisciple = instance->GetCreature(*itr))
                    {
                        pDisciple->ForcedDespawn();
                    }
                }

                m_lDiscipleGuids.clear();
            }

            uint32 m_auiEncounter[MAX_ENCOUNTER];
            uint32 m_uiAlizabalIntro;
            std::string m_strInstData;
            GuidList m_lDiscipleGuids;
    };

    InstanceData* GetInstanceData(Map* pMap) override
    {
        return new instance_baradin_hold(pMap);
    }
};

/*######
## at_alizabal_intro
######*/

// The first player past Alizabal's door hears her intro, once per lockout.
struct at_alizabal_intro : public AreaTriggerScript
{
    at_alizabal_intro() : AreaTriggerScript("at_alizabal_intro") {}

    bool OnTrigger(Player* pPlayer, AreaTriggerEntry const* /*pAt*/) override
    {
        if (pPlayer->isGameMaster() || !pPlayer->IsAlive())
        {
            return false;
        }

        ScriptedInstance* pInstance = (ScriptedInstance*)pPlayer->GetInstanceData();
        if (!pInstance || pInstance->GetData(TYPE_ALIZABAL_INTRO) == DONE || pInstance->GetData(TYPE_ALIZABAL) == DONE)
        {
            return false;
        }

        Creature* pAlizabal = pInstance->GetSingleCreatureFromStorage(NPC_ALIZABAL);
        if (!pAlizabal || !pAlizabal->IsAlive() || pAlizabal->IsInCombat())
        {
            return false;
        }

        DoScriptText(SAY_ALIZABAL_INTRO, pAlizabal);
        pInstance->SetData(TYPE_ALIZABAL_INTRO, DONE);
        return true;
    }
};

/**
 * Registers the Baradin Hold instance and area trigger scripts.
 */
void AddSC_instance_baradin_hold()
{
    Script* s;

    s = new is_baradin_hold();
    s->RegisterSelf();
    s = new at_alizabal_intro();
    s->RegisterSelf();
}
