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
 * SDName:      Wandering_Isle_Carts
 * SD%Complete: 90
 * SDComment:   Quest support: 29680, 29775 (the delivery carts), 29786.
 *              The routes and the course of the fight come from the SkyFire
 *              5.4.8 core. The carts are visible for everybody.
 * SDCategory:  The Wandering Isle
 * EndScriptData
 */

/**
 * ContentData
 * npc_delivery_cart_stop
 * npc_delivery_cart
 * npc_firework_launcher
 * npc_zhao_ren
 * EndContentData
 */

#include "precompiled.h"
#include "wandering_isle.h"
#include "TemporarySummon.h"
#include "TransportSystem.h"
#include "movement/MoveSpline.h"

/*######
## The delivery carts, from the Singing Pools to the farmstead and on to the temple
## npc_delivery_cart_stop: waits at the stop, a click calls a cart of one's own
## npc_delivery_cart: drives the player behind a yak
######*/

enum
{
    QUEST_THE_SOURCE_OF_OUR_LIVELIHOOD = 29680,
    QUEST_THE_SPIRIT_AND_BODY   = 29775,

    NPC_FARM_CART_STOP          = 57710,
    NPC_FARM_CART               = 57208,
    NPC_FARM_YAK                = 57207,
    NPC_TEMPLE_CART_STOP        = 59497,
    NPC_TEMPLE_CART             = 59496,
    NPC_TEMPLE_YAK              = 59498,

    SPELL_RIDE_CART             = 46598,

    CART_WAIT_TIME              = 6000,
};

static const ScenePoint aFarmCartRide[] =
{
    {  981.86f, 2857.81f,  88.82f }, {  978.11f, 2848.56f,  87.32f },
    {  948.36f, 2835.56f,  87.32f }, {  919.11f, 2825.06f,  87.32f },
    {  895.61f, 2811.31f,  87.07f }, {  880.61f, 2807.06f,  83.82f },
    {  853.36f, 2799.06f,  83.82f }, {  825.61f, 2790.81f,  78.57f },
    {  802.36f, 2785.31f,  76.82f }, {  790.36f, 2792.81f,  75.82f },
    {  762.86f, 2815.56f,  76.07f }, {  746.61f, 2834.81f,  75.82f },
    {  746.36f, 2851.81f,  76.07f }, {  755.61f, 2869.81f,  75.32f },
    {  753.36f, 2890.06f,  75.07f }, {  732.86f, 2915.06f,  74.57f },
    {  703.61f, 2939.06f,  74.57f }, {  683.86f, 2954.81f,  75.32f },
    {  674.11f, 2975.56f,  75.07f }, {  667.36f, 2983.31f,  75.32f },
    {  660.61f, 2990.56f,  79.82f }, {  652.36f, 2999.31f,  75.07f },
    {  645.11f, 3006.31f,  74.82f }, {  629.11f, 3016.56f,  75.32f },
    {  616.11f, 3035.56f,  76.57f }, {  612.86f, 3061.31f,  80.57f },
    {  612.86f, 3080.31f,  84.32f }, {  615.66f, 3096.24f,  86.59f },
};

static const ScenePoint aFarmCartLeave[] =
{
    {  618.05f, 3107.17f,  87.54f }, {  617.05f, 3131.92f,  87.79f },
    {  607.05f, 3143.92f,  87.79f }, {  591.30f, 3146.67f,  88.04f },
    {  574.55f, 3148.67f,  87.04f }, {  555.05f, 3159.17f,  78.04f },
    {  547.30f, 3174.92f,  77.29f }, {  544.45f, 3196.60f,  77.00f },
};

