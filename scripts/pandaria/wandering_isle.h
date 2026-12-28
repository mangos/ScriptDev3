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

#ifndef DEF_WANDERING_ISLE_H
#define DEF_WANDERING_ISLE_H

#include "precompiled.h"

/**
 * The scenes of the island are played by the creatures that are in the world
 * for everybody: whoever is near with the quest takes part and is credited.
 */

enum
{
    MAP_WANDERING_ISLE = 860,
};

struct ScenePoint
{
    float fX, fY, fZ;
};

struct SceneCue
{
    uint32 uiTime;                                          // since the scene began, in ms
    uint32 uiAction;
};

/// Is the player alive and still busy with this quest?
bool IsOnIsleQuest(Player* pPlayer, uint32 uiQuest);

/// Does the player still need this credit for the quest?
bool NeedsIsleCredit(Player* pPlayer, uint32 uiQuest, uint32 uiCredit);

/// The living players around a place; fRangeZ keeps other floors out.
std::list<Player*> GetIslePlayers(WorldObject* pSource, float fX, float fY, float fZ,
                                  float fRange, float fRangeZ);

/// Gives the credit to every player around the source who still needs it.
bool CreditIslePlayers(WorldObject* pSource, uint32 uiQuest, uint32 uiCredit,
                       float fRange, float fRangeZ = 15.0f);

/// Sends the unit along the points, at the given speed in yards per second.
void MoveAlongPoints(Unit* pUnit, ScenePoint const* pPoints, uint32 uiCount,
                     float fSpeed, bool bFly = false);

/// Shows the progress of a scene on the power bar of the player's quest aura.
void SetIsleProgress(Player* pPlayer, uint32 uiProgress, uint32 uiMax);

/// The creature of this entry that the player has summoned, if it is near.
Creature* GetIsleCompanion(Player* pPlayer, uint32 uiEntry, float fRange = 100.0f);

/// The player who has summoned the creature.
Player* GetIsleSummoner(Creature* pCreature);

/**
 * An actor who does not fight, and plays a list of cues.
 */
struct isle_actorAI : public ScriptedAI
{
    explicit isle_actorAI(Creature* pCreature) : ScriptedAI(pCreature),
        m_pCues(nullptr), m_uiCueCount(0), m_uiNextCue(0), m_uiSceneTime(0)
    {
    }

    void MoveInLineOfSight(Unit* /*pWho*/) override {}
    void AttackStart(Unit* /*pWho*/) override {}

    void EnterEvadeMode() override
    {
        m_creature->DeleteThreatList();
        m_creature->CombatStop(true);
    }

    void StartScene(SceneCue const* pCues, uint32 uiCount)
    {
        m_pCues = pCues;
        m_uiCueCount = uiCount;
        m_uiNextCue = 0;
        m_uiSceneTime = 0;
    }

    void StopScene()
    {
        m_pCues = nullptr;
    }

    bool IsInScene() const
    {
        return m_pCues != nullptr;
    }

    uint32 GetSceneTime() const
    {
        return m_uiSceneTime;
    }

    virtual void DoCue(uint32 /*uiAction*/) {}
    virtual void UpdateActor(uint32 /*uiDiff*/) {}

    void UpdateAI(const uint32 uiDiff) override;

private:
    SceneCue const* m_pCues;
    uint32 m_uiCueCount;
    uint32 m_uiNextCue;
    uint32 m_uiSceneTime;
};

#endif
