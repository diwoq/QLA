// Q3A client-side weapon prediction, adapted from OSP2-BE cg_unlagged.c.
// Projectile and hit feedback only. Never change player velocity or movement traces.
#include "cg_local.h"
#include <stdlib.h>

#define MAX_BOLTS 32
#define MAX_HITS 16
#define MAX_RAIL_TARGETS 4

typedef struct {
    int flags, prestep, speed[WP_NUM_WEAPONS], clock, limit;
    int seed, damage[WP_NUM_WEAPONS], width[WP_NUM_WEAPONS], back, ahead;
    float muzzle[2], spread[2], quad, radius, height;
} weaponConfig_t;

typedef struct {
    int sequence, time, weapon, viewheight, duck, client;
    vec3_t origin, angles;
    float quad;
    qboolean valid;
} fireCmd_t;

typedef struct {
    int time, solid;
    vec3_t origin;
} shotPose_t;

typedef struct {
    int expires, weapon;
    trajectory_t pos;
    vec3_t last;
    qboolean exploded;
} bolt_t;

typedef struct {
    int expires, damage;
    qboolean sound, plum;
} hit_t;

typedef struct {
    int weapon, expires;
    vec3_t point;
} impact_t;

static weaponConfig_t cfg;
static struct {
    fireCmd_t commands[MAX_PS_EVENTS];
    shotPose_t poses[MAX_CLIENTS];
    bolt_t bolts[MAX_BOLTS];
    struct { int time, shift; qboolean hidden; } handoff[MAX_GENTITIES];
    hit_t hits[MAX_HITS];
    impact_t impacts[64];
    unsigned nextHit, nextImpact;
    int tick, candidate, snapTime;
} pred;

vmCvar_t cg_predictMissiles, cg_predictHitscan;

void CG_Q3AResetWeaponPrediction(void) {
    memset(&pred, 0, sizeof(pred));
}

static float Number(const char* info, const char* key, float fallback, float low, float high) {
    const char* s = Info_ValueForKey(info, key);
    char* end;
    double v = strtod(s, &end);
    return end != s && !*end && v >= low && v <= high ? (float)v : fallback;
}

void CG_Q3AParseWeaponPrediction(void) {
    const char* info = cgs.gameState.stringData + cgs.gameState.stringOffsets[Q3A_CS_PREDICT];
    const char* box = cgs.gameState.stringData + cgs.gameState.stringOffsets[Q3A_CS_HITBOX];
    weaponConfig_t c;
    char mode[8];
    float radius, height;
    char extra;

    memset(&c, 0, sizeof(c));
    if (!Q_stricmp(Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), "gamename"), "unfreeze")) {
        info = box = "";
    }
    if (sscanf(box, "%7s %f %f %c", mode, &radius, &height, &extra) == 3 &&
        (!strcmp(mode, "1") || !strcmp(mode, "2")) &&
        radius > 0 && radius <= 256 && height > 0 && height <= 512) {
        c.radius = MAX(1.0f, radius);
        c.height = MAX(1.0f, height);
    }
    c.muzzle[0] = c.muzzle[1] = 14;
    if (*info == '\\') {
        c.flags = (int)Number(info, "pr", 0, 0, 255) & 3;
        c.prestep = (int)Number(info, "pre", 0, -1000, 1000);
        c.speed[WP_ROCKET_LAUNCHER] = (int)Number(info, "rl", 900, 0, 100000);
        c.speed[WP_PLASMAGUN] = (int)Number(info, "pg", 2000, 0, 100000);
        c.speed[WP_BFG] = (int)Number(info, "bfg", 2000, 0, 100000);
        c.clock = (int)Number(info, "mc", 0, 0, 1);
        c.limit = (int)Number(info, "ml", 0, 0, 10000);
        c.muzzle[0] = Number(info, "mz", 14, -256, 256);
        c.muzzle[1] = Number(info, "mzd", c.muzzle[0], -256, 256);
        c.quad = Number(info, "qd", 3, 0, 100);
        c.seed = (int)Number(info, "seed", 0, 0, 255);
        c.damage[WP_MACHINEGUN] = (int)Number(info, "mg", 7, 0, 10000);
        c.damage[WP_SHOTGUN] = (int)Number(info, "sg", -1, 0, 10000);
        c.damage[WP_LIGHTNING] = (int)Number(info, "lg", 8, 0, 10000);
        c.damage[WP_RAILGUN] = (int)Number(info, "rg", 100, 0, 10000);
        c.spread[0] = Number(info, "mgs", 200, 0, 10000);
        c.spread[1] = Number(info, "mgsd", c.spread[0], 0, 10000);
        c.width[WP_LIGHTNING] = (int)Number(info, "lgh", 0, 0, 256);
        c.width[WP_RAILGUN] = (int)Number(info, "rgh", 0, 0, 256);
        c.back = (int)Number(info, "hb", 0, 0, 1000);
        c.ahead = (int)Number(info, "hn", 0, 0, 1000);
    } else if (*info) {
        int enabled, pre, rl, pg, bfg, fromPos;
        int n = sscanf(info, "%d %d %d %d %d %d %c", &enabled, &pre, &rl, &pg, &bfg, &fromPos, &extra);
        if ((n == 5 || n == 6) && enabled && pre >= -1000 && pre <= 1000 &&
            rl >= 0 && rl <= 100000 && pg >= 0 && pg <= 100000 && bfg >= 0 && bfg <= 100000) {
            c.flags = 1;
            c.clock = n == 6;
            c.prestep = pre;
            c.speed[WP_ROCKET_LAUNCHER] = rl;
            c.speed[WP_PLASMAGUN] = pg;
            c.speed[WP_BFG] = bfg;
        }
    }
    // Empty outside cgame_q3a. Publish zero even on the first vanilla snapshot.
    trap_Cvar_Set("cg_q3aPredictionFlags", va("%d", c.flags));
    if (memcmp(&cfg, &c, sizeof(c))) {
        cfg = c;
        CG_Q3AResetWeaponPrediction();
    }
}

