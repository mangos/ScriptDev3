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
 * SDName:      Wandering_Isle_Airship
 * SD%Complete: 90
 * SDComment:   Quest support: 29790, 29791, 29792, 29794, 29799, 30767.
 *              The explosion of 30767 is shown in the world: the film of the
 *              original is not known.
 * SDCategory:  The Wandering Isle
 * EndScriptData
 */

/**
 * ContentData
 * npc_master_shang_xi_staves
 * npc_shang_xi_balloon
 * npc_shang_xi_balloon_ride
 * at_wandering_isle_gate
 * npc_aysa_gate
 * npc_injured_sailor
 * npc_aysa_thorn
 * npc_wound_healer
 * npc_ji_wound
 * npc_trapped_healer
 * EndContentData
 */

// Places, times and lines of the scenes: ProjectSkyfire's scripts of the
// island, which were made from recordings of the 5.4 servers.

#include "precompiled.h"
#include "wandering_isle.h"
#include "TransportSystem.h"

/*######
## npc_master_shang_xi_staves: 29790 Passing Wisdom
######*/

enum
{
    QUEST_PASSING_WISDOM        = 29790,

    NPC_WALKING_STICK           = 57874,
    NPC_PLANTING_STAVE_CREDIT   = 56688,

    SAY_STAVES_FIRST            = -1860027,                 // 6 lines

    CUE_STAVES_WALK             = 1,
    CUE_STAVES_SAY              = 2,
    CUE_STAVES_FACE             = 3,
    CUE_STAVES_PLANT            = 4,
    CUE_STAVES_KNEEL            = 5,
    CUE_STAVES_CREDIT           = 6,
    CUE_STAVES_HOME             = 7,
};

static const SceneCue aStavesCues[] =
{
    {   500, CUE_STAVES_WALK },
    {  3500, CUE_STAVES_SAY },
    { 13500, CUE_STAVES_SAY },
    { 19500, CUE_STAVES_WALK },
    { 21500, CUE_STAVES_FACE },
    { 29500, CUE_STAVES_SAY },
    { 33500, CUE_STAVES_WALK },
    { 34500, CUE_STAVES_WALK },
    { 35500, CUE_STAVES_WALK },
    { 36500, CUE_STAVES_PLANT },
    { 37500, CUE_STAVES_SAY },
    { 42500, CUE_STAVES_WALK },
    { 44500, CUE_STAVES_SAY },
    { 49500, CUE_STAVES_SAY },
    { 54500, CUE_STAVES_KNEEL },
    { 56500, CUE_STAVES_CREDIT },
    { 80000, CUE_STAVES_HOME },
};

static const ScenePoint aStavesWalk[] =
{
    { 871.06f, 4460.55f, 241.34f }, { 868.01f, 4464.84f, 241.60f },
    { 869.68f, 4467.75f, 241.67f }, { 872.24f, 4467.27f, 241.61f },
    { 872.79f, 4465.13f, 241.33f }, { 874.21f, 4464.75f, 241.35f },
};

struct npc_master_shang_xi_staves : public CreatureScript
{
    npc_master_shang_xi_staves() : CreatureScript("npc_master_shang_xi_staves") {}

    struct npc_master_shang_xi_stavesAI : public isle_actorAI
    {
        explicit npc_master_shang_xi_stavesAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiCheckTimer(1000), m_uiPoint(0), m_uiLine(0)
        {
        }

        uint32 m_uiCheckTimer;
        uint32 m_uiPoint;
        uint32 m_uiLine;
        ObjectGuid m_playerGuid;

