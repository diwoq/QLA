/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
#include "cg_local.h"
#include "../../ui/menudef.h"
#include "../ui/ui_shared.h"

typedef struct {
    const char* order;
    int taskNum;
} orderTask_t;

static const orderTask_t validOrders[] = {
    {VOICECHAT_GETFLAG, TEAMTASK_OFFENSE},
    {VOICECHAT_OFFENSE, TEAMTASK_OFFENSE},
    {VOICECHAT_DEFEND, TEAMTASK_DEFENSE},
    {VOICECHAT_DEFENDFLAG, TEAMTASK_DEFENSE},
    {VOICECHAT_PATROL, TEAMTASK_PATROL},
    {VOICECHAT_CAMP, TEAMTASK_CAMP},
    {VOICECHAT_FOLLOWME, TEAMTASK_FOLLOW},
    {VOICECHAT_RETURNFLAG, TEAMTASK_RETRIEVE},
    {VOICECHAT_FOLLOWFLAGCARRIER, TEAMTASK_ESCORT}};

static const int numValidOrders = ARRAY_LEN(validOrders);

static const char* cg_disableLoadoutCvarNames[WP_NUM_WEAPONS] = {
    NULL,
    "cg_disableLoadout_g",
    "cg_disableLoadout_mg",
    "cg_disableLoadout_sg",
    "cg_disableLoadout_gl",
    "cg_disableLoadout_rl",
    "cg_disableLoadout_lg",
    "cg_disableLoadout_rg",
    "cg_disableLoadout_pg",
    "cg_disableLoadout_bfg",
    "cg_disableLoadout_gh",
    "cg_disableLoadout_ng",
    "cg_disableLoadout_pl",
    "cg_disableLoadout_cg",
    "cg_disableLoadout_hmg",
};

static void CG_UpdateDisableLoadout(int loadout) {
    int disabled = atoi(CG_ConfigString(CS_DISABLE_LOADOUT));
    int starting = atoi(CG_ConfigString(CS_STARTING_WEAPONS));
    int i;

    for (i = WP_GAUNTLET; i < WP_NUM_WEAPONS; i++) {
        const char* name = cg_disableLoadoutCvarNames[i];

        if (!name) {
            continue;
        }
        if (!loadout || (disabled & (1 << i)) || (starting & (1 << (i - 1)))) {
            trap_Cvar_Set(name, "1");
        } else if (trap_Cvar_VariableValue(name) != 0.0f) {
            trap_Cvar_Set(name, "0");
        }
    }
}

static int CG_ValidOrder(const char* p) {
    int i;
    for (i = 0; i < numValidOrders; i++) {
        if (Q_stricmp(p, validOrders[i].order) == 0) {
            return validOrders[i].taskNum;
        }
    }
    return -1;
}

static void CG_ParseScores_Ffa(void) {
    int i, idx;

    cg.numScores = atoi(CG_Argv(1));
    if (cg.numScores > MAX_CLIENTS) {
        cg.numScores = MAX_CLIENTS;
    }
    cg.teamScores[0] = atoi(CG_Argv(2));
    cg.teamScores[1] = atoi(CG_Argv(3));

    memset(cg.scores, 0, sizeof(cg.scores));
    for (i = 0; i < cg.numScores; i++) {
        score_t *sp = &cg.scores[i];
        idx = i * 18 + 4;
        sp->client = atoi(CG_Argv(idx++));
        sp->score = atoi(CG_Argv(idx++));
        sp->ping = atoi(CG_Argv(idx++));
        sp->time = atoi(CG_Argv(idx++));
        sp->accuracy = atoi(CG_Argv(idx++));
        sp->impressiveCount = atoi(CG_Argv(idx++));
        sp->excellentCount = atoi(CG_Argv(idx++));
        sp->guantletCount = atoi(CG_Argv(idx++));
        sp->defendCount = atoi(CG_Argv(idx++));
        sp->assistCount = atoi(CG_Argv(idx++));
        sp->perfect = atoi(CG_Argv(idx++));
        sp->captures = atoi(CG_Argv(idx++));
        sp->alive = atoi(CG_Argv(idx++));
        sp->frags = atoi(CG_Argv(idx++));
        sp->deaths = atoi(CG_Argv(idx++));
        sp->bestWeapon = atoi(CG_Argv(idx++));
        sp->bestWeaponAccuracy = atoi(CG_Argv(idx++));
        sp->damageDone = atoi(CG_Argv(idx++));
        sp->net = sp->frags - sp->deaths;

        if (sp->client < 0 || sp->client >= MAX_CLIENTS) {
            sp->client = 0;
        }
        cgs.clientinfo[sp->client].score = sp->score;
        sp->team = cgs.clientinfo[sp->client].team;
    }
    CG_SetScoreboardSelection();
}

static int CG_ParseTeamPickups(int i, qboolean ctf) {
    teamPickups_t* p;
    int t;

    for (t = 0; t < 2; t++) {
        p = &cg.teamPickups[t];
        p->ra = atoi(CG_Argv(i++));
        p->ya = atoi(CG_Argv(i++));
        p->ga = atoi(CG_Argv(i++));
        p->mh = atoi(CG_Argv(i++));
        p->quad = atoi(CG_Argv(i++));
        p->bs = atoi(CG_Argv(i++));
        p->regen = atoi(CG_Argv(i++));
        p->haste = atoi(CG_Argv(i++));
        p->invis = atoi(CG_Argv(i++));
        if (ctf) {
            p->flag = atoi(CG_Argv(i++));
            p->medkit = atoi(CG_Argv(i++));
        }
        p->quadTime = atoi(CG_Argv(i++));
        p->bsTime = atoi(CG_Argv(i++));
        p->regenTime = atoi(CG_Argv(i++));
        p->hasteTime = atoi(CG_Argv(i++));
        p->invisTime = atoi(CG_Argv(i++));
        if (ctf) {
            p->flagTime = atoi(CG_Argv(i++));
        }
    }
    return i;
}

static void CG_ParseScores_Tdm(void) {
    int i, n;

    i = CG_ParseTeamPickups(1, qfalse);

    cg.numScores = atoi(CG_Argv(i++));
    if (cg.numScores > MAX_CLIENTS) {
        cg.numScores = MAX_CLIENTS;
    }
    cg.teamScores[0] = atoi(CG_Argv(i++));
    cg.teamScores[1] = atoi(CG_Argv(i++));

    memset(cg.scores, 0, sizeof(cg.scores));
    for (n = 0; n < cg.numScores && *CG_Argv(i); n++) {
        score_t *sp = &cg.scores[n];
        sp->client = atoi(CG_Argv(i++));
        sp->team = atoi(CG_Argv(i++));
        sp->team = CG_ValidTeam(sp->team);
        sp->score = atoi(CG_Argv(i++));
        sp->ping = atoi(CG_Argv(i++));
        sp->time = atoi(CG_Argv(i++));
        sp->frags = atoi(CG_Argv(i++));
        sp->deaths = atoi(CG_Argv(i++));
        sp->accuracy = atoi(CG_Argv(i++));
        sp->bestWeapon = atoi(CG_Argv(i++));
        sp->impressiveCount = atoi(CG_Argv(i++));
        sp->excellentCount = atoi(CG_Argv(i++));
        sp->guantletCount = atoi(CG_Argv(i++));
        sp->tks = atoi(CG_Argv(i++));
        sp->tkd = atoi(CG_Argv(i++));
        sp->damageDone = atoi(CG_Argv(i++));
        sp->net = sp->frags - sp->deaths;

        if (sp->client < 0 || sp->client >= MAX_CLIENTS) {
            sp->client = 0;
        }
        cgs.clientinfo[sp->client].score = sp->score;
        cgs.clientinfo[sp->client].team = sp->team;
    }
    cg.numScores = n;
    CG_SetScoreboardSelection();
}

static int CG_ParseScoreEntries_Ca(int i, int n) {
    if (n < 0 || n > MAX_CLIENTS) {
        n = 0;
    }
    for (; n < MAX_CLIENTS && *CG_Argv(i); n++) {
        score_t *sp = &cg.scores[n];
        sp->client = atoi(CG_Argv(i++));
        sp->team = atoi(CG_Argv(i++));
        sp->team = CG_ValidTeam(sp->team);
        sp->score = atoi(CG_Argv(i++));
        sp->ping = atoi(CG_Argv(i++));
        sp->time = atoi(CG_Argv(i++));
        sp->frags = atoi(CG_Argv(i++));
        sp->deaths = atoi(CG_Argv(i++));
        sp->accuracy = atoi(CG_Argv(i++));
        sp->bestWeapon = atoi(CG_Argv(i++));
        sp->bestWeaponAccuracy = atoi(CG_Argv(i++));
        sp->damageDone = atoi(CG_Argv(i++));
        sp->impressiveCount = atoi(CG_Argv(i++));
        sp->excellentCount = atoi(CG_Argv(i++));
        sp->guantletCount = atoi(CG_Argv(i++));
        sp->perfect = atoi(CG_Argv(i++));
        sp->alive = atoi(CG_Argv(i++));
        sp->net = sp->frags - sp->deaths;

        if (sp->client < 0 || sp->client >= MAX_CLIENTS) {
            sp->client = 0;
        }
        cgs.clientinfo[sp->client].score = sp->score;
        cgs.clientinfo[sp->client].team = sp->team;
    }
    return n;
}

static void CG_ParseScores_Ca(void) {
    cg.teamScores[0] = atoi(CG_Argv(2));
    cg.teamScores[1] = atoi(CG_Argv(3));

    memset(cg.scores, 0, sizeof(cg.scores));
    cg.numScores = CG_ParseScoreEntries_Ca(4, 0);
    CG_SetScoreboardSelection();
}

static void CG_ParseScores_Ca_Ext(void) {
    cg.numScores = CG_ParseScoreEntries_Ca(1, cg.numScores);
    CG_SetScoreboardSelection();
}

static void CG_ParseScores_Ctf(void) {
    int i, n;

    i = CG_ParseTeamPickups(1, qtrue);

    cg.numScores = atoi(CG_Argv(i++));
    if (cg.numScores > MAX_CLIENTS) {
        cg.numScores = MAX_CLIENTS;
    }
    cg.teamScores[0] = atoi(CG_Argv(i++));
    cg.teamScores[1] = atoi(CG_Argv(i++));

    memset(cg.scores, 0, sizeof(cg.scores));
    for (n = 0; n < cg.numScores && *CG_Argv(i); n++) {
        score_t *sp = &cg.scores[n];
        sp->client = atoi(CG_Argv(i++));
        sp->team = atoi(CG_Argv(i++));
        sp->team = CG_ValidTeam(sp->team);
        sp->score = atoi(CG_Argv(i++));
        sp->ping = atoi(CG_Argv(i++));
        sp->time = atoi(CG_Argv(i++));
        sp->frags = atoi(CG_Argv(i++));
        sp->deaths = atoi(CG_Argv(i++));
        sp->accuracy = atoi(CG_Argv(i++));
        sp->bestWeapon = atoi(CG_Argv(i++));
        sp->impressiveCount = atoi(CG_Argv(i++));
        sp->excellentCount = atoi(CG_Argv(i++));
        sp->guantletCount = atoi(CG_Argv(i++));
        sp->defendCount = atoi(CG_Argv(i++));
        sp->assistCount = atoi(CG_Argv(i++));
        sp->captures = atoi(CG_Argv(i++));
        sp->perfect = atoi(CG_Argv(i++));
        sp->alive = atoi(CG_Argv(i++));
        sp->net = sp->frags - sp->deaths;

        if (sp->client < 0 || sp->client >= MAX_CLIENTS) {
            sp->client = 0;
        }
        cgs.clientinfo[sp->client].score = sp->score;
        cgs.clientinfo[sp->client].team = sp->team;
    }
    cg.numScores = n;
    CG_SetScoreboardSelection();
}

static void CG_ParseScores_Ft(void) {
    int i, n;

    i = CG_ParseTeamPickups(1, qfalse);

    cg.numScores = atoi(CG_Argv(i++));
    if (cg.numScores > MAX_CLIENTS) {
        cg.numScores = MAX_CLIENTS;
    }
    cg.teamScores[0] = atoi(CG_Argv(i++));
    cg.teamScores[1] = atoi(CG_Argv(i++));

    memset(cg.scores, 0, sizeof(cg.scores));
    for (n = 0; n < cg.numScores && *CG_Argv(i); n++) {
        score_t *sp = &cg.scores[n];
        sp->client = atoi(CG_Argv(i++));
        sp->team = atoi(CG_Argv(i++));
        sp->team = CG_ValidTeam(sp->team);
        sp->score = atoi(CG_Argv(i++));
        sp->ping = atoi(CG_Argv(i++));
        sp->time = atoi(CG_Argv(i++));
        sp->frags = atoi(CG_Argv(i++));
        sp->deaths = atoi(CG_Argv(i++));
        sp->accuracy = atoi(CG_Argv(i++));
        sp->bestWeapon = atoi(CG_Argv(i++));
        sp->impressiveCount = atoi(CG_Argv(i++));
        sp->excellentCount = atoi(CG_Argv(i++));
        sp->guantletCount = atoi(CG_Argv(i++));
        sp->thaws = atoi(CG_Argv(i++));
        sp->tks = atoi(CG_Argv(i++));
        sp->tkd = atoi(CG_Argv(i++));
        sp->damageDone = atoi(CG_Argv(i++));
        sp->alive = atoi(CG_Argv(i++));
        sp->net = sp->frags - sp->deaths;

        if (sp->client < 0 || sp->client >= MAX_CLIENTS) {
            sp->client = 0;
        }
        cgs.clientinfo[sp->client].score = sp->score;
        cgs.clientinfo[sp->client].team = sp->team;
    }
    cg.numScores = n;
    CG_SetScoreboardSelection();
}