static qboolean LocalPlayer(void) {
    return cg.snap && !cg.demoPlayback && !cg_nopredict.integer && !cgs.q3aSynchronousClients &&
           !cg.intermissionStarted && !(cg.snap->ps.pm_flags & PMF_FOLLOW) &&
           cg.snap->ps.pm_type == PM_NORMAL && cg.snap->ps.persistant[PERS_TEAM] != TEAM_SPECTATOR;
}

static qboolean PredictHitscan(void) {
    return (cfg.flags & 2) && cg_predictHitscan.integer && LocalPlayer();
}

static qboolean PredictBolts(void) {
    return (cfg.flags & 1) && cg_predictMissiles.integer && LocalPlayer();
}

static int Ping(void) {
    return MAX(0, MIN(999, cg.snap->ping));
}

static int Tick(void) {
    if (cg.nextSnap && cg.nextSnap->serverTime != pred.snapTime) {
        int dt = cg.nextSnap->serverTime - cg.snap->serverTime;
        pred.snapTime = cg.nextSnap->serverTime;
        if (dt > 0 && dt <= 200) {
            if (pred.candidate == dt) pred.tick = dt;
            pred.candidate = dt;
        }
    }
    return pred.tick ? pred.tick : (pred.candidate ? pred.candidate : 50);
}

// The player fired at the poses drawn on the preceding frame. Interpolate each
// packed solid component independently so a crouch cannot carry into another axis.
void CG_Q3ASaveShotPoses(void) {
    int i, k;
    float f = MAX(0.0f, MIN(1.0f, cg.frameInterpolation));
    if (!PredictHitscan()) return;
    for (i = 0; i < cg.snap->numEntities; i++) {
        int id = cg.snap->entities[i].number;
        centity_t* cent;
        shotPose_t* pose;
        int a, b;
        if (id < 0 || id >= MAX_CLIENTS) continue;
        cent = &cg_entities[id];
        a = cent->currentState.solid;
        b = cent->nextState.solid;
        if (!cent->currentValid || cent->currentState.eType != ET_PLAYER || !a || a == SOLID_BMODEL ||
            (cent->currentState.eFlags & EF_DEAD)) continue;
        pose = &pred.poses[id];
        VectorCopy(cent->lerpOrigin, pose->origin);
        pose->time = cg.time;
        pose->solid = a;
        if (cent->interpolate && cg.nextSnap && b && b != SOLID_BMODEL && a != b) {
            pose->solid = 0;
            for (k = 0; k < 24; k += 8) {
                int lo = (a >> k) & 255, hi = (b >> k) & 255;
                pose->solid |= (int)(lo + f * (hi - lo)) << k;
            }
        }
    }
}