static const ScenePoint aFarmYakRide[] =
{
    {  981.77f, 2857.77f,  88.74f }, {  978.02f, 2848.52f,  87.24f },
    {  948.27f, 2835.52f,  87.24f }, {  919.02f, 2825.02f,  87.24f },
    {  895.77f, 2811.27f,  86.99f }, {  880.77f, 2807.02f,  83.99f },
    {  853.52f, 2799.02f,  83.74f }, {  825.52f, 2790.77f,  78.74f },
    {  802.27f, 2785.27f,  76.74f }, {  790.27f, 2792.77f,  75.74f },
    {  763.02f, 2815.52f,  76.24f }, {  746.77f, 2834.77f,  75.74f },
    {  746.27f, 2851.77f,  75.99f }, {  755.52f, 2869.77f,  75.24f },
    {  753.52f, 2890.02f,  74.99f }, {  732.77f, 2915.02f,  74.74f },
    {  703.77f, 2939.02f,  74.74f }, {  683.77f, 2954.77f,  75.24f },
    {  674.02f, 2975.52f,  74.99f }, {  667.27f, 2983.27f,  75.24f },
    {  660.52f, 2990.77f,  79.99f }, {  652.27f, 2999.52f,  74.99f },
    {  645.02f, 3006.27f,  74.74f }, {  629.02f, 3016.52f,  75.49f },
    {  616.02f, 3035.52f,  76.74f }, {  612.77f, 3061.27f,  80.49f },
    {  612.77f, 3080.27f,  84.49f }, {  615.66f, 3096.24f,  86.59f },
};

static const ScenePoint aFarmYakLeave[] =
{
    {  618.05f, 3107.17f,  87.54f }, {  617.05f, 3131.92f,  87.79f },
    {  607.05f, 3143.92f,  87.79f }, {  591.30f, 3146.67f,  88.04f },
    {  574.55f, 3148.67f,  87.04f }, {  555.05f, 3159.17f,  78.04f },
    {  547.30f, 3174.92f,  77.29f }, {  544.45f, 3196.60f,  77.00f },
};

static const ScenePoint aTempleCartRide[] =
{
    {  581.87f, 3153.32f,  88.28f }, {  573.37f, 3149.82f,  86.53f },
    {  557.87f, 3157.07f,  79.28f }, {  548.12f, 3172.57f,  77.53f },
    {  545.12f, 3197.32f,  77.28f }, {  538.12f, 3210.82f,  76.28f },
    {  517.87f, 3225.07f,  74.53f }, {  508.12f, 3244.82f,  76.53f },
    {  507.87f, 3265.32f,  77.78f }, {  512.37f, 3291.07f,  74.53f },
    {  519.87f, 3315.07f,  73.53f }, {  524.37f, 3324.07f,  77.78f },
    {  527.37f, 3328.82f,  78.28f }, {  532.12f, 3336.57f,  73.78f },
    {  543.37f, 3355.82f,  76.78f }, {  555.12f, 3367.07f,  78.53f },
    {  568.12f, 3375.82f,  80.53f }, {  608.12f, 3383.57f,  87.03f },
    {  634.87f, 3392.07f,  93.03f }, {  653.12f, 3404.82f,  99.03f },
    {  675.62f, 3427.32f, 106.78f }, {  685.37f, 3443.57f, 112.03f },
    {  694.12f, 3467.57f, 118.03f }, {  715.62f, 3480.57f, 121.53f },
    {  741.87f, 3492.32f, 133.78f }, {  751.37f, 3506.32f, 137.78f },
    {  756.12f, 3525.32f, 139.28f }, {  743.12f, 3552.57f, 140.53f },
    {  741.62f, 3572.57f, 140.78f }, {  744.54f, 3595.51f, 140.55f },
};

static const ScenePoint aTempleCartLeave[] =
{
    {  739.67f, 3604.49f, 140.75f }, {  722.42f, 3605.24f, 140.75f },
    {  704.17f, 3600.99f, 142.00f }, {  683.92f, 3600.74f, 146.00f },
    {  659.92f, 3602.24f, 147.00f }, {  640.18f, 3621.62f, 138.95f },
};