static void CG_ParseScores_Rr(void) {
    int n, idx;

    cg.numScores = atoi(CG_Argv(1));
    if (cg.numScores > MAX_CLIENTS) {
        cg.numScores = MAX_CLIENTS;
    }
    cg.teamScores[0] = atoi(CG_Argv(2));
    cg.teamScores[1] = atoi(CG_Argv(3));

    idx = 4;
    memset(cg.scores, 0, sizeof(cg.scores));
    for (n = 0; n < cg.numScores; n++) {
        score_t *sp = &cg.scores[n];
        sp->client = atoi(CG_Argv(idx++));
        sp->score = atoi(CG_Argv(idx++));
        sp->roundScore = atoi(CG_Argv(idx++));
        sp->ping = atoi(CG_Argv(idx++));
        sp->time = atoi(CG_Argv(idx++));
        sp->frags = atoi(CG_Argv(idx++));
        sp->deaths = atoi(CG_Argv(idx++));
        sp->accuracy = atoi(CG_Argv(idx++));
        sp->bestWeapon = atoi(CG_Argv(idx++));
        sp->bestWeaponAccuracy = atoi(CG_Argv(idx++));
        sp->damageDone = atoi(CG_Argv(idx++));
        sp->impressiveCount = atoi(CG_Argv(idx++));
        sp->excellentCount = atoi(CG_Argv(idx++));
        sp->guantletCount = atoi(CG_Argv(idx++));
        sp->defendCount = atoi(CG_Argv(idx++));
        sp->assistCount = atoi(CG_Argv(idx++));
        sp->perfect = atoi(CG_Argv(idx++));
        sp->captures = atoi(CG_Argv(idx++));
        sp->alive = atoi(CG_Argv(idx++));
        sp->net = sp->frags - sp->deaths;

        if (sp->client < 0 || sp->client >= MAX_CLIENTS) {
            sp->client = 0;
        }
        cgs.clientinfo[sp->client].score = sp->score;
        sp->team = cgs.clientinfo[sp->client].team;
    }
    cg.numScores = n;
    CG_SetScoreboardSelection();
}

static void CG_ParseScores_Race(void) {
    int i, n;

    cg.numScores = atoi(CG_Argv(1));
    if (cg.numScores > MAX_CLIENTS) {
        cg.numScores = MAX_CLIENTS;
    }

    i = 2;
    memset(cg.scores, 0, sizeof(cg.scores));
    for (n = 0; n < cg.numScores && *CG_Argv(i); n++) {
        score_t *sp = &cg.scores[n];
        sp->client = atoi(CG_Argv(i++));
        sp->score = atoi(CG_Argv(i++));
        sp->ping = atoi(CG_Argv(i++));
        sp->time = atoi(CG_Argv(i++));

        if (sp->client < 0 || sp->client >= MAX_CLIENTS) {
            sp->client = 0;
        }
        cgs.clientinfo[sp->client].score = sp->score;
        sp->team = cgs.clientinfo[sp->client].team;
    }
    cg.numScores = n;
    CG_SetScoreboardSelection();
}

static void CG_ParseSmScores(void) {
    int i, n;

    cg.numScores = atoi(CG_Argv(1));
    if (cg.numScores > MAX_CLIENTS) {
        cg.numScores = MAX_CLIENTS;
    }
    cg.teamScores[0] = atoi(CG_Argv(2));
    cg.teamScores[1] = atoi(CG_Argv(3));

    i = 4;
    memset(cg.scores, 0, sizeof(cg.scores));
    for (n = 0; n < cg.numScores && *CG_Argv(i); n++) {
        score_t *sp = &cg.scores[n];
        sp->client = atoi(CG_Argv(i++));
        sp->score = atoi(CG_Argv(i++));
        sp->ping = atoi(CG_Argv(i++));
        sp->time = atoi(CG_Argv(i++));
        i++;
        i++;
        sp->frags = atoi(CG_Argv(i++));
        sp->deaths = atoi(CG_Argv(i++));
        sp->net = sp->frags - sp->deaths;

        if (sp->client < 0 || sp->client >= MAX_CLIENTS) {
            sp->client = 0;
        }
        cgs.clientinfo[sp->client].score = sp->score;
        sp->team = cgs.clientinfo[sp->client].team;
    }
    cg.numScores = n;
    CG_SetScoreboardSelection();
}

int CG_ScoreboardGameType(void) {
#ifdef CGAME_Q3A
    if (cgs.q3aFreeze) {
        return GT_FREEZE;
    }
#endif
    return cgs.gametype;
}

#ifdef CGAME_Q3A
// OSP counts damage events (including each pellet and splash victim), but
// xstats1 reports only total damage. Split the remainder by nominal damage.
static int CG_Q3AGetBestWeapon(const q3aScoreStats_t* stats) {
    int mode = cgs.q3aPhysics.ospMode;
    int team = cgs.gametype == GT_TEAM || cgs.gametype == GT_CA;
    int base[WP_BFG + 1] = {0};
    int fixed = 0, splash = 0, best = WP_NONE, mostKills = WP_NONE, i;
    long long bestDamage = 0;

    if (stats->damageGiven <= 0) return WP_NONE;

    base[WP_GAUNTLET] = 50;
    base[WP_MACHINEGUN] = team ? 5 : 7;
    if (mode & Q3A_OSP_PROMODE) {
        base[WP_MACHINEGUN] = 5;
    } else if (mode & Q3A_OSP_CQ3) {
        base[WP_MACHINEGUN] = team ? 4 : (cgs.gametype == GT_CTF ? 7 : 5);
    }
    base[WP_SHOTGUN] = (mode & (Q3A_OSP_PROMODE | Q3A_OSP_CQ3 | Q3A_OSP_CPMA)) ? 6 : 10;
    base[WP_LIGHTNING] = 8;
    base[WP_RAILGUN] = 100;
    base[WP_GRENADE_LAUNCHER] = base[WP_ROCKET_LAUNCHER] = base[WP_BFG] = 100;
    base[WP_PLASMAGUN] = (mode & Q3A_OSP_PROMODE) ? 15 : 20;

    for (i = WP_GAUNTLET; i <= WP_BFG; i++) {
        base[i] *= stats->weapons[i].hits;
        if (i == WP_GRENADE_LAUNCHER || i == WP_ROCKET_LAUNCHER || i == WP_PLASMAGUN || i == WP_BFG) {
            splash += base[i];
        } else {
            fixed += base[i];
        }
    }

    // Compare scaled integers to retain fractional shares and break ties by lower ID.
    for (i = WP_GAUNTLET; i <= WP_BFG; i++) {
        long long damage = base[i];
        if (splash && stats->damageGiven > fixed) {
            if (i == WP_GRENADE_LAUNCHER || i == WP_ROCKET_LAUNCHER || i == WP_PLASMAGUN || i == WP_BFG) {
                damage *= stats->damageGiven - fixed;
            } else {
                damage *= splash;
            }
        }
        if (damage > bestDamage) {
            bestDamage = damage;
            best = i;
        }
        if (stats->weapons[i].kills > stats->weapons[mostKills].kills) mostKills = i;
    }
    return best != WP_NONE ? best : mostKills;
}

static void CG_Q3AUpdateScoreStats(void) {
    int i, duelCount = 0;

    if (cgs.gametype == GT_DUEL) {
        memset(cg.duelScores, 0, sizeof(cg.duelScores));
        cg.duelScores[0].clientNum = cg.duelScores[1].clientNum = -1;
        cg.duelScoresValid = qfalse;
    }

    for (i = 0; i < cg.numScores; i++) {
        score_t* score = &cg.scores[i];
        const q3aScoreStats_t* stats = &cgs.q3aScoreStats[score->client];

        score->bestWeapon = stats->bestWeapon;
        score->bestWeaponAccuracy = stats->weapons[score->bestWeapon].accuracy;
        score->damageDone = stats->damageGiven;
        score->damageReceived = stats->damageReceived;
        score->frags = stats->kills;
        score->deaths = stats->deaths;

        if (cgs.gametype == GT_DUEL && score->team == TEAM_FREE && duelCount < 2) {
            duelScore_t* duel = &cg.duelScores[duelCount++];

            duel->clientNum = score->client;
            duel->score = score->score;
            duel->ping = score->ping;
            duel->time = score->time;
            duel->accuracy = score->accuracy;
            duel->awardExcellent = score->excellentCount;
            duel->awardImpressive = score->impressiveCount;
            duel->awardHumiliation = score->guantletCount;
            duel->bestWeapon = score->bestWeapon;
            duel->kills = stats->kills;
            duel->deaths = stats->deaths;
            duel->damage = stats->damageGiven;
            duel->redArmorPickups = stats->redArmor;
            duel->yellowArmorPickups = stats->yellowArmor;
            duel->greenArmorPickups = stats->greenArmor;
            duel->megaHealthPickups = stats->megaHealth;
            memcpy(duel->weaponStats, stats->weapons + 1, (ARRAY_LEN(stats->weapons) - 1) * sizeof(duel->weaponStats[0]));
            cg.duelScoresValid = qtrue;
        }
    }

    if (cgs.gametype == GT_DUEL && duelCount > 0) {
        cgs.score1stPlayer = cg.duelScores[0].score;
        cgs.score2ndPlayer = duelCount == 2 ? cg.duelScores[1].score : SCORE_NOT_PRESENT;
        Q_strncpyz(cgs.name1stPlayer, cgs.clientinfo[cg.duelScores[0].clientNum].name, sizeof(cgs.name1stPlayer));
        Q_strncpyz(cgs.name2ndPlayer, duelCount == 2 ? cgs.clientinfo[cg.duelScores[1].clientNum].name : "",
                   sizeof(cgs.name2ndPlayer));
    }
}

static qboolean CG_Q3AStatsNumber(int index, long long min, long long max, long long* value) {
    const char* text = CG_Argv(index);
    char* end;

    *value = strtoll(text, &end, 10);
    return end != text && !*end && *value >= min && *value <= max;
}

static void CG_ParseQ3AXStats(void) {
    q3aScoreStats_t stats = {0};
    int i, client, mask, arg = 1;
    long long value, hits, attempts;
    int* totals[] = {&stats.damageGiven, &stats.damageReceived, &stats.megaHealth,
                     &stats.greenArmor, &stats.redArmor, &stats.yellowArmor};

    if (!CG_Q3AStatsNumber(arg++, 0, MAX_CLIENTS - 1, &value)) {
        return;
    }
    client = (int)value;
    if (!cgs.clientinfo[client].infoValid ||
        !CG_Q3AStatsNumber(arg++, 0, (1 << (WP_GRAPPLING_HOOK + 1)) - 2, &value) || (value & 1)) {
        return;
    }
    mask = (int)value;
    for (i = WP_GAUNTLET; i <= WP_GRAPPLING_HOOK; i++) {
        duelWeaponStats_t* weapon = &stats.weapons[i];

        if (!(mask & (1 << i))) {
            continue;
        }
        // OSP packs pickups and drops in the upper halves of the attempt and hit counts.
        if (!CG_Q3AStatsNumber(arg++, -2147483648LL, 4294967295LL, &hits) ||
            !CG_Q3AStatsNumber(arg++, -2147483648LL, 4294967295LL, &attempts) ||
            !CG_Q3AStatsNumber(arg++, 0, INT_MAX / WP_NUM_WEAPONS, &value)) {
            return;
        }
        weapon->hits = (int)(hits & 0xffff);
        weapon->atts = (int)(attempts & 0xffff);
        weapon->kills = (int)value;
        weapon->accuracy = weapon->atts ? 100 * weapon->hits / weapon->atts : 0;
        stats.kills += weapon->kills;

        if (!CG_Q3AStatsNumber(arg++, 0, INT_MAX / WP_NUM_WEAPONS, &value)) {
            return;
        }
        stats.deaths += (int)value;
    }
    // The first two totals are armor and health taken.
    for (i = 0; i < 2; i++) {
        if (!CG_Q3AStatsNumber(arg++, INT_MIN, INT_MAX, &value)) {
            return;
        }
    }
    for (i = 0; i < ARRAY_LEN(totals); i++) {
        if (!CG_Q3AStatsNumber(arg++, 0, INT_MAX, &value)) {
            return;
        }
        *totals[i] = (int)value;
    }

    stats.valid = qtrue;
    stats.bestWeapon = CG_Q3AGetBestWeapon(&stats);
    cgs.q3aScoreStats[client] = stats;
    cgs.q3aStatsDeadline = 0;
    cgs.q3aStatsTimeouts = 0;
    CG_Q3AUpdateScoreStats();
}

// Keep the rejection list in an engine cvar so it survives a cgame reload.
static qboolean CG_Q3AStatsRejected(qboolean remember) {
    char address[MAX_OSPATH], token[MAX_OSPATH + 3], list[MAX_STRING_CHARS];

    trap_Cvar_VariableStringBuffer("cl_currentServerAddress", address, sizeof(address));
    if (!address[0] || strchr(address, '|')) {
        return qfalse;
    }
    Com_sprintf(token, sizeof(token), "|%s|", address);
    Q_strlwr(token);
    trap_Cvar_VariableStringBuffer("cg_q3aStatsRejected", list, sizeof(list));
    if (strstr(list, token)) {
        return qtrue;
    }
    if (remember && strlen(list) + strlen(token) < sizeof(list)) {
        Q_strcat(list, sizeof(list), token);
        trap_Cvar_Set("cg_q3aStatsRejected", list);
    }
    return qfalse;
}

