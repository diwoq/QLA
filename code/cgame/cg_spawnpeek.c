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
#include "cg_local.h"
#include "../../ui/menudef.h"

#define SPE_MAX_SPAWNS 512
#define SPE_MAX_ITEMS  512
#define SPE_REQUEST_RETRY 2500

typedef struct {
    vec3_t origin;
    float yaw;
} speSpawn_t;

typedef struct {
    vec3_t origin;
    int item;
} speItem_t;

static struct {
    qboolean requested;
    int requestTime;
    int firstRequestTime;
    qboolean haveGeom;
    qboolean rulesKnown;
    qboolean wasDemo;
    qboolean wasFeeding;
    float ruleRatio;
    float ruleMinDist;
    float ruleEnemyRatio;
    int numSpawns;
    int numItems;
    float prob[SPE_MAX_SPAWNS];
    float sim[SPE_MAX_SPAWNS];
    float nearest[SPE_MAX_SPAWNS];
    int kind[SPE_MAX_SPAWNS];
    int itemTime[SPE_MAX_ITEMS];
    int itemEnd[SPE_MAX_ITEMS];
    speSpawn_t spawns[SPE_MAX_SPAWNS];
    speItem_t items[SPE_MAX_ITEMS];
} spe;

void CG_SpawnPeekInit(void) {
    memset(&spe, 0, sizeof(spe));
    spe.requestTime = -1000000;
    spe.firstRequestTime = -1000000;
}

static qboolean SPE_Trainer(void) {
    return !cg.demoPlayback && (cgs.practice & PRACTICE_SPAWN_TRAINER) ? qtrue : qfalse;
}

static qboolean SPE_Enabled(void) {
    return cg_spawnPeek.integer || SPE_Trainer() ? qtrue : qfalse;
}

static float SPE_Scale(void) {
    return SPE_Trainer() ? cg_spawnPeekScale.value * 1.2f : cg_spawnPeekScale.value;
}

static void SPE_ProbColor(float prob, vec4_t color) {
    if (prob > 0.0f) {
        color[0] = 0.15f;
        color[1] = 1.00f;
        color[2] = 0.15f;
    } else {
        color[0] = 1.00f;
        color[1] = 0.20f;
        color[2] = 0.20f;
    }
    color[3] = 1.0f;
}

static float SPE_TextXScale(void) {
    int ws = cg_currentWidescreen;

    if (cgs.widescreenBias > 0.0f && (ws != 0 || CG_MenuHoldsKeys())) {
        return (cgs.glconfig.vidHeight * 4.0f / 3.0f) / 640.0f;
    }

    return cgs.screenXScale;
}

static float SPE_TextXBias(void) {
    int ws = cg_currentWidescreen;
    float bias = 0.0f;

    if (cgs.widescreenBias > 0.0f && (ws != 0 || CG_MenuHoldsKeys())) {
        if (ws == 2 || CG_MenuHoldsKeys()) {
            bias = cgs.widescreenBias;
        } else if (ws == 3) {
            bias = cgs.widescreenBias * 2.0f;
        }
    }

    return bias;
}

static qboolean SPE_WorldToScreen(const vec3_t world, vec3_t screen) {
    vec3_t local;
    float tanX;
    float tanY;
    float z;
    float px;
    float py;
    float xscale;

    VectorSubtract(world, cg.refdef.vieworg, local);

    z = DotProduct(local, cg.refdef.viewaxis[0]);
    if (z < 1.0f) {
        return qfalse;
    }

    tanX = (float)tan(cg.refdef.fov_x * 0.5f * M_PI / 180.0f);
    tanY = (float)tan(cg.refdef.fov_y * 0.5f * M_PI / 180.0f);
    if (tanX <= 0.0f || tanY <= 0.0f || cg.refdef.width <= 0 || cg.refdef.height <= 0) {
        return qfalse;
    }

    px = (float)cg.refdef.x + (float)cg.refdef.width * 0.5f -
         (DotProduct(local, cg.refdef.viewaxis[1]) / z) / tanX * ((float)cg.refdef.width * 0.5f);
    py = (float)cg.refdef.y + (float)cg.refdef.height * 0.5f -
         (DotProduct(local, cg.refdef.viewaxis[2]) / z) / tanY * ((float)cg.refdef.height * 0.5f);

    xscale = SPE_TextXScale();
    if (xscale <= 0.0f) {
        xscale = 1.0f;
    }

    screen[0] = (px - SPE_TextXBias()) / xscale;
    screen[1] = py / (cgs.screenYScale > 0.0f ? cgs.screenYScale : 1.0f);
    screen[2] = z;

    return qtrue;
}

static clientInfo_t* SPE_ModelInfo(void) {
    int i;
    int n = cg.snap ? cg.snap->ps.clientNum : -1;

    if (n >= 0 && n < MAX_CLIENTS && cgs.clientinfo[n].infoValid) {
        return &cgs.clientinfo[n];
    }

    for (i = 0; i < MAX_CLIENTS; i++) {
        if (cgs.clientinfo[i].infoValid) {
            return &cgs.clientinfo[i];
        }
    }

    return NULL;
}

static struct {
    char key[MAX_QPATH];
    qhandle_t legs;
    qhandle_t torso;
    qhandle_t head;
    qhandle_t legsSkin;
    qhandle_t torsoSkin;
    qhandle_t headSkin;
    int legsFrame;
    int torsoFrame;
} speekGhost;

static qhandle_t speekGhostShader;
static qboolean speekGhostShaderTried;