// Read saved poses without mutating centities or the movement collision list.
void CG_Q3AShotBounds(const centity_t* cent, vec3_t origin, vec3_t mins, vec3_t maxs, qboolean predicted) {
    int k, id = cent->currentState.number;
    const shotPose_t* pose = &pred.poses[id];
    if (predicted && pose->solid && pose->time == cg.oldTime && cent->currentValid) {
        int s = pose->solid;
        VectorCopy(pose->origin, origin);
        VectorSet(mins, -(s & 255), -(s & 255), -((s >> 8) & 255));
        VectorSet(maxs, s & 255, s & 255, ((s >> 16) & 255) - 32);
    }
    if (cfg.radius) {
        float h = cfg.height;
        if (maxs[2] < 32) h *= (maxs[2] - mins[2]) / (32 - mins[2]);
        mins[0] = mins[1] = -cfg.radius;
        maxs[0] = maxs[1] = cfg.radius;
        maxs[2] = mins[2] + MAX(1.0f, h);
    }
    if (predicted) {
        for (k = 0; k < 3; k++) {
            float v = cent->currentState.pos.trDelta[k] * 0.001f;
            mins[k] += MIN(-v * cfg.back, v * cfg.ahead);
            maxs[k] += MAX(-v * cfg.back, v * cfg.ahead);
        }
    }
}

// CS 911 modes 1/2: intersect the horizontal disk and vertical slab. The
// regular transformed box trace remains the broad phase and handles walls.
qboolean CG_Q3ARefineShot(trace_t* tr, const vec3_t start, const vec3_t end, const vec3_t origin,
                          const vec3_t mins, const vec3_t maxs, float width) {
    vec3_t d, p;
    double a, b, c, disc;
    float enter = 0, leave = 1, r, lo, hi;
    if (!cfg.radius) return qtrue;
    VectorSubtract(end, start, d);
    VectorSubtract(start, origin, p);
    r = cfg.radius + width;
    lo = mins[2] - width;
    hi = maxs[2] + width;
    a = (double)d[0]*d[0] + (double)d[1]*d[1];
    b = (double)p[0]*d[0] + (double)p[1]*d[1];
    c = (double)p[0]*p[0] + (double)p[1]*p[1] - r*r;
    if (a > 0) {
        disc = b*b - a*c;
        if (disc < 0) return qfalse;
        disc = sqrt(disc);
        enter = MAX(enter, (-b - disc) / a);
        leave = MIN(leave, (-b + disc) / a);
    } else if (c > 0) return qfalse;
    if (d[2]) {
        float z1 = (lo - p[2]) / d[2], z2 = (hi - p[2]) / d[2];
        enter = MAX(enter, MIN(z1, z2));
        leave = MIN(leave, MAX(z1, z2));
    } else if (p[2] < lo || p[2] > hi) return qfalse;
    if (enter > leave) return qfalse;
    if (enter > 0) {
        float z = p[2] + enter * d[2];
        if (fabsf(z - lo) < 0.001f || fabsf(z - hi) < 0.001f) {
            VectorSet(tr->plane.normal, 0, 0, d[2] > 0 ? -1 : 1);
        } else {
            VectorSet(tr->plane.normal, p[0] + enter * d[0], p[1] + enter * d[1], 0);
            VectorNormalize(tr->plane.normal);
        }
    }
    tr->fraction = enter;
    tr->startsolid = enter == 0;
    tr->allsolid = enter == 0 && leave == 1;
    VectorMA(start, enter, d, tr->endpos);
    return qtrue;
}

