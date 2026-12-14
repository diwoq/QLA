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

static pmove_t cg_pmove;

static int cg_numSolidEntities;
static centity_t* cg_solidEntities[MAX_ENTITIES_IN_SNAPSHOT];
static int cg_numTriggerEntities;
static centity_t* cg_triggerEntities[MAX_ENTITIES_IN_SNAPSHOT];

void CG_BuildSolidList(void) {
    int i;
    centity_t* cent;
    snapshot_t* snap;
    entityState_t* ent;

    cg_numSolidEntities = 0;
    cg_numTriggerEntities = 0;

    if (cg.nextSnap && !cg.nextFrameTeleport && !cg.thisFrameTeleport) {
        snap = cg.nextSnap;
    } else {
        snap = cg.snap;
    }

    for (i = 0; i < snap->numEntities; i++) {
        cent = &cg_entities[snap->entities[i].number];
        ent = &cent->currentState;

        if (ent->eType == ET_ITEM || ent->eType == ET_PUSH_TRIGGER || ent->eType == ET_TELEPORT_TRIGGER) {
            cg_triggerEntities[cg_numTriggerEntities] = cent;
            cg_numTriggerEntities++;
            continue;
        }

        if (cent->nextState.solid) {
            cg_solidEntities[cg_numSolidEntities] = cent;
            cg_numSolidEntities++;
            continue;
        }
    }
}

typedef struct {
    qboolean predicted;
    const int* ignored;
    int count;
    float width;
} shotTrace_t;

static void CG_ClipMoveToEntities(const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int skipNumber, int mask, trace_t* tr, qboolean capsule, qboolean movement, const shotTrace_t* shot) {
    int i, x, zd, zu;
    trace_t trace;
    entityState_t* ent;
    clipHandle_t cmodel;
    vec3_t bmins, bmaxs;
    vec3_t origin, angles;
    centity_t* cent;

    for (i = 0; i < cg_numSolidEntities; i++) {
        qboolean playerShot;
        cent = cg_solidEntities[i];
        ent = &cent->currentState;
        playerShot = shot && ent->eType == ET_PLAYER && ent->number >= 0 &&
                     ent->number < MAX_CLIENTS && ent->solid != SOLID_BMODEL;
        if (playerShot) {
            int k;
            for (k = 0; k < shot->count; k++) {
                if (shot->ignored[k] == ent->number) break;
            }
            if (k < shot->count) continue;
        }
        if (ent->number == skipNumber) {
            continue;
        }

        if (movement && (mask & CONTENTS_BODY) && ent->eType == ET_PLAYER &&
            ent->number >= 0 && ent->number < MAX_CLIENTS &&
            cgs.clientinfo[ent->number].infoValid) {
            int team = cg.snap->ps.persistant[PERS_TEAM];
            qboolean ally = (team == TEAM_RED || team == TEAM_BLUE) &&
                            cgs.clientinfo[ent->number].team == team;
            if (cgs.q3aPhysics.ratFlags & (ally ? Q3A_RAT_PASSALLIES : Q3A_RAT_PASSENEMIES)) {
                continue;
            }
        }
        if (ent->solid == SOLID_BMODEL) {
            cmodel = trap_CM_InlineModel(ent->modelindex);
            VectorCopy(cent->lerpAngles, angles);
            BG_EvaluateTrajectory(&cent->currentState.pos, cg.physicsTime, origin);
        } else {
            x = (ent->solid & 255);
            zd = ((ent->solid >> 8) & 255);
            zu = ((ent->solid >> 16) & 255) - 32;

            bmins[0] = bmins[1] = -x;
            bmaxs[0] = bmaxs[1] = x;
            bmins[2] = -zd;
            bmaxs[2] = zu;

            VectorCopy(cent->lerpOrigin, origin);
            if (playerShot) CG_Q3AShotBounds(cent, origin, bmins, bmaxs, shot->predicted);
            cmodel = capsule ? trap_CM_TempCapsuleModel(bmins, bmaxs)
                             : trap_CM_TempBoxModel(bmins, bmaxs);
            VectorCopy(vec3_origin, angles);
        }

        if (capsule) {
            trap_CM_TransformedCapsuleTrace(&trace, start, end,
                                            mins, maxs, cmodel, mask, origin, angles);
        } else {
            trap_CM_TransformedBoxTrace(&trace, start, end,
                                        mins, maxs, cmodel, mask, origin, angles);
        }

        if (playerShot && (trace.startsolid || trace.fraction < 1) &&
            !CG_Q3ARefineShot(&trace, start, end, origin, bmins, bmaxs, shot->width)) continue;
        if (trace.allsolid || trace.fraction < tr->fraction) {
            trace.entityNum = ent->number;
            *tr = trace;
        } else if (trace.startsolid) {
            tr->startsolid = qtrue;
        }
        if (tr->allsolid) {
            return;
        }
    }
}