static void SPE_EnsureGhostModels(void) {
    clientInfo_t* ci = SPE_ModelInfo();
    char key[MAX_QPATH];
    char path[MAX_QPATH];

    if (!ci || !ci->infoValid || !ci->modelName[0]) {
        speekGhost.legs = speekGhost.torso = speekGhost.head = 0;
        speekGhost.key[0] = '\0';
        return;
    }

    Com_sprintf(key, sizeof(key), "%s/%s", ci->modelName, ci->headModelName[0] ? ci->headModelName : ci->modelName);
    if (speekGhost.key[0] && !Q_stricmp(speekGhost.key, key)) {
        return;
    }

    if (ci->legsModel && ci->torsoModel && ci->headModel) {
        speekGhost.legs = ci->legsModel;
        speekGhost.torso = ci->torsoModel;
        speekGhost.head = ci->headModel;
        speekGhost.legsSkin = ci->legsSkin;
        speekGhost.torsoSkin = ci->torsoSkin;
        speekGhost.headSkin = ci->headSkin;
    } else {
        const char* headName = ci->headModelName[0] ? ci->headModelName : ci->modelName;

        Com_sprintf(path, sizeof(path), "models/players/%s/lower.md3", ci->modelName);
        speekGhost.legs = trap_R_RegisterModel(path);
        Com_sprintf(path, sizeof(path), "models/players/%s/upper.md3", ci->modelName);
        speekGhost.torso = trap_R_RegisterModel(path);
        Com_sprintf(path, sizeof(path), "models/players/%s/head.md3", headName);
        speekGhost.head = trap_R_RegisterModel(path);

        Com_sprintf(path, sizeof(path), "models/players/%s/lower_%s.skin", ci->modelName, ci->skinName);
        speekGhost.legsSkin = trap_R_RegisterSkin(path);
        Com_sprintf(path, sizeof(path), "models/players/%s/upper_%s.skin", ci->modelName, ci->skinName);
        speekGhost.torsoSkin = trap_R_RegisterSkin(path);
        Com_sprintf(path, sizeof(path), "models/players/%s/head_%s.skin", headName, ci->headSkinName);
        speekGhost.headSkin = trap_R_RegisterSkin(path);
    }

    speekGhost.legsFrame = (ci->animations[LEGS_IDLE].numFrames > 0) ? ci->animations[LEGS_IDLE].firstFrame : 0;
    speekGhost.torsoFrame = (ci->animations[TORSO_STAND].numFrames > 0) ? ci->animations[TORSO_STAND].firstFrame : 0;

    Q_strncpyz(speekGhost.key, key, sizeof(speekGhost.key));
}

static void SPE_AddModel(qhandle_t model, qhandle_t skin, qhandle_t customShader, const byte* rgba,
                         const vec3_t origin, const vec3_t angles, float scale, int frame) {
    refEntity_t ent;

    if (!model) {
        return;
    }

    memset(&ent, 0, sizeof(ent));
    ent.reType = RT_MODEL;
    ent.hModel = model;
    ent.customSkin = skin;
    ent.customShader = customShader;
    VectorCopy(origin, ent.origin);
    VectorCopy(origin, ent.oldorigin);
    AnglesToAxis(angles, ent.axis);
    if (scale != 1.0f && scale > 0.0f) {
        VectorScale(ent.axis[0], scale, ent.axis[0]);
        VectorScale(ent.axis[1], scale, ent.axis[1]);
        VectorScale(ent.axis[2], scale, ent.axis[2]);
        ent.nonNormalizedAxes = qtrue;
    }
    ent.frame = frame;
    ent.oldframe = frame;
    ent.backlerp = 0.0f;
    ent.renderfx = RF_MINLIGHT | RF_NOSHADOW;
    if (cg_spawnPeekThroughWalls.integer) {
        ent.renderfx |= RF_DEPTHHACK;
    }
    ent.shaderRGBA[0] = rgba ? rgba[0] : 255;
    ent.shaderRGBA[1] = rgba ? rgba[1] : 255;
    ent.shaderRGBA[2] = rgba ? rgba[2] : 255;
    ent.shaderRGBA[3] = rgba ? rgba[3] : 255;
    trap_R_AddRefEntityToScene(&ent);
}

static void SPE_AddSprite(const vec3_t origin, const vec4_t color, float radius) {
    refEntity_t ent;

    memset(&ent, 0, sizeof(ent));
    ent.reType = RT_SPRITE;
    VectorCopy(origin, ent.origin);
    ent.radius = radius;
    ent.customShader = cgs.media.whiteShader;
    if (cg_spawnPeekThroughWalls.integer) {
        ent.renderfx |= RF_DEPTHHACK;
    }
    ent.shaderRGBA[0] = (byte)(color[0] * 255);
    ent.shaderRGBA[1] = (byte)(color[1] * 255);
    ent.shaderRGBA[2] = (byte)(color[2] * 255);
    ent.shaderRGBA[3] = (byte)(color[3] * 255);
    trap_R_AddRefEntityToScene(&ent);
}

static qboolean SPE_IsSpectator(void);
static qboolean SPE_OverlayAllowed(void);

void CG_SpawnPeekServerCommand(const char* cmd) {
    char cmdName[32];

    Q_strncpyz(cmdName, cmd, sizeof(cmdName));

    if (!cg.demoPlayback && !SPE_OverlayAllowed()) {
        return;
    }

    if (!Q_stricmp(cmdName, "speekg")) {
        int i = 2;
        int part = atoi(CG_Argv(1));

        spe.wasFeeding = qtrue;

        if (part == 0) {
            spe.numSpawns = 0;
            spe.numItems = 0;
        }

        while (CG_Argv(i)[0]) {
            char type = CG_Argv(i)[0];

            if (type == 'c' && !CG_Argv(i)[1]) {
                spe.ruleRatio = (float)atof(CG_Argv(i + 1)) / 1000.0f;
                spe.ruleMinDist = (float)atof(CG_Argv(i + 2));
                spe.ruleEnemyRatio = (float)atof(CG_Argv(i + 3)) / 1000.0f;
                spe.rulesKnown = qtrue;
                i += 4;
            } else if (type == 'p' && !CG_Argv(i)[1]) {
                if (spe.numSpawns >= SPE_MAX_SPAWNS) {
                    i += 6;
                    continue;
                }

                spe.spawns[spe.numSpawns].origin[0] = (float)atof(CG_Argv(i + 1));
                spe.spawns[spe.numSpawns].origin[1] = (float)atof(CG_Argv(i + 2));
                spe.spawns[spe.numSpawns].origin[2] = (float)atof(CG_Argv(i + 3));
                spe.spawns[spe.numSpawns].yaw = (float)atof(CG_Argv(i + 4));
                spe.kind[spe.numSpawns] = CG_Argv(i + 5)[0] ? atoi(CG_Argv(i + 5)) : 0;
                spe.numSpawns++;
                i += 6;
            } else if (type == 'i' && !CG_Argv(i)[1]) {
                if (spe.numItems >= SPE_MAX_ITEMS) {
                    i += 5;
                    continue;
                }

                spe.items[spe.numItems].origin[0] = (float)atof(CG_Argv(i + 1));
                spe.items[spe.numItems].origin[1] = (float)atof(CG_Argv(i + 2));
                spe.items[spe.numItems].origin[2] = (float)atof(CG_Argv(i + 3));
                spe.items[spe.numItems].item = atoi(CG_Argv(i + 4));
                spe.numItems++;
                i += 5;
            } else {
                break;
            }
        }
        return;
    }

    if (!Q_stricmp(cmdName, "speekgen")) {
        spe.haveGeom = qtrue;
        spe.wasFeeding = qtrue;
        return;
    }

    if (!Q_stricmp(cmdName, "speekoff")) {
        CG_SpawnPeekInit();
        return;
    }

    if (!Q_stricmp(cmdName, "speeki")) {
        int i;
        int n = atoi(CG_Argv(1));

        if (n > (trap_Argc() - 2) / 2) {
            n = (trap_Argc() - 2) / 2;
        }

        for (i = 0; i < n; i++) {
            int idx = atoi(CG_Argv(2 + i * 2));
            int ms = atoi(CG_Argv(3 + i * 2));

            if (ms > 3600000) {
                ms = 3600000;
            }

            if (idx >= 0 && idx < SPE_MAX_ITEMS) {
                spe.itemEnd[idx] = ms > 0 ? cg.time + ms : 0;
            }
        }
        return;
    }
}