static const ScenePoint aTempleYakRide[] =
{
    {  582.08f, 3153.46f,  88.26f }, {  573.33f, 3149.96f,  86.76f },
    {  558.08f, 3156.96f,  79.26f }, {  548.08f, 3172.46f,  77.51f },
    {  545.08f, 3197.46f,  77.51f }, {  538.08f, 3210.71f,  76.51f },
    {  517.83f, 3224.96f,  74.51f }, {  508.08f, 3244.71f,  76.51f },
    {  508.08f, 3265.46f,  77.76f }, {  512.33f, 3291.21f,  74.51f },
    {  520.08f, 3315.21f,  73.51f }, {  524.33f, 3323.96f,  77.76f },
    {  527.33f, 3328.71f,  78.26f }, {  532.08f, 3336.46f,  73.76f },
    {  543.58f, 3355.71f,  76.76f }, {  555.08f, 3366.96f,  78.51f },
    {  568.33f, 3375.71f,  80.51f }, {  608.08f, 3383.46f,  87.01f },
    {  635.08f, 3392.21f,  93.26f }, {  653.08f, 3404.96f,  99.01f },
    {  675.58f, 3427.21f, 106.76f }, {  685.33f, 3443.71f, 112.01f },
    {  694.08f, 3467.46f, 118.01f }, {  715.58f, 3480.71f, 121.51f },
    {  741.83f, 3492.21f, 133.76f }, {  751.33f, 3506.46f, 137.76f },
    {  756.08f, 3525.21f, 139.26f }, {  743.08f, 3552.71f, 140.51f },
    {  741.58f, 3572.46f, 140.76f }, {  744.54f, 3595.51f, 140.55f },
};

static const ScenePoint aTempleYakLeave[] =
{
    {  739.85f, 3604.49f, 140.75f }, {  722.60f, 3605.24f, 140.75f },
    {  704.10f, 3600.99f, 142.00f }, {  683.85f, 3600.74f, 146.00f },
    {  659.85f, 3602.24f, 147.00f }, {  640.18f, 3621.62f, 138.95f },
};

struct CartRoute
{
    ScenePoint const* pPoints;
    uint32 uiCount;
    uint32 uiDuration;
};

struct CartTrip
{
    uint32 uiStop, uiCart, uiYak, uiQuest;
    float fYakX, fYakY, fYakZ, fYakO;
    CartRoute cartRide, cartLeave, yakRide, yakLeave;
};

static const CartTrip aCartTrips[] =
{
    {
        NPC_FARM_CART_STOP, NPC_FARM_CART, NPC_FARM_YAK, QUEST_THE_SOURCE_OF_OUR_LIVELIHOOD,
        979.37f, 2860.29f, 88.29f, 4.7822f,
        { aFarmCartRide, countof(aFarmCartRide), 75685 },
        { aFarmCartLeave, countof(aFarmCartLeave), 18506 },
        { aFarmYakRide, countof(aFarmYakRide), 75283 },
        { aFarmYakLeave, countof(aFarmYakLeave), 18506 },
    },
    {
        NPC_TEMPLE_CART_STOP, NPC_TEMPLE_CART, NPC_TEMPLE_YAK, QUEST_THE_SPIRIT_AND_BODY,
        587.61f, 3161.92f, 89.39f, 4.36332f,
        { aTempleCartRide, countof(aTempleCartRide), 80052 },
        { aTempleCartLeave, countof(aTempleCartLeave), 15247 },
        { aTempleYakRide, countof(aTempleYakRide), 79593 },
        { aTempleYakLeave, countof(aTempleYakLeave), 14982 },
    },
};

/// The trip of a stop or of a cart
static CartTrip const* GetCartTrip(uint32 uiEntry)
{
    for (CartTrip const& trip : aCartTrips)
    {
        if (trip.uiStop == uiEntry || trip.uiCart == uiEntry)
        {
            return &trip;
        }
    }
    return nullptr;
}

/// Sends the creature along the route so that it takes the given time.
static void DriveRoute(Creature* pCreature, CartRoute const& route)
{
    G3D::Vector3 last(pCreature->GetPositionX(), pCreature->GetPositionY(), pCreature->GetPositionZ());
    float fLength = 0.0f;
    for (uint32 i = 0; i < route.uiCount; ++i)
    {
        G3D::Vector3 next(route.pPoints[i].fX, route.pPoints[i].fY, route.pPoints[i].fZ);
        fLength += (next - last).length();
        last = next;
    }
    MoveAlongPoints(pCreature, route.pPoints, route.uiCount,
                    fLength * IN_MILLISECONDS / route.uiDuration);
}

struct npc_delivery_cart_stop : public CreatureScript
{
    npc_delivery_cart_stop() : CreatureScript("npc_delivery_cart_stop") {}