static void CG_Q3ACheckStatsRejection(const char* message) {
    char text[MAX_STRING_CHARS];
    char* end;

    if (!cgs.q3aStatsDeadline) {
        return;
    }
    Q_strncpyz(text, message, sizeof(text));
    end = strpbrk(text, "\r\n");
    if (end) {
        *end = '\0';
    }
    Q_CleanStr(text);
    if (!Q_stricmp(text, "Unknown command: statsall") || !Q_stricmp(text, "Unknown command statsall")) {
        cgs.q3aStatsUnavailable = qtrue;
        cgs.q3aStatsDeadline = 0;
        CG_Q3AStatsRejected(qtrue);
    }
}

static qboolean CG_Q3ASupportsOSPUserInfo(const char* info) {
    const char* version = Info_ValueForKey(info, "gameversion");

    // osp_gamename 0 advertises baseq3 while keeping the OSP version.
    return !Q_stristr(version, "OSP Tourney") &&
           (!Q_stricmpn(version, "OSP v1", 6) || !Q_stricmp(Info_ValueForKey(info, "gamename"), "osp"));
}

void CG_Q3AUpdateOSPUserInfo(void) {
    char args[64];
    int flags, maxPackets;

    if (!cgs.q3aOspUserInfo || cg.demoPlayback) {
        return;
    }

    flags = (cg_followPowerup.integer ? 1 : 0) | (cg_followKiller.integer ? 2 : 0);
    maxPackets = cg_q3aMaxPackets.integer > 0 ? cg_q3aMaxPackets.integer : 125;
    // maxpackets, snaps, timeNudge, custom locations, follow flags, autoAction, JPEG
    Com_sprintf(args, sizeof(args), "%d %d %d 0 %d 0 1", maxPackets, Q3A_REQUESTED_SNAPS,
                cg_q3aTimeNudge.integer, flags);

    if (cgs.q3aOspSent[0]) {
        if (!strcmp(args, cgs.q3aOspSent)) {
            cgs.q3aOspPending[0] = 0;
            return;
        }
        if (strcmp(args, cgs.q3aOspPending)) {
            Q_strncpyz(cgs.q3aOspPending, args, sizeof(cgs.q3aOspPending));
            cgs.q3aOspUpdateTime = cg.time + 1200;
            return;
        }
        if (cg.time < cgs.q3aOspUpdateTime) {
            return;
        }
    }

    trap_SendClientCommand(va("%s %s\n", cgs.q3aOspSent[0] ? "uinfo" : "uvinfo", args));
    Q_strncpyz(cgs.q3aOspSent, args, sizeof(cgs.q3aOspSent));
    cgs.q3aOspPending[0] = 0;
}

void CG_Q3ARequestScoreStats(void) {
    const qboolean intermission = cg.snap->ps.pm_type == PM_INTERMISSION;
    const qboolean onscreen = cg.showScores || cg.scoreBoardShowing || intermission;

    if (!cgs.q3aPhysics.osp || cg.demoPlayback || cgs.q3aStatsUnavailable) {
        return;
    }
    if (cgs.q3aStatsDeadline && cg.time >= cgs.q3aStatsDeadline) {
        cgs.q3aStatsDeadline = 0;
        if (++cgs.q3aStatsTimeouts >= 2) {
            cgs.q3aStatsUnavailable = qtrue;
            return;
        }
        cgs.q3aStatsNextRequest = cg.time + 4000;
        cgs.q3aFinalStatsRequested = qfalse;
    }
    if (!onscreen || cgs.q3aStatsDeadline ||
        (intermission && cgs.q3aFinalStatsRequested)) {
        return;
    }
    if (intermission && !cgs.q3aFinalScoreRequested) {
        cgs.q3aFinalScoreRequested = qtrue;
        if (cg.time - cg.scoresRequestTime >= 500) {
            cg.scoresRequestTime = cg.time;
            trap_SendClientCommand("score");
        }
    }
    if (!cg.scoresRequestTime || cg.time - cg.scoresRequestTime < 500 ||
        cg.time < cgs.q3aStatsNextRequest ||
        (!intermission && cg.time - cg.scoresRequestTime >= 2000)) {
        return;
    }
    if (CG_Q3AStatsRejected(qfalse)) {
        cgs.q3aStatsUnavailable = qtrue;
        return;
    }
    cgs.q3aStatsDeadline = cg.time + 3000;
    cgs.q3aStatsNextRequest = cg.time + 4000;
    cgs.q3aFinalStatsRequested = intermission;
    trap_SendClientCommand("statsall");
}
#endif

#ifdef CGAME_Q3A
static void CG_Q3ASetCAScore(score_t* score) {
    const clientInfo_t* ci = &cgs.clientinfo[score->client];

    score->team = ci->infoValid ? ci->team : TEAM_SPECTATOR;
    score->alive = CG_Q3ACAAlive(ci);
}
#endif

static void CG_ParseScores(void) {
    int i, idx;
#ifdef CGAME_Q3A
    const int rowSize = 14;
#else
    const int rowSize = 18;
#endif

    cg.numScores = atoi(CG_Argv(1));
    if (cg.numScores > MAX_CLIENTS) {
        cg.numScores = MAX_CLIENTS;
    }
    cg.teamScores[0] = atoi(CG_Argv(2));
    cg.teamScores[1] = atoi(CG_Argv(3));

    memset(cg.scores, 0, sizeof(cg.scores));
    for (i = 0; i < cg.numScores; i++) {
        score_t *sp = &cg.scores[i];
        idx = i * rowSize + 4;
        sp->client = atoi(CG_Argv(idx++));
        sp->score = atoi(CG_Argv(idx++));
        sp->ping = atoi(CG_Argv(idx++));
        sp->time = atoi(CG_Argv(idx++));
#ifdef CGAME_Q3A
        int scoreFlags = atoi(CG_Argv(idx++));
        int powerups = atoi(CG_Argv(idx++));

        if (cgs.q3aFreeze) {
            sp->thaws = scoreFlags;
        } else if (cgs.q3aPhysics.osp && cgs.gametype == GT_TEAM) {
            sp->net = scoreFlags;
        }
#else
        idx += 2;
#endif
        sp->accuracy = atoi(CG_Argv(idx++));
        sp->impressiveCount = atoi(CG_Argv(idx++));
        sp->excellentCount = atoi(CG_Argv(idx++));
        sp->guantletCount = atoi(CG_Argv(idx++));
        sp->defendCount = atoi(CG_Argv(idx++));
        sp->assistCount = atoi(CG_Argv(idx++));
        sp->perfect = atoi(CG_Argv(idx++));
        sp->captures = atoi(CG_Argv(idx++));
#ifndef CGAME_Q3A
        sp->alive = atoi(CG_Argv(idx++));
        sp->frags = atoi(CG_Argv(idx++));
        sp->deaths = atoi(CG_Argv(idx++));
        sp->bestWeapon = atoi(CG_Argv(idx++));
        sp->net = sp->frags - sp->deaths;
#endif

        if (sp->client < 0 || sp->client >= MAX_CLIENTS) {
            sp->client = 0;
        }
        cgs.clientinfo[sp->client].score = sp->score;
#ifdef CGAME_Q3A
        cgs.clientinfo[sp->client].q3aPowerups = powerups;
#endif
        sp->team = cgs.clientinfo[sp->client].team;
#ifdef CGAME_Q3A
        if (cgs.gametype == GT_CA) {
            CG_Q3ASetCAScore(sp);
        }
#endif
    }
#ifdef CGAME_Q3A
    CG_Q3AUpdateScoreStats();
#endif
    CG_SetScoreboardSelection();
}

static void CG_ParseTeamInfo(void) {
    int i;
    int client;

    numSortedTeamPlayers = atoi(CG_Argv(1));
    if (numSortedTeamPlayers < 0 || numSortedTeamPlayers > TEAM_MAXOVERLAY) {
        CG_Error("CG_ParseTeamInfo: numSortedTeamPlayers out of range (%d)",
                 numSortedTeamPlayers);
        return;
    }

    for (i = 0; i < numSortedTeamPlayers; i++) {
#ifdef CGAME_Q3A
        int row = i * 6 + 2;
        client = atoi(CG_Argv(row));
#else
        client = atoi(CG_Argv(i + 2));
#endif
        if (client < 0 || client >= MAX_CLIENTS) {
            CG_Error("CG_ParseTeamInfo: bad client number: %d", client);
            return;
        }
        sortedTeamPlayers[i] = client;
#ifdef CGAME_Q3A
        cgs.clientinfo[client].location = atoi(CG_Argv(row + 1));
        cgs.clientinfo[client].health = atoi(CG_Argv(row + 2));
        cgs.clientinfo[client].armor = atoi(CG_Argv(row + 3));
        cgs.clientinfo[client].curWeapon = atoi(CG_Argv(row + 4));
        cgs.clientinfo[client].q3aPowerups = atoi(CG_Argv(row + 5));
#endif
    }
}

#ifdef CGAME_Q3A
enum {
    Q3A_CS_UNFREEZE_RED_ALIVE = 19,
    Q3A_CS_UNFREEZE_BLUE_ALIVE = 29,
    Q3A_DSTATUS_INTERVAL = 1500,
    Q3A_DSTATUS_TIMEOUT = 4500
};

static const char* CG_Q3ARawConfigString(int index) {
    return cgs.gameState.stringData + cgs.gameState.stringOffsets[index];
}

static void CG_ParseQ3ATeamScores(void) {
    int oldGameType = CG_ScoreboardGameType();
    int redAlive = -1, blueAlive = -1;
    int redScore = atoi(CG_ConfigString(CS_SCORES1));
    int blueScore = atoi(CG_ConfigString(CS_SCORES2));

    cgs.q3aFreeze = cgs.gametype != GT_CA && atoi(CG_Q3ARawConfigString(Q3A_CS_OSP_FREEZE)) != 0;
    if (cgs.q3aFreeze && (redScore != cgs.scores1 || blueScore != cgs.scores2)) {
        cgs.q3aDstatusReceivedTime = 0;
    }
    if (cgs.q3aFreeze || cgs.gametype == GT_CA) {
        sscanf(CG_ConfigString(CS_SCORES1), "%d %d", &redScore, &redAlive);
        sscanf(CG_ConfigString(CS_SCORES2), "%d %d", &blueScore, &blueAlive);
    }
    if (cgs.q3aFreeze && cgs.q3aPhysics.q3msk &&
        !Q_stricmp(Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), "gamename"), "unfreeze")) {
        sscanf(CG_Q3ARawConfigString(Q3A_CS_UNFREEZE_RED_ALIVE), "%d", &redAlive);
        sscanf(CG_Q3ARawConfigString(Q3A_CS_UNFREEZE_BLUE_ALIVE), "%d", &blueAlive);
    }
    cgs.scores1 = redScore;
    cgs.scores2 = blueScore;
    cgs.teamCountRed = redAlive;
    cgs.teamCountBlue = blueAlive;
    if (cgs.gametype == GT_CA) {
        // OSP restarts tied rounds without awarding a point.
        cgs.roundNum = 1;
        if (redScore >= 0 && blueScore >= 0 && redScore < 32768 && blueScore < 32768) {
            cgs.roundNum += redScore + blueScore;
            if (cgs.roundlimit > 0 && (redScore >= cgs.roundlimit || blueScore >= cgs.roundlimit)) {
                --cgs.roundNum;
            }
        }
    }
    if (oldGameType != CG_ScoreboardGameType()) {
        CG_SetEndScoreboardMenu();
    }
}

static qboolean CG_Q3ACanQueryFreezeStatus(void) {
    return cgs.q3aFreeze && cgs.q3aPhysics.q3msk && cg_freezeGetDstatus.integer &&
           cg.snap && !cg.demoPlayback && !cg.warmup && !cg.intermissionStarted &&
           cg.snap->ps.pm_type != PM_INTERMISSION;
}

static qboolean CG_Q3AHasFreezeStatus(void) {
    return CG_Q3ACanQueryFreezeStatus() && cgs.q3aDstatusReceivedTime > 0 &&
           cg.time - cgs.q3aDstatusReceivedTime < Q3A_DSTATUS_TIMEOUT;
}

void CG_Q3ARequestFreezeStatus(void) {
    if (!CG_Q3ACanQueryFreezeStatus()) {
        cgs.q3aDstatusReceivedTime = 0;
        return;
    }
    if (cg.time >= cgs.q3aDstatusNextRequest) {
        cgs.q3aDstatusNextRequest = cg.time + Q3A_DSTATUS_INTERVAL;
        trap_SendClientCommand("getdstatus");
    }
}

static void CG_ParseQ3AFreezeStatus(void) {
    qboolean frozen[MAX_CLIENTS] = {qfalse};
    int i, argc = trap_Argc();

    if (!CG_Q3ACanQueryFreezeStatus()) {
        return;
    }

    // q3msk sends a list of frozen client numbers, or -1 when everyone is alive.
    if (argc != 2 || strcmp(CG_Argv(1), "-1")) {
        for (i = 1; i < argc; ++i) {
            const char* arg = CG_Argv(i);
            char* end;
            long clientNum = strtol(arg, &end, 10);

            if (end == arg || *end || clientNum < 0 || clientNum >= MAX_CLIENTS) {
                return;
            }
            frozen[clientNum] = qtrue;
        }
    }

    memcpy(cgs.q3aFrozenClients, frozen, sizeof(frozen));
    cgs.q3aDstatusReceivedTime = cg.time;
}

// Returns -1 if the player has no usable Freeze Tag status.
int CG_Q3AFreezePlayerAlive(int clientNum) {
    if (!cgs.q3aFreeze || !cg.snap || cg.warmup || cg.intermissionStarted ||
        cg.snap->ps.pm_type == PM_INTERMISSION || clientNum < 0 || clientNum >= MAX_CLIENTS ||
        (cgs.clientinfo[clientNum].team != TEAM_RED && cgs.clientinfo[clientNum].team != TEAM_BLUE)) {
        return -1;
    }
    if (CG_Q3AHasFreezeStatus()) {
        return !cgs.q3aFrozenClients[clientNum];
    }
    // Q3A transmits each playerstate stat as a short.
    if (clientNum >= 16) {
        return -1;
    }
    return !(cg.snap->ps.stats[STAT_CLIENTS_READY] & (1u << clientNum));
}