#define SPE_DEMO_ENT_MAX (768 * 1024)
#define SPE_MAX_CANDIDATES 26

#define SPE_DEMO_DM    0
#define SPE_DEMO_RED   1
#define SPE_DEMO_BLUE  2

typedef struct {
    int offset;
    int length;
} speLump_t;

typedef struct {
    int ident;
    int version;
    speLump_t lumps[17];
} speBspHeader_t;

static char speDemoEnts[SPE_DEMO_ENT_MAX];
static char speDemoMap[MAX_QPATH];
static qboolean speDemoLoaded;
static int speDemoKind[SPE_MAX_SPAWNS];
static int speDemoFlags[SPE_MAX_SPAWNS];

static const char* SPE_SkipSpace(const char* p, const char* end) {
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) {
        p++;
    }
    return p;
}

static const char* SPE_ReadToken(const char* p, const char* end, char* out, int outSize) {
    int n = 0;

    out[0] = '\0';
    p = SPE_SkipSpace(p, end);
    if (p >= end) {
        return p;
    }

    if (*p == '"') {
        p++;
        while (p < end && *p != '"') {
            if (n < outSize - 1) {
                out[n++] = *p;
            }
            p++;
        }
        if (p < end) {
            p++;
        }
    } else {
        while (p < end && *p > ' ') {
            if (n < outSize - 1) {
                out[n++] = *p;
            }
            p++;
        }
    }

    out[n] = '\0';
    return p;
}

static int SPE_DemoKindForClass(const char* cls) {
    if (!Q_stricmp(cls, "info_player_deathmatch")) {
        return SPE_DEMO_DM;
    }
    if (!Q_stricmp(cls, "team_CTF_redspawn") || !Q_stricmp(cls, "team_CTF_redplayer")) {
        return SPE_DEMO_RED;
    }
    if (!Q_stricmp(cls, "team_CTF_bluespawn") || !Q_stricmp(cls, "team_CTF_blueplayer")) {
        return SPE_DEMO_BLUE;
    }
    return -1;
}

static qboolean SPE_DemoLoad(void) {
    speBspHeader_t hdr;
    fileHandle_t f = 0;
    byte junk[4096];
    int len;
    int remaining;
    int lumpLen;
    const char* p;
    const char* end;
    char token[128];
    char cls[64];
    char originStr[128];
    char angleStr[32];
    char flagsStr[32];
    vec3_t origin;
    float yaw;
    int flags;

    if (speDemoLoaded && !Q_stricmp(speDemoMap, cgs.mapname)) {
        return (qboolean)(spe.numSpawns > 0);
    }

    speDemoLoaded = qfalse;
    spe.numSpawns = 0;
    spe.numItems = 0;

    if (!cgs.mapname[0]) {
        return qfalse;
    }

    len = trap_FS_FOpenFile(cgs.mapname, &f, FS_READ);
    if (len <= 0 || !f) {
        if (f) {
            trap_FS_FCloseFile(f);
        }
        return qfalse;
    }

    trap_FS_Read(&hdr, sizeof(hdr), f);
    if (hdr.ident != (('I') | ('B' << 8) | ('S' << 16) | ('P' << 24)) || hdr.lumps[0].length <= 0) {
        trap_FS_FCloseFile(f);
        return qfalse;
    }

    lumpLen = hdr.lumps[0].length;
    if (lumpLen >= SPE_DEMO_ENT_MAX) {
        lumpLen = SPE_DEMO_ENT_MAX - 1;
    }

    remaining = hdr.lumps[0].offset - (int)sizeof(hdr);
    while (remaining > 0) {
        int chunk = remaining > (int)sizeof(junk) ? (int)sizeof(junk) : remaining;

        trap_FS_Read(junk, chunk, f);
        remaining -= chunk;
    }

    trap_FS_Read(speDemoEnts, lumpLen, f);
    trap_FS_FCloseFile(f);
    speDemoEnts[lumpLen] = '\0';

    p = speDemoEnts;
    end = speDemoEnts + lumpLen;

    while (p < end) {
        p = SPE_SkipSpace(p, end);
        if (p >= end) {
            break;
        }
        if (*p != '{') {
            p++;
            continue;
        }
        p++;

        cls[0] = '\0';
        originStr[0] = '\0';
        angleStr[0] = '\0';
        flagsStr[0] = '\0';

        while (p < end) {
            p = SPE_SkipSpace(p, end);
            if (p >= end || *p == '}') {
                p++;
                break;
            }

            p = SPE_ReadToken(p, end, token, sizeof(token));
            if (token[0] == '\0' || token[0] == '{') {
                continue;
            }

            {
                char value[128];

                p = SPE_ReadToken(p, end, value, sizeof(value));
                if (!Q_stricmp(token, "classname")) {
                    Q_strncpyz(cls, value, sizeof(cls));
                } else if (!Q_stricmp(token, "origin")) {
                    Q_strncpyz(originStr, value, sizeof(originStr));
                } else if (!Q_stricmp(token, "angle")) {
                    Q_strncpyz(angleStr, value, sizeof(angleStr));
                } else if (!Q_stricmp(token, "spawnflags")) {
                    Q_strncpyz(flagsStr, value, sizeof(flagsStr));
                }
            }
        }

        {
            int kind = SPE_DemoKindForClass(cls);

            if (kind < 0 || !originStr[0] || spe.numSpawns >= SPE_MAX_SPAWNS) {
                continue;
            }

            if (sscanf(originStr, "%f %f %f", &origin[0], &origin[1], &origin[2]) != 3) {
                continue;
            }

            yaw = angleStr[0] ? (float)atof(angleStr) : 0.0f;
            flags = flagsStr[0] ? atoi(flagsStr) : 0;

            VectorCopy(origin, spe.spawns[spe.numSpawns].origin);
            spe.spawns[spe.numSpawns].yaw = yaw;
            speDemoKind[spe.numSpawns] = kind;
            speDemoFlags[spe.numSpawns] = flags;
            spe.kind[spe.numSpawns] = kind;
            spe.numSpawns++;
        }
    }

    Q_strncpyz(speDemoMap, cgs.mapname, sizeof(speDemoMap));
    speDemoLoaded = qtrue;

    return (qboolean)(spe.numSpawns > 0);
}