    bool OnSpellClick(Player* pPlayer, Creature* pCreature, uint32 /*uiSpellId*/) override
    {
        CartTrip const* pTrip = GetCartTrip(pCreature->GetEntry());
        // Also for whoever has done the quest and wants to go that way again
        if (pTrip && pPlayer->IsAlive() && !pPlayer->IsInCombat() && !pPlayer->IsBoarded() &&
            (pPlayer->GetQuestStatus(pTrip->uiQuest) != QUEST_STATUS_NONE ||
             pPlayer->GetQuestRewardStatus(pTrip->uiQuest)) &&
            !GetIsleCompanion(pPlayer, pTrip->uiCart))
        {
            pPlayer->SummonCreature(pTrip->uiCart, pCreature->GetPositionX(),
                pCreature->GetPositionY(), pCreature->GetPositionZ(),
                pCreature->GetOrientation(), TEMPSPAWN_DEAD_DESPAWN, 0, true);
        }
        return true;
    }
};

struct npc_delivery_cart : public CreatureScript
{
    npc_delivery_cart() : CreatureScript("npc_delivery_cart") {}

    struct npc_delivery_cartAI : public isle_actorAI
    {
        explicit npc_delivery_cartAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_pTrip(GetCartTrip(pCreature->GetEntry())), m_uiState(STATE_ARRIVED),
            m_uiWaitTimer(CART_WAIT_TIME)
        {
        }

        enum CartState
        {
            STATE_ARRIVED,
            STATE_WAITING,
            STATE_RIDING,
            STATE_LEAVING,
        };

        CartTrip const* m_pTrip;
        uint32 m_uiState;
        uint32 m_uiWaitTimer;
        ObjectGuid m_yakGuid;

        bool IsAboard(Player* pPlayer)
        {
            return pPlayer && pPlayer->IsBoarded() &&
                   pPlayer->GetTransportInfo()->GetTransport() == m_creature;
        }

        void Unload(Player* pPlayer)
        {
            if (IsAboard(pPlayer))
            {
                m_creature->RemoveSpellsCausingAura(SPELL_AURA_CONTROL_VEHICLE, pPlayer->GetObjectGuid());
            }
        }

        void EndTrip()
        {
            if (Creature* pYak = m_creature->GetMap()->GetCreature(m_yakGuid))
            {
                pYak->ForcedDespawn();
            }
            m_creature->ForcedDespawn();
        }

        void Drive(CartRoute const& cart, CartRoute const& yak)
        {
            if (Creature* pYak = m_creature->GetMap()->GetCreature(m_yakGuid))
            {
                DriveRoute(pYak, yak);
            }
            DriveRoute(m_creature, cart);
        }

        void UpdateActor(uint32 uiDiff) override
        {
            Player* pPlayer = GetIsleSummoner(m_creature);
            if (!m_pTrip)
            {
                m_creature->ForcedDespawn();
                return;
            }

            if (m_uiState == STATE_ARRIVED && pPlayer)
            {
                int32 iBasePoints = 1;                      // the first seat
                pPlayer->CastCustomSpell(m_creature, SPELL_RIDE_CART, &iBasePoints, nullptr, nullptr, true);
                if (Creature* pYak = m_creature->SummonCreature(m_pTrip->uiYak, m_pTrip->fYakX,
                        m_pTrip->fYakY, m_pTrip->fYakZ, m_pTrip->fYakO, TEMPSPAWN_DEAD_DESPAWN, 0, true))
                {
                    m_yakGuid = pYak->GetObjectGuid();
                }
                m_uiState = STATE_WAITING;
            }

            // Whoever jumps off has to walk
            if (m_uiState != STATE_LEAVING && !IsAboard(pPlayer))
            {
                EndTrip();
                return;
            }

            switch (m_uiState)
            {
                case STATE_WAITING:
                    if (m_uiWaitTimer <= uiDiff)
                    {
                        m_uiState = STATE_RIDING;
                        Drive(m_pTrip->cartRide, m_pTrip->yakRide);
                    }
                    else
                    {
                        m_uiWaitTimer -= uiDiff;
                    }
                    break;
                case STATE_RIDING:
                    if (m_creature->movespline->Finalized())
                    {
                        m_uiState = STATE_LEAVING;
                        Unload(pPlayer);
                        Drive(m_pTrip->cartLeave, m_pTrip->yakLeave);
                    }
                    break;
                case STATE_LEAVING:
                    if (m_creature->movespline->Finalized())
                    {
                        EndTrip();
                    }
                    break;
                default:
                    break;
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_delivery_cartAI(pCreature);
    }
};

/*######
## 29786 Battle for the Skies
## npc_zhao_ren: circles over the summit until the fireworks bring him down
## npc_firework_launcher: a click fires at him while he is overhead
######*/

enum
{
    QUEST_BATTLE_FOR_THE_SKIES  = 29786,

