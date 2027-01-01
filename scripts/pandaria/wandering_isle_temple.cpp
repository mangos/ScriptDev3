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
 * SDName:      Wandering_Isle_Temple
 * SD%Complete: 100
 * SDComment:   Quest support: 29414, 29419, 29422, 29423, 29523.
 * SDCategory:  The Wandering Isle
 * EndScriptData
 */

/**
 * ContentData
 * npc_min_dimwind
 * npc_aysa_tushui
 * npc_aysa_tushui_guide
 * npc_aysa_meditation
 * spell_summon_living_air
 * npc_living_air
 * npc_huo_resting
 * npc_huo
 * npc_huo_follower
 * npc_master_shang_xi_temple
 * EndContentData
 */

// Places, times and lines of the scenes: ProjectSkyfire's scripts of the
// island, which were made from recordings of the 5.4 servers.

#include "precompiled.h"
#include "wandering_isle.h"

/*######
## npc_min_dimwind: 29419 The Missing Driver
######*/

enum
{
    QUEST_THE_MISSING_DRIVER    = 29419,

    NPC_MIN_DIMWIND             = 54855,
    NPC_AMBERLEAF_SCAMP         = 54130,

    SAY_MIN_THANKS              = -1860000,
    SAY_MIN_FIND_CART           = -1860001,
    YELL_MIN_CART               = -1860002,
    SAY_MIN_HELLO_CART          = -1860003,
    YELL_SCAMP_FRIENDS          = -1860004,
    YELL_SCAMP_RUN              = -1860005,

    // They show the copies that belong to the player's part of the story
    SPELL_SEE_MIN_AT_POND       = 47396,                    // Min, until he has reached his cart
    SPELL_SEE_MIN_AT_CART       = 84761,                    // the Min who stays at the cart
    SPELL_SEE_EXERCISE          = 95477,                    // Aysa on the poles, Lorvo beside the road
    SPELL_SEE_LORVO_AT_PIER     = 94567,
    SPELL_SEE_AYSA_AT_PIER      = 90161,

    EMOTE_STATE_THREATENED      = 512,

    CUE_MIN_SCAMPS_FLEE         = 1,
    CUE_MIN_THANKS              = 2,
    CUE_MIN_FIND_CART           = 3,
    CUE_MIN_RUN                 = 4,
    CUE_MIN_YELL                = 5,
    CUE_MIN_HELLO_CART          = 6,
    CUE_MIN_WALK                = 7,
    CUE_MIN_FACE_CART           = 8,
    CUE_MIN_HAND_OVER           = 9,
    CUE_MIN_RETURN              = 10,
};

static const SceneCue aMinCues[] =
{
    {   500, CUE_MIN_SCAMPS_FLEE },
    {  4232, CUE_MIN_THANKS },
    {  9068, CUE_MIN_FIND_CART },
    { 12157, CUE_MIN_RUN },
    { 15059, CUE_MIN_YELL },
    { 22703, CUE_MIN_YELL },
    { 38365, CUE_MIN_HELLO_CART },
    { 40284, CUE_MIN_WALK },
    { 49000, CUE_MIN_FACE_CART },
    { 50315, CUE_MIN_HAND_OVER },
    { 50815, CUE_MIN_RETURN },
};

// From the pond up to the overturned cart
static const ScenePoint aMinRoute[] =
{
    { 1411.8f, 3536.4f, 87.4f }, { 1407.8f, 3542.1f, 88.4f },
    { 1398.5f, 3547.5f, 90.6f }, { 1388.9f, 3557.3f, 90.3f },
    { 1379.5f, 3566.8f, 91.8f }, { 1375.9f, 3574.6f, 92.4f },
    { 1374.9f, 3583.1f, 91.4f }, { 1360.2f, 3583.0f, 90.0f },
    { 1350.2f, 3583.0f, 91.0f }, { 1343.7f, 3578.4f, 92.0f },
    { 1335.0f, 3568.8f, 92.8f }, { 1328.0f, 3558.3f, 95.7f },
    { 1323.0f, 3544.1f, 98.5f }, { 1315.6f, 3536.4f, 100.0f },
    { 1306.5f, 3529.6f, 99.6f }, { 1298.5f, 3526.8f, 98.8f },
};

// Around the cart, to the place of the Min who stays there
static const ScenePoint aMinCartWalk[] =
{
    { 1297.0f, 3522.4f, 99.8f }, { 1295.5f, 3518.5f, 100.7f },
    { 1291.6f, 3517.4f, 100.3f }, { 1288.1f, 3518.9f, 98.8f },
    { 1286.5f, 3522.4f, 97.6f },
};

static const float MIN_CART_FACING = 0.576f;

struct npc_min_dimwind : public CreatureScript
{
    npc_min_dimwind() : CreatureScript("npc_min_dimwind") {}

    struct npc_min_dimwindAI : public isle_actorAI
    {
        explicit npc_min_dimwindAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiCheckTimer(500)
        {
            Reset();
        }

        uint32 m_uiCheckTimer;

        void Reset() override
        {
            m_creature->HandleEmoteState(EMOTE_STATE_THREATENED);
        }