int CG_Q3AAliveTeamCount(int team) {
    int serverCount, count = 0, i;

    if (team != TEAM_RED && team != TEAM_BLUE) {
        return -1;
    }
    serverCount = team == TEAM_RED ? cgs.teamCountRed : cgs.teamCountBlue;
    if (cgs.gametype == GT_CA && serverCount < 0) {
        for (i = 0; i < MAX_CLIENTS; ++i) {
            const clientInfo_t* ci = &cgs.clientinfo[i];
            if (ci->team == team && CG_Q3ACAAlive(ci)) {
                ++count;
            }
        }
        return count;
    }
    if (!cgs.q3aFreeze || (serverCount >= 0 && !CG_Q3AHasFreezeStatus())) {
        return serverCount;
    }
    for (i = 0; i < MAX_CLIENTS; ++i) {
        int alive;

        if (!cgs.clientinfo[i].infoValid || cgs.clientinfo[i].team != team) {
            continue;
        }
        alive = CG_Q3AFreezePlayerAlive(i);
        if (alive < 0) {
            return serverCount;
        }
        count += alive;
    }
    return count;
}

static void CG_ParseQ3APhysics(void) {
    const char* server = CG_ConfigString(CS_SERVERINFO);
    const char* system = CG_ConfigString(CS_SYSTEMINFO);
    const char* mode = cgs.gameState.stringData + cgs.gameState.stringOffsets[Q3A_CS_OSP_MODE];
    const char* lock = cgs.gameState.stringData + cgs.gameState.stringOffsets[Q3A_CS_MOVEMENT_LOCK];
    const char* admin = strstr(server, ".Admin\\");
    q3aPhysics_t physics;

    memset(&physics, 0, sizeof(physics));
    physics.osp = *mode || !Q_stricmp(Info_ValueForKey(server, "gamename"), "osp");
    physics.ospMode = atoi(mode);
    if (admin) {
        char name[MAX_INFO_VALUE];
        Q_strncpyz(name, admin + 7, sizeof(name));
        Q_CleanStr(name);
        physics.q3msk = admin[7] == 'X' || !strncmp(name, "RateX7", 6);
    }
    physics.ratFlags = atoi(Info_ValueForKey(server, "g_altFlags"));
    physics.movementLock = *lock != '\0';
    physics.lockFps = MAX(0, atoi(lock));
    physics.accurate = atoi(Info_ValueForKey(system, "pmove_accurate"));
    if (physics.movementLock || physics.accurate < 1 || physics.accurate > 2) {
        physics.accurate = 0;
    }
    physics.floatVelocity = atoi(Info_ValueForKey(system, "pmove_float")) != 0;

    if (memcmp(&physics, &cgs.q3aPhysics, sizeof(physics))) {
        cgs.q3aPhysics = physics;
        trap_Cvar_Set("cl_ospText", physics.osp ? "1" : "0");
        memset(cg.q3mskOverbounceTimes, 0, sizeof(cg.q3mskOverbounceTimes));
        cg.realPredictedValid = qfalse;
    }
}
#endif

void CG_ParseServerinfo(void) {
    const char* info;
    const char* mapname;
    const char* version;

    info = CG_ConfigString(CS_SERVERINFO);

    cgs.gametype = atoi(Info_ValueForKey(info, "g_gametype"));
#ifdef CGAME_Q3A
    CG_ParseQ3APhysics();
    CG_Q3AParseWeaponPrediction();
    cgs.q3aOspUserInfo = CG_Q3ASupportsOSPUserInfo(info);
    if (!cgs.q3aOspUserInfo) {
        cgs.q3aOspSent[0] = 0;
    }
    if (cgs.gametype == GT_SINGLE_PLAYER) {
        cgs.gametype = GT_FFA;
    }
#endif
    cgs.ioqlServer = !Q_stricmp(Info_ValueForKey(info, "com_gamename"), "ioquakelive");
    version = Info_ValueForKey(info, "version");
    cgs.ioqlVersion = Q_stricmpn(version, "ioquakelive v", 13) ? 0 : BG_IoqlVersion(version + 13);
    trap_Cvar_Set("cg_gametype", va("%i", cgs.gametype));
    cgs.teamsize = atoi(Info_ValueForKey(info, "teamsize"));
    cgs.teamSizeMin = atoi(Info_ValueForKey(info, "g_teamSizeMin"));
    cgs.teamForceBalance = atoi(Info_ValueForKey(info, "g_teamForceBalance"));
    cgs.dmflags = atoi(Info_ValueForKey(info, "dmflags"));
    cgs.fraglimit = atoi(Info_ValueForKey(info, "fraglimit"));
    cgs.capturelimit = atoi(Info_ValueForKey(info, "capturelimit"));
    cgs.scorelimit = atoi(Info_ValueForKey(info, "scorelimit"));
    cgs.mercylimit = atoi(Info_ValueForKey(info, "mercylimit"));
    cgs.timelimit = atoi(Info_ValueForKey(info, "timelimit"));
    cgs.roundlimit = atoi(Info_ValueForKey(info, "roundlimit"));
#ifdef CGAME_Q3A
    if (cgs.gametype == GT_CA && !*Info_ValueForKey(info, "roundlimit")) {
        cgs.roundlimit = cgs.fraglimit; // OSP mirrors roundlimit into serverinfo fraglimit.
    }
#endif
    cgs.roundtimelimit = atoi(Info_ValueForKey(info, "roundtimelimit"));
    cgs.roundWarmupDelay = atoi(Info_ValueForKey(info, "g_roundWarmupDelay"));
    cgs.startingHealth = atoi(Info_ValueForKey(info, "g_startingHealth"));
    cgs.adCaptureScoreBonus = atoi(Info_ValueForKey(info, "g_adCaptureScoreBonus"));
    cgs.adElimScoreBonus = atoi(Info_ValueForKey(info, "g_adElimScoreBonus"));
    cgs.adtouchScoreBonus = atoi(Info_ValueForKey(info, "g_adtouchScoreBonus"));
    cgs.freezeRoundDelay = atoi(Info_ValueForKey(info, "g_freezeRoundDelay"));
    cgs.maxclients = atoi(Info_ValueForKey(info, "sv_maxclients"));
    if (cgs.maxclients < 0 || cgs.maxclients > MAX_CLIENTS) {
        cgs.maxclients = MAX_CLIENTS;
    }
    cgs.timeoutCount = atoi(Info_ValueForKey(info, "g_timeoutCount"));
    cgs.timelimit_overtime = atoi(Info_ValueForKey(info, "g_overtime"));
    cgs.itemHeight = atoi(Info_ValueForKey(info, "g_itemHeight"));
    cgs.gravity = atoi(Info_ValueForKey(info, "g_gravity"));
    cgs.weaponRespawn = atoi(Info_ValueForKey(info, "g_weaponRespawn"));
    cgs.itemTimers = atoi(Info_ValueForKey(info, "g_itemTimers"));
    cgs.quadDamageFactor = atoi(Info_ValueForKey(info, "g_quadDamageFactor"));

    trap_Cvar_Set("cg_loadout", Info_ValueForKey(info, "g_loadout"));
    CG_UpdateDisableLoadout(atoi(Info_ValueForKey(info, "g_loadout")));

    mapname = Info_ValueForKey(info, "mapname");
    Com_sprintf(cgs.mapname, sizeof(cgs.mapname), "maps/%s.bsp", mapname);

    cgs.voteFlags = atoi(Info_ValueForKey(info, "g_voteFlags"));
    if (cgs.voteFlags & (VF_MAP | VF_NEXTMAP)) {
        trap_Cvar_Set("ui_mapVotingDisabled", "1");
    } else {
        trap_Cvar_Set("ui_mapVotingDisabled", "0");
    }
    if ((cgs.voteFlags & VF_ENDMAP_VOTING) || cgs.localServer) {
        trap_Cvar_Set("ui_endMapVotingDisabled", "1");
    } else {
        trap_Cvar_Set("ui_endMapVotingDisabled", "0");
    }
    if (cgs.voteFlags & VF_GAMETYPE) {
        trap_Cvar_Set("ui_gameTypeVotingDisabled", "1");
    } else {
        trap_Cvar_Set("ui_gameTypeVotingDisabled", "0");
    }
}

static void CG_ParseWarmup(void) {
    const char* info;
    const char* s;
    int warmup;

    info = CG_ConfigString(CS_WARMUP);

#ifdef CGAME_Q3A
    if (cgs.gametype == GT_CA) {
        // OSP sends an integer deadline, including -1 while waiting for ready.
        warmup = atoi(info);
        s = "";
    } else
#endif
    {
        warmup = atoi(Info_ValueForKey(info, "time"));
        s = Info_ValueForKey(info, "g_gametype");
    }
    cg.warmupRound = 0;
    if (*s) {
        cg.warmupGametype = atoi(s);
    } else {
        cg.warmupGametype = -1;
    }

    if (warmup > 0 && cg.warmup < 1) {
        sfxHandle_t sfx = cgs.media.countPrepareTeamSound;

        if (cg.warmupGametype < GT_TEAM &&
            (cgs.gametype < GT_TEAM || cg.warmupGametype == GT_DUEL || cgs.gametype == GT_RR)) {
            sfx = cgs.media.countPrepareSound;
        }
        trap_S_StartLocalSoundVolume(sfx, CHAN_ANNOUNCER, s_announcerVolume.value);
        if (!cg.demoPlayback) {
            trap_MatchAlert(qtrue);
        }
    } else if (warmup < 0 && cg.warmup >= 0) {
        trap_MatchAlert(qfalse);
    }

    cg.warmup = warmup;

    trap_Cvar_Set("ui_warmup", va("%i", warmup));
}

static void CG_ParseWarmupInfo(void) {
    const char* info;
    int warmup;

#ifdef CGAME_Q3A
    if (cgs.gametype == GT_CA) {
        return; // OSP has no separate QL round warmup configstring.
    }
#endif
    info = CG_ConfigString(CS_ROUND_WARMUP);

    warmup = atoi(Info_ValueForKey(info, "time"));
    cg.warmupRound = atoi(Info_ValueForKey(info, "round"));
    cg.timelimitWarnings &= ~8;

    if (cgs.gametype == GT_AD) {
        cg.warmupTurn = atoi(Info_ValueForKey(info, "turn"));
        cg.warmupState = atoi(Info_ValueForKey(info, "state"));
        cg.warmupRound++;
    }

    if (warmup > 0 && cg.warmup < 1 && !cg.demoPlayback && cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR) {
        trap_MatchAlert(qtrue);
    }

    cg.warmup = warmup;
}

static void CG_ParseArmorTiered(void) {
    const char* info;

    info = CG_ConfigString(CS_ARMORINFO);
    cgs.armorTiered = atoi(Info_ValueForKey(info, "armor_tiered"));
    trap_Cvar_Set("cg_armorTiered", va("%d", cgs.armorTiered));
}

void CG_ParseConfigParams(void) {
    const char* info;
    const char* val;

    info = CG_ConfigString(CS_PLAYERINFO);

    Q_strncpyz(cgs.playermodelOverride, Info_ValueForKey(info, "g_playermodelOverride"),
               sizeof(cgs.playermodelOverride));
    Q_strncpyz(cgs.playerheadmodelOverride, Info_ValueForKey(info, "g_playerheadmodelOverride"),
               sizeof(cgs.playerheadmodelOverride));
    cgs.allowCustomHeadmodels = atoi(Info_ValueForKey(info, "g_allowCustomHeadmodels"));

    val = Info_ValueForKey(info, "g_playerheadScale");       cgs.playerheadScale = *val ? atof(val) : 1.0f;
    val = Info_ValueForKey(info, "g_playerheadScaleOffset");  cgs.playerheadScaleOffset = *val ? atof(val) : 1.0f;
    val = Info_ValueForKey(info, "g_playerModelScale");       cgs.playerModelScale = *val ? atof(val) : 1.1f;

#ifdef CGAME_Q3A
    cgs.playerModelScale = 1.0f;
#endif
    CG_UpdateAllModelScales();
}

void CG_ParseWeaponInfo(void) {
    static const struct {
        int weapon;
        const char* key;
    } reloads[] = {
        {WP_GAUNTLET, "weapon_reload_gauntlet"},
        {WP_MACHINEGUN, "weapon_reload_mg"},
        {WP_SHOTGUN, "weapon_reload_sg"},
        {WP_GRENADE_LAUNCHER, "weapon_reload_gl"},
        {WP_ROCKET_LAUNCHER, "weapon_reload_rl"},
        {WP_LIGHTNING, "weapon_reload_lg"},
        {WP_RAILGUN, "weapon_reload_rg"},
        {WP_PLASMAGUN, "weapon_reload_pg"},
        {WP_BFG, "weapon_reload_bfg"},
        {WP_GRAPPLING_HOOK, "weapon_reload_hook"},
        {WP_NAILGUN, "weapon_reload_ng"},
        {WP_PROX_LAUNCHER, "weapon_reload_prox"},
        {WP_CHAINGUN, "weapon_reload_cg"},
        {WP_HMG, "weapon_reload_hmg"},
    };
    const char* info = CG_ConfigString(CS_WEAPONINFO);
    const char* val;
    int i;

    for (i = 0; i < ARRAY_LEN(reloads); i++) {
        val = Info_ValueForKey(info, reloads[i].key);
        if (val[0]) {
            bg_weaponReloadTime[reloads[i].weapon] = atoi(val);
        }
    }
}