void CG_Trace(trace_t* result, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int skipNumber, int mask) {
    trace_t t;

    trap_CM_BoxTrace(&t, start, end, mins, maxs, 0, mask);
    t.entityNum = t.fraction != 1.0 ? ENTITYNUM_WORLD : ENTITYNUM_NONE;
    CG_ClipMoveToEntities(start, mins, maxs, end, skipNumber, mask, &t, qfalse, qfalse, NULL);

    *result = t;
}

void CG_Q3AShotTrace(trace_t* tr, const vec3_t start, const vec3_t end, int skip, int weapon,
                     qboolean predicted, const int* ignored, int count) {
    shotTrace_t shot = {predicted, ignored, count, CG_Q3AShotWidth(weapon)};
    float w = shot.width;
    vec3_t mins = {-w, -w, -w}, maxs = {w, w, w};

    trap_CM_BoxTrace(tr, start, end, mins, maxs, 0, MASK_SHOT);
    tr->entityNum = tr->fraction != 1.0f ? ENTITYNUM_WORLD : ENTITYNUM_NONE;
    CG_ClipMoveToEntities(start, mins, maxs, end, skip, MASK_SHOT, tr, qfalse, qfalse, &shot);
}

static void CG_Q3AMoveTrace(trace_t* result, const vec3_t start, const vec3_t mins,
                           const vec3_t maxs, const vec3_t end, int skipNumber, int mask) {
    const int pass = Q3A_RAT_PASSALLIES | Q3A_RAT_PASSENEMIES;
    if (cgs.q3aPhysics.ratFlags & Q3A_RAT_NOINVISWALLS) {
        mask &= ~CONTENTS_PLAYERCLIP;
    }
    if ((cgs.q3aPhysics.ratFlags & pass) == pass) {
        mask &= ~CONTENTS_BODY;
    }
    trap_CM_BoxTrace(result, start, end, mins, maxs, 0, mask);
    result->entityNum = result->fraction != 1.0f ? ENTITYNUM_WORLD : ENTITYNUM_NONE;
    CG_ClipMoveToEntities(start, mins, maxs, end, skipNumber, mask, result, qfalse, qtrue, NULL);
}

void CG_CapsuleTrace(trace_t* result, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int skipNumber, int mask) {
    trace_t t;

    trap_CM_CapsuleTrace(&t, start, end, mins, maxs, 0, mask);
    t.entityNum = t.fraction != 1.0 ? ENTITYNUM_WORLD : ENTITYNUM_NONE;
    CG_ClipMoveToEntities(start, mins, maxs, end, skipNumber, mask, &t, qtrue, qfalse, NULL);

    *result = t;
}

int CG_PointContents(const vec3_t point, int passEntityNum) {
    int i;
    entityState_t* ent;
    centity_t* cent;
    clipHandle_t cmodel;
    int contents;

    contents = trap_CM_PointContents(point, 0);

    for (i = 0; i < cg_numSolidEntities; i++) {
        cent = cg_solidEntities[i];

        ent = &cent->currentState;

        if (ent->number == passEntityNum) {
            continue;
        }

        if (ent->solid != SOLID_BMODEL) {
            continue;
        }

        cmodel = trap_CM_InlineModel(ent->modelindex);
        if (!cmodel) {
            continue;
        }

        contents |= trap_CM_TransformedPointContents(point, cmodel, cent->lerpOrigin, cent->lerpAngles);
    }

    return contents;
}

