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

#ifndef DEF_BARADIN_HOLD_H
#define DEF_BARADIN_HOLD_H

enum
{
    MAX_ENCOUNTER               = 3,

    // Encounter types, saved in this order
    TYPE_ARGALOTH               = 0,
    TYPE_OCCUTHAR               = 1,
    TYPE_ALIZABAL               = 2,
    TYPE_ALIZABAL_INTRO         = 3,                        // DONE once Alizabal has yelled her intro

    // Bosses
    NPC_ARGALOTH                = 47120,
    NPC_OCCUTHAR                = 52363,
    NPC_ALIZABAL                = 55869,

    // Encounter creatures
    NPC_FEL_FLAMES              = 47829,                    // Argaloth: a Fel Firestorm patch
    NPC_EYESTALK                = 52368,                    // Occu'thar: the seven passengers on his back
    NPC_FOCUS_FIRE_DUMMY        = 52369,                    // Occu'thar: where Focused Fire lands
    NPC_EYE_OF_OCCUTHAR         = 52389,                    // Occu'thar: an Eye bound to one player

    // Trash
    NPC_DISCIPLE_OF_HATE        = 56350,                    // Alizabal's guards: gone once she is dead

    // Doors: open, closed while their boss is engaged
    GO_ARGALOTH_DOOR            = 207619,
    GO_OCCUTHAR_DOOR            = 208953,
    GO_ALIZABAL_DOOR            = 209849,

    AREATRIGGER_ALIZABAL_INTRO  = 7246,                     // just inside Alizabal's door
};

/// Strips a boss debuff from every player in the instance, after a wipe or a kill.
inline void RemoveAuraFromInstancePlayers(Map* pMap, uint32 uiSpellId)
{
    Map::PlayerList const& lPlayers = pMap->GetPlayers();
    for (Map::PlayerList::const_iterator itr = lPlayers.begin(); itr != lPlayers.end(); ++itr)
    {
        if (Player* pPlayer = itr->getSource())
        {
            pPlayer->RemoveAurasDueToSpell(uiSpellId);
        }
    }
}

#endif