// Separate queues: a PERS_HITS update and its plum can arrive in either order.
static void Hit(int victim, int weapon, int damage) {
    hit_t* h;
    vec3_t point;
    int team = cg.snap->ps.persistant[PERS_TEAM];
    if (damage <= 0 || victim < 0 || victim >= MAX_CLIENTS || victim == cg.clientNum ||
        !cg_entities[victim].currentValid || cg_entities[victim].currentState.eType != ET_PLAYER ||
        (cg_entities[victim].currentState.eFlags & EF_DEAD) ||
        ((team == TEAM_RED || team == TEAM_BLUE) && team == cgs.clientinfo[victim].team)) return;
    if (cg_entities[victim].currentState.powerups & (1 << PW_BATTLESUIT)) {
        int divisor = ((cgs.q3aPhysics.ospMode & Q3A_OSP_PROMODE) || cgs.gametype == GT_CA) ? 4 : 2;
        damage = MAX(1, damage / divisor);
    }
    h = &pred.hits[pred.nextHit++ % MAX_HITS];
    h->expires = cg.time + Ping() + 150;
    h->damage = damage;
    h->sound = qtrue;
    h->plum = (Com_ParseWeaponStringToMask(cg_damagePlum.string) & (1 << weapon)) != 0;
    CG_Q3AHitSound(damage);
    if (h->plum) {
        const shotPose_t* pose = &pred.poses[victim];
        qboolean saved = pose->solid && pose->time == cg.oldTime;
        int solid = saved ? pose->solid : cg_entities[victim].currentState.solid;
        if (saved) {
            VectorCopy(pose->origin, point);
        } else {
            VectorCopy(cg_entities[victim].lerpOrigin, point);
        }
        point[2] += 2 * (((solid >> 16) & 255) - 32);
        CG_DamagePlum(damage, weapon, point);
    }
}

// As in OSP2-BE, the delta determines how many entries to consume.
// A damage mismatch (e.g. a different pellet count) is not another hit.
qboolean CG_Q3AConfirmHits(int count, qboolean damage, qboolean plum) {
    qboolean confirmed = qfalse;
    unsigned i;
    for (i = 0; i < MAX_HITS && count > 0; i++) {
        hit_t* h = &pred.hits[(pred.nextHit + i) % MAX_HITS];
        if (h->expires < cg.time || !(plum ? h->plum : h->sound)) continue;
        confirmed = qtrue;
        if (plum) h->plum = qfalse;
        else h->sound = qfalse;
        count -= damage ? h->damage : 1;
    }
    return confirmed;
}

static void RememberImpact(int weapon, const vec3_t point) {
    impact_t* fx = &pred.impacts[pred.nextImpact++ % ARRAY_LEN(pred.impacts)];
    fx->expires = cg.time + Ping() + 150;
    fx->weapon = weapon;
    VectorCopy(point, fx->point);
}

qboolean CG_Q3AConsumeImpact(int weapon, int shooter, const vec3_t point) {
    int i, best = -1;
    float nearest = weapon == WP_LIGHTNING ? 64 : 48;
    if (!pred.nextImpact || cg.demoPlayback || (shooter >= 0 && shooter != cg.clientNum)) return qfalse;
    for (i = 0; i < ARRAY_LEN(pred.impacts); i++) {
        impact_t* fx = &pred.impacts[(pred.nextImpact + i) % ARRAY_LEN(pred.impacts)];
        if (!fx->expires || fx->expires < cg.time || fx->weapon != weapon) continue;
        if (shooter >= 0) {
            fx->expires = 0;
            return qtrue;
        }
        // Missile events have no reliable shooter id. Match by weapon and proximity.
        if (Distance(point, fx->point) < nearest) {
            nearest = Distance(point, fx->point);
            best = (int)(fx - pred.impacts);
        }
    }
    if (best < 0) return qfalse;
    pred.impacts[best].expires = 0;
    return qtrue;
}

void CG_Q3ARecordFire(int before, const playerState_t* ps) {
    int i;
    if (ps->eventSequence == before) return;
    for (i = MAX(before, ps->eventSequence - MAX_PS_EVENTS); i < ps->eventSequence; i++) {
        fireCmd_t* cmd = &pred.commands[i & (MAX_PS_EVENTS - 1)];
        cmd->valid = ps->events[i & (MAX_PS_EVENTS - 1)] == EV_FIRE_WEAPON;
        if (!cmd->valid) continue;
        cmd->sequence = i;
        cmd->time = ps->commandTime;
        cmd->client = ps->clientNum;
        cmd->weapon = ps->weapon;
        cmd->duck = !!(ps->pm_flags & PMF_DUCKED);
        cmd->viewheight = ps->viewheight;
        cmd->quad = ps->powerups[PW_QUAD] ? cfg.quad : 1;
        VectorCopy(ps->origin, cmd->origin);
        VectorCopy(ps->viewangles, cmd->angles);
    }
}