static void CG_InterpolatePlayerState(qboolean grabAngles) {
    float f;
    int i;
    playerState_t* out;
    snapshot_t *prev, *next;

    out = &cg.predictedPlayerState;
    prev = cg.snap;
    next = cg.nextSnap;

    *out = cg.snap->ps;

    if (grabAngles) {
        usercmd_t cmd;
        int cmdNum;

        if (!trap_GetPendingCmd(&cmd)) {
            cmdNum = trap_GetCurrentCmdNumber();
            trap_GetUserCmd(cmdNum, &cmd);
        }

        PM_UpdateViewAngles(out, &cmd);
    }

    if (cg.nextFrameTeleport) {
        return;
    }

    if (!next || next->serverTime <= prev->serverTime) {
        return;
    }

    f = ((float)(cg.time - prev->serverTime) + cg.timeFraction) / (next->serverTime - prev->serverTime);

    i = next->ps.bobCycle;
    if (i < prev->ps.bobCycle) {
        i += 256;
    }
    out->bobCycle = prev->ps.bobCycle + f * (i - prev->ps.bobCycle);

    for (i = 0; i < 3; i++) {
        out->origin[i] = prev->ps.origin[i] + f * (next->ps.origin[i] - prev->ps.origin[i]);
        if (!grabAngles) {
            out->viewangles[i] = LerpAngle(
                prev->ps.viewangles[i], next->ps.viewangles[i], f);
        }
        out->velocity[i] = prev->ps.velocity[i] +
                           f * (next->ps.velocity[i] - prev->ps.velocity[i]);
    }
}

static void CG_TouchItem(centity_t* cent) {
    gitem_t* item;

    if (!cg_predictItems.integer || (cent->currentState.eFlags & EF_NODRAW)) {
        return;
    }
    if (!BG_PlayerTouchesItem(&cg.predictedPlayerState, &cent->currentState, cg.time, cgs.itemHeight)) {
        return;
    }

    if (cent->pickupFrame == cg.clientFrame) {
        return;
    }

    if (!BG_CanItemBeGrabbed(cg.time, cg.warmup, cgs.armorTiered, cgs.weaponRespawn,
                             cgs.gametype, &cent->currentState, &cg.predictedPlayerState)) {
        return;
    }

    item = &bg_itemlist[cent->currentState.modelindex];

    if (item->giType == IT_TEAM && item->giTag >= PW_REDFLAG && item->giTag <= PW_NEUTRALFLAG) {
        return;
    }

    BG_AddPredictableEventToPlayerstate(EV_ITEM_PICKUP, cent->currentState.modelindex, &cg.predictedPlayerState);

    cent->currentState.eFlags |= EF_NODRAW;

    cent->miscTime = cg.time;
    cent->pickupFrame = cg.clientFrame;

    if (item->giType == IT_WEAPON) {
        cg.predictedPlayerState.stats[STAT_WEAPONS] |= 1 << item->giTag;
        if (!cg.predictedPlayerState.ammo[item->giTag]) {
            cg.predictedPlayerState.ammo[item->giTag] = 1;
        }
    }
}