        void ChaseOffScamps()
        {
            std::list<Creature*> lScamps;
            GetCreatureListWithEntryInGrid(lScamps, m_creature, NPC_AMBERLEAF_SCAMP, 20.0f);

            uint32 uiIndex = 0;
            for (Creature* pScamp : lScamps)
            {
                if (!pScamp->IsAlive() || pScamp->IsInCombat())
                {
                    continue;
                }
                if (uiIndex < 2)
                {
                    DoScriptText(uiIndex ? YELL_SCAMP_RUN : YELL_SCAMP_FRIENDS, pScamp);
                }
                ++uiIndex;

                // Away from Min; they come back when they respawn
                float fAngle = m_creature->GetAngle(pScamp);
                float fX = pScamp->GetPositionX() + 25.0f * cos(fAngle);
                float fY = pScamp->GetPositionY() + 25.0f * sin(fAngle);
                float fZ = pScamp->GetPositionZ();
                pScamp->UpdateGroundPositionZ(fX, fY, fZ);
                pScamp->SetWalk(false);
                pScamp->GetMotionMaster()->MovePoint(1, fX, fY, fZ);
                pScamp->ForcedDespawn(5000);
            }
        }

        // Aysa ends her exercise and Lorvo joins her while the player is still away
        void MoveToPier(Player* pPlayer)
        {
            pPlayer->RemoveAurasDueToSpell(SPELL_SEE_EXERCISE);
            pPlayer->CastSpell(pPlayer, SPELL_SEE_LORVO_AT_PIER, true);
            pPlayer->CastSpell(pPlayer, SPELL_SEE_AYSA_AT_PIER, true);
        }

        // From now on whoever rescued him sees the Min who stays at the cart
        void ShowMinAtCart()
        {
            Map::PlayerList const& players = m_creature->GetMap()->GetPlayers();
            for (Map::PlayerList::const_iterator itr = players.begin(); itr != players.end(); ++itr)
            {
                Player* pPlayer = itr->getSource();
                if (pPlayer && pPlayer->IsInWorld() && pPlayer->HasAura(SPELL_SEE_MIN_AT_POND) &&
                    pPlayer->GetQuestStatus(QUEST_THE_MISSING_DRIVER) == QUEST_STATUS_COMPLETE)
                {
                    pPlayer->RemoveAurasDueToSpell(SPELL_SEE_MIN_AT_POND);
                    pPlayer->CastSpell(pPlayer, SPELL_SEE_MIN_AT_CART, true);
                }
            }
        }

