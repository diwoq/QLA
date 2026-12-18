/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.
Copyright (C) 2025 ioquakezero contributors

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2, or (at your
option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
#include "g_local.h"

#define SPEEK_MAX_SPOTS     512
#define SPEEK_MAX_ITEMS     512
#define SPEEK_CHUNK         820

typedef struct {
    qboolean enabled;
    qboolean geomSent;
} speekClient_t;

static speekClient_t speekClients[MAX_CLIENTS];
static int speekLevelTime;

static gentity_t* speekSpots[SPEEK_MAX_SPOTS];
static int speekNumSpots;

static gentity_t* speekItems[SPEEK_MAX_ITEMS];
static int speekNumItems;
static int speekItemEnd[SPEEK_MAX_ITEMS];
static qboolean speekItemChanged[SPEEK_MAX_ITEMS];
static int speekItemCount;

static const char* speekSpawnClassnames[] = {
    "info_player_deathmatch",
    "team_CTF_redplayer",
    "team_CTF_blueplayer",
    "team_CTF_redspawn",
    "team_CTF_bluespawn",
};

static void SPE_BuildLists(void) {
    int i;
    int c;

    speekNumSpots = 0;
    speekNumItems = 0;

    for (i = 0; i < level.num_entities; i++) {
        gentity_t* ent = &g_entities[i];

        if (!ent->inuse || !ent->classname) {
            continue;
        }

        if (speekNumSpots < SPEEK_MAX_SPOTS) {
            for (c = 0; c < (int)ARRAY_LEN(speekSpawnClassnames); c++) {
                if (!Q_stricmp(ent->classname, speekSpawnClassnames[c])) {
                    speekSpots[speekNumSpots++] = ent;
                    break;
                }
            }
        }

        if (speekNumItems < SPEEK_MAX_ITEMS && ent->item && ent->s.eType == ET_ITEM &&
            !(ent->flags & FL_DROPPED_ITEM)) {
            speekItems[speekNumItems++] = ent;
        }
    }
}

static void SPE_SendGeometry(int clientNum) {
    char payload[SPEEK_CHUNK];
    int len = 0;
    int part = 0;
    int i;

    payload[0] = '\0';

    len = Com_sprintf(payload, sizeof(payload), "c %d %d %d ",
                      (int)(g_spawnRandomRatio.value * 1000.0f + 0.5f),
                      g_spawnMinDistance.integer,
                      (int)(g_enemyTeamRespawnRatio.value * 1000.0f + 0.5f));

    for (i = 0; i < speekNumSpots; i++) {
        gentity_t* spot = speekSpots[i];
        char record[128];
        int recordLen;
        int kind;

        if (!Q_stricmpn(spot->classname, "team_CTF_red", 12)) {
            kind = 1;
        } else if (!Q_stricmpn(spot->classname, "team_CTF_blue", 13)) {
            kind = 2;
        } else {
            kind = 0;
        }

        recordLen = Com_sprintf(record, sizeof(record), "p %d %d %d %d %d ",
                                (int)spot->s.origin[0], (int)spot->s.origin[1], (int)spot->s.origin[2],
                                (int)spot->s.angles[YAW], kind);

        if (len + recordLen + 1 >= (int)sizeof(payload)) {
            trap_SendServerCommand(clientNum, va("speekg %d %s", part++, payload));
            len = 0;
            payload[0] = '\0';
        }

        memcpy(payload + len, record, recordLen + 1);
        len += recordLen;
    }

    for (i = 0; i < speekNumItems; i++) {
        gentity_t* item = speekItems[i];
        char record[128];
        int recordLen;

        recordLen = Com_sprintf(record, sizeof(record), "i %d %d %d %d ",
                                (int)item->s.pos.trBase[0], (int)item->s.pos.trBase[1],
                                (int)item->s.pos.trBase[2], (int)(item->item - bg_itemlist));

        if (len + recordLen + 1 >= (int)sizeof(payload)) {
            trap_SendServerCommand(clientNum, va("speekg %d %s", part++, payload));
            len = 0;
            payload[0] = '\0';
        }

        memcpy(payload + len, record, recordLen + 1);
        len += recordLen;
    }

    if (len) {
        trap_SendServerCommand(clientNum, va("speekg %d %s", part++, payload));
    }

    trap_SendServerCommand(clientNum, "speekgen");

    if (trap_Cvar_VariableIntegerValue("developer")) {
        G_Printf("spawnpeek: sent %d spawn spots and %d items to client %d\n", speekNumSpots, speekNumItems,
                 clientNum);
    }
}

static int SPE_ItemEnd(gentity_t* item) {
    if (item->nextthink && item->think == RespawnItem) {
        return item->nextthink;
    }
    return -1;
}

static void SPE_SendItems(int clientNum, qboolean changedOnly) {
    char pairs[MAX_STRING_CHARS];
    int len = 0;
    int num = 0;
    int i;

    pairs[0] = '\0';

    for (i = 0; i < speekNumItems; i++) {
        int remaining;

        if (changedOnly && !speekItemChanged[i]) {
            continue;
        }

        if (speekItemEnd[i] < 0) {
            remaining = -1;
        } else {
            remaining = speekItemEnd[i] > level.time ? speekItemEnd[i] - level.time : 0;
        }

        len += Com_sprintf(pairs + len, sizeof(pairs) - len, " %d %d", i, remaining);
        num++;

        if (len > (int)sizeof(pairs) - 160) {
            trap_SendServerCommand(clientNum, va("speeki %d%s", num, pairs));
            len = 0;
            num = 0;
            pairs[0] = '\0';
        }
    }

    if (num) {
        trap_SendServerCommand(clientNum, va("speeki %d%s", num, pairs));
    }
}

void Cmd_SpawnPeek_f(gentity_t* ent) {
    char arg[16];
    int clientNum;

    if (!ent || !ent->client) {
        return;
    }

    clientNum = (int)(ent - g_entities);
    if (clientNum < 0 || clientNum >= MAX_CLIENTS) {
        return;
    }

    trap_Argv(1, arg, sizeof(arg));

    if (arg[0] == '0') {
        speekClients[clientNum].enabled = qfalse;
        speekClients[clientNum].geomSent = qfalse;
        trap_SendServerCommand(clientNum, "speekoff");
        trap_SendServerCommand(clientNum, "print \"^5spawnpeek^7: off\n\"");
        return;
    }

    if (ent->client->sess.sessionTeam != TEAM_SPECTATOR && ent->client->ps.pm_type != PM_SPECTATOR) {
        if (!trap_Cvar_VariableIntegerValue("sv_cheats")) {
            speekClients[clientNum].enabled = qfalse;
            speekClients[clientNum].geomSent = qfalse;
            trap_SendServerCommand(clientNum, "speekoff");
            trap_SendServerCommand(clientNum, "print \"^5spawnpeek^7: requires sv_cheats 1 while in the match\n\"");
            return;
        }
    }

    speekClients[clientNum].enabled = qtrue;
    speekClients[clientNum].geomSent = qfalse;

    trap_SendServerCommand(clientNum, "print \"^5spawnpeek^7: on, analysing spawn points\n\"");

    if (trap_Cvar_VariableIntegerValue("developer")) {
        G_Printf("spawnpeek: client %d requested the spawn feed\n", clientNum);
    }
}

void G_SpawnPeekFrame(void) {
    qboolean any = qfalse;
    qboolean anyChanged = qfalse;
    int i;

    if (level.time < speekLevelTime) {
        memset(speekClients, 0, sizeof(speekClients));
        speekItemCount = 0;
    }
    speekLevelTime = level.time;

    if (level.restarted || !level.num_entities) {
        return;
    }

    for (i = 0; i < level.maxclients; i++) {
        gentity_t* ent = &g_entities[i];

        if (!speekClients[i].enabled) {
            continue;
        }

        if (!ent->client || ent->client->pers.connected != CON_CONNECTED) {
            speekClients[i].enabled = qfalse;
            continue;
        }

        if (!trap_Cvar_VariableIntegerValue("sv_cheats") &&
            ent->client->sess.sessionTeam != TEAM_SPECTATOR && ent->client->ps.pm_type != PM_SPECTATOR) {
            speekClients[i].enabled = qfalse;
            speekClients[i].geomSent = qfalse;
            trap_SendServerCommand(i, "speekoff");
            continue;
        }

        any = qtrue;
    }

    if (!any) {
        return;
    }

    if (g_gametype.integer == GT_DOMINATION || level.mapIsTrainingMap) {
        return;
    }

    SPE_BuildLists();

    for (i = 0; i < speekNumItems; i++) {
        int end = SPE_ItemEnd(speekItems[i]);

        speekItemChanged[i] = (qboolean)(i >= speekItemCount || end != speekItemEnd[i]);
        if (speekItemChanged[i]) {
            speekItemEnd[i] = end;
            anyChanged = qtrue;
        }
    }
    speekItemCount = speekNumItems;

    for (i = 0; i < level.maxclients; i++) {
        if (!speekClients[i].enabled) {
            continue;
        }

        if (!speekClients[i].geomSent) {
            SPE_SendGeometry(i);
            speekClients[i].geomSent = qtrue;
            SPE_SendItems(i, qfalse);
        } else if (anyChanged) {
            SPE_SendItems(i, qtrue);
        }
    }
}