static void CG_TouchTriggerPrediction(void) {
    int i;
    trace_t trace;
    entityState_t* ent;
    clipHandle_t cmodel;
    centity_t* cent;
    qboolean spectator;

    if (cg.predictedPlayerState.stats[STAT_HEALTH] <= 0) {
        return;
    }

    spectator = (cg.predictedPlayerState.pm_type == PM_SPECTATOR);

    if (cg.predictedPlayerState.pm_type != PM_NORMAL && !spectator) {
        return;
    }

    for (i = 0; i < cg_numTriggerEntities; i++) {
        cent = cg_triggerEntities[i];
        ent = &cent->currentState;

        if (ent->eType == ET_ITEM && !spectator) {
            CG_TouchItem(cent);
            continue;
        }

        if (ent->solid != SOLID_BMODEL) {
            continue;
        }

        cmodel = trap_CM_InlineModel(ent->modelindex);
        if (!cmodel) {
            continue;
        }

        trap_CM_BoxTrace(&trace, cg.predictedPlayerState.origin, cg.predictedPlayerState.origin,
                         cg_pmove.mins, cg_pmove.maxs, cmodel, -1);

        if (!trace.startsolid) {
            continue;
        }

        if (ent->eType == ET_TELEPORT_TRIGGER) {
            cg.hyperspace = qtrue;
        } else if (ent->eType == ET_PUSH_TRIGGER) {
            BG_TouchJumpPad(&cg.predictedPlayerState, ent);
        }
    }

    if (cg.predictedPlayerState.jumppad_frame != cg.predictedPlayerState.pmove_framecount) {
        cg.predictedPlayerState.jumppad_frame = 0;
        cg.predictedPlayerState.jumppad_ent = 0;
    }
}

static void CG_CheckPredictionError(const playerState_t* base) {
    vec3_t delta;
    float len;

    if (cg.thisFrameTeleport) {
        VectorClear(cg.predictedError);
        if (cg_showmiss.integer) {
            CG_Printf("PredictionTeleport\n");
        }
        cg.thisFrameTeleport = qfalse;
    } else {
        vec3_t adjusted, new_angles;
        CG_AdjustPositionForMover(cg.predictedPlayerState.origin,
                                  cg.predictedPlayerState.groundEntityNum, cg.physicsTime, cg.oldTime, adjusted, cg.predictedPlayerState.viewangles, new_angles);

        if (cg_showmiss.integer) {
            if (!VectorCompare(base->origin, adjusted)) {
                CG_Printf("prediction error\n");
            }
        }
        VectorSubtract(base->origin, adjusted, delta);
        len = VectorLength(delta);
        if (len > 0.1) {
            if (cg_showmiss.integer) {
                CG_Printf(" Prediction miss: %f { %f %f %f }\n", len, delta[0], delta[1], delta[2]);
                if (cg_showmiss.integer >= 2) {
                    CG_Printf(" Q3A replay t=%d snapTime=%d osp=%d mode=%d q3msk=%d adminQ3msk=%d fixedMsec=%d lock=%d/%d accurate=%d float=%d\n",
                              base->commandTime, cg.physicsTime,
                              cgs.q3aPhysics.osp, cgs.q3aPhysics.ospMode,
                              BG_Q3MSKMovement(&cgs.q3aPhysics), cgs.q3aPhysics.q3msk,
                              cg_pmove.fixedMsec, cgs.q3aPhysics.movementLock, cgs.q3aPhysics.lockFps,
                              cgs.q3aPhysics.accurate, cgs.q3aPhysics.floatVelocity);
                    CG_Printf(" velocity old=(%.3f %.3f %.3f) replay=(%.3f %.3f %.3f) ground=%d/%d yaw=%.3f/%.3f\n",
                              base->velocity[0], base->velocity[1], base->velocity[2],
                              cg.predictedPlayerState.velocity[0], cg.predictedPlayerState.velocity[1],
                              cg.predictedPlayerState.velocity[2], base->groundEntityNum,
                              cg.predictedPlayerState.groundEntityNum, base->viewangles[YAW], new_angles[YAW]);
                }
            }
            if (cg_errorDecay.integer) {
                int t;
                float f;

                t = cg.time - cg.predictedErrorTime;
                f = (cg_errorDecay.value - t) / cg_errorDecay.value;
                if (f < 0) {
                    f = 0;
                }
                if (f > 0 && cg_showmiss.integer) {
                    CG_Printf("Double prediction decay: %.3f\n", f);
                }
                VectorScale(cg.predictedError, f, cg.predictedError);
            } else {
                VectorClear(cg.predictedError);
            }
            VectorAdd(delta, cg.predictedError, cg.predictedError);
            cg.predictedErrorTime = cg.oldTime;
        }
    }
}