void CG_ParsePmoveParams(void) {
#ifdef CGAME_Q3A
    const char* info = CG_ConfigString(CS_SYSTEMINFO);
    const char* fixed;
    qboolean useFixed;
    int msec;

    CG_ParseQ3APhysics();
    fixed = Info_ValueForKey(info, "pmove_fixed");
    if (!*fixed && cgs.q3aPhysics.osp) {
        fixed = cgs.gameState.stringData + cgs.gameState.stringOffsets[Q3A_CS_OSP_PMOVE_FIXED];
    }
    useFixed = atoi(fixed) != 0;
    msec = atoi(Info_ValueForKey(info, "pmove_msec"));

    cgs.q3aSynchronousClients = atoi(Info_ValueForKey(info, "g_synchronousClients")) != 0;
    msec = useFixed ? MAX(8, MIN(33, msec)) : 0;
    if (msec != cgs.q3aPmoveMsec) {
        cgs.q3aPmoveMsec = msec;
        cg.realPredictedValid = qfalse;
        memset(cg.q3mskOverbounceTimes, 0, sizeof(cg.q3mskOverbounceTimes));
    }
#else
    const char *info;
    const char *val;

    info = CG_ConfigString(CS_PMOVEINFO);
    if (!info[0]) {
        return;
    }

    val = Info_ValueForKey(info, "pmove_AirAccel");
    if (*val) PM_SetAirAccel(atof(val));

    val = Info_ValueForKey(info, "pmove_AirStepFriction");
    if (*val) PM_SetAirStepFriction(atof(val));

    val = Info_ValueForKey(info, "pmove_AirSteps");
    if (*val) PM_SetAirSteps(atoi(val));

    val = Info_ValueForKey(info, "pmove_AirStopAccel");
    if (*val) PM_SetAirStopAccel(atof(val));

    val = Info_ValueForKey(info, "pmove_AirControl");
    if (*val) PM_SetAirControl(atof(val));

    val = Info_ValueForKey(info, "pmove_AutoHop");
    if (*val) PM_SetAutoHop(atoi(val));

    val = Info_ValueForKey(info, "pmove_BunnyHop");
    if (*val) PM_SetBunnyHop(atoi(val));

    val = Info_ValueForKey(info, "pmove_ChainJump");
    if (*val) PM_SetChainJump(atoi(val));

    val = Info_ValueForKey(info, "pmove_ChainJumpVelocity");
    if (*val) PM_SetChainJumpVelocity(atof(val));

    val = Info_ValueForKey(info, "pmove_CircleStrafeFriction");
    if (*val) PM_SetCircleStrafeFriction(atof(val));

    val = Info_ValueForKey(info, "pmove_CrouchSlideFriction");
    if (*val) PM_SetCrouchSlideFriction(atof(val));

    val = Info_ValueForKey(info, "pmove_CrouchSlideTime");
    if (*val) PM_SetCrouchSlideTime(atoi(val));

    val = Info_ValueForKey(info, "pmove_CrouchSlide");
    if (*val) PM_SetCrouchSlide(atoi(val));

    val = Info_ValueForKey(info, "pmove_CrouchStepJump");
    if (*val) PM_SetCrouchStepJump(atoi(val));

    val = Info_ValueForKey(info, "pmove_DoubleJump");
    if (*val) PM_SetDoubleJump(atoi(val));

    val = Info_ValueForKey(info, "pmove_JumpTimeDeltaMin");
    if (*val) PM_SetJumpTimeDeltaMin(atof(val));

    val = Info_ValueForKey(info, "pmove_JumpVelocity");
    if (*val) PM_SetJumpVelocity(atof(val));

    val = Info_ValueForKey(info, "pmove_JumpVelocityMax");
    if (*val) PM_SetJumpVelocityMax(atof(val));

    val = Info_ValueForKey(info, "pmove_JumpVelocityScaleAdd");
    if (*val) PM_SetJumpVelocityScaleAdd(atof(val));

    val = Info_ValueForKey(info, "pmove_JumpVelocityTimeThreshold");
    if (*val) PM_SetJumpVelocityTimeThreshold(atof(val));

    val = Info_ValueForKey(info, "pmove_JumpVelocityTimeThresholdOffset");
    if (*val) PM_SetJumpVelocityTimeThresholdOffset(atof(val));

    val = Info_ValueForKey(info, "pmove_noPlayerClip");
    if (*val) PM_SetNoPlayerClip(atoi(val));

    val = Info_ValueForKey(info, "pmove_RampJump");
    if (*val) PM_SetRampJump(atoi(val));

    val = Info_ValueForKey(info, "pmove_RampJumpScale");
    if (*val) PM_SetRampJumpScale(atof(val));

    val = Info_ValueForKey(info, "pmove_StepHeight");
    if (*val) PM_SetStepHeight(atof(val));

    val = Info_ValueForKey(info, "pmove_StepJump");
    if (*val) PM_SetStepJump(atoi(val));

    val = Info_ValueForKey(info, "pmove_StepJumpVelocity");
    if (*val) PM_SetStepJumpVelocity(atof(val));

    val = Info_ValueForKey(info, "pmove_StrafeAccel");
    if (*val) PM_SetStrafeAccel(atof(val));

    val = Info_ValueForKey(info, "pmove_velocity_gh");
    if (*val) PM_SetVelocityGH(atof(val));

    val = Info_ValueForKey(info, "pmove_WalkAccel");
    if (*val) PM_SetWalkAccel(atof(val));

    val = Info_ValueForKey(info, "pmove_WalkFriction");
    if (*val) PM_SetWalkFriction(atof(val));

    val = Info_ValueForKey(info, "pmove_WaterSwimScale");
    if (*val) PM_SetWaterSwimScale(atof(val));

    val = Info_ValueForKey(info, "pmove_WaterWadeScale");
    if (*val) PM_SetWaterWadeScale(atof(val));

    val = Info_ValueForKey(info, "pmove_WeaponRaiseTime");
    if (*val) PM_SetWeaponRaiseTime(atoi(val));

    val = Info_ValueForKey(info, "pmove_WeaponDropTime");
    if (*val) PM_SetWeaponDropTime(atoi(val));

    val = Info_ValueForKey(info, "pmove_WishSpeed");
    if (*val) PM_SetWishSpeed(atof(val));
#endif
}

void CG_SetConfigValues(void) {
    const char* s;

    cgs.scores1 = atoi(CG_ConfigString(CS_SCORES1));
    cgs.scores2 = atoi(CG_ConfigString(CS_SCORES2));
    Q_strncpyz(cgs.firstPlaceName, CG_ConfigString(CS_SCORES1PLAYER), sizeof(cgs.firstPlaceName));
    Q_strncpyz(cgs.secondPlaceName, CG_ConfigString(CS_SCORES2PLAYER), sizeof(cgs.secondPlaceName));
    if (cgs.gametype == GT_DUEL) {
        cgs.clientNum1stPlayer = atoi(CG_ConfigString(CS_CLIENTNUM1STPLAYER));
        cgs.clientNum2ndPlayer = atoi(CG_ConfigString(CS_CLIENTNUM2NDPLAYER));
        cgs.score1stPlayer = atoi(CG_ConfigString(CS_SCORE1STPLAYER));
        cgs.score2ndPlayer = atoi(CG_ConfigString(CS_SCORE2NDPLAYER));
        Q_strncpyz(cgs.name1stPlayer, CG_ConfigString(CS_NAME1STPLAYER), sizeof(cgs.name1stPlayer));
        Q_strncpyz(cgs.name2ndPlayer, CG_ConfigString(CS_NAME2NDPLAYER), sizeof(cgs.name2ndPlayer));
    }
    cgs.levelStartTime = atoi(CG_ConfigString(CS_LEVEL_START_TIME));
#ifdef CGAME_Q3A
    CG_ParseQ3ATeamScores();
#else
    if (cgs.gametype >= GT_TEAM) {
        cgs.teamCountRed = atoi(CG_ConfigString(CS_TEAMCOUNT_RED));
        cgs.teamCountBlue = atoi(CG_ConfigString(CS_TEAMCOUNT_BLUE));
    }
#endif
    cgs.customSettings = atoi(CG_ConfigString(CS_CUSTOM_SETTINGS));
    cgs.dmgThroughDepth = atof(CG_ConfigString(CS_DMGTHROUGHDEPTH));
    cgs.playerCylinders = atoi(CG_ConfigString(CS_PLAYER_CYLINDERS));
    cgs.freezeEnd = atoi(CG_ConfigString(CS_PAUSE_START_TIME));
    cgs.pauseEnd = atoi(CG_ConfigString(CS_PAUSE_END_TIME));
    cgs.practice = atoi(CG_ConfigString(CS_PRACTICE));
    cgs.freecam = atoi(CG_ConfigString(CS_FREECAM));

    CG_ParsePmoveParams();
    CG_ParseConfigParams();
    CG_ParseWeaponInfo();
    if (cgs.gametype == GT_CTF) {
        s = CG_ConfigString(CS_FLAGSTATUS);
        cgs.redflag = s[0] - '0';
        cgs.blueflag = s[1] - '0';
    } else if (cgs.gametype == GT_1FCTF) {
        s = CG_ConfigString(CS_FLAGSTATUS);
        cgs.flagStatus = s[0] - '0';
    }
    CG_ParseWarmup();
    switch (cgs.gametype) {
    case GT_CA:
    case GT_FREEZE:
    case GT_AD:
    case GT_RR:
        CG_ParseWarmupInfo();
        break;
    default:
        break;
    }
    CG_UpdateDisableLoadout(atoi(Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), "g_loadout")));
}

static void CG_CopyPart(char* out, int size, const char* start, const char* end) {
    int len = (int)(end - start);

    if (len < 0) {
        len = 0;
    }
    if (len >= size) {
        len = size - 1;
    }
    memcpy(out, start, len);
    out[len] = 0;
}

void CG_ShaderStateChanged(void) {
    char originalShader[MAX_QPATH];
    char newShader[MAX_QPATH];
    char timeOffset[16];
    const char* o;
    char *n, *t;

    o = CG_ConfigString(CS_SHADERSTATE);
    while (o && *o) {
        n = strstr(o, "=");
        if (n && *n) {
            CG_CopyPart(originalShader, sizeof(originalShader), o, n);
            n++;
            t = strstr(n, ":");
            if (t && *t) {
                CG_CopyPart(newShader, sizeof(newShader), n, t);
            } else {
                break;
            }
            t++;
            o = strstr(t, "@");
            if (o) {
                CG_CopyPart(timeOffset, sizeof(timeOffset), t, o);
                o++;
                trap_R_RemapShader(originalShader, newShader, timeOffset);
            }
        } else {
            break;
        }
    }
}