    NPC_ZHAO_REN                = 55786,
    NPC_AYSA_SKIES              = 64506,

    SPELL_OVERPACKED_FIREWORK   = 104855,
    SPELL_LAUNCHER_INACTIVE     = 125964,
    SPELL_STUNNED_BY_FIREWORKS  = 125992,
    SPELL_SERPENT_SWEEP         = 125990,
    SPELL_LIGHTNING_POOL        = 126006,

    SAY_AYSA_FIREWORKS          = -1860066,
    SAY_AYSA_GROUNDED           = -1860067,
    SAY_AYSA_GROUNDED_AGAIN     = -1860068,

    ZHAO_REN_LAP_TIME           = 24000,
    ZHAO_REN_STUN_TIME          = 12000,
    ZHAO_REN_SWEEP_TIME         = 3500,
    ZHAO_REN_LIGHTNING_TIME     = 5000,
    ZHAO_REN_GIVE_UP_TIME       = 30000,

    LAUNCHER_RELOAD_TIME        = 30000,
};

static const float ZHAO_REN_RANGE = 100.0f;
static const float LAUNCHER_RANGE = 20.0f;                  // of the firework

static const ScenePoint aZhaoRenLap[] =
{
    { 704.30f, 4195.27f, 215.21f }, { 688.20f, 4186.41f, 214.87f },
    { 682.38f, 4176.08f, 214.52f }, { 682.06f, 4157.68f, 214.09f },
    { 691.18f, 4145.19f, 214.62f }, { 709.08f, 4137.22f, 216.30f },
    { 734.30f, 4134.32f, 220.85f }, { 750.48f, 4142.91f, 222.95f },
    { 760.12f, 4158.66f, 223.89f }, { 752.17f, 4179.30f, 222.46f },
    { 736.62f, 4189.58f, 220.09f }, { 720.89f, 4193.51f, 216.79f },
};

static const ScenePoint aZhaoRenLanding[] =
{
    { 723.16f, 4163.80f, 205.00f },
};

struct npc_zhao_ren : public CreatureScript
{
    npc_zhao_ren() : CreatureScript("npc_zhao_ren") {}

    struct npc_zhao_renAI : public ScriptedAI
    {
        explicit npc_zhao_renAI(Creature* pCreature) : ScriptedAI(pCreature)
        {
            Reset();
        }

        enum Phase
        {
            PHASE_WAITING,
            PHASE_FLYING,
            PHASE_LANDING,
            PHASE_STUNNED,
            PHASE_SWEEPING,
        };

        uint32 m_uiPhase;
        uint32 m_uiPhaseTimer;
        uint32 m_uiLightningTimer;
        uint32 m_uiCheckTimer;
        uint32 m_uiAbsentTime;
        uint32 m_uiLandings;
        uint32 m_uiFireworks;

        void Reset() override
        {
            m_uiPhase = PHASE_WAITING;
            m_uiPhaseTimer = 0;
            m_uiLightningTimer = ZHAO_REN_LIGHTNING_TIME;
            m_uiCheckTimer = 1000;
            m_uiAbsentTime = 0;
            m_uiLandings = 0;
            m_uiFireworks = 0;
        }

        void MoveInLineOfSight(Unit* /*pWho*/) override {}
        void AttackStart(Unit* /*pWho*/) override {}

        void EnterEvadeMode() override
        {
            // He flies on as long as somebody is there: see GiveUp()
        }

        void GiveUp()
        {
            m_creature->RemoveAurasDueToSpell(SPELL_STUNNED_BY_FIREWORKS);
            m_creature->DeleteThreatList();
            m_creature->CombatStop(true);
            m_creature->SetHealth(m_creature->GetMaxHealth());

            float fX, fY, fZ, fO;
            m_creature->GetRespawnCoord(fX, fY, fZ, &fO);
            m_creature->NearTeleportTo(fX, fY, fZ, fO);
            Reset();
        }