static float SPE_DemoInfoFloat(const char* key, float fallback) {
    const char* v = Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), key);
    float f;

    if (!v || !v[0]) {
        return fallback;
    }

    f = (float)atof(v);
    return (f != 0.0f) ? f : fallback;
}

static void SPE_DemoComputeSet(int kind, int otherTeam, float* probs, const vec3_t* pOrg, const int* pTeam,
                               int numPlayers) {
    struct {
        int index;
        float dist;
    } list[SPE_MAX_CANDIDATES];
    int pickCounts[SPE_MAX_CANDIDATES];
    float ratio = SPE_DemoInfoFloat("g_spawnRandomRatio", 0.5f);
    float enemyRatio = SPE_DemoInfoFloat("g_enemyTeamRespawnRatio", 1.5f);
    int minDistance = (int)SPE_DemoInfoFloat("g_spawnMinDistance", 64.0f);
    float threshold;
    float nearest;
    float weight;
    float dist;
    int numSpots = 0;
    int numCandidates = 3;
    int count = 0;
    int i;
    int k;
    int r;

    if (ratio < 0.1f) {
        ratio = 0.1f;
    } else if (ratio > 1.0f) {
        ratio = 1.0f;
    }

    for (i = 0; i < spe.numSpawns && count < SPE_MAX_CANDIDATES; i++) {
        if (speDemoKind[i] != kind) {
            continue;
        }
        if (speDemoFlags[i] & 2) {
            continue;
        }

        numSpots++;
        numCandidates = (int)ceil(numSpots * ratio);
        if (numCandidates > SPE_MAX_CANDIDATES) {
            numCandidates = SPE_MAX_CANDIDATES;
        } else if (numCandidates < 3) {
            numCandidates = 3;
        }

        threshold = (count >= numCandidates && count >= 5) ? list[count - 1].dist : 0.0f;

        nearest = -1.0f;
        for (k = 0; k < numPlayers; k++) {
            weight = 1.0f;
            if (otherTeam && pTeam[k] == otherTeam) {
                if (enemyRatio == 0.0f) {
                    continue;
                }
                weight = enemyRatio;
            }

            dist = (float)fabs(spe.spawns[i].origin[0] - pOrg[k][0]);
            if ((float)fabs(spe.spawns[i].origin[1] - pOrg[k][1]) > dist) {
                dist = (float)fabs(spe.spawns[i].origin[1] - pOrg[k][1]);
            }
            if ((float)fabs(spe.spawns[i].origin[2] - pOrg[k][2]) > dist) {
                dist = (float)fabs(spe.spawns[i].origin[2] - pOrg[k][2]);
            }
            dist *= weight;

            if (nearest == -1.0f || dist < nearest) {
                nearest = dist;
                if (threshold != 0.0f && dist <= threshold) {
                    break;
                }
            }
        }

        if (nearest > threshold) {
            for (k = count; k > 0 && list[k - 1].dist < nearest; k--) {
                list[k] = list[k - 1];
            }
            list[k].index = i;
            list[k].dist = nearest;
            count++;
        }
    }

    if (!count) {
        if (!numSpots) {
            return;
        }
        for (i = 0; i < spe.numSpawns; i++) {
            if (speDemoKind[i] == kind && !(speDemoFlags[i] & 2)) {
                probs[i] = 1.0f / (float)numSpots;
            }
        }
        return;
    }

    if (numCandidates > count) {
        numCandidates = count;
    }

    while (numCandidates > 0 && list[numCandidates - 1].dist < (float)minDistance) {
        numCandidates--;
    }
    if (!numCandidates) {
        numCandidates = 1;
    }

    memset(pickCounts, 0, sizeof(pickCounts));
    for (r = 0; r < 0x8000; r++) {
        int pick = (int)((r / 32767.0) * numCandidates);

        if (pick >= count) {
            pick = count - 1;
        }
        if (pick < 0) {
            pick = 0;
        }
        pickCounts[pick]++;
    }

    for (i = 0; i < numCandidates; i++) {
        probs[list[i].index] = pickCounts[i] / 32768.0f;
    }
}

static int SPE_DemoPlayers(vec3_t* org, int* team, int max) {
    int i;
    int n = 0;

    for (i = 0; i < MAX_CLIENTS && n < max; i++) {
        centity_t* cent = &cg_entities[i];
        entityState_t* es = &cent->currentState;

        if (!cgs.clientinfo[i].infoValid || cgs.clientinfo[i].team == TEAM_SPECTATOR) {
            continue;
        }
        if (es->eType != ET_PLAYER || (es->eFlags & EF_DEAD)) {
            continue;
        }

        VectorCopy(cent->lerpOrigin, org[n]);
        team[n] = cgs.clientinfo[i].team;
        n++;
    }

    return n;
}

static qboolean SPE_DemoHasKind(int kind) {
    int i;

    for (i = 0; i < spe.numSpawns; i++) {
        if (spe.kind[i] == kind) {
            return qtrue;
        }
    }
    return qfalse;
}