        void DoCue(uint32 uiAction) override
        {
            switch (uiAction)
            {
                case CUE_MIN_SCAMPS_FLEE:
                    // He reaches his cart even if nobody follows him
                    m_creature->SetActiveObjectState(true);
                    ChaseOffScamps();
                    break;
                case CUE_MIN_THANKS:
                    m_creature->HandleEmoteState(0);
                    DoScriptText(SAY_MIN_THANKS, m_creature);
                    break;
                case CUE_MIN_FIND_CART:
                    DoScriptText(SAY_MIN_FIND_CART, m_creature);
                    break;
                case CUE_MIN_RUN:
                    MoveAlongPoints(m_creature, aMinRoute, countof(aMinRoute), 6.5f);
                    break;
                case CUE_MIN_YELL:
                    DoScriptText(YELL_MIN_CART, m_creature);
                    break;
                case CUE_MIN_HELLO_CART:
                    DoScriptText(SAY_MIN_HELLO_CART, m_creature);
                    break;
                case CUE_MIN_WALK:
                    MoveAlongPoints(m_creature, aMinCartWalk, countof(aMinCartWalk), 2.5f);
                    break;
                case CUE_MIN_FACE_CART:
                    m_creature->SetFacingTo(MIN_CART_FACING);
                    break;
                case CUE_MIN_HAND_OVER:
                    ShowMinAtCart();
                    break;
                case CUE_MIN_RETURN:
                {
                    float fX, fY, fZ, fO;
                    m_creature->GetRespawnCoord(fX, fY, fZ, &fO);
                    m_creature->NearTeleportTo(fX, fY, fZ, fO);
                    m_creature->SetActiveObjectState(false);
                    Reset();
                    break;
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

            // Whoever logged out during the scene has missed its end
            if (!IsInScene())
            {
                ShowMinAtCart();
            }

            // Also while Min is away: nobody has to wait for the next rescue
            float fX, fY, fZ;
            m_creature->GetRespawnCoord(fX, fY, fZ);
            std::list<Player*> lPlayers = GetIslePlayers(m_creature, fX, fY, fZ, 15.0f, 8.0f);
            for (Player* pPlayer : lPlayers)
            {
                if (NeedsIsleCredit(pPlayer, QUEST_THE_MISSING_DRIVER, NPC_MIN_DIMWIND))
                {
                    pPlayer->KilledMonsterCredit(NPC_MIN_DIMWIND, m_creature->GetObjectGuid());
                    MoveToPier(pPlayer);
                    if (!IsInScene())
                    {
                        StartScene(aMinCues, countof(aMinCues));
                    }
                }
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_min_dimwindAI(pCreature);
    }
};

/*######
## 29414 The Way of the Tushui
## npc_aysa_tushui: shows the way to the cave
## npc_aysa_meditation: meditates there until Master Li Fei has spoken
######*/

enum
{
    QUEST_THE_WAY_OF_THE_TUSHUI = 29414,

    NPC_AYSA_GUIDE              = 59652,
    NPC_MASTER_LI_FEI           = 54856,
    NPC_TROUBLEMAKER            = 59637,
    NPC_TUSHUI_MONK             = 59649,

    SPELL_MEDITATION_BAR        = 116421,
    SPELL_SEE_SHANG_XI_AT_CAVE  = 49417,                    // he comes when the meditation is over
    SPELL_GHOST_VISUAL          = 22650,

    SAY_AYSA_MEET_ME            = -1860006,
    SAY_AYSA_KEEP_AT_BAY        = -1860007,
    SAY_AYSA_PATH               = -1860008,
    EMOTE_LI_FEI_FIRST          = -1860009,                 // 6 lines and his farewell

    MEDITATION_SECONDS          = 90,

    CUE_GUIDE_SAY               = 1,
    CUE_GUIDE_JUMP              = 2,
    CUE_GUIDE_RUN               = 3,
    CUE_GUIDE_GONE              = 4,

    CUE_AYSA_KEEP_AT_BAY        = 1,
    CUE_AYSA_WAVE               = 2,
    CUE_AYSA_LI_FEI             = 3,
    CUE_AYSA_LI_FEI_LINE        = 4,
    CUE_AYSA_CREDIT             = 5,
    CUE_AYSA_PATH               = 6,
    CUE_AYSA_END                = 7,
};

static const SceneCue aGuideCues[] =
{
    {   500, CUE_GUIDE_SAY },
    {  4025, CUE_GUIDE_JUMP },
    {  5631, CUE_GUIDE_JUMP },
    {  7644, CUE_GUIDE_JUMP },
    {  9656, CUE_GUIDE_RUN },
    { 17500, CUE_GUIDE_GONE },
};

static const ScenePoint aGuideJumps[] =
{
    { 1196.72f, 3492.85f, 90.98f },
    { 1192.29f, 3478.69f, 108.79f },
    { 1197.99f, 3460.63f, 103.04f },
};

static const ScenePoint aGuideRun[] =
{
    { 1185.67f, 3451.03f, 102.92f }, { 1178.18f, 3445.94f, 103.10f },
    { 1172.18f, 3443.94f, 104.35f }, { 1162.68f, 3441.19f, 105.10f },
    { 1149.95f, 3437.17f, 104.97f },
};

static const SceneCue aMeditationCues[] =
{
    {  2121, CUE_AYSA_WAVE },
    {  8400, CUE_AYSA_KEEP_AT_BAY },
    { 14149, CUE_AYSA_WAVE },
    { 25007, CUE_AYSA_WAVE },
    { 30000, CUE_AYSA_LI_FEI },
    { 33992, CUE_AYSA_LI_FEI_LINE },
    { 37097, CUE_AYSA_WAVE },
    { 44444, CUE_AYSA_LI_FEI_LINE },
    { 49156, CUE_AYSA_WAVE },
    { 56488, CUE_AYSA_LI_FEI_LINE },
    { 59951, CUE_AYSA_WAVE },
    { 67767, CUE_AYSA_LI_FEI_LINE },
    { 72057, CUE_AYSA_WAVE },
    { 78125, CUE_AYSA_LI_FEI_LINE },
    { 82930, CUE_AYSA_WAVE },
    { 84630, CUE_AYSA_LI_FEI_LINE },
    { 90000, CUE_AYSA_CREDIT },
    { 90600, CUE_AYSA_LI_FEI_LINE },
    { 92700, CUE_AYSA_PATH },
    { 97000, CUE_AYSA_END },
};

struct npc_aysa_tushui : public CreatureScript
{
    npc_aysa_tushui() : CreatureScript("npc_aysa_tushui") {}

    bool OnQuestAccept(Player* pPlayer, Creature* pCreature, Quest const* pQuest) override
    {
        if (pQuest->GetQuestId() == QUEST_THE_WAY_OF_THE_TUSHUI)
        {
            pPlayer->SummonCreature(NPC_AYSA_GUIDE, pCreature->GetPositionX(),
                pCreature->GetPositionY(), pCreature->GetPositionZ(),
                pCreature->GetOrientation(), TEMPSPAWN_TIMED_OR_DEAD_DESPAWN, 30000);

            // The guide takes her place
            pPlayer->RemoveAurasDueToSpell(SPELL_SEE_AYSA_AT_PIER);
        }
        return true;
    }
};

struct npc_aysa_tushui_guide : public CreatureScript
{
    npc_aysa_tushui_guide() : CreatureScript("npc_aysa_tushui_guide") {}

    struct npc_aysa_tushui_guideAI : public isle_actorAI
    {
        explicit npc_aysa_tushui_guideAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiJump(0)
        {
            StartScene(aGuideCues, countof(aGuideCues));
        }

        uint32 m_uiJump;

        void DoCue(uint32 uiAction) override
        {
            switch (uiAction)
            {
                case CUE_GUIDE_SAY:
                    DoScriptText(SAY_AYSA_MEET_ME, m_creature, GetIsleSummoner(m_creature));
                    break;
                case CUE_GUIDE_JUMP:
                {
                    ScenePoint const& to = aGuideJumps[m_uiJump++];
                    m_creature->GetMotionMaster()->MoveJump(to.fX, to.fY, to.fZ, 14.0f, 6.0f);
                    break;
                }
                case CUE_GUIDE_RUN:
                    MoveAlongPoints(m_creature, aGuideRun, countof(aGuideRun), 8.0f);
                    break;
                case CUE_GUIDE_GONE:
                    m_creature->ForcedDespawn();
                    break;
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_aysa_tushui_guideAI(pCreature);
    }
};

struct npc_aysa_meditation : public CreatureScript
{
    npc_aysa_meditation() : CreatureScript("npc_aysa_meditation") {}

    struct npc_aysa_meditationAI : public isle_actorAI
    {
        explicit npc_aysa_meditationAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiCheckTimer(1000), m_uiAloneTime(0), m_uiLine(0)
        {
        }

        uint32 m_uiCheckTimer;
        uint32 m_uiAloneTime;
        uint32 m_uiLine;
        ObjectGuid m_liFeiGuid;
        GuidList m_lTroublemakers;

        void SendWave()
        {
            for (uint32 i = 0; i < 2; ++i)
            {
                if (Creature* pTrouble = m_creature->SummonCreature(NPC_TROUBLEMAKER,
                        1180.5f + 4.0f * i, 3448.7f, 102.6f, 3.4f,
                        TEMPSPAWN_TIMED_OOC_OR_DEAD_DESPAWN, 45000))
                {
                    m_lTroublemakers.push_back(pTrouble->GetObjectGuid());
                    pTrouble->SetWalk(false);

                    Creature* pMonk = GetClosestCreatureWithEntry(m_creature, NPC_TUSHUI_MONK, 20.0f);
                    if (pMonk && pTrouble->AI())
                    {
                        pTrouble->AI()->AttackStart(pMonk);
                    }
                    if (!pTrouble->getVictim())
                    {
                        pTrouble->GetMotionMaster()->MovePoint(1, 1141.0f + 2.0f * i, 3435.0f, 105.6f);
                    }
                }
            }
        }

        // The bar has done its work, and Master Shang Xi waits outside
        void CallMasterShangXi()
        {
            std::list<Player*> lPlayers = GetIslePlayers(m_creature, m_creature->GetPositionX(),
                m_creature->GetPositionY(), m_creature->GetPositionZ(), 60.0f, 10.0f);
            for (Player* pPlayer : lPlayers)
            {
                if (pPlayer->GetQuestStatus(QUEST_THE_WAY_OF_THE_TUSHUI) == QUEST_STATUS_COMPLETE &&
                    pPlayer->HasAura(SPELL_MEDITATION_BAR))
                {
                    pPlayer->RemoveAurasDueToSpell(SPELL_MEDITATION_BAR);
                    pPlayer->CastSpell(pPlayer, SPELL_SEE_SHANG_XI_AT_CAVE, true);
                }
            }
        }

        void EndMeditation()
        {
            if (Creature* pLiFei = m_creature->GetMap()->GetCreature(m_liFeiGuid))
            {
                pLiFei->ForcedDespawn();
            }
            m_liFeiGuid.Clear();

            for (ObjectGuid const& guid : m_lTroublemakers)
            {
                Creature* pTrouble = m_creature->GetMap()->GetCreature(guid);
                if (pTrouble && pTrouble->IsAlive())
                {
                    pTrouble->ForcedDespawn();
                }
            }
            m_lTroublemakers.clear();
            StopScene();
        }

        void DoCue(uint32 uiAction) override
        {
            switch (uiAction)
            {
                case CUE_AYSA_KEEP_AT_BAY:
                    DoScriptText(SAY_AYSA_KEEP_AT_BAY, m_creature);
                    break;
                case CUE_AYSA_WAVE:
                    SendWave();
                    break;
                case CUE_AYSA_LI_FEI:
                    if (Creature* pLiFei = m_creature->SummonCreature(NPC_MASTER_LI_FEI,
                            1130.46f, 3435.93f, 105.57f, 5.72f, TEMPSPAWN_TIMED_OR_DEAD_DESPAWN, 90000))
                    {
                        m_liFeiGuid = pLiFei->GetObjectGuid();
                        pLiFei->CastSpell(pLiFei, SPELL_GHOST_VISUAL, true);
                    }
                    break;
                case CUE_AYSA_LI_FEI_LINE:
                    if (Creature* pLiFei = m_creature->GetMap()->GetCreature(m_liFeiGuid))
                    {
                        DoScriptText(EMOTE_LI_FEI_FIRST - int32(m_uiLine), pLiFei);
                    }
                    ++m_uiLine;
                    break;
                case CUE_AYSA_CREDIT:
                    CreditIslePlayers(m_creature, QUEST_THE_WAY_OF_THE_TUSHUI, NPC_MASTER_LI_FEI, 60.0f);
                    CallMasterShangXi();
                    break;
                case CUE_AYSA_PATH:
                    DoScriptText(SAY_AYSA_PATH, m_creature);
                    break;
                case CUE_AYSA_END:
                    EndMeditation();
                    break;
            }
        }

        void UpdateActor(uint32 uiDiff) override
        {
            if (m_uiCheckTimer > uiDiff)
            {
                m_uiCheckTimer -= uiDiff;
                return;
            }
            m_uiCheckTimer = 1000;

            bool bPlayerNear = false;
            uint32 uiSeconds = IsInScene() ?
                std::min(GetSceneTime() / IN_MILLISECONDS, uint32(MEDITATION_SECONDS)) : 0;
            std::list<Player*> lPlayers = GetIslePlayers(m_creature, m_creature->GetPositionX(),
                m_creature->GetPositionY(), m_creature->GetPositionZ(), IsInScene() ? 60.0f : 25.0f, 10.0f);
            for (Player* pPlayer : lPlayers)
            {
                if (IsOnIsleQuest(pPlayer, QUEST_THE_WAY_OF_THE_TUSHUI))
                {
                    bPlayerNear = true;
                    if (pPlayer->HasAura(SPELL_MEDITATION_BAR))
                    {
                        SetIsleProgress(pPlayer, uiSeconds, MEDITATION_SECONDS);
                    }
                }
            }

            if (!IsInScene())
            {
                if (bPlayerNear)
                {
                    m_uiLine = 0;
                    m_uiAloneTime = 0;
                    StartScene(aMeditationCues, countof(aMeditationCues));
                }
                return;
            }

            // Nobody left to defend her: the next player begins anew
            m_uiAloneTime = bPlayerNear ? 0 : m_uiAloneTime + 1000;
            if (m_uiAloneTime >= 10000 && uiSeconds < MEDITATION_SECONDS)
            {
                EndMeditation();
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_aysa_meditationAI(pCreature);
    }
};

/*######
## 29523 Fanning the Flames
######*/

enum
{
    QUEST_FANNING_THE_FLAMES    = 29523,

    NPC_LIVING_AIR              = 54631,

    SPELL_LIVING_AIR_LIGHTNING  = 109062,
    SPELL_LIGHTNING_BOLT        = 73212,
    SPELL_LIGHTNING_CLOUD       = 108693,
};

// The Wind Stone at the shrine; 106299 itself is only a dummy
struct spell_summon_living_air : public SpellScript
{
    spell_summon_living_air() : SpellScript("spell_summon_living_air") {}

    bool EffectDummy(Unit* pCaster, uint32 /*uiSpellId*/, SpellEffectIndex /*uiEffIndex*/,
                     Object* pTarget, ObjectGuid /*originalCasterGuid*/) override
    {
        Player* pPlayer = pCaster->ToPlayer();
        WorldObject* pShrine = pTarget ? static_cast<WorldObject*>(pTarget) : nullptr;
        if (!pShrine || !IsOnIsleQuest(pPlayer, QUEST_FANNING_THE_FLAMES) ||
            GetIsleCompanion(pPlayer, NPC_LIVING_AIR, 60.0f))
        {
            return true;
        }

        float fX, fY, fZ;
        pShrine->GetNearPoint(pShrine, fX, fY, fZ, 0.0f, 5.0f, frand(0.0f, 2 * M_PI_F));
        pPlayer->SummonCreature(NPC_LIVING_AIR, fX, fY, fZ, pShrine->GetAngle(pPlayer),
                                TEMPSPAWN_TIMED_OOC_OR_DEAD_DESPAWN, 60000);
        return true;
    }
};

struct npc_living_air : public CreatureScript
{
    npc_living_air() : CreatureScript("npc_living_air") {}

    struct npc_living_airAI : public ScriptedAI
    {
        explicit npc_living_airAI(Creature* pCreature) : ScriptedAI(pCreature),
            m_uiAttackTimer(1000), m_uiBoltTimer(3000), m_uiCloudTimer(7000)
        {
        }

        uint32 m_uiAttackTimer;
        uint32 m_uiBoltTimer;
        uint32 m_uiCloudTimer;

        void Reset() override
        {
            m_uiBoltTimer = 3000;
            m_uiCloudTimer = 7000;
        }

        void UpdateAI(const uint32 uiDiff) override
        {
            if (m_uiAttackTimer)
            {
                if (m_uiAttackTimer > uiDiff)
                {
                    m_uiAttackTimer -= uiDiff;
                    return;
                }
                m_uiAttackTimer = 0;
                Player* pSummoner = GetIsleSummoner(m_creature);
                if (pSummoner && pSummoner->IsAlive())
                {
                    AttackStart(pSummoner);
                }
            }

            if (!m_creature->SelectHostileTarget() || !m_creature->getVictim())
            {
                return;
            }

            if (m_uiBoltTimer <= uiDiff)
            {
                DoCastSpellIfCan(m_creature->getVictim(), SPELL_LIGHTNING_BOLT);
                m_uiBoltTimer = 3000;
            }
            else
            {
                m_uiBoltTimer -= uiDiff;
            }

            if (m_uiCloudTimer <= uiDiff)
            {
                DoCastSpellIfCan(m_creature->getVictim(), SPELL_LIGHTNING_CLOUD);
                m_uiCloudTimer = 7000;
            }
            else
            {
                m_uiCloudTimer -= uiDiff;
            }

            DoMeleeAttackIfReady();
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_living_airAI(pCreature);
    }
};

/*######
## 29422 Huo, the Spirit of Fire
## 29423 The Passion of Shen-zin Su
######*/

enum
{
    QUEST_HUO                   = 29422,
    QUEST_THE_PASSION           = 29423,

    NPC_HUO                     = 54787,
    NPC_HUO_FOLLOWER            = 54958,
    NPC_SHANG_XI_TEMPLE         = 54786,
    NPC_AYSA_TEMPLE             = 61126,
    NPC_JI_TEMPLE               = 61127,
    NPC_FIRE_AT_TEMPLE_CREDIT   = 61128,

    SPELL_BLESSING_OF_HUO       = 102630,
    SPELL_FAN_THE_FLAMES        = 102522,
    SPELL_FAN_THROW_WOOD        = 109090,
    SPELL_FAN_BLOW_AIR          = 109095,
    SPELL_FAN_BLOW_AIR_BIG      = 109105,
    SPELL_FAN_BLOW_AIR_BIGGER   = 109109,

    FAN_TICK                    = 750,
    FAN_TICKS                   = 14,

    SAY_SHANG_XI_WELCOME_HUO    = -1860016,
    SAY_SHANG_XI_CONQUERED      = -1860017,
    SAY_SHANG_XI_PROBLEM        = -1860018,
    SAY_SHANG_XI_SPIRITS        = -1860019,
    SAY_SHANG_XI_JI             = -1860020,
    SAY_SHANG_XI_AYSA           = -1860021,
    SAY_SHANG_XI_YOU            = -1860022,
    SAY_JI_ON_IT                = -1860023,
    SAY_AYSA_YES_MASTER         = -1860024,

    STUDENTS_WAIT               = 5 * MINUTE * IN_MILLISECONDS,

    CUE_TEMPLE_CONQUERED        = 1,
    CUE_TEMPLE_PROBLEM          = 2,
    CUE_TEMPLE_SPIRITS          = 3,
    CUE_TEMPLE_SEND_JI          = 4,
    CUE_TEMPLE_JI_LEAVES        = 5,
    CUE_TEMPLE_SEND_AYSA        = 6,
    CUE_TEMPLE_AYSA_LEAVES      = 7,
    CUE_TEMPLE_YOU              = 8,
};

static const SceneCue aTempleCues[] =
{
    {   750, CUE_TEMPLE_CONQUERED },
    { 10000, CUE_TEMPLE_PROBLEM },
    { 25250, CUE_TEMPLE_SPIRITS },
    { 39000, CUE_TEMPLE_SEND_JI },
    { 48250, CUE_TEMPLE_JI_LEAVES },
    { 51000, CUE_TEMPLE_SEND_AYSA },
    { 58625, CUE_TEMPLE_AYSA_LEAVES },
    { 61450, CUE_TEMPLE_YOU },
};

static const ScenePoint aTempleBrazier = { 955.12f, 3604.04f, 200.72f };

// He sleeps in his brazier. Huo's Offerings are a spell of twelve seconds, in which
// the player feeds him and fans his flames harder and harder; the last blow wakes him.
struct npc_huo_resting : public CreatureScript
{
    npc_huo_resting() : CreatureScript("npc_huo_resting") {}

    struct npc_huo_restingAI : public isle_actorAI
    {
        explicit npc_huo_restingAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiTickTimer(FAN_TICK)
        {
        }

        uint32 m_uiTickTimer;
        std::map<ObjectGuid, uint32> m_mTicks;

        static uint32 GetFanSpell(uint32 uiTick)
        {
            if (uiTick <= 4)
            {
                return SPELL_FAN_THROW_WOOD;
            }
            if (uiTick <= 9)
            {
                return SPELL_FAN_BLOW_AIR;
            }
            return uiTick < FAN_TICKS ? SPELL_FAN_BLOW_AIR_BIG : SPELL_FAN_BLOW_AIR_BIGGER;
        }

        void UpdateActor(uint32 uiDiff) override
        {
            if (m_uiTickTimer > uiDiff)
            {
                m_uiTickTimer -= uiDiff;
                return;
            }
            // Carry the delay over: the spell ends soon after the last blow
            m_uiTickTimer = FAN_TICK - std::min<uint32>(uiDiff - m_uiTickTimer, FAN_TICK);

            // Whoever stops fanning has to begin again
            std::map<ObjectGuid, uint32> mTicks;
            std::list<Player*> lPlayers = GetIslePlayers(m_creature, m_creature->GetPositionX(),
                m_creature->GetPositionY(), m_creature->GetPositionZ(), 20.0f, 10.0f);
            for (Player* pPlayer : lPlayers)
            {
                if (!pPlayer->HasAura(SPELL_FAN_THE_FLAMES) ||
                    !NeedsIsleCredit(pPlayer, QUEST_HUO, NPC_HUO))
                {
                    continue;
                }

                uint32 uiTick = m_mTicks[pPlayer->GetObjectGuid()] + 1;
                pPlayer->CastSpell(m_creature, GetFanSpell(uiTick), true);
                if (uiTick < FAN_TICKS)
                {
                    mTicks[pPlayer->GetObjectGuid()] = uiTick;
                }
                else if (NeedsIsleCredit(pPlayer, QUEST_HUO, NPC_HUO))
                {
                    pPlayer->KilledMonsterCredit(NPC_HUO, m_creature->GetObjectGuid());
                }
            }
            m_mTicks.swap(mTicks);
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_huo_restingAI(pCreature);
    }
};

struct npc_huo : public CreatureScript
{
    npc_huo() : CreatureScript("npc_huo") {}

    struct npc_huoAI : public isle_actorAI
    {
        explicit npc_huoAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiCheckTimer(1000)
        {
        }

        uint32 m_uiCheckTimer;

        // On taking the quest, and again for whoever has lost him on the way
        void UpdateActor(uint32 uiDiff) override
        {
            if (m_uiCheckTimer > uiDiff)
            {
                m_uiCheckTimer -= uiDiff;
                return;
            }
            m_uiCheckTimer = 1000;

            std::list<Player*> lPlayers = GetIslePlayers(m_creature, m_creature->GetPositionX(),
                m_creature->GetPositionY(), m_creature->GetPositionZ(), 12.0f, 10.0f);
            for (Player* pPlayer : lPlayers)
            {
                if (NeedsIsleCredit(pPlayer, QUEST_THE_PASSION, NPC_FIRE_AT_TEMPLE_CREDIT) &&
                    !GetIsleCompanion(pPlayer, NPC_HUO_FOLLOWER))
                {
                    pPlayer->CastSpell(pPlayer, SPELL_BLESSING_OF_HUO, true);
                    pPlayer->SummonCreature(NPC_HUO_FOLLOWER, m_creature->GetPositionX(),
                        m_creature->GetPositionY(), m_creature->GetPositionZ(),
                        m_creature->GetOrientation(), TEMPSPAWN_DEAD_DESPAWN, 0, true);
                }
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_huoAI(pCreature);
    }
};

struct npc_huo_follower : public CreatureScript
{
    npc_huo_follower() : CreatureScript("npc_huo_follower") {}

    struct npc_huo_followerAI : public isle_actorAI
    {
        explicit npc_huo_followerAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiCheckTimer(500), m_bFollowing(false), m_bArrived(false)
        {
        }

        uint32 m_uiCheckTimer;
        bool m_bFollowing;
        bool m_bArrived;

        void UpdateActor(uint32 uiDiff) override
        {
            if (m_bArrived)
            {
                return;
            }
            if (m_uiCheckTimer > uiDiff)
            {
                m_uiCheckTimer -= uiDiff;
                return;
            }
            m_uiCheckTimer = 500;

            Player* pPlayer = GetIsleSummoner(m_creature);
            if (!pPlayer || pPlayer->GetQuestStatus(QUEST_THE_PASSION) != QUEST_STATUS_INCOMPLETE)
            {
                m_creature->ForcedDespawn();
                return;
            }

            if (!m_bFollowing || !m_creature->IsWithinDistInMap(pPlayer, 60.0f))
            {
                if (m_bFollowing)
                {
                    m_creature->NearTeleportTo(pPlayer->GetPositionX(), pPlayer->GetPositionY(),
                                               pPlayer->GetPositionZ(), pPlayer->GetOrientation());
                }
                m_creature->GetMotionMaster()->MoveFollow(pPlayer, 2.0f, M_PI_F / 2);
                m_bFollowing = true;
            }

            Creature* pShangXi = GetClosestCreatureWithEntry(pPlayer, NPC_SHANG_XI_TEMPLE, 25.0f);
            if (pShangXi && pShangXi->IsWithinDistInMap(pPlayer, 25.0f))
            {
                m_bArrived = true;
                pPlayer->KilledMonsterCredit(NPC_FIRE_AT_TEMPLE_CREDIT);
                DoScriptText(SAY_SHANG_XI_WELCOME_HUO, pShangXi, pPlayer);
                SendAIEvent(AI_EVENT_CUSTOM_A, pPlayer, pShangXi);

                m_creature->GetMotionMaster()->Clear();
                m_creature->GetMotionMaster()->MoveIdle();
                MoveAlongPoints(m_creature, &aTempleBrazier, 1, 7.0f, true);
                m_creature->ForcedDespawn(60000);
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_huo_followerAI(pCreature);
    }
};

// His students come when the temple flames burn again. He speaks to them and the player
// as soon as Huo is handed over, and has his next quest only when he has finished.
struct npc_master_shang_xi_temple : public CreatureScript
{
    npc_master_shang_xi_temple() : CreatureScript("npc_master_shang_xi_temple") {}

    struct npc_master_shang_xi_templeAI : public isle_actorAI
    {
        explicit npc_master_shang_xi_templeAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiStudentsTimer(0)
        {
        }

        uint32 m_uiStudentsTimer;

        ObjectGuid m_playerGuid;
        ObjectGuid m_aysaGuid;
        ObjectGuid m_jiGuid;

        Creature* SummonStudent(uint32 uiEntry, float fX, float fY, float fZ, ScenePoint const& to)
        {
            Creature* pStudent = m_creature->SummonCreature(uiEntry, fX, fY, fZ, 2.8f,
                                                            TEMPSPAWN_DEAD_DESPAWN, 0);
            if (pStudent)
            {
                pStudent->GetMotionMaster()->MovePoint(1, to.fX, to.fY, to.fZ);
            }
            return pStudent;
        }

        void ReceiveAIEvent(AIEventType eventType, Creature* /*pSender*/, Unit* /*pInvoker*/, uint32 /*uiMiscValue*/) override
        {
            if (eventType == AI_EVENT_CUSTOM_A && !IsInScene())
            {
                GatherStudents();
            }
        }

        // They wait a few minutes for the player to hand in the quest
        void GatherStudents()
        {
            m_uiStudentsTimer = STUDENTS_WAIT;
            Map* pMap = m_creature->GetMap();
            if (pMap->GetCreature(m_aysaGuid) && pMap->GetCreature(m_jiGuid))
            {
                return;
            }
            DismissStudents();
            Creature* pAysa = SummonStudent(NPC_AYSA_TEMPLE, 968.27f, 3602.21f, 196.64f,
                                            { 966.37f, 3602.76f, 196.48f });
            m_aysaGuid = pAysa ? pAysa->GetObjectGuid() : ObjectGuid();
            Creature* pJi = SummonStudent(NPC_JI_TEMPLE, 971.56f, 3607.80f, 195.71f,
                                          { 966.15f, 3607.09f, 196.51f });
            m_jiGuid = pJi ? pJi->GetObjectGuid() : ObjectGuid();
        }

        void DismissStudents()
        {
            for (ObjectGuid const& guid : { m_aysaGuid, m_jiGuid })
            {
                if (Creature* pStudent = m_creature->GetMap()->GetCreature(guid))
                {
                    pStudent->ForcedDespawn();
                }
            }
        }

        void UpdateActor(uint32 uiDiff) override
        {
            if (!m_uiStudentsTimer || IsInScene())
            {
                return;
            }
            if (m_uiStudentsTimer > uiDiff)
            {
                m_uiStudentsTimer -= uiDiff;
                return;
            }
            m_uiStudentsTimer = 0;
            DismissStudents();
        }

        void Begin(Player* pPlayer)
        {
            if (IsInScene())
            {
                return;
            }
            m_playerGuid = pPlayer->GetObjectGuid();
            GatherStudents();
            m_uiStudentsTimer = 0;
            m_creature->RemoveFlag(UNIT_NPC_FLAGS, UNIT_NPC_FLAG_QUESTGIVER);
            StartScene(aTempleCues, countof(aTempleCues));
        }

        void SendAway(ObjectGuid guid, int32 iText, ScenePoint const& to)
        {
            if (Creature* pStudent = m_creature->GetMap()->GetCreature(guid))
            {
                DoScriptText(iText, pStudent);
                pStudent->SetWalk(false);
                pStudent->GetMotionMaster()->MovePoint(2, to.fX, to.fY, to.fZ);
                pStudent->ForcedDespawn(8000);
            }
        }

        void DoCue(uint32 uiAction) override
        {
            Player* pPlayer = m_creature->GetMap()->GetPlayer(m_playerGuid);
            switch (uiAction)
            {
                case CUE_TEMPLE_CONQUERED:
                    DoScriptText(SAY_SHANG_XI_CONQUERED, m_creature, pPlayer);
                    break;
                case CUE_TEMPLE_PROBLEM:
                    DoScriptText(SAY_SHANG_XI_PROBLEM, m_creature, pPlayer);
                    break;
                case CUE_TEMPLE_SPIRITS:
                    DoScriptText(SAY_SHANG_XI_SPIRITS, m_creature, pPlayer);
                    break;
                case CUE_TEMPLE_SEND_JI:
                    DoScriptText(SAY_SHANG_XI_JI, m_creature, pPlayer);
                    break;
                case CUE_TEMPLE_JI_LEAVES:
                    SendAway(m_jiGuid, SAY_JI_ON_IT, { 950.76f, 3588.81f, 196.82f });
                    break;
                case CUE_TEMPLE_SEND_AYSA:
                    DoScriptText(SAY_SHANG_XI_AYSA, m_creature, pPlayer);
                    break;
                case CUE_TEMPLE_AYSA_LEAVES:
                    SendAway(m_aysaGuid, SAY_AYSA_YES_MASTER, { 943.13f, 3572.15f, 193.65f });
                    break;
                case CUE_TEMPLE_YOU:
                    DoScriptText(SAY_SHANG_XI_YOU, m_creature, pPlayer);
                    m_creature->SetFlag(UNIT_NPC_FLAGS, UNIT_NPC_FLAG_QUESTGIVER);
                    if (pPlayer)
                    {
                        pPlayer->SendQuestGiverStatusMultiple();
                    }
                    break;
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_master_shang_xi_templeAI(pCreature);
    }

    bool OnQuestRewarded(Player* pPlayer, Creature* pCreature, Quest const* pQuest) override
    {
        if (pQuest->GetQuestId() == QUEST_THE_PASSION)
        {
            if (npc_master_shang_xi_templeAI* pAI = dynamic_cast<npc_master_shang_xi_templeAI*>(pCreature->AI()))
            {
                pAI->Begin(pPlayer);
            }
        }
        return false;
    }
};

void AddSC_wandering_isle_temple()
{
    Script* s;

    s = new npc_min_dimwind();
    s->RegisterSelf();
    s = new npc_aysa_tushui();
    s->RegisterSelf();
    s = new npc_aysa_tushui_guide();
    s->RegisterSelf();
    s = new npc_aysa_meditation();
    s->RegisterSelf();
    s = new spell_summon_living_air();
    s->RegisterSelf();
    s = new npc_living_air();
    s->RegisterSelf();
    s = new npc_huo_resting();
    s->RegisterSelf();
    s = new npc_huo();
    s->RegisterSelf();
    s = new npc_huo_follower();
    s->RegisterSelf();
    s = new npc_master_shang_xi_temple();
    s->RegisterSelf();
}