void CG_PredictPlayerState(void) {
    int cmdNum, current;
    qboolean checked;
    playerState_t oldPlayerState;
    qboolean moved;
    usercmd_t oldestCmd;
    usercmd_t latestCmd;
    int following;

    cg.hyperspace = qfalse;

    if (!cg.validPPS) {
        cg.validPPS = qtrue;
        cg.predictedPlayerState = cg.snap->ps;
    }

    following = (cg.predictedPlayerState.pm_flags & PMF_FOLLOW) != 0;
    if (cg.reloadFollowing != following ||
        cg_playerTeam.integer != cg.predictedPlayerState.persistant[PERS_TEAM]) {
        cg.reloadOtherClients = qtrue;
    }
    cg.reloadFollowing = following;
    if (following && cg.reloadFollowedClient != cg.predictedPlayerState.clientNum) {
        cg.reloadFollowedClient = cg.predictedPlayerState.clientNum;
        cg.reloadOtherClients = qtrue;
    }
    cg_playerTeam.integer = cg.predictedPlayerState.persistant[PERS_TEAM];

    cg.viewExtrapolate = qfalse;

    if (cg.demoPlayback || (cg.snap->ps.pm_flags & PMF_FOLLOW)) {
        CG_InterpolatePlayerState(qfalse);
        return;
    }

    if (cg_nopredict.integer || cgs.q3aSynchronousClients) {
        CG_InterpolatePlayerState(qtrue);
        return;
    }

    cg.viewExtrapolate = qtrue;
    cg_pmove.ps = &cg.predictedPlayerState;
    cg_pmove.pointcontents = CG_PointContents;
    if (cg_pmove.ps->pm_type == PM_DEAD) {
        cg_pmove.tracemask = MASK_PLAYERSOLID & ~CONTENTS_BODY;
    } else {
        cg_pmove.tracemask = MASK_PLAYERSOLID;
    }
    if (cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR) {
        cg_pmove.tracemask &= ~CONTENTS_BODY;
    }
    cg_pmove.noFootsteps = (cgs.dmflags & DF_NO_FOOTSTEPS) > 0;
    cg_pmove.trace = CG_Q3AMoveTrace;
    cg_pmove.fixedMsec = cgs.q3aPmoveMsec;
    cg_pmove.q3aPhysics = cgs.q3aPhysics;
    cg_pmove.q3mskOverbounce = qfalse;

    oldPlayerState = cg.predictedPlayerState;

    current = trap_GetCurrentCmdNumber();

    cmdNum = current - CMD_BACKUP + 1;
    trap_GetUserCmd(cmdNum, &oldestCmd);
    if (oldestCmd.serverTime > cg.snap->ps.commandTime && oldestCmd.serverTime < cg.time) {
        if (cg_showmiss.integer) {
            CG_Printf("exceeded PACKET_BACKUP on commands\n");
        }
        return;
    }

    trap_GetUserCmd(current, &latestCmd);

    if (cg.nextSnap && !cg.nextFrameTeleport && !cg.thisFrameTeleport) {
        cg.predictedPlayerState = cg.nextSnap->ps;
        cg.physicsTime = cg.nextSnap->serverTime;
    } else {
        cg.predictedPlayerState = cg.snap->ps;
        cg.physicsTime = cg.snap->serverTime;
    }

    if (BG_Q3MSKMovement(&cgs.q3aPhysics) && (cgs.q3aPhysics.ratFlags & Q3A_RAT_NOOVERBOUNCE)) {
        int commandTime = cg.predictedPlayerState.commandTime;
        if (cg.thisFrameTeleport) {
            memset(cg.q3mskOverbounceTimes, 0, sizeof(cg.q3mskOverbounceTimes));
        } else if (commandTime) {
            for (cmdNum = 0; cmdNum < CMD_BACKUP; cmdNum++) {
                if (cg.q3mskOverbounceTimes[cmdNum] == commandTime) {
                    cg_pmove.q3mskOverbounce = qtrue;
                    break;
                }
            }
        }
    }

    moved = qfalse;
    checked = qfalse;
    for (cmdNum = current - CMD_BACKUP + 1; cmdNum <= current; cmdNum++) {
        if (!trap_GetUserCmd(cmdNum, &cg_pmove.cmd)) {
            continue;
        }

        if (cg_pmove.fixedMsec && cg_pmove.cmd.serverTime <= latestCmd.serverTime) {
            // OSP updates view angles even for commands in an already predicted time slice.
            PM_UpdateViewAngles(cg_pmove.ps, &cg_pmove.cmd);
        }

        if (cg_pmove.cmd.serverTime <= cg.predictedPlayerState.commandTime) {
            continue;
        }

        if (cg_pmove.cmd.serverTime > latestCmd.serverTime) {
            continue;
        }

        if (!checked && cg.predictedPlayerState.commandTime == oldPlayerState.commandTime) {
            CG_CheckPredictionError(&oldPlayerState);
            checked = qtrue;
        }

        cg_pmove.gauntletHit = qfalse;

        if (cg_pmove.fixedMsec) {
            int msec = cg_pmove.fixedMsec;
            cg_pmove.cmd.serverTime = ((cg_pmove.cmd.serverTime + msec - 1) / msec) * msec;
        }
        {
            int before = cg.predictedPlayerState.eventSequence;
            Pmove(&cg_pmove);
            CG_Q3ARecordFire(before, &cg.predictedPlayerState);
        }
        cg.q3mskOverbounceTimes[cmdNum & CMD_MASK] =
            cg_pmove.q3mskOverbounce ? cg.predictedPlayerState.commandTime : 0;
        moved = qtrue;

        CG_TouchTriggerPrediction();
    }

    if (moved && !checked && cg.predictedPlayerState.commandTime == oldPlayerState.commandTime) {
        CG_CheckPredictionError(&oldPlayerState);
    }

    if (cg_showmiss.integer > 1) {
        CG_Printf("[%i : %i] ", cg_pmove.cmd.serverTime, cg.time);
    }

    if (!moved) {
        return;
    }

    CG_AdjustPositionForMover(cg.predictedPlayerState.origin,
                              cg.predictedPlayerState.groundEntityNum,
                              cg.physicsTime, cg.time, cg.predictedPlayerState.origin, cg.predictedPlayerState.viewangles, cg.predictedPlayerState.viewangles);

    if (cg_showmiss.integer) {
        if (cg.predictedPlayerState.eventSequence > oldPlayerState.eventSequence + MAX_PS_EVENTS) {
            CG_Printf("WARNING: dropped event\n");
        }
    }

    CG_TransitionPlayerState(&cg.predictedPlayerState, &oldPlayerState);

    if (cg_showmiss.integer) {
        if (cg.eventSequence > cg.predictedPlayerState.eventSequence) {
            CG_Printf("WARNING: double event\n");
            cg.eventSequence = cg.predictedPlayerState.eventSequence;
        }
    }
}

void CG_SpecAutoFollow(int clientNum, int mode) {
    const char* suffix;

    if (!cg_followPowerup.integer) {
        return;
    }
    if (cg.snap->ps.pm_type != PM_SPECTATOR) {
        return;
    }
    if (cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR) {
        return;
    }

    if (cg_followPowerup.integer == 2 && mode == 0) {
        suffix = " pw";
    } else {
        suffix = "";
    }

    trap_SendClientCommand(va("follow %d%s", clientNum, suffix));
}

void CG_SpecFollowKiller(int clientNum) {
    if (!ch_followKiller.integer || clientNum < 0 || clientNum >= MAX_CLIENTS) {
        return;
    }
    if (!cg.snap || cg.snap->ps.pm_type != PM_SPECTATOR) {
        return;
    }
    if (cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR) {
        return;
    }
    if (cg.time < cg.followKillerTime + 2000) {
        return;
    }
    cg.followKillerTime = cg.time;
    trap_SendConsoleCommand(va("follow %d\n", clientNum));
}