        void DoCue(uint32 uiAction) override
        {
            switch (uiAction)
            {
                case CUE_STAVES_WALK:
                {
                    ScenePoint const& to = aStavesWalk[m_uiPoint++];
                    m_creature->GetMotionMaster()->MovePoint(m_uiPoint, to.fX, to.fY, to.fZ);
                    break;
                }
                case CUE_STAVES_SAY:
                    DoScriptText(SAY_STAVES_FIRST - int32(m_uiLine++), m_creature,
                                 m_creature->GetMap()->GetPlayer(m_playerGuid));
                    break;
                case CUE_STAVES_FACE:
                    m_creature->SetFacingTo(M_PI_F / 4);
                    break;
                case CUE_STAVES_PLANT:
                    if (Creature* pStick = m_creature->SummonCreature(NPC_WALKING_STICK,
                            873.09f, 4462.26f, 241.41f, 3.80f, TEMPSPAWN_TIMED_OR_DEAD_DESPAWN, 45000))
                    {
                        m_creature->SetFacingToObject(pStick);
                    }
                    break;
                case CUE_STAVES_KNEEL:
                    m_creature->HandleEmoteCommand(EMOTE_ONESHOT_KNEEL);
                    break;
                case CUE_STAVES_CREDIT:
                    CreditIslePlayers(m_creature, QUEST_PASSING_WISDOM, NPC_PLANTING_STAVE_CREDIT, 30.0f);
                    break;
                case CUE_STAVES_HOME:
                    m_creature->GetMotionMaster()->MoveTargetedHome();
                    break;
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
            m_uiCheckTimer = 1000;

            std::list<Player*> lPlayers = GetIslePlayers(m_creature, m_creature->GetPositionX(),
                m_creature->GetPositionY(), m_creature->GetPositionZ(), 15.0f, 10.0f);
            for (Player* pPlayer : lPlayers)
            {
                if (NeedsIsleCredit(pPlayer, QUEST_PASSING_WISDOM, NPC_PLANTING_STAVE_CREDIT))
                {
                    m_playerGuid = pPlayer->GetObjectGuid();
                    m_uiPoint = 0;
                    m_uiLine = 0;
                    StartScene(aStavesCues, countof(aStavesCues));
                    return;
                }
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_master_shang_xi_stavesAI(pCreature);
    }
};

/*######
## 29791 The Suffering of Shen-zin Su
## npc_shang_xi_balloon: stands ready on the platform
## npc_shang_xi_balloon_ride: takes one player around the turtle's head
######*/

enum
{
    QUEST_THE_SUFFERING         = 29791,

    NPC_BALLOON_RIDE            = 55649,
    NPC_BALLOON_AYSA            = 56661,
    NPC_BALLOON_JI              = 56660,
    NPC_VOICE_OF_SHEN_ZIN_SU    = 56676,
    NPC_BOARD_BALLOON_CREDIT    = 56378,
    NPC_SPEAK_SHEN_ZIN_SU_CREDIT = 55939,

    SPELL_RIDE_BALLOON          = 46598,
    SPELL_BALLOON_PARACHUTE     = 45472,

    SAY_BALLOON_FIRST           = -1860033,                 // 24 lines

    SEAT_BALLOON_PLAYER         = 0,
    SEAT_BALLOON_AYSA           = 1,
    SEAT_BALLOON_JI             = 2,

    BALLOON_FLIGHT_TIME         = 214532,
    BALLOON_CREDIT_TIME         = 185594,
};

struct BalloonLeg
{
    uint32 uiTime, uiDuration, uiFirst, uiCount;
};

struct BalloonLine
{
    uint32 uiTime, uiSpeaker;
};

static const ScenePoint aBalloonRoute[] =
{
    {  934.24f, 4571.04f, 233.65f }, { 1015.72f, 4604.33f, 216.55f },
    { 1056.45f, 4658.66f, 187.74f }, { 1081.42f, 4796.38f, 157.66f },
    { 1091.85f, 4926.62f, 137.93f }, { 1026.33f, 5137.10f, 138.06f },
    {  818.29f, 5216.31f, 134.64f }, {  621.72f, 5132.56f, 142.15f },
    {  547.26f, 5035.91f, 130.49f }, {  440.75f, 4867.26f, 117.58f },
    {  403.52f, 4650.16f,  81.14f }, {  341.30f, 4475.94f,  75.50f },
    {  222.56f, 4369.27f,  93.21f }, {  164.76f, 4297.13f, 112.24f },
    {  131.75f, 4156.71f, 124.64f }, {  123.95f, 4109.05f, 124.64f },
    {  112.05f, 3931.90f, 128.34f }, {  218.50f, 3824.77f, 137.58f },
    {  388.92f, 3765.61f, 159.47f }, {  596.57f, 3689.25f, 183.04f },
    {  745.19f, 3664.53f, 194.05f },
};

static const BalloonLeg aBalloonLegs[] =
{
    {      0, 44491,  0, 4 },
    {  44179, 98889,  4, 4 },
    { 142990, 42320,  8, 7 },
    { 185594, 29142, 15, 6 },
};

static const BalloonLine aBalloonLines[] =
{
    {     93, NPC_BALLOON_JI },   {   3307, NPC_BALLOON_AYSA },
    {   9734, NPC_BALLOON_JI },   {  20202, NPC_BALLOON_AYSA },
    {  25818, NPC_BALLOON_JI },   {  31434, NPC_BALLOON_AYSA },
    {  44289, NPC_BALLOON_AYSA }, {  51511, NPC_BALLOON_AYSA },
    {  57533, NPC_VOICE_OF_SHEN_ZIN_SU }, {  71199, NPC_VOICE_OF_SHEN_ZIN_SU },
    {  84849, NPC_VOICE_OF_SHEN_ZIN_SU }, {  98499, NPC_VOICE_OF_SHEN_ZIN_SU },
    { 113350, NPC_BALLOON_AYSA }, { 120183, NPC_VOICE_OF_SHEN_ZIN_SU },
    { 135065, NPC_BALLOON_AYSA }, { 141898, NPC_VOICE_OF_SHEN_ZIN_SU },
    { 148716, NPC_BALLOON_JI },   { 155143, NPC_BALLOON_JI },
    { 161586, NPC_BALLOON_AYSA }, { 176063, NPC_BALLOON_JI },
    { 182490, NPC_BALLOON_AYSA }, { 189713, NPC_BALLOON_JI },
    { 196967, NPC_BALLOON_AYSA }, { 203394, NPC_BALLOON_AYSA },
};

struct npc_shang_xi_balloon : public CreatureScript
{
    npc_shang_xi_balloon() : CreatureScript("npc_shang_xi_balloon") {}

    bool OnSpellClick(Player* pPlayer, Creature* pCreature, uint32 /*uiSpellId*/) override
    {
        if (IsOnIsleQuest(pPlayer, QUEST_THE_SUFFERING) && !pPlayer->IsBoarded() &&
            !GetIsleCompanion(pPlayer, NPC_BALLOON_RIDE))
        {
            pPlayer->SummonCreature(NPC_BALLOON_RIDE, pCreature->GetPositionX(),
                pCreature->GetPositionY(), pCreature->GetPositionZ(),
                pCreature->GetOrientation(), TEMPSPAWN_DEAD_DESPAWN, 0, true);
        }
        return true;
    }
};

struct npc_shang_xi_balloon_ride : public CreatureScript
{
    npc_shang_xi_balloon_ride() : CreatureScript("npc_shang_xi_balloon_ride") {}

    struct npc_shang_xi_balloon_rideAI : public isle_actorAI
    {
        explicit npc_shang_xi_balloon_rideAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiFlightTime(0), m_uiLeg(0), m_uiLine(0), m_bBoarded(false), m_bCredited(false)
        {
        }

        uint32 m_uiFlightTime;
        uint32 m_uiLeg;
        uint32 m_uiLine;
        bool m_bBoarded;
        bool m_bCredited;
        ObjectGuid m_aysaGuid;
        ObjectGuid m_jiGuid;

        void TakeSeat(Unit* pPassenger, int32 iSeat)
        {
            int32 iBasePoints = iSeat + 1;
            pPassenger->CastCustomSpell(m_creature, SPELL_RIDE_BALLOON, &iBasePoints,
                                        nullptr, nullptr, true);
        }

        ObjectGuid SummonCrew(uint32 uiEntry, int32 iSeat)
        {
            Creature* pCrew = m_creature->SummonCreature(uiEntry, m_creature->GetPositionX(),
                m_creature->GetPositionY(), m_creature->GetPositionZ(),
                m_creature->GetOrientation(), TEMPSPAWN_DEAD_DESPAWN, 0);
            if (!pCrew)
            {
                return ObjectGuid();
            }
            TakeSeat(pCrew, iSeat);
            return pCrew->GetObjectGuid();
        }

        bool IsAboard(Player* pPlayer)
        {
            return pPlayer && pPlayer->IsBoarded() &&
                   pPlayer->GetTransportInfo()->GetTransport() == m_creature;
        }

        void EndFlight(Player* pPlayer)
        {
            if (IsAboard(pPlayer))
            {
                m_creature->RemoveSpellsCausingAura(SPELL_AURA_CONTROL_VEHICLE, pPlayer->GetObjectGuid());
            }
            // Also for whoever has jumped out on the way
            if (pPlayer && pPlayer->IsAlive() && m_bBoarded)
            {
                pPlayer->CastSpell(pPlayer, SPELL_BALLOON_PARACHUTE, true);
            }

            for (ObjectGuid guid : { m_aysaGuid, m_jiGuid })
            {
                if (Creature* pCrew = m_creature->GetMap()->GetCreature(guid))
                {
                    pCrew->ForcedDespawn();
                }
            }
            m_creature->ForcedDespawn();
        }

        void Speak(uint32 uiLine, Player* pPlayer)
        {
            Creature* pSpeaker = nullptr;
            switch (aBalloonLines[uiLine].uiSpeaker)
            {
                case NPC_BALLOON_AYSA:
                    pSpeaker = m_creature->GetMap()->GetCreature(m_aysaGuid);
                    break;
                case NPC_BALLOON_JI:
                    pSpeaker = m_creature->GetMap()->GetCreature(m_jiGuid);
                    break;
                default:
                    // His voice has to reach the balloon wherever it is
                    pSpeaker = m_creature->SummonCreature(NPC_VOICE_OF_SHEN_ZIN_SU,
                        m_creature->GetPositionX(), m_creature->GetPositionY(),
                        m_creature->GetPositionZ() - 10.0f, 0.0f, TEMPSPAWN_TIMED_OR_DEAD_DESPAWN, 1000);
                    if (pSpeaker)
                    {
                        pSpeaker->SetVisibility(VISIBILITY_OFF);
                    }
                    break;
            }
            if (pSpeaker)
            {
                DoScriptText(SAY_BALLOON_FIRST - int32(uiLine), pSpeaker, pPlayer);
            }
        }

        void UpdateActor(uint32 uiDiff) override
        {
            Player* pPlayer = GetIsleSummoner(m_creature);
            if (!m_bBoarded)
            {
                if (!pPlayer)
                {
                    m_creature->ForcedDespawn();
                    return;
                }
                m_aysaGuid = SummonCrew(NPC_BALLOON_AYSA, SEAT_BALLOON_AYSA);
                m_jiGuid = SummonCrew(NPC_BALLOON_JI, SEAT_BALLOON_JI);
                TakeSeat(pPlayer, SEAT_BALLOON_PLAYER);
                m_bBoarded = IsAboard(pPlayer);
                if (!m_bBoarded)
                {
                    EndFlight(nullptr);
                    return;
                }
                if (NeedsIsleCredit(pPlayer, QUEST_THE_SUFFERING, NPC_BOARD_BALLOON_CREDIT))
                {
                    pPlayer->KilledMonsterCredit(NPC_BOARD_BALLOON_CREDIT);
                }
                return;
            }

            if (!IsAboard(pPlayer))
            {
                EndFlight(pPlayer);
                return;
            }

            m_uiFlightTime += uiDiff;
            if (m_uiLeg < countof(aBalloonLegs) && m_uiFlightTime >= aBalloonLegs[m_uiLeg].uiTime)
            {
                BalloonLeg const& leg = aBalloonLegs[m_uiLeg++];
                ScenePoint const* pPoints = &aBalloonRoute[leg.uiFirst];
                float fLength = m_creature->GetDistance(pPoints[0].fX, pPoints[0].fY, pPoints[0].fZ);
                for (uint32 i = 1; i < leg.uiCount; ++i)
                {
                    fLength += sqrt(pow(pPoints[i].fX - pPoints[i - 1].fX, 2) +
                                    pow(pPoints[i].fY - pPoints[i - 1].fY, 2) +
                                    pow(pPoints[i].fZ - pPoints[i - 1].fZ, 2));
                }
                MoveAlongPoints(m_creature, pPoints, leg.uiCount,
                                fLength * IN_MILLISECONDS / leg.uiDuration, true);
            }

            while (m_uiLine < countof(aBalloonLines) && m_uiFlightTime >= aBalloonLines[m_uiLine].uiTime)
            {
                Speak(m_uiLine++, pPlayer);
            }

            if (!m_bCredited && m_uiFlightTime >= BALLOON_CREDIT_TIME)
            {
                m_bCredited = true;
                if (NeedsIsleCredit(pPlayer, QUEST_THE_SUFFERING, NPC_SPEAK_SHEN_ZIN_SU_CREDIT))
                {
                    pPlayer->KilledMonsterCredit(NPC_SPEAK_SHEN_ZIN_SU_CREDIT);
                }
            }

            if (m_uiFlightTime >= BALLOON_FLIGHT_TIME + 1000)
            {
                EndFlight(pPlayer);
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_shang_xi_balloon_rideAI(pCreature);
    }
};

/*######
## 29792 Bidden to Greatness
## at_wandering_isle_gate: before the Mandori gate and the Pei-Wu gate
## npc_aysa_gate: opens them, with Ji and Jojo
######*/

enum
{
    QUEST_BIDDEN_TO_GREATNESS   = 29792,

    NPC_GATE_AYSA               = 59986,
    NPC_GATE_JI                 = 59988,
    NPC_GATE_JOJO               = 59989,
    NPC_MANDORI_GATE_CREDIT     = 59946,
    NPC_PEI_WU_GATE_CREDIT      = 59947,

    GO_MANDORI_GATE             = 210965,
    GO_PEI_WU_GATE              = 211298,

    AT_MANDORI_GATE             = 7710,
    AT_PEI_WU_GATE              = 7709,

    GATE_OPEN_SECONDS           = 60,

    SAY_AYSA_LETS_GO            = -1860057,
    SAY_AYSA_WHA                = -1860058,
    SAY_AYSA_JAMMED             = -1860059,
    SAY_JI_LET_ME_TRY           = -1860060,
    SAY_JI_BOULDER              = -1860061,
    SAY_JI_WELL_DONE            = -1860062,

    EMOTE_ONESHOT_SHAKE_HEAD    = 274,

    CUE_GATE_CREDIT             = 1,
    CUE_GATE_LETS_GO            = 2,
    CUE_GATE_OPEN               = 3,
    CUE_GATE_LEAVE              = 4,
    CUE_GATE_AYSA_WALK          = 5,
    CUE_GATE_AYSA_USE           = 6,
    CUE_GATE_WHA                = 7,
    CUE_GATE_JAMMED             = 8,
    CUE_GATE_JI_WALK            = 9,
    CUE_GATE_JI_FLEX            = 10,
    CUE_GATE_JI_BOULDER         = 11,
    CUE_GATE_JOJO_ROAR          = 12,
    CUE_GATE_STEP_ASIDE         = 13,
    CUE_GATE_JOJO_WALK          = 14,
    CUE_GATE_WELL_DONE          = 15,
    CUE_GATE_END                = 16,
};

static const SceneCue aMandoriCues[] =
{
    {   967, CUE_GATE_CREDIT },
    {  1139, CUE_GATE_LETS_GO },
    {  3978, CUE_GATE_OPEN },
    {  4617, CUE_GATE_LEAVE },
    { 12000, CUE_GATE_END },
};

static const SceneCue aPeiWuCues[] =
{
    {  3635, CUE_GATE_AYSA_WALK },
    {  4820, CUE_GATE_AYSA_USE },
    {  6833, CUE_GATE_AYSA_USE },
    {  6942, CUE_GATE_WHA },
    {  9360, CUE_GATE_JAMMED },
    { 11669, CUE_GATE_JI_WALK },
    { 16505, CUE_GATE_JI_FLEX },
    { 16598, CUE_GATE_JI_BOULDER },
    { 25334, CUE_GATE_JOJO_ROAR },
    { 26146, CUE_GATE_STEP_ASIDE },
    { 26941, CUE_GATE_JOJO_WALK },
    { 26950, CUE_GATE_CREDIT },
    { 30155, CUE_GATE_OPEN },
    { 31075, CUE_GATE_WELL_DONE },
    { 33000, CUE_GATE_LEAVE },
    { 40000, CUE_GATE_END },
};

struct at_wandering_isle_gate : public AreaTriggerScript
{
    at_wandering_isle_gate() : AreaTriggerScript("at_wandering_isle_gate") {}

    bool OnTrigger(Player* pPlayer, AreaTriggerEntry const* pAt) override
    {
        bool bMandori = pAt->ID == AT_MANDORI_GATE;
        GameObject* pGate = GetClosestGameObjectWithEntry(pPlayer,
            bMandori ? GO_MANDORI_GATE : GO_PEI_WU_GATE, 60.0f);

        // Whoever has seen the scene goes through without it
        QuestStatus status = pPlayer->GetQuestStatus(QUEST_BIDDEN_TO_GREATNESS);
        if (!NeedsIsleCredit(pPlayer, QUEST_BIDDEN_TO_GREATNESS,
                             bMandori ? NPC_MANDORI_GATE_CREDIT : NPC_PEI_WU_GATE_CREDIT))
        {
            if (pGate && pGate->getLootState() == GO_READY &&
                (status == QUEST_STATUS_INCOMPLETE || status == QUEST_STATUS_COMPLETE ||
                 pPlayer->GetQuestRewardStatus(QUEST_BIDDEN_TO_GREATNESS)))
            {
                pGate->UseDoorOrButton(GATE_OPEN_SECONDS);
            }
            return false;
        }

        if (!GetClosestCreatureWithEntry(pPlayer, NPC_GATE_AYSA, 60.0f))
        {
            if (bMandori)
            {
                pPlayer->SummonCreature(NPC_GATE_AYSA, 698.04f, 3601.79f, 142.99f, 3.04f,
                                        TEMPSPAWN_TIMED_OR_DEAD_DESPAWN, 60000);
            }
            else
            {
                pPlayer->SummonCreature(NPC_GATE_AYSA, 571.20f, 3584.60f, 94.92f, 3.12f,
                                        TEMPSPAWN_TIMED_OR_DEAD_DESPAWN, 60000);
            }
        }
        return false;
    }
};

struct npc_aysa_gate : public CreatureScript
{
    npc_aysa_gate() : CreatureScript("npc_aysa_gate") {}

    struct npc_aysa_gateAI : public isle_actorAI
    {
        explicit npc_aysa_gateAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_bStarted(false), m_bMandori(false), m_bCredit(false), m_uiCreditTimer(0)
        {
        }

        bool m_bStarted;
        bool m_bMandori;
        bool m_bCredit;
        uint32 m_uiCreditTimer;
        ObjectGuid m_jiGuid;
        ObjectGuid m_jojoGuid;

        Creature* GetJi()
        {
            return m_creature->GetMap()->GetCreature(m_jiGuid);
        }

        Creature* GetJojo()
        {
            return m_creature->GetMap()->GetCreature(m_jojoGuid);
        }

        ObjectGuid SummonFriend(uint32 uiEntry, ScenePoint const& at)
        {
            Creature* pFriend = m_creature->SummonCreature(uiEntry, at.fX, at.fY, at.fZ,
                m_creature->GetOrientation(), TEMPSPAWN_TIMED_OR_DEAD_DESPAWN, 60000);
            return pFriend ? pFriend->GetObjectGuid() : ObjectGuid();
        }

        void Walk(Creature* pActor, ScenePoint const& to)
        {
            if (pActor)
            {
                MoveAlongPoints(pActor, &to, 1, 3.5f);
            }
        }

        void Say(Creature* pActor, int32 iText)
        {
            if (pActor)
            {
                DoScriptText(iText, pActor, GetIsleSummoner(m_creature));
            }
        }

        void DoCue(uint32 uiAction) override
        {
            switch (uiAction)
            {
                case CUE_GATE_CREDIT:
                    m_bCredit = true;
                    if (m_bMandori)
                    {
                        m_creature->HandleEmoteCommand(EMOTE_ONESHOT_USESTANDING);
                    }
                    break;
                case CUE_GATE_LETS_GO:
                    Say(m_creature, SAY_AYSA_LETS_GO);
                    break;
                case CUE_GATE_OPEN:
                {
                    GameObject* pGate = GetClosestGameObjectWithEntry(m_creature,
                        m_bMandori ? GO_MANDORI_GATE : GO_PEI_WU_GATE, 30.0f);
                    if (pGate && pGate->getLootState() == GO_READY)
                    {
                        pGate->UseDoorOrButton(GATE_OPEN_SECONDS);
                    }
                    break;
                }
                case CUE_GATE_LEAVE:
                    for (Creature* pActor : { m_creature, GetJi(), GetJojo() })
                    {
                        if (pActor)
                        {
                            pActor->SetWalk(false);
                            if (m_bMandori)
                            {
                                pActor->GetMotionMaster()->MovePoint(1, 660.0f, 3597.0f, 134.0f);
                            }
                            else
                            {
                                pActor->GetMotionMaster()->MovePoint(1, 540.0f, 3583.0f, 92.0f);
                            }
                        }
                    }
                    break;
                case CUE_GATE_AYSA_WALK:
                    Walk(m_creature, { 568.72f, 3584.41f, 94.77f });
                    break;
                case CUE_GATE_AYSA_USE:
                    m_creature->HandleEmoteCommand(EMOTE_ONESHOT_USESTANDING);
                    break;
                case CUE_GATE_WHA:
                    Say(m_creature, SAY_AYSA_WHA);
                    break;
                case CUE_GATE_JAMMED:
                    m_creature->HandleEmoteCommand(EMOTE_ONESHOT_SHAKE_HEAD);
                    Say(m_creature, SAY_AYSA_JAMMED);
                    break;
                case CUE_GATE_JI_WALK:
                    Say(GetJi(), SAY_JI_LET_ME_TRY);
                    Walk(GetJi(), { 569.15f, 3582.24f, 94.96f });
                    break;
                case CUE_GATE_JI_FLEX:
                    if (Creature* pJi = GetJi())
                    {
                        pJi->HandleEmoteCommand(EMOTE_ONESHOT_FLEX);
                    }
                    break;
                case CUE_GATE_JI_BOULDER:
                    Say(GetJi(), SAY_JI_BOULDER);
                    break;
                case CUE_GATE_JOJO_ROAR:
                    if (Creature* pJojo = GetJojo())
                    {
                        pJojo->HandleEmoteCommand(EMOTE_ONESHOT_ROAR);
                    }
                    break;
                case CUE_GATE_STEP_ASIDE:
                    Walk(m_creature, { 571.80f, 3586.57f, 94.83f });
                    Walk(GetJi(), { 571.66f, 3578.93f, 94.99f });
                    break;
                case CUE_GATE_JOJO_WALK:
                    if (Creature* pJojo = GetJojo())
                    {
                        ScenePoint const to = { 569.90f, 3582.06f, 95.03f };
                        MoveAlongPoints(pJojo, &to, 1, 8.0f);
                    }
                    break;
                case CUE_GATE_WELL_DONE:
                    Say(GetJi(), SAY_JI_WELL_DONE);
                    break;
                case CUE_GATE_END:
                    for (Creature* pActor : { GetJi(), GetJojo(), m_creature })
                    {
                        if (pActor)
                        {
                            pActor->ForcedDespawn();
                        }
                    }
                    break;
            }
        }

        void UpdateActor(uint32 uiDiff) override
        {
            if (!m_bStarted)
            {
                m_bStarted = true;
                m_bMandori = m_creature->GetPositionX() > 650.0f;
                if (m_bMandori)
                {
                    m_jiGuid = SummonFriend(NPC_GATE_JI, { 698.06f, 3599.34f, 142.79f });
                    m_jojoGuid = SummonFriend(NPC_GATE_JOJO, { 702.79f, 3603.58f, 142.18f });
                    StartScene(aMandoriCues, countof(aMandoriCues));
                }
                else
                {
                    m_jiGuid = SummonFriend(NPC_GATE_JI, { 573.77f, 3577.92f, 95.11f });
                    m_jojoGuid = SummonFriend(NPC_GATE_JOJO, { 580.22f, 3579.16f, 95.16f });
                    StartScene(aPeiWuCues, countof(aPeiWuCues));
                }
                return;
            }

            // Until they leave, so that latecomers are credited as well
            if (!m_bCredit)
            {
                return;
            }
            if (m_uiCreditTimer > uiDiff)
            {
                m_uiCreditTimer -= uiDiff;
                return;
            }
            m_uiCreditTimer = 1000;
            CreditIslePlayers(m_creature, QUEST_BIDDEN_TO_GREATNESS,
                m_bMandori ? NPC_MANDORI_GATE_CREDIT : NPC_PEI_WU_GATE_CREDIT, 45.0f);
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_aysa_gateAI(pCreature);
    }
};

/*######
## npc_injured_sailor: 29794 None Left Behind
## Carried on the player's back to Delora Lionheart
######*/

enum
{
    QUEST_NONE_LEFT_BEHIND      = 29794,

    NPC_INJURED_SAILOR          = 55999,

    SPELL_RESCUE_SAILOR         = 129340,                   // makes a vehicle of the player
    SPELL_RIDE_PLAYER           = 46598,
    SPELL_SAILOR_FEIGN_DEATH    = 130966,

    SAY_SAILOR_THANKS           = -1860063,
};

static const ScenePoint aSailorDrop = { 240.71f, 3843.14f, 73.50f };

struct npc_injured_sailor : public CreatureScript
{
    npc_injured_sailor() : CreatureScript("npc_injured_sailor") {}

    struct npc_injured_sailorAI : public isle_actorAI
    {
        explicit npc_injured_sailorAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiCheckTimer(500), m_bSaved(false)
        {
        }

        uint32 m_uiCheckTimer;
        bool m_bSaved;

        void UpdateActor(uint32 uiDiff) override
        {
            // Those in the wreckage wait for help
            if (m_bSaved || !m_creature->IsTemporarySummon())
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
            if (!pPlayer || !m_creature->IsBoarded() || !pPlayer->HasAura(SPELL_RESCUE_SAILOR) ||
                !IsOnIsleQuest(pPlayer, QUEST_NONE_LEFT_BEHIND))
            {
                if (pPlayer)
                {
                    pPlayer->RemoveAurasDueToSpell(SPELL_RESCUE_SAILOR);
                }
                m_creature->ForcedDespawn();
                return;
            }

            if (pPlayer->GetDistance2d(aSailorDrop.fX, aSailorDrop.fY) > 13.0f ||
                std::fabs(pPlayer->GetPositionZ() - aSailorDrop.fZ) > 6.0f)
            {
                return;
            }

            m_bSaved = true;
            pPlayer->RemoveAurasDueToSpell(SPELL_RESCUE_SAILOR);
            pPlayer->KilledMonsterCredit(NPC_INJURED_SAILOR);
            DoScriptText(SAY_SAILOR_THANKS, m_creature, pPlayer);
            m_creature->SetWalk(true);
            m_creature->GetMotionMaster()->MovePoint(1, 241.5f, 3838.0f, 73.5f);
            m_creature->ForcedDespawn(8000);
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_injured_sailorAI(pCreature);
    }

    static bool IsCarryingSailor(Player* pPlayer)
    {
        std::list<Creature*> lSailors;
        GetCreatureListWithEntryInGrid(lSailors, pPlayer, NPC_INJURED_SAILOR, 10.0f);
        for (Creature* pSailor : lSailors)
        {
            if (pSailor->IsTemporarySummon() && pSailor->IsBoarded() &&
                GetIsleSummoner(pSailor) == pPlayer)
            {
                return true;
            }
        }
        return false;
    }

    bool OnSpellClick(Player* pPlayer, Creature* pCreature, uint32 /*uiSpellId*/) override
    {
        if (pCreature->IsTemporarySummon() || pPlayer->IsBoarded() || IsCarryingSailor(pPlayer) ||
            !NeedsIsleCredit(pPlayer, QUEST_NONE_LEFT_BEHIND, NPC_INJURED_SAILOR))
        {
            return true;
        }

        // The aura is saved with the character, the sailor carried at logout is not
        pPlayer->RemoveAurasDueToSpell(SPELL_RESCUE_SAILOR);
        pPlayer->CastSpell(pPlayer, SPELL_RESCUE_SAILOR, true);
        Creature* pSailor = pPlayer->SummonCreature(NPC_INJURED_SAILOR, pPlayer->GetPositionX(),
            pPlayer->GetPositionY(), pPlayer->GetPositionZ(), pPlayer->GetOrientation(),
            TEMPSPAWN_DEAD_DESPAWN, 0);
        if (pSailor)
        {
            int32 iBasePoints = 1;
            pSailor->SetUInt32Value(UNIT_NPC_FLAGS, UNIT_NPC_FLAG_NONE);
            pSailor->RemoveAurasDueToSpell(SPELL_SAILOR_FEIGN_DEATH);
            pSailor->CastCustomSpell(pPlayer, SPELL_RIDE_PLAYER, &iBasePoints, nullptr, nullptr, true);
            pCreature->ForcedDespawn();
        }
        return true;
    }
};

/*######
## npc_aysa_thorn: 30767 Risking It All
######*/

enum
{
    QUEST_RISKING_IT_ALL        = 30767,

    NPC_EXPLOSION_CREDIT        = 60727,

    SPELL_SHIP_EXPLOSION        = 46225,
    SPELL_SHIP_SHAKES           = 44762,

    CUE_THORN_EXPLOSION         = 1,
    CUE_THORN_SHAKE             = 2,
    CUE_THORN_CREDIT            = 3,
    CUE_THORN_END               = 4,
};

static const SceneCue aThornCues[] =
{
    {  3000, CUE_THORN_EXPLOSION },
    {  4200, CUE_THORN_EXPLOSION },
    {  4300, CUE_THORN_SHAKE },
    {  5400, CUE_THORN_EXPLOSION },
    {  6500, CUE_THORN_EXPLOSION },
    {  8000, CUE_THORN_CREDIT },
    { 10000, CUE_THORN_END },
};

// Along the deck of the Skyseeker
static const ScenePoint aThornCharges[] =
{
    { 268.3f, 3995.5f, 90.0f }, { 245.3f, 4018.5f, 78.3f },
    { 224.4f, 3993.6f, 75.2f }, { 201.5f, 4005.4f, 90.0f },
};

struct npc_aysa_thorn : public CreatureScript
{
    npc_aysa_thorn() : CreatureScript("npc_aysa_thorn") {}

    struct npc_aysa_thornAI : public isle_actorAI
    {
        explicit npc_aysa_thornAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiCheckTimer(1000), m_uiCharge(0)
        {
        }

        uint32 m_uiCheckTimer;
        uint32 m_uiCharge;

        void DoCue(uint32 uiAction) override
        {
            switch (uiAction)
            {
                case CUE_THORN_EXPLOSION:
                {
                    ScenePoint const& at = aThornCharges[m_uiCharge++];
                    if (Creature* pCharge = m_creature->SummonCreature(NPC_EXPLOSION_CREDIT,
                            at.fX, at.fY, at.fZ, 0.0f, TEMPSPAWN_TIMED_OR_DEAD_DESPAWN, 5000))
                    {
                        pCharge->CastSpell(pCharge, SPELL_SHIP_EXPLOSION, true);
                    }
                    break;
                }
                case CUE_THORN_SHAKE:
                    m_creature->CastSpell(m_creature, SPELL_SHIP_SHAKES, true);
                    break;
                case CUE_THORN_CREDIT:
                    CreditIslePlayers(m_creature, QUEST_RISKING_IT_ALL, NPC_EXPLOSION_CREDIT, 100.0f, 40.0f);
                    break;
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
            m_uiCheckTimer = 1000;

            std::list<Player*> lPlayers = GetIslePlayers(m_creature, m_creature->GetPositionX(),
                m_creature->GetPositionY(), m_creature->GetPositionZ(), 20.0f, 10.0f);
            for (Player* pPlayer : lPlayers)
            {
                if (NeedsIsleCredit(pPlayer, QUEST_RISKING_IT_ALL, NPC_EXPLOSION_CREDIT))
                {
                    m_uiCharge = 0;
                    StartScene(aThornCues, countof(aThornCues));
                    return;
                }
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_aysa_thornAI(pCreature);
    }
};

/*######
## 29799 The Healing of Shen-zin Su
## npc_wound_healer: goes to the wound and heals it
## npc_ji_wound: watches over the wound and counts the healing
## npc_trapped_healer: is freed with a click
######*/

enum
{
    QUEST_THE_HEALING           = 29799,

    NPC_JI_WOUND                = 57739,
    NPC_TRAPPED_DRUID           = 60770,
    NPC_TRAPPED_PRIEST          = 60877,
    NPC_FREE_DRUID              = 60834,
    NPC_FREE_PRIEST             = 60878,
    NPC_FLESHRIPPER             = 60858,
    NPC_SHEN_ZIN_SU_HEALED      = 56011,

    SPELL_HEALING_BAR           = 117783,
    SPELL_PRIEST_HEALS_WOUND    = 117784,
    SPELL_DRUID_HEALS_WOUND     = 117932,

    SAY_HEALER_FREED            = -1860064,
    SAY_JI_HEALERS              = -1860065,

    WOUND_HEALING_MAX           = 700,
    MAX_WOUND_FLESHRIPPERS      = 5,
};

static bool IsHealingWound(Creature* pCreature)
{
    return pCreature->IsAlive() && pCreature->GetUInt32Value(UNIT_CHANNEL_SPELL) != 0;
}

static std::list<Creature*> GetWoundHealers(Creature* pSource)
{
    std::list<Creature*> lHealers;
    GetCreatureListWithEntryInGrid(lHealers, pSource, NPC_FREE_DRUID, 120.0f);
    GetCreatureListWithEntryInGrid(lHealers, pSource, NPC_FREE_PRIEST, 120.0f);
    return lHealers;
}

struct npc_wound_healer : public CreatureScript
{
    npc_wound_healer() : CreatureScript("npc_wound_healer") {}

    struct npc_wound_healerAI : public isle_actorAI
    {
        explicit npc_wound_healerAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiCheckTimer(500), m_bSent(false), m_bAtWound(false)
        {
        }

        uint32 m_uiCheckTimer;
        bool m_bSent;
        bool m_bAtWound;

        void JustRespawned() override
        {
            m_bSent = false;
            m_bAtWound = false;
            SetHealing(false);
        }

        void JustDied(Unit* /*pKiller*/) override
        {
            SetHealing(false);
        }

        void GoToWound()
        {
            // Ji calls until they are there, as something may stop them
            if (m_bAtWound || m_creature->GetMotionMaster()->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE)
            {
                return;
            }
            m_bSent = true;
            m_creature->RemoveFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_STUNNED);

            float fX = frand(233.0f, 265.0f);
            float fY = frand(3949.0f, 3962.0f);
            float fZ = 70.0f;
            m_creature->UpdateGroundPositionZ(fX, fY, fZ);
            m_creature->SetWalk(false);
            m_creature->GetMotionMaster()->MovePoint(1, fX, fY, fZ);
        }

        void GoHome()
        {
            if (m_bSent)
            {
                m_bSent = false;
                m_bAtWound = false;
                SetHealing(false);
                m_creature->GetMotionMaster()->MoveTargetedHome();
            }
        }

        // The spells stun the healer, which ends them at once: only show them
        void SetHealing(bool bHeal)
        {
            if (bHeal == IsHealingWound(m_creature))
            {
                return;
            }
            if (bHeal)
            {
                m_creature->SetFacingTo(1.37f);
            }
            m_creature->SetGuidValue(UNIT_FIELD_CHANNEL_OBJECT,
                                     bHeal ? m_creature->GetObjectGuid() : ObjectGuid());
            m_creature->SetUInt32Value(UNIT_CHANNEL_SPELL, !bHeal ? 0 :
                m_creature->GetEntry() == NPC_FREE_PRIEST ? SPELL_PRIEST_HEALS_WOUND :
                                                            SPELL_DRUID_HEALS_WOUND);
        }

        void MovementInform(uint32 uiType, uint32 uiPointId) override
        {
            if (uiType == POINT_MOTION_TYPE && uiPointId == 1)
            {
                m_bAtWound = true;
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

            // Nobody can heal while being attacked
            if (m_creature->IsInCombat() && m_creature->getAttackers().empty())
            {
                EnterEvadeMode();
            }
            SetHealing(m_bAtWound && m_creature->getAttackers().empty());
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_wound_healerAI(pCreature);
    }
};

static npc_wound_healer::npc_wound_healerAI* GetWoundHealerAI(Creature* pHealer)
{
    return dynamic_cast<npc_wound_healer::npc_wound_healerAI*>(pHealer->AI());
}

struct npc_ji_wound : public CreatureScript
{
    npc_ji_wound() : CreatureScript("npc_ji_wound") {}

    struct npc_ji_woundAI : public isle_actorAI
    {
        explicit npc_ji_woundAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiProgress(0), m_uiHealTimer(2000), m_uiSpawnTimer(7500),
            m_uiSpeechTimer(5000), m_uiAloneTime(0), m_bHelped(false)
        {
        }

        uint32 m_uiProgress;
        uint32 m_uiHealTimer;
        uint32 m_uiSpawnTimer;
        uint32 m_uiSpeechTimer;
        uint32 m_uiAloneTime;
        bool m_bHelped;
        GuidList m_lFleshrippers;

        void SendFleshripper()
        {
            for (GuidList::iterator itr = m_lFleshrippers.begin(); itr != m_lFleshrippers.end();)
            {
                Creature* pRipper = m_creature->GetMap()->GetCreature(*itr);
                if (!pRipper || !pRipper->IsAlive())
                {
                    itr = m_lFleshrippers.erase(itr);
                }
                else
                {
                    ++itr;
                }
            }
            if (m_lFleshrippers.size() >= MAX_WOUND_FLESHRIPPERS)
            {
                return;
            }

            std::vector<Creature*> vHealers;
            for (Creature* pHealer : GetWoundHealers(m_creature))
            {
                if (IsHealingWound(pHealer))
                {
                    vHealers.push_back(pHealer);
                }
            }
            if (vHealers.empty())
            {
                return;
            }

            float fX = urand(0, 1) ? 215.0f : 290.0f;
            float fY = 3951.0f;
            float fZ = m_creature->GetPositionZ() + 5.0f;
            m_creature->UpdateGroundPositionZ(fX, fY, fZ);
            if (Creature* pRipper = m_creature->SummonCreature(NPC_FLESHRIPPER, fX, fY, fZ, 0.0f,
                    TEMPSPAWN_TIMED_OOC_OR_DEAD_DESPAWN, 30000))
            {
                m_lFleshrippers.push_back(pRipper->GetObjectGuid());
                if (pRipper->AI())
                {
                    pRipper->AI()->AttackStart(vHealers[urand(0, vHealers.size() - 1)]);
                }
            }
        }

        void EndHealing()
        {
            m_uiProgress = 0;
            m_uiAloneTime = 0;
            for (Creature* pHealer : GetWoundHealers(m_creature))
            {
                if (pHealer->IsTemporarySummon())
                {
                    pHealer->ForcedDespawn(3000);
                }
                else if (pHealer->IsAlive() && GetWoundHealerAI(pHealer))
                {
                    GetWoundHealerAI(pHealer)->GoHome();
                }
            }
            for (ObjectGuid const& guid : m_lFleshrippers)
            {
                Creature* pRipper = m_creature->GetMap()->GetCreature(guid);
                if (pRipper && pRipper->IsAlive())
                {
                    pRipper->ForcedDespawn();
                }
            }
            m_lFleshrippers.clear();
        }

        void Heal()
        {
            std::list<Player*> lHelpers;
            std::list<Player*> lPlayers = GetIslePlayers(m_creature, m_creature->GetPositionX(),
                m_creature->GetPositionY(), m_creature->GetPositionZ(), 150.0f, 40.0f);
            for (Player* pPlayer : lPlayers)
            {
                if (NeedsIsleCredit(pPlayer, QUEST_THE_HEALING, NPC_SHEN_ZIN_SU_HEALED))
                {
                    lHelpers.push_back(pPlayer);
                }
                else if (pPlayer->HasAura(SPELL_HEALING_BAR))
                {
                    pPlayer->RemoveAurasDueToSpell(SPELL_HEALING_BAR);
                }
            }

            m_bHelped = !lHelpers.empty();
            if (!m_bHelped)
            {
                m_uiAloneTime += 2000;
                if (m_uiAloneTime == 60000)
                {
                    EndHealing();
                }
                return;
            }
            m_uiAloneTime = 0;

            for (Creature* pHealer : GetWoundHealers(m_creature))
            {
                if (IsHealingWound(pHealer))
                {
                    m_uiProgress += 2;
                }
                else if (pHealer->IsAlive() && GetWoundHealerAI(pHealer))
                {
                    GetWoundHealerAI(pHealer)->GoToWound();
                }
            }
            m_uiProgress = std::min(m_uiProgress, uint32(WOUND_HEALING_MAX));

            for (Player* pPlayer : lHelpers)
            {
                if (!pPlayer->HasAura(SPELL_HEALING_BAR))
                {
                    pPlayer->CastSpell(pPlayer, SPELL_HEALING_BAR, true);
                }
                SetIsleProgress(pPlayer, m_uiProgress, WOUND_HEALING_MAX);

                if (m_uiProgress == WOUND_HEALING_MAX)
                {
                    pPlayer->KilledMonsterCredit(NPC_SHEN_ZIN_SU_HEALED);
                    pPlayer->RemoveAurasDueToSpell(SPELL_HEALING_BAR);
                }
            }
            if (m_uiProgress == WOUND_HEALING_MAX)
            {
                EndHealing();
            }
        }

        void UpdateActor(uint32 uiDiff) override
        {
            if (m_uiHealTimer <= uiDiff)
            {
                m_uiHealTimer = 2000;
                Heal();
            }
            else
            {
                m_uiHealTimer -= uiDiff;
            }

            if (!m_bHelped)
            {
                return;
            }

            if (m_uiSpawnTimer <= uiDiff)
            {
                m_uiSpawnTimer = 7500;
                SendFleshripper();
            }
            else
            {
                m_uiSpawnTimer -= uiDiff;
            }

            if (m_uiSpeechTimer <= uiDiff)
            {
                m_uiSpeechTimer = 60000;
                DoScriptText(SAY_JI_HEALERS, m_creature);
            }
            else
            {
                m_uiSpeechTimer -= uiDiff;
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_ji_woundAI(pCreature);
    }
};

struct npc_trapped_healer : public CreatureScript
{
    npc_trapped_healer() : CreatureScript("npc_trapped_healer") {}

    bool OnSpellClick(Player* pPlayer, Creature* pCreature, uint32 /*uiSpellId*/) override
    {
        if (!NeedsIsleCredit(pPlayer, QUEST_THE_HEALING, NPC_SHEN_ZIN_SU_HEALED))
        {
            return true;
        }

        Creature* pHealer = pPlayer->SummonCreature(
            pCreature->GetEntry() == NPC_TRAPPED_PRIEST ? NPC_FREE_PRIEST : NPC_FREE_DRUID,
            pCreature->GetPositionX(), pCreature->GetPositionY(), pCreature->GetPositionZ(),
            pCreature->GetOrientation(), TEMPSPAWN_TIMED_OR_DEAD_DESPAWN, 10 * MINUTE * IN_MILLISECONDS, true);
        if (pHealer)
        {
            DoScriptText(SAY_HEALER_FREED, pHealer, pPlayer);
            if (GetWoundHealerAI(pHealer))
            {
                GetWoundHealerAI(pHealer)->GoToWound();
            }
            pCreature->ForcedDespawn();
        }
        return true;
    }
};

void AddSC_wandering_isle_airship()
{
    Script* s;

    s = new npc_master_shang_xi_staves();
    s->RegisterSelf();
    s = new npc_shang_xi_balloon();
    s->RegisterSelf();
    s = new npc_shang_xi_balloon_ride();
    s->RegisterSelf();
    s = new at_wandering_isle_gate();
    s->RegisterSelf();
    s = new npc_aysa_gate();
    s->RegisterSelf();
    s = new npc_injured_sailor();
    s->RegisterSelf();
    s = new npc_aysa_thorn();
    s->RegisterSelf();
    s = new npc_ji_wound();
    s->RegisterSelf();
    s = new npc_wound_healer();
    s->RegisterSelf();
    s = new npc_trapped_healer();
    s->RegisterSelf();
}