static void CG_ConfigStringModified(void) {
    const char* str;
    int num;

    num = atoi(CG_Argv(1));

    trap_GetGameState(&cgs.gameState);

#ifdef CGAME_Q3A
    if (num == Q3A_CS_OSP_FREEZE || num == Q3A_CS_UNFREEZE_RED_ALIVE ||
        num == Q3A_CS_UNFREEZE_BLUE_ALIVE) {
        CG_ParseQ3ATeamScores();
        return;
    }
    if (num == Q3A_CS_PREDICT || num == Q3A_CS_HITBOX) {
        CG_Q3AParseWeaponPrediction();
        return;
    }
    if (num == Q3A_CS_OSP_MODE || num == Q3A_CS_MOVEMENT_LOCK || num == Q3A_CS_OSP_PMOVE_FIXED) {
        CG_ParsePmoveParams();
        return;
    }
    num = CG_Q3AConfigIndex(num, qtrue);
    if (num < 0) {
        return;
    }
#else
    CG_ResetPredictionCache();
#endif
    str = CG_ConfigString(num);

    if (num == CS_MUSIC) {
        CG_StartMusic();
    } else if (num == CS_SERVERINFO) {
        CG_ParseServerinfo();
#ifdef CGAME_Q3A
    } else if (num == CS_SYSTEMINFO) {
        CG_ParsePmoveParams();
#endif
    } else if (num == CS_WARMUP) {
        CG_ParseWarmup();
#ifdef CGAME_Q3A
    } else if (num == CS_SCORES1 || num == CS_SCORES2) {
        CG_ParseQ3ATeamScores();
#else
    } else if (num == CS_SCORES1) {
        cgs.scores1 = atoi(str);
    } else if (num == CS_SCORES2) {
        cgs.scores2 = atoi(str);
#endif
    } else if (num == CS_SCORES1PLAYER) {
        Q_strncpyz(cgs.firstPlaceName, str, sizeof(cgs.firstPlaceName));
    } else if (num == CS_SCORES2PLAYER) {
        Q_strncpyz(cgs.secondPlaceName, str, sizeof(cgs.secondPlaceName));
    } else if (num == CS_LEVEL_START_TIME) {
        int levelStartTime = atoi(str);
        if (cgs.gametype == GT_RACE && cg.race.active == 1) {
            cg.race.startTime += levelStartTime - cgs.levelStartTime;
        }
        cgs.levelStartTime = levelStartTime;
    } else if (num == CS_VOTE_TIME) {
        cgs.voteTime = atoi(str);
        cgs.voteModified = qtrue;
        if (cgs.voteTime && !cgs.localServer) {
            trap_Cvar_Set("ui_voteactive", "1");
        } else {
            trap_Cvar_Set("ui_voteactive", "0");
        }
    } else if (num == CS_VOTE_YES) {
        cgs.voteYes = atoi(str);
        cgs.voteModified = qtrue;
    } else if (num == CS_VOTE_NO) {
        cgs.voteNo = atoi(str);
        cgs.voteModified = qtrue;
    } else if (num == CS_VOTE_STRING) {
        Q_strncpyz(cgs.voteString, str, sizeof(cgs.voteString));
        trap_Cvar_Set("ui_votestring", cgs.voteString);
        if (cgs.voteString[0]) {
            CG_AddBufferedSound(cgs.media.voteNow);
        }
    } else if (num == CS_INTERMISSION) {
        cg.intermissionStarted = atoi(str);
        if (cg.intermissionStarted == 1) {
            trap_Cvar_Set("ui_intermission", "1");
        }
    } else if (num >= CS_MODELS && num < CS_MODELS + MAX_MODELS) {
        cgs.gameModels[num - CS_MODELS] = trap_R_RegisterModel(str);
    } else if (num >= CS_SOUNDS && num < CS_SOUNDS + MAX_SOUNDS) {
        if (str[0] != '*') {
            cgs.gameSounds[num - CS_SOUNDS] = trap_S_RegisterSound(str, qfalse);
        }
    } else if (num >= CS_PLAYERS && num < CS_PLAYERS + MAX_CLIENTS) {
        if (num - CS_PLAYERS == cg.clientNum) {
            cg.reloadOtherClients = qtrue;
        }
#ifdef CGAME_Q3A
        if (!str[0]) {
            memset(&cgs.q3aScoreStats[num - CS_PLAYERS], 0, sizeof(cgs.q3aScoreStats[0]));
            CG_Q3AUpdateScoreStats();
        }
#endif
        CG_NewClientInfo(num - CS_PLAYERS);
#ifdef CGAME_Q3A
        // OSP sends deaths and returns through CS_PLAYERS between scores replies.
        if (cgs.gametype == GT_CA) {
            int row;
            for (row = 0; row < cg.numScores; ++row) {
                if (cg.scores[row].client == num - CS_PLAYERS) {
                    CG_Q3ASetCAScore(&cg.scores[row]);
                }
            }
        }
#endif
        CG_BuildSpectatorString();
    } else if (num == CS_FLAGSTATUS) {
        if (cgs.gametype == GT_CTF) {
            cgs.redflag = str[0] - '0';
            cgs.blueflag = str[1] - '0';
        } else if (cgs.gametype == GT_1FCTF) {
            cgs.flagStatus = str[0] - '0';
        }
    } else if (num == CS_CLIENTNUM1STPLAYER) {
        cgs.clientNum1stPlayer = atoi(str);
        cg.duelPlayer1 = cgs.clientNum1stPlayer;
    } else if (num == CS_CLIENTNUM2NDPLAYER) {
        cgs.clientNum2ndPlayer = atoi(str);
        cg.duelPlayer2 = cgs.clientNum2ndPlayer;
    } else if (num == CS_SCORE1STPLAYER) {
        cgs.score1stPlayer = atoi(str);
    } else if (num == CS_SCORE2NDPLAYER) {
        cgs.score2ndPlayer = atoi(str);
    } else if (num == CS_NAME1STPLAYER) {
        Q_strncpyz(cgs.name1stPlayer, str, sizeof(cgs.name1stPlayer));
    } else if (num == CS_NAME2NDPLAYER) {
        Q_strncpyz(cgs.name2ndPlayer, str, sizeof(cgs.name2ndPlayer));
    } else if (num == CS_ROUND_START_TIME) {
        cgs.roundStartTime = atoi(str);
        if (cgs.roundStartTime) {
            cgs.roundStarted = qtrue;
        }
    } else if (num == CS_ROUND_WARMUP) {
        CG_ParseWarmupInfo();
    } else if (num == CS_TEAMCOUNT_RED) {
        cgs.teamCountRed = atoi(str);
    } else if (num == CS_TEAMCOUNT_BLUE) {
        cgs.teamCountBlue = atoi(str);
    } else if (num == CS_ARMORINFO) {
        CG_ParseArmorTiered();
    } else if (num == CS_PLAYERINFO) {
        CG_ParseConfigParams();
    } else if (num == CS_ROTATIONMAPS) {
        cg.mapVoteActive = (str[0] != '\0');
    } else if (num == CS_SHADERSTATE) {
        CG_ShaderStateChanged();
    } else if (num == CS_PMOVEINFO) {
        CG_ParsePmoveParams();
    } else if (num == CS_WEAPONINFO) {
        CG_ParseWeaponInfo();
    } else if (num == CS_CUSTOM_SETTINGS) {
        cgs.customSettings = atoi(str);
    } else if (num == CS_DISABLE_VOTE_UI) {
        if (atoi(str)) {
            trap_Cvar_Set("ui_voteactive", "0");
        }
    } else if (num == CS_DMGTHROUGHDEPTH) {
        cgs.dmgThroughDepth = atof(str);
    } else if (num == CS_PLAYER_CYLINDERS) {
        cgs.playerCylinders = atoi(str);
    } else if (num == CS_PAUSE_START_TIME) {
        cgs.freezeEnd = atoi(str);
    } else if (num == CS_PAUSE_END_TIME) {
        cgs.pauseEnd = atoi(str);
    } else if (num == CS_PRACTICE) {
        cgs.practice = atoi(str);
    } else if (num == CS_FREECAM) {
        cgs.freecam = atoi(str);
    } else if (num == CS_ALLREADY_TIME) {
        cgs.allReadyTime = atoi(str);
    } else if (num == CS_DISABLE_LOADOUT || num == CS_STARTING_WEAPONS) {
        CG_UpdateDisableLoadout(atoi(Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), "g_loadout")));
    }
}

static void CG_AddToTeamChat(const char* str) {
    int len = 0;
    char *p, *line, *space = NULL;
    const char* afterSpace = NULL;
    char color[9] = S_COLOR_WHITE;
    char spaceColor[9];
    int chatHeight;

    if (cg_teamChatHeight.integer < TEAMCHAT_HEIGHT) {
        chatHeight = cg_teamChatHeight.integer;
    } else {
        chatHeight = TEAMCHAT_HEIGHT;
    }

    if (chatHeight <= 0 || cg_teamChatTime.integer <= 0) {
        cgs.teamChatPos = cgs.teamLastChatPos = 0;
        return;
    }

    line = p = cgs.teamChatMsgs[cgs.teamChatPos % chatHeight];
    while (*str) {
        int rgb;
        int token = CG_TextColorToken(str, &rgb);
        int bytes = token ? token : 1;

        if (len >= TEAMCHAT_WIDTH || p - line + bytes >= sizeof(cgs.teamChatMsgs[0])) {
            if (space) {
                str = afterSpace;
                p = space;
                Q_strncpyz(color, spaceColor, sizeof(color));
            }
            *p = '\0';
            cgs.teamChatMsgTimes[cgs.teamChatPos % chatHeight] = cg.time;

            cgs.teamChatPos++;
            line = p = cgs.teamChatMsgs[cgs.teamChatPos % chatHeight];
            Q_strncpyz(p, color, sizeof(cgs.teamChatMsgs[0]));
            p += strlen(color);
            len = 0;
            space = NULL;
            continue;
        }

        if (token) {
            memcpy(p, str, token);
#ifdef CGAME_Q3A
            if (!cgs.q3aPhysics.osp || rgb >= 0)
#endif
            {
                memcpy(color, str, token);
                color[token] = '\0';
            }
        } else {
            if (*str == ' ') {
                space = p;
                afterSpace = str + 1;
                Q_strncpyz(spaceColor, color, sizeof(spaceColor));
            }
            *p = *str;
            len++;
        }
        p += bytes;
        str += bytes;
    }
    *p = 0;

    cgs.teamChatMsgTimes[cgs.teamChatPos % chatHeight] = cg.time;
    cgs.teamChatPos++;

    if (cgs.teamChatPos - cgs.teamLastChatPos > chatHeight)
        cgs.teamLastChatPos = cgs.teamChatPos - chatHeight;
}

#define MAX_VOICEFILESIZE 16384
#define MAX_VOICECHATS    64
#define MAX_VOICESOUNDS   64
#define MAX_CHATSIZE      64

typedef struct {
    char        id[64];
    int         numSounds;
    sfxHandle_t sounds[MAX_VOICESOUNDS];
    char        chats[MAX_VOICESOUNDS][MAX_CHATSIZE];
} qlVoiceChat_t;

typedef struct {
    char          name[64];
    int           gender;
    int           numVoiceChats;
    qlVoiceChat_t voiceChats[MAX_VOICECHATS];
} qlVoiceFile_t;

typedef struct {
    char name[64];
    int  index;
} qlVoiceNameCache_t;

static qlVoiceFile_t       voiceFiles[MAX_VOICEFILES];
static qlVoiceNameCache_t  voiceChatLists[MAX_VOICECHATS];
static bufferedVoiceChat_t voiceChatBuffer[MAX_VOICECHATBUFFER];
static qlVoiceFile_t*      cg_currentVoiceChatList;

extern vmCvar_t cg_playVoiceChats;
extern vmCvar_t cg_showVoiceText;

void CG_LoadVoiceChats(void) {
    memset(voiceChatLists, 0, sizeof(voiceChatLists));
    memset(voiceFiles, 0, sizeof(voiceFiles));
    cg_currentVoiceChatList = NULL;
}

int CG_ParseVoiceChats(const char* filename) {
    fileHandle_t f;
    int len;
    char buf[MAX_VOICEFILESIZE];
    char* p;
    const char* token;
    int i;

    len = trap_FS_FOpenFile(filename, &f, FS_READ);
    if (!f) {
        return -1;
    }
    if (len >= (int)sizeof(buf)) {
        CG_Printf("^1voice chat file too large: %s is %i, max allowed is %i\n",
                  filename, len, MAX_VOICEFILESIZE);
        trap_FS_FCloseFile(f);
        return -1;
    }

    trap_FS_Read(buf, len, f);
    buf[len] = '\0';
    trap_FS_FCloseFile(f);

    p = buf;
    token = COM_ParseExt(&p, qtrue);
    if (!token || !token[0]) {
        return -1;
    }

    for (i = 0; i < MAX_VOICEFILES; i++) {
        if (!Q_stricmpn(token, voiceFiles[i].name, sizeof(voiceFiles[i].name))) {
            return i;
        }
    }
    return -1;
}

qboolean CG_GetVoiceChat(const char* cmd, sfxHandle_t* snd, const char** chat) {
    qlVoiceFile_t* list = cg_currentVoiceChatList;
    int i, rnd;

    if (!list) {
        return qfalse;
    }

    for (i = 0; i < list->numVoiceChats; i++) {
        if (cmd == NULL) {
            continue;
        }
        if (!Q_stricmp(cmd, list->voiceChats[i].id)) {
            rnd = (int)(((float)(rand() & 0x7fff) / 32768.0f) * list->voiceChats[i].numSounds);
            *snd = list->voiceChats[i].sounds[rnd];
            *chat = list->voiceChats[i].chats[rnd];
            return qtrue;
        }
    }
    return qfalse;
}

void CG_VoiceChatListForClient(int clientNum) {
    clientInfo_t* ci;
    char vchatName[64];
    char vchatFile[64];
    int pass;
    int i, j;
    int vchatIndex;
    const char* name;
    int searchGender;

    if (clientNum < 0 || clientNum >= MAX_CLIENTS) {
        clientNum = 0;
    }
    ci = &cgs.clientinfo[clientNum];

    for (pass = 0; pass < 2; pass++) {
        if (pass == 0) {
            if (ci->forcedHeadModel[0] == '*') {
                Com_sprintf(vchatName, sizeof(vchatName), "%s/%s",
                            ci->forcedHeadModel + 1, ci->forcedHeadSkin);
            } else {
                Com_sprintf(vchatName, sizeof(vchatName), "%s/%s",
                            ci->forcedHeadModel, ci->forcedHeadSkin);
            }
        } else {
            if (ci->forcedHeadModel[0] == '*') {
                name = ci->forcedHeadModel + 1;
            } else {
                name = ci->forcedHeadModel;
            }
            Com_sprintf(vchatName, sizeof(vchatName), "%s", name);
        }

        for (i = 0; i < MAX_VOICECHATS; i++) {
            if (voiceChatLists[i].name[0] &&
                !Q_stricmp(vchatName, voiceChatLists[i].name)) {
                cg_currentVoiceChatList = &voiceFiles[voiceChatLists[i].index];
                return;
            }
        }

        for (i = 0; i < MAX_VOICECHATS; i++) {
            if (!voiceChatLists[i].name[0]) {
                Com_sprintf(vchatFile, sizeof(vchatFile), "scripts/%s.vc", vchatName);
                vchatIndex = CG_ParseVoiceChats(vchatFile);
                if (vchatIndex != -1) {
                    Q_strncpyz(voiceChatLists[i].name, vchatName,
                               sizeof(voiceChatLists[i].name));
                    voiceChatLists[i].index = vchatIndex;
                    cg_currentVoiceChatList = &voiceFiles[vchatIndex];
                    return;
                }
                break;
            }
        }
    }

    searchGender = ci->gender;
    for (pass = 0; pass < 2; pass++) {
        for (i = 0; i < MAX_VOICEFILES; i++) {
            if (voiceFiles[i].name[0] && voiceFiles[i].gender == searchGender) {
                for (j = 0; j < MAX_VOICECHATS; j++) {
                    if (!voiceChatLists[j].name[0]) {
                        Q_strncpyz(voiceChatLists[j].name, vchatName,
                                   sizeof(voiceChatLists[j].name));
                        voiceChatLists[j].index = i;
                        break;
                    }
                }
                cg_currentVoiceChatList = &voiceFiles[i];
                return;
            }
        }
        if (searchGender == 0) {
            break;
        }
        searchGender = 0;
    }

    for (i = 0; i < MAX_VOICECHATS; i++) {
        if (!voiceChatLists[i].name[0]) {
            Q_strncpyz(voiceChatLists[i].name, vchatName,
                       sizeof(voiceChatLists[i].name));
            voiceChatLists[i].index = 0;
            break;
        }
    }
    cg_currentVoiceChatList = &voiceFiles[0];
}