static void SPE_DemoCompute(void) {
    vec3_t org[MAX_CLIENTS];
    int team[MAX_CLIENTS];
    int numPlayers = SPE_DemoPlayers(org, team, MAX_CLIENTS);

    memset(spe.prob, 0, sizeof(spe.prob));

    if (cgs.gametype >= GT_TEAM && cgs.gametype != GT_DOMINATION && SPE_DemoHasKind(SPE_DEMO_RED)) {
        SPE_DemoComputeSet(SPE_DEMO_RED, TEAM_BLUE, spe.prob, org, team, numPlayers);
        SPE_DemoComputeSet(SPE_DEMO_BLUE, TEAM_RED, spe.prob, org, team, numPlayers);
    } else {
        SPE_DemoComputeSet(SPE_DEMO_DM, 0, spe.prob, org, team, numPlayers);
    }
}

typedef struct {
    int index;
    float dist;
} speCand_t;

typedef struct {
    speCand_t list[SPE_MAX_CANDIDATES];
    int count;
    int numCandidates;
    int numSpots;
} speList_t;

static float SPE_RuleRatio(void) {
    float ratio = spe.ruleRatio > 0.0f ? spe.ruleRatio : 0.5f;

    if (ratio < 0.1f) {
        ratio = 0.1f;
    } else if (ratio > 1.0f) {
        ratio = 1.0f;
    }
    return ratio;
}

static void SPE_LoadRules(qboolean demo) {
    if (demo || !spe.rulesKnown) {
        spe.ruleRatio = SPE_DemoInfoFloat("g_spawnRandomRatio", 0.5f);
        spe.ruleMinDist = SPE_DemoInfoFloat("g_spawnMinDistance", 64.0f);
        spe.ruleEnemyRatio = SPE_DemoInfoFloat("g_enemyTeamRespawnRatio", 1.5f);
    }
}

static int SPE_GatherPlayers(vec3_t* org, int* team, int max, int skip) {
    int i;
    int n = 0;

    for (i = 0; i < MAX_CLIENTS && n < max; i++) {
        centity_t* cent = &cg_entities[i];
        entityState_t* es = &cent->currentState;

        if (i == skip) {
            continue;
        }
        if (!cgs.clientinfo[i].infoValid || cgs.clientinfo[i].team == TEAM_SPECTATOR) {
            continue;
        }
        if (es->eType != ET_PLAYER || (es->eFlags & EF_DEAD)) {
            continue;
        }

        VectorCopy(cent->lerpOrigin, org[n]);
        team[n] = cgs.clientinfo[i].team;
        n++;
    }

    return n;
}

static void SPE_BuildCandidates(int kind, int otherTeam, const vec3_t* org, const int* team, int numPlayers,
                                speList_t* out) {
    float ratio = SPE_RuleRatio();
    float enemyRatio = spe.ruleEnemyRatio > 0.0f ? spe.ruleEnemyRatio : 1.5f;
    float threshold;
    float nearest;
    float rawNearest;
    float weight;
    float dist;
    int i;
    int k;

    out->count = 0;
    out->numSpots = 0;
    out->numCandidates = 3;

    for (i = 0; i < spe.numSpawns && out->count < SPE_MAX_CANDIDATES; i++) {
        if (spe.kind[i] != kind) {
            continue;
        }
        if (speDemoLoaded && (speDemoFlags[i] & 2)) {
            continue;
        }

        out->numSpots++;
        out->numCandidates = (int)ceil(out->numSpots * ratio);
        if (out->numCandidates > SPE_MAX_CANDIDATES) {
            out->numCandidates = SPE_MAX_CANDIDATES;
        } else if (out->numCandidates < 3) {
            out->numCandidates = 3;
        }

        threshold = (out->count >= out->numCandidates && out->count >= 5) ? out->list[out->count - 1].dist : 0.0f;

        nearest = -1.0f;
        rawNearest = -1.0f;
        for (k = 0; k < numPlayers; k++) {
            weight = 1.0f;
            if (otherTeam && team[k] == otherTeam) {
                if (enemyRatio == 0.0f) {
                    continue;
                }
                weight = enemyRatio;
            }

            dist = (float)fabs(spe.spawns[i].origin[0] - org[k][0]);
            if ((float)fabs(spe.spawns[i].origin[1] - org[k][1]) > dist) {
                dist = (float)fabs(spe.spawns[i].origin[1] - org[k][1]);
            }
            if ((float)fabs(spe.spawns[i].origin[2] - org[k][2]) > dist) {
                dist = (float)fabs(spe.spawns[i].origin[2] - org[k][2]);
            }

            if (rawNearest < 0.0f || dist < rawNearest) {
                rawNearest = dist;
            }

            dist *= weight;
            if (nearest == -1.0f || dist < nearest) {
                nearest = dist;
                if (threshold != 0.0f && dist <= threshold) {
                    break;
                }
            }
        }

        spe.nearest[i] = rawNearest;

        if (nearest > threshold) {
            for (k = out->count; k > 0 && out->list[k - 1].dist < nearest; k--) {
                out->list[k] = out->list[k - 1];
            }
            out->list[k].index = i;
            out->list[k].dist = nearest;
            out->count++;
        }
    }
}

static void SPE_AssignProbs(const speList_t* in, float* probs, float* sim) {
    int pickCounts[SPE_MAX_CANDIDATES];
    float minDistance = spe.ruleMinDist;
    int numCandidates;
    int count = in->count;
    int i;
    int r;

    if (!count) {
        return;
    }

    numCandidates = in->numCandidates;
    if (numCandidates > count) {
        numCandidates = count;
    }

    while (numCandidates > 0 && in->list[numCandidates - 1].dist < minDistance) {
        numCandidates--;
    }
    if (!numCandidates) {
        numCandidates = 1;
    }

    memset(pickCounts, 0, sizeof(pickCounts));

    if (cg_spawnPeekWeighted.integer) {
        float total = 0.0f;
        float w[SPE_MAX_CANDIDATES];

        for (i = 0; i < numCandidates; i++) {
            float d = in->list[i].dist;

            if (d < 1.0f) {
                d = 1.0f;
            }
            w[i] = d * d;
            total += w[i];
        }

        if (total <= 0.0f) {
            total = 1.0f;
        }

        for (i = 0; i < numCandidates; i++) {
            probs[in->list[i].index] = w[i] / total;
            if (sim) {
                sim[in->list[i].index] = probs[in->list[i].index];
            }
        }
        return;
    }

    for (r = 0; r < 0x8000; r++) {
        int pick = (int)((r / 32767.0) * numCandidates);

        if (pick >= count) {
            pick = count - 1;
        }
        if (pick < 0) {
            pick = 0;
        }
        pickCounts[pick]++;
    }

    for (i = 0; i < numCandidates; i++) {
        probs[in->list[i].index] = pickCounts[i] / 32768.0f;
    }

    if (sim) {
        static int simCounts[SPE_MAX_CANDIDATES];
        int passes = 20000;

        memset(simCounts, 0, sizeof(simCounts));
        for (r = 0; r < passes; r++) {
            int pick = (int)(((rand() & 0x7fff) / 32767.0) * numCandidates);

            if (pick >= count) {
                pick = count - 1;
            }
            if (pick < 0) {
                pick = 0;
            }
            simCounts[pick]++;
        }

        for (i = 0; i < numCandidates; i++) {
            sim[in->list[i].index] = simCounts[i] / (float)passes;
        }
    }
}