static void Launch(const fireCmd_t* cmd, vec3_t start, const vec3_t forward) {
    int i;
    bolt_t* bolt = pred.bolts;
    for (i = 0; i < MAX_BOLTS; i++) {
        if (pred.bolts[i].expires < bolt->expires) bolt = &pred.bolts[i];
    }
    memset(bolt, 0, sizeof(*bolt));
    bolt->expires = cg.time + Ping() + 3 * Tick() + 50;
    bolt->weapon = cmd->weapon;
    bolt->pos.trType = TR_LINEAR;
    bolt->pos.trTime = cmd->time - cfg.prestep;
    VectorMA(start, cfg.muzzle[cmd->duck], forward, bolt->pos.trBase);
    SnapVector(bolt->pos.trBase);
    VectorCopy(bolt->pos.trBase, bolt->last);
    VectorScale(forward, cfg.speed[cmd->weapon], bolt->pos.trDelta);
    SnapVector(bolt->pos.trDelta);
}

static void Rail(const fireCmd_t* cmd, vec3_t start, vec3_t end) {
    trace_t tr;
    int through[MAX_RAIL_TARGETS], n = 0;
    for (;;) {
        CG_Q3AShotTrace(&tr, start, end, cmd->client, WP_RAILGUN, qtrue, through, n);
        if (tr.entityNum >= MAX_CLIENTS || tr.fraction >= 1) break;
        if (n < MAX_RAIL_TARGETS) Hit(tr.entityNum, WP_RAILGUN, (int)(cfg.damage[WP_RAILGUN] * cmd->quad));
        if (n == MAX_RAIL_TARGETS) break;
        through[n++] = tr.entityNum;
    }
    if (cg_predictLocalRailshots.integer) {
        RememberImpact(WP_RAILGUN, tr.endpos);
        CG_RailTrail(&cgs.clientinfo[cmd->client], start, tr.endpos);
        if (tr.fraction < 1 && !(tr.surfaceFlags & SURF_NOIMPACT) && tr.entityNum >= MAX_CLIENTS)
            CG_MissileHitWall(WP_RAILGUN, cmd->client, tr.endpos, tr.plane.normal, IMPACTSOUND_DEFAULT);
    }
}

// OSP2-BE DoubleShoot. Use the firing command clock when available so two
// legitimate shots processed in one render frame can both pass the guard.
qboolean CG_Q3AAllowFire(int weapon, int sequence) {
    const fireCmd_t* cmd = &pred.commands[sequence & (MAX_PS_EVENTS - 1)];
    int when = cg.time, interval;

    if (!LocalPlayer()) return qtrue;
    if (sequence >= 0 && cmd->valid && cmd->sequence == sequence && cmd->client == cg.clientNum) {
        when = cmd->time;
        weapon = cmd->weapon;
    }
    switch (weapon) {
        case WP_GAUNTLET:
        case WP_GRAPPLING_HOOK: interval = 360; break;
        case WP_MACHINEGUN:
            interval = !Q_stricmp(Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), "gamename"), "unfreeze") ? 70 : 90;
            break;
        case WP_SHOTGUN: interval = 900; break;
        case WP_GRENADE_LAUNCHER:
            interval = cgs.q3aPhysics.osp && (cgs.q3aPhysics.ospMode & Q3A_OSP_PROMODE) &&
                       !(cgs.q3aPhysics.ospMode & Q3A_OSP_CPMA) ? 600 : 700;
            break;
        case WP_ROCKET_LAUNCHER: interval = 700; break;
        case WP_LIGHTNING: interval = 45; break;
        case WP_RAILGUN: interval = 200; break;
        case WP_PLASMAGUN: interval = 90; break;
        case WP_BFG: interval = 180; break;
        default: return qtrue;
    }
    if (cg.q3aShotWeapon == weapon && cg.time >= cg.q3aShotFrame &&
        when - cg.q3aShotTime < cg.q3aShotInterval) {
        return qfalse;
    }
    cg.q3aShotWeapon = weapon;
    cg.q3aShotTime = when;
    cg.q3aShotFrame = cg.time;
    cg.q3aShotInterval = cg.predictedPlayerState.powerups[PW_HASTE] ? (int)(interval / 1.3f) : interval;
    return qtrue;
}