void CG_PlayVoiceChat(bufferedVoiceChat_t* vchat) {
    int orderTask;

    if (cg.intermissionStarted == 1) {
        return;
    }

    if (cg_playVoiceChats.integer) {
        trap_S_StartLocalSound(vchat->snd, CHAN_VOICE);

        if (vchat->clientNum != cg.snap->ps.clientNum) {
            orderTask = CG_ValidOrder(vchat->cmd);
            if (orderTask > 0) {
                cgs.acceptOrderTime = cg.time + 5000;
                Q_strncpyz(cgs.acceptVoice, vchat->cmd, sizeof(cgs.acceptVoice));
                cgs.acceptTask = orderTask;
                cgs.currentOrder = vchat->clientNum;
            }
            Menus_ActivateByName("voiceMenu");
            cg.voiceTime = cg.time;
        }
    }

    if (vchat->voiceOnly == qfalse && cg_showVoiceText.integer) {
        CG_AddToTeamChat(vchat->message);
        CG_Printf("%s\n", vchat->message);
    }

    voiceChatBuffer[cg.voiceChatBufferOut].snd = 0;
}

void CG_AddBufferedVoiceChat(bufferedVoiceChat_t* vchat) {
    if (cg.intermissionStarted == 1) {
        return;
    }

    memcpy(&voiceChatBuffer[cg.voiceChatBufferIn], vchat, sizeof(bufferedVoiceChat_t));
    cg.voiceChatBufferIn = (cg.voiceChatBufferIn + 1) % MAX_VOICECHATBUFFER;

    if (cg.voiceChatBufferIn == cg.voiceChatBufferOut) {
        CG_PlayVoiceChat(&voiceChatBuffer[cg.voiceChatBufferOut]);
        cg.voiceChatBufferOut = (cg.voiceChatBufferOut + 1) % MAX_VOICECHATBUFFER;
    }
}

void CG_PlayBufferedVoiceChats(void) {
    if (cg.voiceChatTime < cg.time &&
        cg.voiceChatBufferOut != cg.voiceChatBufferIn &&
        voiceChatBuffer[cg.voiceChatBufferOut].snd != 0) {
        CG_PlayVoiceChat(&voiceChatBuffer[cg.voiceChatBufferOut]);
        cg.voiceChatBufferOut = (cg.voiceChatBufferOut + 1) % MAX_VOICECHATBUFFER;
        cg.voiceChatTime = cg.time + 1000;
    }
}

void CG_VoiceChatLocal(int clientNum, const char* cmd) {
    bufferedVoiceChat_t vchat;
    sfxHandle_t snd;
    const char* chatStr;

    if (cg.intermissionStarted == 1) {
        return;
    }

    if (clientNum < 0 || clientNum >= MAX_CLIENTS) {
        clientNum = 0;
    }
    cgs.currentVoiceClient = clientNum;

    CG_VoiceChatListForClient(clientNum);

    if (!CG_GetVoiceChat(cmd, &snd, &chatStr)) {
        return;
    }

    vchat.clientNum = clientNum;
    vchat.snd = snd;
    vchat.voiceOnly = qfalse;
    Q_strncpyz(vchat.cmd, cmd, sizeof(vchat.cmd));
    Com_sprintf(vchat.message, sizeof(vchat.message), "(%s): ^5%s",
                cgs.clientinfo[clientNum].name, chatStr);

    CG_AddBufferedVoiceChat(&vchat);
}

static void CG_MapRestart(void) {
#ifdef CGAME_Q3A
    CG_Q3AResetPrediction();
    CG_Q3AResetWeaponPrediction();
    cgs.q3aOspSent[0] = 0;
    cgs.q3aDstatusReceivedTime = 0;
    cgs.q3aDstatusNextRequest = 0;
    cgs.q3aStatsDeadline = cgs.q3aStatsNextRequest = cgs.q3aStatsTimeouts = 0;
    cgs.q3aFinalStatsRequested = cgs.q3aFinalScoreRequested = qfalse;
    memset(cgs.q3aScoreStats, 0, sizeof(cgs.q3aScoreStats));
    memset(cg.q3mskOverbounceTimes, 0, sizeof(cg.q3mskOverbounceTimes));
#endif
    if (cg_showmiss.integer) {
        CG_Printf("CG_MapRestart\n");
    }

    CG_InitLocalEntities();
    CG_InitMarkPolys();
    CG_ClearParticles();

    cg.damageTime = 0;
    cg.intermissionStarted = qfalse;
    cg.fraglimitWarnings = 0;
    cg.timelimitWarnings = 0;
    cg.mapRestart = qtrue;
#ifdef CGAME_Q3A
    cg.validPPS = qfalse;
    cg.realPredictedValid = qfalse;
    VectorClear(cg.predictedError);
    cg.predictedErrorTime = 0;
    cg.stepTime = 0;
    cg.stepChange = 0;
    cg.numScores = 0;
    numSortedTeamPlayers = 0;
    CG_SetConfigValues();
    CG_ShaderStateChanged();
#endif
    cg.soundBufferLocked = qfalse;
    cg.itemPickup = 0;
    cg.itemPickupTime = 0;
    cg.itemPickupLast = 0;
    cg.itemPickupBlendTime = 0;
    cg.itemPickupCount = 1;
    cg.levelShot = qfalse;
    cgs.voteTime = 0;
    cg.complaintClient = -1;
    cg.complaintEndTime = 0;
    cgs.allReadyTime = 0;

    CG_ResetAnnouncements();
    CG_StartMusic();
    trap_S_ClearLoopingSounds(qtrue);
    memset(cg.obituaries, 0, sizeof(cg.obituaries));
    memset(&cg.race, 0, sizeof(cg.race));
    cg.obitSlideStart = 0;
    cg.obitSlideKey = 0;

    if (!cg.warmup && !BG_IsRoundBasedGameType(cgs.gametype)) {
        CG_PlayFightSound();
    }
    trap_Cvar_Set("cg_thirdPerson", "0");
    trap_Cvar_Set("ui_voteactive", "0");
    CG_ResetSpecItemTimers();
}

static int CG_ChatSender(const char* arg) {
    const char* p = arg;

    while (*p >= '0' && *p <= '9') {
        p++;
    }
    return (p > arg && *p == ' ') ? atoi(arg) : -1;
}

static qboolean CG_ChatMuted(const char* arg) {
    int sender = atoi(arg);

    if (sender < 0 || sender >= MAX_CLIENTS) {
        return qtrue;
    }
    return trap_VoiceIsIgnored(cgs.clientinfo[sender].steamId);
}

static void CG_ChatConsoleAvatar(int sender) {
    const clientInfo_t* ci;

    if (sender < 0 || sender >= MAX_CLIENTS || !cgs.clientinfo[sender].infoValid) {
        return;
    }
    ci = &cgs.clientinfo[sender];
    trap_ConsoleAvatar(cg_drawProfileImages.integer ? ci->steamId : 0,
                       va("models/players/%s/icon_%s.tga", ci->headModelName, ci->headSkinName));
}

static void CG_RemoveChatEscapeChar(char* text) {
    int i, l;

    l = 0;
    for (i = 0; text[i]; i++) {
        if (text[i] == '\x19')
            continue;
        text[l++] = text[i];
    }
    text[l] = '\0';
}

void CG_ParseAccuracy(void) {
    int i;
    for (i = 0; i < MAX_WEAPONS && i < trap_Argc() - 1; i++) {
        cg.accuracyStats.accuracy[i] = atoi(CG_Argv(i + 1));
    }
    cg.accuracyStats.time = cg.time;
    cg.accuracyStats.clientNum = cg.snap ? cg.snap->ps.clientNum : 0;
    cg.accuracyStats.valid = qtrue;
}

static void CG_DuelScoreToScore(score_t *sp, const duelScore_t *ds) {
    sp->client = ds->clientNum;
    if (sp->client < 0 || sp->client >= MAX_CLIENTS) {
        sp->client = 0;
    }
    sp->score = ds->score;
    sp->ping = ds->ping;
    sp->time = ds->time;
    sp->frags = ds->kills;
    sp->deaths = ds->deaths;
    sp->accuracy = ds->accuracy;
    sp->bestWeapon = ds->bestWeapon;
    sp->damageDone = ds->damage;
    sp->perfect = ds->perfect;
    sp->impressiveCount = ds->awardImpressive;
    sp->excellentCount = ds->awardExcellent;
    sp->guantletCount = ds->awardHumiliation;
    sp->net = ds->kills - ds->deaths;
    sp->team = cgs.clientinfo[sp->client].team;
}

void CG_ParseDuelScores(void) {
    int j, idx;
    int player;
    int slot;

    cg.numScores = atoi(CG_Argv(1));
    if (cg.numScores > MAX_CLIENTS) {
        cg.numScores = MAX_CLIENTS;
    }

    memset(cg.scores, 0, sizeof(cg.scores));

    if (cg.warmup) {
        memset(cg.duelScores, 0, sizeof(cg.duelScores));
        cg.duelScores[0].clientNum = -1;
        cg.duelScores[1].clientNum = -1;
    }

    idx = 2;
    slot = 0;
    for (player = 0; player < cg.numScores; player++) {
        duelScore_t *ds;

        if (cg.intermissionStarted == 1 && cg.numScores < 2 &&
            atoi(CG_Argv(2)) != cg.duelScores[0].clientNum) {
            if (slot < MAX_CLIENTS) {
                CG_DuelScoreToScore(&cg.scores[slot], &cg.duelScores[0]);
            }
            slot++;
        }

        ds = &cg.duelScores[slot < 2 ? slot : 1];
        ds->clientNum = atoi(CG_Argv(idx++));
        ds->score = atoi(CG_Argv(idx++));
        ds->ping = atoi(CG_Argv(idx++));
        ds->time = atoi(CG_Argv(idx++));
        ds->kills = atoi(CG_Argv(idx++));
        ds->deaths = atoi(CG_Argv(idx++));
        ds->accuracy = atoi(CG_Argv(idx++));
        ds->bestWeapon = atoi(CG_Argv(idx++));
        ds->damage = atoi(CG_Argv(idx++));
        ds->awardImpressive = atoi(CG_Argv(idx++));
        ds->awardExcellent = atoi(CG_Argv(idx++));
        ds->awardHumiliation = atoi(CG_Argv(idx++));
        ds->perfect = atoi(CG_Argv(idx++));
        ds->redArmorPickups = atoi(CG_Argv(idx++));
        ds->redArmorTime = atof(CG_Argv(idx++));
        ds->yellowArmorPickups = atoi(CG_Argv(idx++));
        ds->yellowArmorTime = atof(CG_Argv(idx++));
        ds->greenArmorPickups = atoi(CG_Argv(idx++));
        ds->greenArmorTime = atof(CG_Argv(idx++));
        ds->megaHealthPickups = atoi(CG_Argv(idx++));
        ds->megaHealthTime = atof(CG_Argv(idx++));
        for (j = 0; j < 14; j++) {
            if (idx >= trap_Argc()) break;
            ds->weaponStats[j].hits = atoi(CG_Argv(idx++));
            ds->weaponStats[j].atts = atoi(CG_Argv(idx++));
            ds->weaponStats[j].accuracy = atoi(CG_Argv(idx++));
            ds->weaponStats[j].damage = atoi(CG_Argv(idx++));
            ds->weaponStats[j].kills = atoi(CG_Argv(idx++));
        }

        if (slot < MAX_CLIENTS) {
            CG_DuelScoreToScore(&cg.scores[slot], ds);
        }
        slot++;
    }

    cg.duelScoresValid = qtrue;
    CG_SetScoreboardSelection();
}

void CG_InitScores(void) {
    int i;

    memset(cg.adScores, 0, sizeof(cg.adScores));
    cg.teamScores[0] = 0;
    cg.teamScores[1] = 0;

    for (i = 0; i < 20; i++) {
        cg.adScores[i] = atoi(CG_Argv(i + 1));
    }
    cg.teamScores[0] = atoi(CG_Argv(21));
    cg.teamScores[1] = atoi(CG_Argv(22));
}

static void CG_DamageText(char* out, int size, const char* label, int damage, int hits) {
    if (damage) {
        Com_sprintf(out, size, "%s %i in %i %s", label, damage, hits, hits == 1 ? "hit" : "hits");
    } else {
        Com_sprintf(out, size, "%s 0", label);
    }
}

static char damageLines[MAX_CLIENTS + 1][256];
static int damageLineCount;

void CG_FlushDamageReport(void) {
    int i;

    for (i = 0; i < damageLineCount; i++) {
        CG_Printf("[skipnotify]%s\n", damageLines[i]);
    }
    damageLineCount = 0;
}