static void SPE_UniformFallback(int kind, float* probs, int numSpots) {
    int i;

    if (!numSpots) {
        return;
    }

    for (i = 0; i < spe.numSpawns; i++) {
        if (spe.kind[i] == kind && (!speDemoLoaded || !(speDemoFlags[i] & 2))) {
            probs[i] = 1.0f / (float)numSpots;
            if (cg_spawnPeekSim.integer) {
                spe.sim[i] = probs[i];
            }
        }
    }
}

static void SPE_LocalCompute(qboolean demo) {
    vec3_t org[MAX_CLIENTS];
    int team[MAX_CLIENTS];
    int skip = -1;
    int numPlayers;
    speList_t list;

    if (!demo && cg_spawnPeekSelf.integer && cg.snap) {
        skip = cg.snap->ps.clientNum;
    }

    SPE_LoadRules(demo);

    numPlayers = SPE_GatherPlayers(org, team, MAX_CLIENTS, skip);

    memset(spe.prob, 0, sizeof(spe.prob));
    memset(spe.sim, 0, sizeof(spe.sim));
    memset(spe.nearest, 0, sizeof(spe.nearest));

    if (cgs.gametype >= GT_TEAM && cgs.gametype != GT_DOMINATION && SPE_DemoHasKind(SPE_DEMO_RED) &&
        SPE_DemoHasKind(SPE_DEMO_BLUE)) {
        SPE_BuildCandidates(SPE_DEMO_RED, TEAM_BLUE, org, team, numPlayers, &list);
        if (!list.count && list.numSpots) {
            SPE_UniformFallback(SPE_DEMO_RED, spe.prob, list.numSpots);
        } else {
            SPE_AssignProbs(&list, spe.prob, cg_spawnPeekSim.integer ? spe.sim : NULL);
        }

        SPE_BuildCandidates(SPE_DEMO_BLUE, TEAM_RED, org, team, numPlayers, &list);
        if (!list.count && list.numSpots) {
            SPE_UniformFallback(SPE_DEMO_BLUE, spe.prob, list.numSpots);
        } else {
            SPE_AssignProbs(&list, spe.prob, cg_spawnPeekSim.integer ? spe.sim : NULL);
        }
    } else {
        SPE_BuildCandidates(SPE_DEMO_DM, 0, org, team, numPlayers, &list);
        if (!list.count && list.numSpots) {
            SPE_UniformFallback(SPE_DEMO_DM, spe.prob, list.numSpots);
        } else {
            SPE_AssignProbs(&list, spe.prob, cg_spawnPeekSim.integer ? spe.sim : NULL);
        }
    }
}

static void SPE_DemoItems(void) {
    int i;
    int n = 0;

    for (i = 0; i < MAX_GENTITIES && n < SPE_MAX_ITEMS; i++) {
        centity_t* cent = &cg_entities[i];
        entityState_t* es = &cent->currentState;
        int ms;

        if (es->eType != ET_ITEM || es->modelindex <= 0) {
            continue;
        }
        if (es->time2 <= 0) {
            continue;
        }

        ms = es->time - cg.time;
        if (ms <= 0) {
            continue;
        }

        VectorCopy(es->pos.trBase, spe.items[n].origin);
        spe.items[n].item = es->modelindex;
        spe.itemTime[n] = ms;
        n++;
    }

    spe.numItems = n;
}

static qboolean SPE_IsLocalGame(void) {
    return trap_Cvar_VariableValue("com_sv_running") != 0.0f;
}

static qboolean SPE_CheatsAllowed(void) {
    return trap_Cvar_VariableValue("sv_cheats") != 0.0f;
}

static qboolean SPE_OverlayAllowed(void) {
    if (SPE_IsSpectator()) {
        return qtrue;
    }
    return SPE_CheatsAllowed();
}

static qboolean SPE_IsSpectator(void) {
    int me;

    if (cg.demoPlayback) {
        return qtrue;
    }
    if (!cg.snap) {
        return qfalse;
    }
    if (cg.snap->ps.pm_type == PM_SPECTATOR || cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR) {
        return qtrue;
    }

    me = cg.snap->ps.clientNum;
    if (me >= 0 && me < MAX_CLIENTS && cgs.clientinfo[me].infoValid && cgs.clientinfo[me].team == TEAM_SPECTATOR) {
        return qtrue;
    }

    return qfalse;
}

static void SPE_FeedItems(void) {
    int i;

    for (i = 0; i < spe.numItems; i++) {
        spe.itemTime[i] = spe.itemEnd[i] > cg.time ? spe.itemEnd[i] - cg.time : 0;
    }
}