        std::list<Player*> GetFighters()
        {
            std::list<Player*> lPlayers = GetIslePlayers(m_creature, m_creature->GetPositionX(),
                m_creature->GetPositionY(), m_creature->GetPositionZ(), ZHAO_REN_RANGE, ZHAO_REN_RANGE);
            lPlayers.remove_if([](Player* pPlayer)
            {
                return !IsOnIsleQuest(pPlayer, QUEST_BATTLE_FOR_THE_SKIES);
            });
            return lPlayers;
        }

        void Praise(int32 iText)
        {
            if (Creature* pAysa = GetClosestCreatureWithEntry(m_creature, NPC_AYSA_SKIES, ZHAO_REN_RANGE))
            {
                DoScriptText(iText, pAysa);
            }
        }

        void SpellHit(Unit* /*pCaster*/, const SpellEntry* pSpell) override
        {
            if (pSpell->ID == SPELL_OVERPACKED_FIREWORK && ++m_uiFireworks == 3)
            {
                Praise(SAY_AYSA_FIREWORKS);
            }
        }

        void JustDied(Unit* /*pKiller*/) override
        {
            // For everybody who was there, not only for the one with the first hit
            CreditIslePlayers(m_creature, QUEST_BATTLE_FOR_THE_SKIES, NPC_ZHAO_REN,
                              ZHAO_REN_RANGE, ZHAO_REN_RANGE);
        }

        void FlyLap()
        {
            float fLength = 0.0f;
            for (uint32 i = 0; i < countof(aZhaoRenLap); ++i)
            {
                ScenePoint const& from = aZhaoRenLap[i];
                ScenePoint const& to = aZhaoRenLap[(i + 1) % countof(aZhaoRenLap)];
                fLength += (G3D::Vector3(to.fX, to.fY, to.fZ) -
                            G3D::Vector3(from.fX, from.fY, from.fZ)).length();
            }
            MoveAlongPoints(m_creature, aZhaoRenLap, countof(aZhaoRenLap),
                            fLength * IN_MILLISECONDS / ZHAO_REN_LAP_TIME, true);
        }

        void GetStunned()
        {
            m_uiPhase = PHASE_STUNNED;
            m_uiPhaseTimer = ZHAO_REN_STUN_TIME;
            m_creature->CastSpell(m_creature, SPELL_STUNNED_BY_FIREWORKS, true);
        }

        void CheckForFighters(uint32 uiDiff)
        {
            if (m_uiCheckTimer > uiDiff)
            {
                m_uiCheckTimer -= uiDiff;
                return;
            }
            m_uiCheckTimer = 1000;

            if (!GetFighters().empty())
            {
                m_uiAbsentTime = 0;
                if (m_uiPhase == PHASE_WAITING)
                {
                    m_uiPhase = PHASE_FLYING;
                    FlyLap();
                }
            }
            else if (m_uiPhase != PHASE_WAITING)
            {
                m_uiAbsentTime += 1000;
                if (m_uiAbsentTime >= ZHAO_REN_GIVE_UP_TIME)
                {
                    GiveUp();
                }
            }
        }

        void UpdateFlight(uint32 uiDiff)
        {
            // He comes down twice, and the second time he does not get up again
            float fLandAt = m_uiLandings == 0 ? 80.0f : 30.0f;
            if (m_creature->GetHealthPercent() < fLandAt)
            {
                m_uiPhase = PHASE_LANDING;
                MoveAlongPoints(m_creature, aZhaoRenLanding, countof(aZhaoRenLanding), 10.0f, true);
                return;
            }

            if (m_creature->movespline->Finalized())
            {
                FlyLap();
            }

            if (m_uiLightningTimer > uiDiff)
            {
                m_uiLightningTimer -= uiDiff;
                return;
            }
            m_uiLightningTimer = ZHAO_REN_LIGHTNING_TIME;

            std::list<Player*> lFighters = GetFighters();
            if (!lFighters.empty())
            {
                std::list<Player*>::iterator itr = lFighters.begin();
                std::advance(itr, urand(0, uint32(lFighters.size()) - 1));
                m_creature->CastSpell(*itr, SPELL_LIGHTNING_POOL, false);
            }
        }