void CG_Q3APredictFire(int sequence) {
    fireCmd_t* cmd = &pred.commands[sequence & (MAX_PS_EVENTS - 1)];
    int wp = cmd->weapon, seed = cmd->time & 255;
    vec3_t forward, right, up, start, end;
    trace_t tr;
    qboolean osp, flesh;
    if (!cmd->valid || cmd->sequence != sequence || cmd->client != cg.clientNum || !LocalPlayer() ||
        wp <= WP_NONE || wp >= WP_NUM_WEAPONS) return;
    cmd->valid = qfalse;
    AngleVectors(cmd->angles, forward, right, up);
    VectorCopy(cmd->origin, start);
    if (cfg.speed[wp] && PredictBolts()) {
        start[2] += cmd->viewheight;
        Launch(cmd, start, forward);
        return;
    }
    if (!PredictHitscan() || (cgs.gametype == GT_CA && cg.warmup)) return;
    if (wp != WP_LIGHTNING && wp != WP_RAILGUN &&
        !(wp == WP_MACHINEGUN && cfg.seed) &&
        !(wp == WP_SHOTGUN && (cfg.seed || (cgs.q3aPhysics.ospMode & Q3A_OSP_CPMA)))) return;

    osp = cgs.gameState.stringData[cgs.gameState.stringOffsets[Q3A_CS_OSP_MODE]] &&
          !cgs.q3aPhysics.movementLock;
    if (osp) {
        SnapVector(start);
    }
    start[2] += cmd->viewheight;
    if (osp) {
        VectorMA(start, cfg.muzzle[cmd->duck], forward, start);
        SnapVector(start);
    }
    if (wp == WP_SHOTGUN) {
        int i, damage[MAX_CLIENTS] = {0};
        int base = cfg.damage[wp];
        if (base < 0) base = (cgs.q3aPhysics.ospMode & (Q3A_OSP_PROMODE | Q3A_OSP_CQ3 | Q3A_OSP_CPMA)) ? 6 : 10;
        SnapVector(start);
        VectorScale(forward, 4096, end);
        SnapVector(end);
        CG_Q3APredictShotgun(start, end, seed, cmd->client, damage);
        RememberImpact(wp, start);
        for (i = 0; i < MAX_CLIENTS; i++) {
            if (damage[i]) Hit(i, wp, damage[i] * (int)(base * cmd->quad));
        }
        return;
    }
    if (wp == WP_MACHINEGUN) {
        float spread = cfg.spread[cmd->duck] * 16;
        float angle = Q_random(&seed) * M_PI * 2;
        float u = sin(angle) * Q_crandom(&seed) * spread;
        float r = cos(angle) * Q_crandom(&seed) * spread;
        VectorMA(start, 8192 * 16, forward, end);
        VectorMA(end, r, right, end);
        VectorMA(end, u, up, end);
    } else {
        VectorMA(start, (wp == WP_RAILGUN ? 8192 : 768), forward, end);
    }
    if (wp == WP_RAILGUN) {
        Rail(cmd, start, end);
        return;
    }
    CG_Q3AShotTrace(&tr, start, end, cmd->client, wp, qtrue, NULL, 0);
    if (tr.fraction >= 1 || (tr.surfaceFlags & SURF_NOIMPACT)) return;
    flesh = tr.entityNum < MAX_CLIENTS && cg_entities[tr.entityNum].currentState.eType == ET_PLAYER;
    RememberImpact(wp, tr.endpos);
    if (wp == WP_MACHINEGUN) {
        CG_Bullet(tr.endpos, cmd->client, tr.plane.normal, flesh, tr.entityNum);
    } else if (flesh) {
        CG_MissileHitPlayer(wp, tr.endpos, tr.plane.normal, tr.entityNum);
    } else {
        CG_MissileHitWall(wp, cmd->client, tr.endpos, tr.plane.normal,
                          (tr.surfaceFlags & SURF_METALSTEPS) ? IMPACTSOUND_METAL : IMPACTSOUND_DEFAULT);
    }
    if (flesh) Hit(tr.entityNum, wp, (int)(cfg.damage[wp] * cmd->quad));
}

float CG_Q3AShotWidth(int weapon) {
    return cfg.width[weapon];
}