void CG_SpawnPeekFrame(void) {
    if (!cg.snap) {
        return;
    }

    if (cg.demoPlayback) {
        spe.wasDemo = qtrue;
        if (!SPE_Enabled()) {
            spe.haveGeom = qfalse;
            speDemoLoaded = qfalse;
            Q_strncpyz(speDemoMap, "", sizeof(speDemoMap));
            return;
        }

        if (SPE_DemoLoad()) {
            SPE_LocalCompute(qtrue);
            SPE_DemoItems();
            spe.haveGeom = qtrue;
        }
        return;
    }

    if (spe.wasDemo) {
        spe.wasDemo = qfalse;
        speDemoLoaded = qfalse;
        Q_strncpyz(speDemoMap, "", sizeof(speDemoMap));
        spe.haveGeom = qfalse;
    }

    if (!SPE_Enabled()) {
        if (spe.requested) {
            trap_SendClientCommand("spawnpeek 0");
            spe.requested = qfalse;
        }
        return;
    }

    if (!SPE_OverlayAllowed()) {
        if (spe.requested || spe.wasFeeding) {
            trap_SendClientCommand("spawnpeek 0");
        }
        spe.requested = qfalse;
        spe.wasFeeding = qfalse;
        spe.haveGeom = qfalse;
        spe.numSpawns = 0;
        spe.numItems = 0;
        memset(spe.prob, 0, sizeof(spe.prob));
        memset(spe.sim, 0, sizeof(spe.sim));
        memset(spe.nearest, 0, sizeof(spe.nearest));
        memset(spe.itemTime, 0, sizeof(spe.itemTime));
        memset(spe.itemEnd, 0, sizeof(spe.itemEnd));
        speDemoLoaded = qfalse;
        Q_strncpyz(speDemoMap, "", sizeof(speDemoMap));
        return;
    }

    if (!spe.haveGeom && cg.time - spe.requestTime > SPE_REQUEST_RETRY) {
        if (!spe.requested) {
            spe.firstRequestTime = cg.time;
        }
        trap_SendClientCommand("spawnpeek 1");
        spe.requested = qtrue;
        spe.requestTime = cg.time;
    }

    if (!spe.haveGeom && cg.time - spe.firstRequestTime > 3000 && SPE_DemoLoad()) {
        spe.rulesKnown = qfalse;
        spe.haveGeom = qtrue;
    }

    if (spe.haveGeom) {
        SPE_LocalCompute(qfalse);
        if (!spe.wasFeeding) {
            SPE_DemoItems();
        } else {
            SPE_FeedItems();
        }
    }
}

static void SPE_DrawHeat(void) {
    static qhandle_t shader;
    static qboolean tried;
    polyVert_t verts[24];
    int i;
    int ring;
    int k;

    if (!cg_spawnPeekHeat.integer) {
        return;
    }
    if (!tried) {
        tried = qtrue;
        shader = trap_R_RegisterShaderNoMip("spawnpeek_heat");
    }
    if (!shader) {
        return;
    }

    for (i = 0; i < spe.numSpawns; i++) {
        float p = spe.prob[i];
        float radius;
        float cx;
        float cy;
        float cz;

        if (p <= 0.0f) {
            continue;
        }

        radius = 150.0f * SPE_Scale();
        cx = spe.spawns[i].origin[0];
        cy = spe.spawns[i].origin[1];
        cz = spe.spawns[i].origin[2] + 1.0f;

        for (ring = 0; ring < 3; ring++) {
            float rr = radius * (1.0f - ring * 0.32f);
            float a = 0.16f + ring * 0.10f + p * 0.45f;
            byte cr = (byte)(60.0f + 195.0f * p);
            byte cgn = (byte)(180.0f + 75.0f * p);
            byte cb = 60;
            byte ca = (byte)(a * 255.0f);

            if (ca > 160) {
                ca = 160;
            }

            for (k = 0; k < 24; k++) {
                float ang = (float)(23 - k) * (2.0f * (float)M_PI / 24.0f);

                verts[k].xyz[0] = cx + (float)cos(ang) * rr;
                verts[k].xyz[1] = cy + (float)sin(ang) * rr;
                verts[k].xyz[2] = cz;
                verts[k].st[0] = 0.0f;
                verts[k].st[1] = 0.0f;
                verts[k].modulate[0] = cr;
                verts[k].modulate[1] = cgn;
                verts[k].modulate[2] = cb;
                verts[k].modulate[3] = ca;
            }

            trap_R_AddPolyToScene(shader, 24, verts);
        }
    }
}

static void SPE_DrawPanel(void) {
    int order[SPE_MAX_SPAWNS];
    int n = 0;
    int i;
    int j;
    int rows;
    float x = 10.0f;
    float y = 46.0f;
    float w = 250.0f;
    float lineH = 9.0f;
    float scale = 0.16f;
    vec4_t bg = {0.0f, 0.0f, 0.0f, 0.55f};
    vec4_t title = {0.55f, 0.78f, 1.0f, 0.95f};
    vec4_t white = {1.0f, 1.0f, 1.0f, 0.95f};
    vec4_t dim = {0.70f, 0.78f, 0.90f, 0.85f};
    char text[128];

    if (!cg_spawnPeekPanel.integer && !cg_spawnPeekSim.integer) {
        return;
    }

    for (i = 0; i < spe.numSpawns; i++) {
        if (spe.prob[i] > 0.0f) {
            order[n++] = i;
        }
    }

    for (i = 0; i < n; i++) {
        for (j = i + 1; j < n; j++) {
            if (spe.prob[order[j]] > spe.prob[order[i]]) {
                int tmp = order[i];

                order[i] = order[j];
                order[j] = tmp;
            }
        }
    }

    rows = (n < 10) ? n : 10;

    CG_FillRect(x - 4.0f, y - 4.0f, w, (float)(rows + 2) * lineH + 12.0f, bg);

    Com_sprintf(text, sizeof(text), "spawn analyser: %s, %s%s",
                cg_spawnPeekSelf.integer && !cg.demoPlayback ? "you dead" : "all players",
                cg_spawnPeekWeighted.integer ? "weighted" : "exact", cg_spawnPeekSim.integer ? "  (sim)" : "");
    CG_Text_Paint(x, y, scale, title, text, 0, 0, ITEM_TEXTSTYLE_SHADOWED);
    y += lineH + 2.0f;

    Com_sprintf(text, sizeof(text), "  %-14s %6s %5s", "chance", "dist", "sim");
    CG_Text_Paint(x, y, scale, dim, text, 0, 0, ITEM_TEXTSTYLE_SHADOWED);
    y += lineH;

    if (!rows) {
        CG_Text_Paint(x, y, scale, dim, "no candidate spawn points", 0, 0, ITEM_TEXTSTYLE_SHADOWED);
        return;
    }

    for (i = 0; i < rows; i++) {
        int idx = order[i];

        if (cg_spawnPeekSim.integer && spe.sim[idx] > 0.0f) {
            Com_sprintf(text, sizeof(text), "%2d %5.1f%%  d=%4d  %5.1f%%", i + 1, spe.prob[idx] * 100.0f,
                        (int)spe.nearest[idx], spe.sim[idx] * 100.0f);
        } else {
            Com_sprintf(text, sizeof(text), "%2d %5.1f%%  d=%4d", i + 1, spe.prob[idx] * 100.0f, (int)spe.nearest[idx]);
        }

        CG_Text_Paint(x, y, scale, i == 0 ? white : dim, text, 0, 0, ITEM_TEXTSTYLE_SHADOWED);
        y += lineH;
    }
}