        void UpdateAI(const uint32 uiDiff) override
        {
            CheckForFighters(uiDiff);

            switch (m_uiPhase)
            {
                case PHASE_FLYING:
                    UpdateFlight(uiDiff);
                    break;
                case PHASE_LANDING:
                    if (m_creature->movespline->Finalized())
                    {
                        Praise(++m_uiLandings == 1 ? SAY_AYSA_GROUNDED : SAY_AYSA_GROUNDED_AGAIN);
                        GetStunned();
                    }
                    break;
                case PHASE_STUNNED:
                    if (m_uiPhaseTimer > uiDiff)
                    {
                        m_uiPhaseTimer -= uiDiff;
                        break;
                    }
                    m_creature->RemoveAurasDueToSpell(SPELL_STUNNED_BY_FIREWORKS);
                    m_creature->CastSpell(m_creature, SPELL_SERPENT_SWEEP, false);
                    m_uiPhase = PHASE_SWEEPING;
                    m_uiPhaseTimer = ZHAO_REN_SWEEP_TIME;
                    break;
                case PHASE_SWEEPING:
                    if (m_uiPhaseTimer > uiDiff)
                    {
                        m_uiPhaseTimer -= uiDiff;
                        break;
                    }
                    if (m_uiLandings >= 2)
                    {
                        GetStunned();
                        break;
                    }
                    m_uiPhase = PHASE_FLYING;
                    m_uiLightningTimer = ZHAO_REN_LIGHTNING_TIME;
                    FlyLap();
                    break;
                default:
                    break;
            }
        }
    };

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_zhao_renAI(pCreature);
    }
};

struct npc_firework_launcher : public CreatureScript
{
    npc_firework_launcher() : CreatureScript("npc_firework_launcher") {}

    struct npc_firework_launcherAI : public isle_actorAI
    {
        explicit npc_firework_launcherAI(Creature* pCreature) : isle_actorAI(pCreature),
            m_uiReloadTimer(0)
        {
        }

        uint32 m_uiReloadTimer;

        void Fire(Player* pPlayer)
        {
            if (m_uiReloadTimer)
            {
                return;
            }

            Creature* pZhaoRen = GetClosestCreatureWithEntry(m_creature, NPC_ZHAO_REN, ZHAO_REN_RANGE);
            if (!pZhaoRen || pPlayer->GetCombatDistance(pZhaoRen, false) > LAUNCHER_RANGE)
            {
                return;
            }

            pPlayer->CastSpell(pZhaoRen, SPELL_OVERPACKED_FIREWORK, true);
            m_creature->CastSpell(m_creature, SPELL_LAUNCHER_INACTIVE, true);
            m_creature->RemoveFlag(UNIT_NPC_FLAGS, UNIT_NPC_FLAG_SPELLCLICK);
            m_uiReloadTimer = LAUNCHER_RELOAD_TIME;
        }

        void UpdateActor(uint32 uiDiff) override
        {
            if (!m_uiReloadTimer)
            {
                return;
            }
            if (m_uiReloadTimer > uiDiff)
            {
                m_uiReloadTimer -= uiDiff;
                return;
            }
            m_uiReloadTimer = 0;
            m_creature->RemoveAurasDueToSpell(SPELL_LAUNCHER_INACTIVE);
            m_creature->SetFlag(UNIT_NPC_FLAGS, UNIT_NPC_FLAG_SPELLCLICK);
        }
    };

    bool OnSpellClick(Player* pPlayer, Creature* pCreature, uint32 /*uiSpellId*/) override
    {
        npc_firework_launcherAI* pLauncher = dynamic_cast<npc_firework_launcherAI*>(pCreature->AI());
        if (pLauncher && IsOnIsleQuest(pPlayer, QUEST_BATTLE_FOR_THE_SKIES))
        {
            pLauncher->Fire(pPlayer);
        }
        return true;
    }

    CreatureAI* GetAI(Creature* pCreature) override
    {
        return new npc_firework_launcherAI(pCreature);
    }
};

void AddSC_wandering_isle_carts()
{
    Script* s;

    s = new npc_delivery_cart_stop();
    s->RegisterSelf();
    s = new npc_delivery_cart();
    s->RegisterSelf();
    s = new npc_zhao_ren();
    s->RegisterSelf();
    s = new npc_firework_launcher();
    s->RegisterSelf();
}