static void CG_ParseDamageReport(void) {
    static char cols[MAX_CLIENTS][4][96];
    struct {
        int client, given, givenHits, taken, takenHits, health, armor;
    } rows[MAX_CLIENTS], swap;
    int width[4] = {0, 0, 0, 0};
    int i, j, k, count = 0, args = trap_Argc();

    if (!cg_damageReport.integer) {
        return;
    }
    for (i = 3; i + 6 < args && count < MAX_CLIENTS; i += 7) {
        rows[count].client = atoi(CG_Argv(i));
        rows[count].given = atoi(CG_Argv(i + 1));
        rows[count].givenHits = atoi(CG_Argv(i + 2));
        rows[count].taken = atoi(CG_Argv(i + 3));
        rows[count].takenHits = atoi(CG_Argv(i + 4));
        rows[count].health = atoi(CG_Argv(i + 5));
        rows[count].armor = atoi(CG_Argv(i + 6));
        if (rows[count].client >= 0 && rows[count].client < MAX_CLIENTS && cgs.clientinfo[rows[count].client].infoValid) {
            count++;
        }
    }
    if (!count) {
        return;
    }
    for (i = 1; i < count; i++) {
        for (j = i; j > 0 && (rows[j].given > rows[j - 1].given ||
                              (rows[j].given == rows[j - 1].given && rows[j].taken > rows[j - 1].taken)); j--) {
            swap = rows[j];
            rows[j] = rows[j - 1];
            rows[j - 1] = swap;
        }
    }
    for (i = 0; i < count; i++) {
        Com_sprintf(cols[i][0], sizeof(cols[i][0]), "%s^7", cgs.clientinfo[rows[i].client].name);
        CG_DamageText(cols[i][1], sizeof(cols[i][1]), "given", rows[i].given, rows[i].givenHits);
        CG_DamageText(cols[i][2], sizeof(cols[i][2]), "taken", rows[i].taken, rows[i].takenHits);
        if (rows[i].health > 0) {
            Com_sprintf(cols[i][3], sizeof(cols[i][3]), "%i hp, %i armor remaining", rows[i].health, rows[i].armor);
        } else {
            Q_strncpyz(cols[i][3], rows[i].health ? "" : "killed", sizeof(cols[i][3]));
        }
        for (k = 0; k < 3; k++) {
            width[k] = MAX(width[k], CG_DrawStrlen(cols[i][k]));
        }
    }
    if (atoi(CG_Argv(2)) && damageLineCount < MAX_CLIENTS + 1) {
        Com_sprintf(damageLines[damageLineCount++], sizeof(damageLines[0]), "Round %i damage:", atoi(CG_Argv(1)));
    }
    for (i = 0; i < count && damageLineCount < MAX_CLIENTS + 1; i++) {
        char* line = damageLines[damageLineCount++];

        Q_strncpyz(line, "  ", sizeof(damageLines[0]));
        for (k = 0; k < 3; k++) {
            Q_strcat(line, sizeof(damageLines[0]), cols[i][k]);
            for (j = CG_DrawStrlen(cols[i][k]); j < width[k] + 3; j++) {
                Q_strcat(line, sizeof(damageLines[0]), " ");
            }
        }
        Q_strcat(line, sizeof(damageLines[0]), cols[i][3]);
    }
}

static void CG_ServerCommand(void) {
    const char* cmd;
    char text[MAX_SAY_TEXT];

    cmd = CG_Argv(0);

    if (!cmd[0]) {
        return;
    }

#ifdef CGAME_Q3A
    // uvinfo also requests the OSP multiview state. QLA has no multiview yet.
    if (cgs.q3aOspUserInfo && (!strcmp(cmd, "viewlist") || !strcmp(cmd, "viewactive"))) {
        return;
    }
    if (!strcmp(cmd, "xstats1")) {
        CG_ParseQ3AXStats();
        return;
    }
    if (!strcmp(cmd, "dstatus")) {
        CG_ParseQ3AFreezeStatus();
        return;
    }
#endif

    if (!strcmp(cmd, "cs")) {
        CG_ConfigStringModified();
        return;
    }

    if (!strcmp(cmd, "speekg") || !strcmp(cmd, "speekgen") || !strcmp(cmd, "speekoff") ||
        !strcmp(cmd, "speeki")) {
        CG_SpawnPeekServerCommand(cmd);
        return;
    }

    if (!strcmp(cmd, "screenshot")) {
        if (!cg.demoPlayback) {
            char name[MAX_QPATH];

            CG_SafeFileName(CG_Argv(1), name, sizeof(name), qfalse);
            trap_SendConsoleCommand(name[0] ? va("screenshotncJPEG \"%s\"\n", name) : "screenshotncJPEG\n");
            CG_QueueSaveNotice("Screenshot Saved\n");
        }
        return;
    }
    if (!strcmp(cmd, "record")) {
        if (!cg.demoPlayback) {
            char name[MAX_QPATH];

            CG_SafeFileName(CG_Argv(1), name, sizeof(name), qfalse);
            trap_SendConsoleCommand(name[0] ? va("record \"%s\"\n", name) : "record\n");
        }
        return;
    }
    if (!strcmp(cmd, "stoprecord")) {
        if (!cg.demoPlayback) {
            char demo[MAX_QPATH];

            trap_Cvar_VariableStringBuffer("cl_demoname", demo, sizeof(demo));
            trap_SendConsoleCommand("stoprecord; wait\n");
            if (demo[0]) {
                CG_QueueSaveNotice("Record Saved\n");
            }
        }
        return;
    }

    if (!strcmp(cmd, "cp")) {
        CG_CenterPrint(CG_Argv(1), cg.warmup ? WARMUP_PRINT_Y : 90, 0.4f);
        return;
    }

    if (!strcmp(cmd, "pcp")) {
        CG_CenterPrint(CG_Argv(1), 90, 0.4f);
        CG_Printf("%s\n", CG_Argv(1));
        return;
    }

    if (!strcmp(cmd, "print")) {
#ifdef CGAME_Q3A
        CG_Q3ACheckStatsRejection(CG_Argv(1));
#endif
        CG_Printf("%s", CG_Argv(1));
        cmd = CG_Argv(1);
        if (!Q_stricmpn(cmd, "vote failed", 11) || !Q_stricmpn(cmd, "team vote failed", 16)) {
            CG_AddBufferedSound(cgs.media.voteFailed);
        } else if (!Q_stricmpn(cmd, "vote passed", 11) || !Q_stricmpn(cmd, "team vote passed", 16)) {
            CG_AddBufferedSound(cgs.media.votePassed);
        }
        CG_AddChat(CG_Argv(1), 0, 0);
        return;
    }

    if (!strcmp(cmd, "chat")) {
        if (cg_teamChatsOnly.integer || CG_ChatMuted(CG_Argv(1))) {
            return;
        }
        if (cg_chatbeep.integer) {
            trap_S_StartLocalSound(cgs.media.talkSound, CHAN_LOCAL_SOUND);
        }
        {
            const char* p = CG_Argv(1);
            while (*p >= '0' && *p <= '9') { p++; }
            if (*p == ' ') { p++; }
            Q_strncpyz(text, p, MAX_SAY_TEXT);
        }
        CG_RemoveChatEscapeChar(text);
        CG_ChatConsoleAvatar(CG_ChatSender(CG_Argv(1)));
        CG_Printf("%s\n", text);
        CG_StreamerChat(CG_ChatSender(CG_Argv(1)), qfalse, text);
        CG_AddChatFrom(text, 0, 0, CG_ChatSender(CG_Argv(1)));
        return;
    }

    if (!strcmp(cmd, "bchat")) {
        trap_S_StartLocalSound(cgs.media.talkSound, CHAN_LOCAL_SOUND);
        Q_strncpyz(text, CG_Argv(1), MAX_SAY_TEXT);
        CG_RemoveChatEscapeChar(text);
        CG_Printf("%s\n", text);
        CG_AddChat(text, 0, Com_Clamp(0, 3600, atoi(CG_Argv(2))) * 1000);
        return;
    }

    if (!strcmp(cmd, "clearChat")) {
        memset(cgs.teamChatMsgs, 0, sizeof(cgs.teamChatMsgs));
        cgs.teamChatPos = 0;
        CG_ClearChat();
        return;
    }

    if (!strcmp(cmd, "playSound")) {
        sfxHandle_t sfx = trap_S_RegisterSound(CG_Argv(1), qfalse);
        float volume = cgs.localServer ? 1.0f : s_playSoundVolume.value;

        if (sfx && volume > 0.0f) {
            trap_S_StartLocalSoundVolume(sfx, CHAN_LOCAL_SOUND, volume);
        }
        return;
    }

    if (!strcmp(cmd, "playMusic")) {
        trap_S_StartBackgroundTrack(CG_Argv(1), CG_Argv(2));
        return;
    }
    if (!strcmp(cmd, "stopMusic")) {
        trap_S_StopBackgroundTrack();
        return;
    }

    if (!strcmp(cmd, "clearSounds")) {
        trap_S_ClearSoundBuffer();
        return;
    }

    if (!strcmp(cmd, "tchat")) {
        if (CG_ChatMuted(CG_Argv(1))) {
            return;
        }
        if (cg_teamChatBeep.integer) {
            trap_S_StartLocalSound(cgs.media.talkSound, CHAN_LOCAL_SOUND);
        }
        {
            const char* p = CG_Argv(1);
            while (*p >= '0' && *p <= '9') { p++; }
            if (*p == ' ') { p++; }
            Q_strncpyz(text, p, MAX_SAY_TEXT);
        }
        CG_RemoveChatEscapeChar(text);
        CG_ChatConsoleAvatar(CG_ChatSender(CG_Argv(1)));
        CG_Printf("%s\n", text);
        CG_StreamerChat(CG_ChatSender(CG_Argv(1)), qtrue, text);
        CG_AddToTeamChat(text);
        CG_AddChatFrom(text, 1, 0, CG_ChatSender(CG_Argv(1)));
        return;
    }

    if (!strcmp(cmd, "priv")) {
        trap_Cvar_Set("ui_priv", CG_Argv(1));
        return;
    }

    if (!strcmp(cmd, "scores_ffa")) {
        CG_ParseScores_Ffa();
        return;
    }
    if (!strcmp(cmd, "scores_tdm")) {
        CG_ParseScores_Tdm();
        return;
    }
    if (!strcmp(cmd, "scores_ca")) {
        CG_ParseScores_Ca();
        return;
    }
    if (!strcmp(cmd, "scores_ca_ext")) {
        CG_ParseScores_Ca_Ext();
        return;
    }
    if (!strcmp(cmd, "scores_ctf")) {
        CG_ParseScores_Ctf();
        return;
    }
    if (!strcmp(cmd, "scores_ft")) {
        CG_ParseScores_Ft();
        return;
    }
    if (!strcmp(cmd, "scores_rr")) {
        CG_ParseScores_Rr();
        return;
    }
    if (!strcmp(cmd, "scores_race")) {
        CG_ParseScores_Race();
        return;
    }
    if (!strcmp(cmd, "smscores")) {
        CG_ParseSmScores();
        return;
    }
    if (!strcmp(cmd, "scores")) {
        CG_ParseScores();
        return;
    }

    if (!strcmp(cmd, "tdmstats")) {
        CG_ParseTeamStats_TDM();
        return;
    }
    if (!strcmp(cmd, "castats")) {
        CG_ParseTeamStats_CA();
        return;
    }
    if (!strcmp(cmd, "cadmg")) {
        CG_ParseDamageReport();
        return;
    }
    if (!strcmp(cmd, "ctfstats")) {
        CG_ParseTeamStats_CTF();
        return;
    }
    if (!strcmp(cmd, "acc")) {
        CG_ParseAccuracy();
        return;
    }
    if (!strcmp(cmd, "scores_duel")) {
        CG_ParseDuelScores();
        return;
    }
    if (!strcmp(cmd, "scores_ad") || !strcmp(cmd, "adscores")) {
        CG_InitScores();
        return;
    }
    if (!strcmp(cmd, "pstats")) {
        return;
    }

    if (!strcmp(cmd, "tinfo")) {
        CG_ParseTeamInfo();
        return;
    }

    if (!strcmp(cmd, "race_info")) {
        cg.race.active = (atoi(CG_Argv(1)) != 0);
        cg.race.startTime = atoi(CG_Argv(2));
        cg.race.lastTime = atoi(CG_Argv(3));
        cg.race.currentCheckPoint = atoi(CG_Argv(4));
        cg.race.nextCheckpointEnt = atoi(CG_Argv(5));
        cg.race.nextNextCheckpointEnt = atoi(CG_Argv(6));
        return;
    }
    if (!strcmp(cmd, "race_init")) {
        CG_RaceInit(1);
        return;
    }

    if (!Q_stricmpn(cmd, "complaint", 9)) {
        if (!cg.warmup) {
            cg.complaintClient = atoi(CG_Argv(1));
            cg.complaintEndTime = cg.time + (cg.complaintClient < 0 ? 10000 : 15000);
        }
        return;
    }

    if (!Q_stricmpn(cmd, "enable_vote_ui", 14)) {
        trap_Cvar_Set("ui_voteactive", "1");
        return;
    }
    if (!Q_stricmpn(cmd, "disable_vote_ui", 15)) {
        trap_Cvar_Set("ui_voteactive", "0");
        return;
    }

    if (!strcmp(cmd, "map_restart")) {
        CG_MapRestart();
        return;
    }

    if (Q_stricmp(cmd, "remapShader") == 0) {
        if (trap_Argc() == 4) {
            char shader1[MAX_QPATH];
            char shader2[MAX_QPATH];
            char shader3[MAX_QPATH];

            Q_strncpyz(shader1, CG_Argv(1), sizeof(shader1));
            Q_strncpyz(shader2, CG_Argv(2), sizeof(shader2));
            Q_strncpyz(shader3, CG_Argv(3), sizeof(shader3));

            trap_R_RemapShader(shader1, shader2, shader3);
        }
        return;
    }

    if (!strcmp(cmd, "loaddefered") || !strcmp(cmd, "loaddeferred")) {
        CG_LoadDeferredPlayers();
        return;
    }

    if (!strcmp(cmd, "clientLevelShot")) {
        cg.levelShot = qtrue;
        return;
    }

    CG_Printf("Unknown client game command: %s\n", cmd);
}

void CG_ExecuteNewServerCommands(int latestSequence) {
    while (cgs.serverCommandSequence < latestSequence) {
        if (trap_GetServerCommand(++cgs.serverCommandSequence)) {
            CG_ServerCommand();
        }
    }
}