void CG_SpawnPeekAddEntities(void) {
    vec3_t angles;
    vec4_t color;
    byte ghostRGBA[4];
    byte itemRGBA[4];
    int i;
    if (!SPE_Enabled() || !spe.haveGeom || !cg.snap) {
        return;
    }

    if (!SPE_OverlayAllowed()) {
        return;
    }

    if (!speekGhostShader && !speekGhostShaderTried) {
        speekGhostShaderTried = qtrue;
        speekGhostShader = trap_R_RegisterShaderNoMip("spawnpeek_ghost");
    }

    if (cg_spawnPeekSpawns.integer) {
        SPE_EnsureGhostModels();

        for (i = 0; i < spe.numSpawns; i++) {
            vec3_t point;

            if (spe.prob[i] > 0.0f) {
                ghostRGBA[0] = 40;
                ghostRGBA[1] = 255;
                ghostRGBA[2] = 40;
            } else {
                ghostRGBA[0] = 255;
                ghostRGBA[1] = 40;
                ghostRGBA[2] = 40;
            }
            ghostRGBA[3] = 190;

            SPE_ProbColor(spe.prob[i], color);
            angles[0] = 0.0f;
            angles[1] = (float)((cg.time / 12 + i * 47) % 360);
            angles[2] = 0.0f;

            SPE_AddModel(speekGhost.legs, speekGhost.legsSkin, speekGhostShader, ghostRGBA, spe.spawns[i].origin,
                         angles, SPE_Scale(), speekGhost.legsFrame);
            SPE_AddModel(speekGhost.torso, speekGhost.torsoSkin, speekGhostShader, ghostRGBA, spe.spawns[i].origin,
                         angles, SPE_Scale(), speekGhost.torsoFrame);
            SPE_AddModel(speekGhost.head, speekGhost.headSkin, speekGhostShader, ghostRGBA, spe.spawns[i].origin,
                         angles, SPE_Scale(), 0);

            VectorCopy(spe.spawns[i].origin, point);
            point[2] += 4.0f * SPE_Scale();
            color[3] = 0.70f;
            SPE_AddSprite(point, color, 5.0f * SPE_Scale());
        }
    }

    if (cg_spawnPeekItems.integer) {
        angles[0] = 0.0f;
        angles[2] = 0.0f;

        for (i = 0; i < spe.numItems; i++) {
            int itemNum = spe.items[i].item;

            if (spe.itemTime[i] <= 0) {
                continue;
            }
            if (itemNum <= 0 || itemNum >= bg_numItems) {
                continue;
            }

            if (!cg_items[itemNum].registered) {
                CG_RegisterItemVisuals(itemNum);
            }

            angles[1] = (float)((cg.time / 8 + i * 31) % 360);
            itemRGBA[0] = 170;
            itemRGBA[1] = 200;
            itemRGBA[2] = 255;
            itemRGBA[3] = 38;
            SPE_AddModel(cg_items[itemNum].models[0], 0, speekGhostShader, itemRGBA, spe.items[i].origin, angles,
                         SPE_Scale(), 0);
        }
    }

    SPE_DrawHeat();
}

static qboolean SPE_PointVisible(const vec3_t point) {
    trace_t trace;

    CG_Trace(&trace, cg.refdef.vieworg, NULL, NULL, point, cg.snap ? cg.snap->ps.clientNum : 0, MASK_SOLID);

    return (qboolean)(trace.fraction >= 0.995f);
}

static void SPE_DrawWorldLabel(const vec3_t origin, float height, const char* text, float scale,
                               const vec4_t colorIn) {
    vec3_t point;
    vec3_t screen;
    vec4_t color;
    qboolean bodyVisible;
    float alpha;
    float x;
    float y;
    float w;
    float th;

    VectorCopy(origin, point);
    point[2] += height;
    if (!SPE_WorldToScreen(point, screen)) {
        return;
    }
    VectorCopy(origin, point);
    point[2] += height * 0.45f;
    bodyVisible = SPE_PointVisible(point);

    if (!bodyVisible && !cg_spawnPeekThroughWalls.integer) {
        return;
    }
    if (screen[0] < -48.0f || screen[0] > 688.0f || screen[1] < -32.0f || screen[1] > 520.0f) {
        return;
    }

    alpha = bodyVisible ? 1.0f : 0.5f;
    if (screen[2] > 1024.0f) {
        alpha *= 1.0f - (screen[2] - 1024.0f) / 2048.0f;
    }
    if (alpha <= 0.05f) {
        return;
    }

    Vector4Copy(colorIn, color);
    color[3] *= alpha;

    w = (float)CG_Text_Width(text, scale, 0);
    th = (float)CG_Text_Height(text, scale, 0);
    x = (float)(int)(screen[0] - w * 0.5f);
    y = (float)(int)(screen[1] - th - 3.0f);

    CG_FillRect(x + w * 0.5f, y + th + 1.0f, 1.0f, 3.0f, color);
    CG_Text_Paint(x, y, scale, color, text, 0, 0, ITEM_TEXTSTYLE_SHADOWED);
}

void CG_SpawnPeekDraw2D(void) {
    char text[32];
    vec4_t color;
    int i;

    if (!SPE_Enabled() || !spe.haveGeom || !cg.snap) {
        return;
    }

    if (!SPE_OverlayAllowed()) {
        return;
    }

    if (cg_spawnPeekSpawns.integer) {
        for (i = 0; i < spe.numSpawns; i++) {
            SPE_ProbColor(spe.prob[i], color);
            Com_sprintf(text, sizeof(text), "%d%%", (int)(spe.prob[i] * 100.0f + 0.5f));

            SPE_DrawWorldLabel(spe.spawns[i].origin, 50.0f * SPE_Scale() + 3.0f, text, 0.22f, color);
        }
    }

    if (cg_spawnPeekItems.integer) {
        for (i = 0; i < spe.numItems; i++) {
            int ms = spe.itemTime[i];

            if (ms <= 0) {
                continue;
            }

            color[0] = 0.75f;
            color[1] = 0.90f;
            color[2] = 1.00f;
            color[3] = 1.0f;

            Com_sprintf(text, sizeof(text), "%d.%d", ms / 1000, (ms % 1000) / 100);
            SPE_DrawWorldLabel(spe.items[i].origin, 16.0f * SPE_Scale() + 6.0f, text, 0.20f, color);
        }
    }

    SPE_DrawPanel();
}