// Pair a stream of plasma bolts by the expected difference of the two launch clocks.
qboolean CG_Q3ABoltOffset(const centity_t* cent, vec3_t offset) {
    const entityState_t* es = &cent->currentState;
    int id = es->number, tick, ping, expect, late, i;
    vec3_t end;
    trace_t tr;
    if (id < 0 || id >= MAX_GENTITIES || es->weapon <= WP_NONE || es->weapon >= WP_NUM_WEAPONS ||
        !PredictBolts() || es->otherEntityNum != cg.clientNum || !cfg.speed[es->weapon] ||
        es->pos.trType != TR_LINEAR) return qfalse;
    tick = Tick();
    if (!pred.handoff[id].time || pred.handoff[id].time != es->pos.trTime) {
        bolt_t* best = NULL;
        int bestError = 0;
        ping = Ping();
        expect = cfg.clock ? (cfg.limit ? MAX(0, ping - cfg.limit) : 0) : ping + tick;
        late = cfg.clock ? expect + 2 * tick + 50 : ping + 4 * tick + 100;
        for (i = 0; i < MAX_BOLTS; i++) {
            bolt_t* b = &pred.bolts[i];
            int delta, error;
            if (!b->expires || b->expires < cg.time || b->weapon != es->weapon) continue;
            delta = es->pos.trTime - b->pos.trTime;
            if (delta < -3 * tick / 2 || delta > late) continue;
            error = abs(delta - expect);
            if (!best || error < bestError) {
                best = b;
                bestError = error;
            }
        }
        if (!best) return qfalse;
        pred.handoff[id].time = es->pos.trTime;
        pred.handoff[id].shift = MAX(-200, MIN(500, es->pos.trTime - best->pos.trTime));
        pred.handoff[id].hidden = best->exploded;
        best->expires = 0;
    }
    if (!offset || pred.handoff[id].hidden) return qtrue;
    BG_EvaluateTrajectory(&es->pos, cg.time + tick + pred.handoff[id].shift, end);
    CG_Q3AShotTrace(&tr, cent->lerpOrigin, end, cg.clientNum, es->weapon, qfalse, NULL, 0);
    VectorSubtract(tr.endpos, cent->lerpOrigin, offset);
    return qtrue;
}

qboolean CG_Q3AHideBolt(const centity_t* cent) {
    return CG_Q3ABoltOffset(cent, NULL) && pred.handoff[cent->currentState.number].hidden;
}

void CG_Q3AAddPredictedMissiles(void) {
    int i;
    if (!PredictBolts()) return;
    for (i = 0; i < MAX_BOLTS; i++) {
        bolt_t* b = &pred.bolts[i];
        refEntity_t ent;
        const weaponInfo_t* wi;
        vec3_t point;
        trace_t tr;
        if (!b->expires || b->expires < cg.time || b->exploded) continue;
        BG_EvaluateTrajectory(&b->pos, cg.time + Tick(), point);
        CG_Q3AShotTrace(&tr, b->last, point, cg.clientNum, b->weapon, qfalse, NULL, 0);
        if (tr.fraction < 1) {
            b->exploded = qtrue;
            if (!(tr.surfaceFlags & SURF_NOIMPACT)) {
                RememberImpact(b->weapon, tr.endpos);
                if (tr.entityNum < MAX_CLIENTS) {
                    CG_MissileHitPlayer(b->weapon, tr.endpos, tr.plane.normal, tr.entityNum);
                } else {
                    CG_MissileHitWall(b->weapon, cg.clientNum, tr.endpos, tr.plane.normal,
                                      (tr.surfaceFlags & SURF_METALSTEPS) ? IMPACTSOUND_METAL : IMPACTSOUND_DEFAULT);
                }
            }
            continue;
        }
        VectorCopy(point, b->last);
        wi = &cg_weapons[b->weapon];
        memset(&ent, 0, sizeof(ent));
        VectorCopy(point, ent.origin);
        VectorCopy(point, ent.oldorigin);
        if (b->weapon == WP_PLASMAGUN) {
            ent.reType = RT_SPRITE;
            ent.radius = 16;
            ent.customShader = cgs.media.plasmaBallShader;
        } else {
            ent.reType = RT_MODEL;
            ent.hModel = wi->missileModel;
            ent.renderfx = wi->missileRenderfx | RF_NOSHADOW;
            ent.skinNum = cg.clientFrame & 1;
            VectorNormalize2(b->pos.trDelta, ent.axis[0]);
            RotateAroundDirection(ent.axis, cg.time / 4);
        }
        trap_R_AddRefEntityToScene(&ent);
        if (wi->missileDlight) {
            CG_AddEffectLight(point, wi->missileDlight, wi->missileDlightColor[0],
                              wi->missileDlightColor[1], wi->missileDlightColor[2]);
        }
    }
}
