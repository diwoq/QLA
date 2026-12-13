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
#include "../qcommon/q_shared.h"
#include "bg_public.h"
#include "bg_local.h"

void trap_SnapVector(float* v);

pmove_t* pm;
pml_t pml;

float pm_stopspeed = 100.0f;
float pm_duckScale = 0.25f;
float pm_swimScale = 0.50f;

float pm_accelerate = 10.0f;
float pm_airaccelerate = 1.0f;
float pm_wateraccelerate = 4.0f;
float pm_flyaccelerate = 8.0f;

float pm_friction = 6.0f;
float pm_waterfriction = 1.0f;
float pm_flightfriction = 3.0f;
float pm_spectatorfriction = 5.0f;

int pm_weaponRaiseTime = 250;
float pm_waterSwimScale = 0.5f;
float pm_waterWadeScale = 0.5f;
float pm_airAccel = 1.0f;
float pm_airStopAccel = 1.0f;
float pm_airControl = 0.0f;
float pm_strafeAccel = 1.0f;
float pm_walkAccel = 10.0f;
float pm_wishSpeed = 400.0f;
int pm_weaponDropTime = 200;
int c_pmove = 0;

void PM_AddEvent(int newEvent) {
    BG_AddPredictableEventToPlayerstate(newEvent, 0, pm->ps);
}

void PM_AddTouchEnt(int entityNum) {
    int i;

    if (entityNum == ENTITYNUM_WORLD) {
        return;
    }
    if (pm->numtouch == MAXTOUCH) {
        return;
    }

    for (i = 0; i < pm->numtouch; i++) {
        if (pm->touchents[i] == entityNum) {
            return;
        }
    }

    pm->touchents[pm->numtouch] = entityNum;
    pm->numtouch++;
}

static void PM_StartTorsoAnim(int anim) {
    if (pm->ps->pm_type >= PM_DEAD) {
        return;
    }
    pm->ps->torsoAnim = ((pm->ps->torsoAnim & ANIM_TOGGLEBIT) ^ ANIM_TOGGLEBIT) | anim;
}
static void PM_StartLegsAnim(int anim) {
    if (pm->ps->pm_type >= PM_DEAD) {
        return;
    }
    if (pm->ps->legsTimer > 0) {
        return;
    }
    pm->ps->legsAnim = ((pm->ps->legsAnim & ANIM_TOGGLEBIT) ^ ANIM_TOGGLEBIT) | anim;
}

static void PM_ContinueLegsAnim(int anim) {
    if ((pm->ps->legsAnim & ~ANIM_TOGGLEBIT) == anim) {
        return;
    }
    if (pm->ps->legsTimer > 0) {
        return;
    }
    PM_StartLegsAnim(anim);
}

static void PM_ContinueTorsoAnim(int anim) {
    if ((pm->ps->torsoAnim & ~ANIM_TOGGLEBIT) == anim) {
        return;
    }
    if (pm->ps->torsoTimer > 0) {
        return;
    }
    PM_StartTorsoAnim(anim);
}

static void PM_ForceLegsAnim(int anim) {
    pm->ps->legsTimer = 0;
    PM_StartLegsAnim(anim);
}

void PM_ClipVelocity(vec3_t in, vec3_t normal, vec3_t out, float overbounce) {
    float backoff;
    float change;
    int i;

    backoff = DotProduct(in, normal);

    if (backoff < 0) {
        backoff *= overbounce;
    } else {
        backoff /= overbounce;
    }

    for (i = 0; i < 3; i++) {
        change = normal[i] * backoff;
        out[i] = in[i] - change;
    }
}

static void PM_Friction(void) {
    vec3_t vec;
    float* vel;
    float speed, newspeed, control;
    float drop;

    vel = pm->ps->velocity;

    VectorCopy(vel, vec);
    if (pml.walking) {
        vec[2] = 0;
    }
    speed = VectorLength(vec);

    if (speed < 1) {
        vel[0] = 0;
        vel[1] = 0;
        return;
    }

    drop = 0;

    if (pm->waterlevel < 2 && pml.walking
        && !(pml.groundTrace.surfaceFlags & SURF_SLICK)
        && !(pm->ps->pm_flags & PMF_TIME_KNOCKBACK)) {
        control = speed < pm_stopspeed ? pm_stopspeed : speed;

        drop += control * pm_friction * pml.frametime;
    }

    if (pm->waterlevel > 0) {
        drop += speed * pm_waterfriction * pm->waterlevel * pml.frametime;
    }
    if (pm->ps->powerups[PW_FLIGHT]) {
        drop += speed * pm_flightfriction * pml.frametime;
    }

    if (pm->ps->pm_type == PM_SPECTATOR) {
        drop += speed * pm_spectatorfriction * pml.frametime;
    }

    newspeed = speed - drop;
    if (newspeed < 0) {
        newspeed = 0;
    }
    newspeed /= speed;

    vel[0] *= newspeed;
    vel[1] *= newspeed;
    vel[2] *= newspeed;
}

static void PM_Accelerate(vec3_t wishdir, float wishspeed, float accel) {
    float addspeed, accelspeed, currentspeed;
    int i;

    currentspeed = DotProduct(pm->ps->velocity, wishdir);
    addspeed = wishspeed - currentspeed;
    if (addspeed <= 0) {
        return;
    }
    accelspeed = accel * pml.frametime * wishspeed;
    if (accelspeed > addspeed) {
        accelspeed = addspeed;
    }
    for (i = 0; i < 3; i++) {
        pm->ps->velocity[i] += accelspeed * wishdir[i];
    }
}

static float PM_CmdScale(usercmd_t* cmd) {
    int max;
    float total;
    float scale;

    max = abs(cmd->forwardmove);
    if (abs(cmd->rightmove) > max) {
        max = abs(cmd->rightmove);
    }
    if (abs(cmd->upmove) > max) {
        max = abs(cmd->upmove);
    }
    if (!max) {
        return 0;
    }

    total = sqrt(cmd->forwardmove * cmd->forwardmove + cmd->rightmove * cmd->rightmove + cmd->upmove * cmd->upmove);
    scale = (float)pm->ps->speed * max / (127.0 * total);

    return scale;
}

static qboolean PM_WishVelocity(vec3_t wishdir, float* wishspeed) {
    float scale;
    float fmove, smove;
    int i;

    scale = PM_CmdScale(&pm->cmd);
    if (scale == 0) {
        VectorClear(wishdir);
        *wishspeed = 0;
        return qfalse;
    }

    fmove = pm->cmd.forwardmove;
    smove = pm->cmd.rightmove;
    for (i = 0; i < 3; i++) {
        wishdir[i] = scale * pml.forward[i] * fmove + scale * pml.right[i] * smove;
    }
    wishdir[2] += scale * pm->cmd.upmove;

    *wishspeed = VectorNormalize(wishdir);
    return qtrue;
}

static void PM_SetMovementDir(void) {
    if (pm->cmd.forwardmove || pm->cmd.rightmove) {
        if (pm->cmd.rightmove == 0 && pm->cmd.forwardmove > 0) {
            pm->ps->movementDir = 0;
        } else if (pm->cmd.rightmove < 0 && pm->cmd.forwardmove > 0) {
            pm->ps->movementDir = 1;
        } else if (pm->cmd.rightmove < 0 && pm->cmd.forwardmove == 0) {
            pm->ps->movementDir = 2;
        } else if (pm->cmd.rightmove < 0 && pm->cmd.forwardmove < 0) {
            pm->ps->movementDir = 3;
        } else if (pm->cmd.rightmove == 0 && pm->cmd.forwardmove < 0) {
            pm->ps->movementDir = 4;
        } else if (pm->cmd.rightmove > 0 && pm->cmd.forwardmove < 0) {
            pm->ps->movementDir = 5;
        } else if (pm->cmd.rightmove > 0 && pm->cmd.forwardmove == 0) {
            pm->ps->movementDir = 6;
        } else if (pm->cmd.rightmove > 0 && pm->cmd.forwardmove > 0) {
            pm->ps->movementDir = 7;
        }
    } else {
        if (pm->ps->movementDir == 2) {
            pm->ps->movementDir = 1;
        } else if (pm->ps->movementDir == 6) {
            pm->ps->movementDir = 7;
        }
    }
}

static qboolean PM_CheckJump(void) {
    if ((pm->ps->pm_flags & PMF_RESPAWNED) || pm->cmd.upmove < 10) {
        return qfalse;
    }
    if (pm->ps->pm_flags & PMF_JUMP_HELD) {
        pm->cmd.upmove = 0; // Do not reduce PM_CmdScale while holding jump.
        return qfalse;
    }

    pml.groundPlane = qfalse;
    pml.walking = qfalse;
    pm->ps->pm_flags |= PMF_JUMP_HELD;
    pm->ps->groundEntityNum = ENTITYNUM_NONE;

    if (PM_Q3APromode() && !BG_Q3MSKMovement(&pm->q3aPhysics)) {
        qboolean cpma = (pm->q3aPhysics.ospMode & Q3A_OSP_CPMA) != 0;
        float jump = cpma ? 275.0f : JUMP_VELOCITY;
        if (pm->ps->velocity[2] > 0) {
            pm->ps->velocity[2] += jump;
        } else {
            pm->ps->velocity[2] = jump;
        }
        if (pm->ps->stats[Q3A_STAT_OSP_PHYS] > 0) {
            pm->ps->velocity[2] += cpma ? 105.0f : 100.0f;
            pm->ps->stats[Q3A_STAT_OSP_STEP] = 1;
        }
        pm->ps->stats[Q3A_STAT_OSP_PHYS] = 400;
    } else {
        pm->ps->velocity[2] = JUMP_VELOCITY;
    }

    PM_AddEvent(EV_JUMP);
    if (pm->cmd.forwardmove >= 0) {
        PM_ForceLegsAnim(LEGS_JUMP);
        pm->ps->pm_flags &= ~PMF_BACKWARDS_JUMP;
    } else {
        PM_ForceLegsAnim(LEGS_JUMPB);
        pm->ps->pm_flags |= PMF_BACKWARDS_JUMP;
    }
    pm->ps->jumpTime = pm->cmd.serverTime;
    return qtrue;
}

static qboolean PM_CheckWaterJump(void) {
    vec3_t spot;
    int cont;
    vec3_t flatforward;

    if (pm->ps->pm_time) {
        return qfalse;
    }

    if (pm->waterlevel != 2) {
        return qfalse;
    }

    flatforward[0] = pml.forward[0];
    flatforward[1] = pml.forward[1];
    flatforward[2] = 0;
    VectorNormalize(flatforward);

    VectorMA(pm->ps->origin, 30, flatforward, spot);
    spot[2] += 4;
    cont = pm->pointcontents(spot, pm->ps->clientNum);
    if (!(cont & CONTENTS_SOLID)) {
        return qfalse;
    }

    spot[2] += 16;
    cont = pm->pointcontents(spot, pm->ps->clientNum);
    if (cont) {
        return qfalse;
    }

    VectorScale(pml.forward, 200, pm->ps->velocity);
    pm->ps->velocity[2] = 350;

    pm->ps->pm_flags |= PMF_TIME_WATERJUMP;
    pm->ps->pm_time = 2000;

    return qtrue;
}

static void PM_WaterJumpMove(void) {

    PM_StepSlideMove(qtrue);

    pm->ps->velocity[2] -= pm->ps->gravity * pml.frametime;
    if (pm->ps->velocity[2] < 0) {
        pm->ps->pm_flags &= ~PMF_ALL_TIMES;
        pm->ps->pm_time = 0;
    }
}

static void PM_WaterMove(void) {
    vec3_t wishdir;
    float wishspeed;
    float maxspeed;

    if (PM_CheckWaterJump()) {
        PM_WaterJumpMove();
        return;
    }
    PM_Friction();

    if (!PM_WishVelocity(wishdir, &wishspeed)) {
        VectorSet(wishdir, 0, 0, -60);
        wishspeed = VectorNormalize(wishdir);
    }

    if (pm->waterlevel == 1) {
        maxspeed = pm->ps->speed * pm_waterWadeScale;
    } else {
        maxspeed = pm->ps->speed * pm_waterSwimScale;
    }
    if (wishspeed > maxspeed) {
        wishspeed = maxspeed;
    }

    PM_Accelerate(wishdir, wishspeed, pm_wateraccelerate);

    if (pml.groundPlane && DotProduct(pm->ps->velocity, pml.groundTrace.plane.normal) < 0) {
        float speed = VectorLength(pm->ps->velocity);
        PM_ClipVelocity(pm->ps->velocity, pml.groundTrace.plane.normal,
                        pm->ps->velocity, OVERCLIP);
        VectorNormalize(pm->ps->velocity);
        VectorScale(pm->ps->velocity, speed, pm->ps->velocity);
    }

    PM_SlideMove(qfalse);
}

static void PM_FlyMove(void) {
    vec3_t wishdir;
    float wishspeed;

    PM_Friction();

    PM_WishVelocity(wishdir, &wishspeed);

    PM_Accelerate(wishdir, wishspeed, pm_flyaccelerate);

    PM_StepSlideMove(qfalse);
}

static void PM_AirMove(void) {
    int i;
    vec3_t wishvel;
    float fmove, smove;
    vec3_t wishdir;
    float wishspeed;
    float scale;
    float accel;
    usercmd_t cmd;
    float zspeed, originalWishspeed;
    qboolean cpma = (pm->q3aPhysics.ospMode & Q3A_OSP_CPMA) != 0;

    PM_Friction();

    fmove = pm->cmd.forwardmove;
    smove = pm->cmd.rightmove;

    cmd = pm->cmd;
    scale = PM_CmdScale(&cmd);

    PM_SetMovementDir();

    pml.forward[2] = 0;
    pml.right[2] = 0;
    VectorNormalize(pml.forward);
    VectorNormalize(pml.right);

    for (i = 0; i < 2; i++) {
        wishvel[i] = pml.forward[i] * fmove + pml.right[i] * smove;
    }
    wishvel[2] = 0;

    VectorCopy(wishvel, wishdir);
    wishspeed = VectorNormalize(wishdir);
    wishspeed *= scale;

    accel = pm_airAccel;
    originalWishspeed = wishspeed;
    if (cpma && pm_airControl) {
        PM_AirControl(wishdir, originalWishspeed);
    }
    if (pm_airControl || (pm->q3aPhysics.osp && !pm->q3aPhysics.movementLock)) {
        const float* direction = cpma ? wishvel : wishdir;
        if (DotProduct(pm->ps->velocity, direction) < 0) {
            accel = pm_airStopAccel;
        }
        if (pm->ps->movementDir == 2 || pm->ps->movementDir == 6) {
            if (wishspeed > pm_wishSpeed) {
                wishspeed = pm_wishSpeed;
            }
            accel = pm_strafeAccel;
        }
    }

    PM_Accelerate(wishdir, wishspeed, accel);

    if (!cpma && pm_airControl) {
        PM_AirControl(wishdir, originalWishspeed);
    }
    if (cpma && pm_airControl && pml.groundPlane) {
        float speed = sqrtf(pm->ps->velocity[0] * pm->ps->velocity[0] +
                            pm->ps->velocity[1] * pm->ps->velocity[1]);
        float cap = 2.0f * pm->ps->speed;
        if (speed > cap && cap > 0.0f) {
            pm->ps->velocity[0] *= cap / speed;
            pm->ps->velocity[1] *= cap / speed;
        }
    }
    zspeed = pm->ps->velocity[2];

    if (pml.groundPlane) {
        PM_ClipVelocity(pm->ps->velocity, pml.groundTrace.plane.normal,
                        pm->ps->velocity, OVERCLIP);
    }

    PM_StepSlideMove(qtrue);

    if (BG_Q3MSKMovement(&pm->q3aPhysics) && (pm->q3aPhysics.ratFlags & Q3A_RAT_NOOVERBOUNCE)) {
        pm->q3mskOverbounce = zspeed >= pm->ps->velocity[2];
    }
}

static void PM_GrappleMove(void) {
    vec3_t vel, v;
    float vlen;

    VectorMA(pm->ps->grapplePoint, -16, pml.forward, v);
    VectorSubtract(v, pm->ps->origin, vel);
    vlen = VectorNormalize(vel);
    VectorScale(vel, (vlen <= 80 ? 10 * vlen : 800), pm->ps->velocity);
    pml.groundPlane = qfalse;
}

static void PM_WalkMove(void) {
    int i;
    vec3_t wishvel;
    float fmove, smove;
    vec3_t wishdir;
    float wishspeed;
    float scale;
    usercmd_t cmd;
    float accelerate;
    float speed;

    if (pm->waterlevel > 2 && DotProduct(pml.forward, pml.groundTrace.plane.normal) > 0) {
        PM_WaterMove();
        return;
    }

    if (PM_CheckJump() || pm->q3mskOverbounce) {
        if (pm->waterlevel > 1) {
            PM_WaterMove();
        } else {
            PM_AirMove();
            pm->q3mskOverbounce = qfalse;
        }
        return;
    }

    PM_Friction();

    fmove = pm->cmd.forwardmove;
    smove = pm->cmd.rightmove;

    cmd = pm->cmd;
    scale = PM_CmdScale(&cmd);

    PM_SetMovementDir();

    pml.forward[2] = 0;
    pml.right[2] = 0;

    PM_ClipVelocity(pml.forward, pml.groundTrace.plane.normal, pml.forward, OVERCLIP);
    PM_ClipVelocity(pml.right, pml.groundTrace.plane.normal, pml.right, OVERCLIP);
    VectorNormalize(pml.forward);
    VectorNormalize(pml.right);

    for (i = 0; i < 3; i++) {
        wishvel[i] = pml.forward[i] * fmove + pml.right[i] * smove;
    }

    VectorCopy(wishvel, wishdir);
    wishspeed = VectorNormalize(wishdir);
    wishspeed *= scale;

    if (pm->ps->pm_flags & PMF_DUCKED) {
        if (wishspeed > pm->ps->speed * pm_duckScale) {
            wishspeed = pm->ps->speed * pm_duckScale;
        }
    }

    if (pm->waterlevel
        && !(BG_Q3MSKMovement(&pm->q3aPhysics) && pm->waterlevel == 1)
    ) {
        float waterScale;
        if (pm->waterlevel == 1) {
            waterScale = pm_waterWadeScale;
        } else {
            waterScale = pm_waterSwimScale;
        }
        float scaledSpeed = 1.0f - ((float)pm->waterlevel / 3.0f) * (1.0f - waterScale);
        if (wishspeed > pm->ps->speed * scaledSpeed) {
            wishspeed = pm->ps->speed * scaledSpeed;
        }
    }

    if ((pml.groundTrace.surfaceFlags & SURF_SLICK) || pm->ps->pm_flags & PMF_TIME_KNOCKBACK) {
        accelerate = pm_airaccelerate;
    } else {
        accelerate = pm_walkAccel;
    }

    PM_Accelerate(wishdir, wishspeed, accelerate);

    if ((pml.groundTrace.surfaceFlags & SURF_SLICK) || pm->ps->pm_flags & PMF_TIME_KNOCKBACK) {
        pm->ps->velocity[2] -= pm->ps->gravity * pml.frametime;
    }

    speed = VectorLength(pm->ps->velocity);
    PM_ClipVelocity(pm->ps->velocity, pml.groundTrace.plane.normal,
                    pm->ps->velocity, OVERCLIP);
    VectorNormalize(pm->ps->velocity);
    VectorScale(pm->ps->velocity, speed, pm->ps->velocity);

    if (!pm->ps->velocity[0] && !pm->ps->velocity[1]) {
        return;
    }

    PM_StepSlideMove(qfalse);
}

static void PM_DeadMove(void) {
    float forward;

    if (!pml.walking) {
        return;
    }

    forward = VectorLength(pm->ps->velocity);
    forward -= 20;
    if (forward <= 0) {
        VectorClear(pm->ps->velocity);
    } else {
        VectorNormalize(pm->ps->velocity);
        VectorScale(pm->ps->velocity, forward, pm->ps->velocity);
    }
}

static void PM_NoclipMove(void) {
    float speed, drop, friction, control, newspeed;
    int i;
    vec3_t wishvel;
    float fmove, smove;
    vec3_t wishdir;
    float wishspeed;
    float scale;

    pm->ps->viewheight = DEFAULT_VIEWHEIGHT;

    speed = VectorLength(pm->ps->velocity);
    if (speed < 1) {
        VectorCopy(vec3_origin, pm->ps->velocity);
    } else {
        drop = 0;

        friction = pm_friction * 1.5f;
        control = speed < pm_stopspeed ? pm_stopspeed : speed;
        drop += control * friction * pml.frametime;

        newspeed = speed - drop;
        if (newspeed < 0)
            newspeed = 0;
        newspeed /= speed;

        VectorScale(pm->ps->velocity, newspeed, pm->ps->velocity);
    }

    scale = PM_CmdScale(&pm->cmd);

    fmove = pm->cmd.forwardmove;
    smove = pm->cmd.rightmove;

    for (i = 0; i < 3; i++)
        wishvel[i] = pml.forward[i] * fmove + pml.right[i] * smove;
    wishvel[2] += pm->cmd.upmove;

    VectorCopy(wishvel, wishdir);
    wishspeed = VectorNormalize(wishdir);
    wishspeed *= scale;

    PM_Accelerate(wishdir, wishspeed, pm_walkAccel);

    VectorMA(pm->ps->origin, pml.frametime, pm->ps->velocity, pm->ps->origin);
}

static int PM_FootstepForSurface(void) {
    if (pml.groundTrace.surfaceFlags & SURF_NOSTEPS) {
        return 0;
    }
    if (pml.groundTrace.surfaceFlags & SURF_METALSTEPS) {
        return EV_FOOTSTEP_METAL;
    }
    return EV_FOOTSTEP;
}

static void PM_CrashLand(void) {
    float delta;
    float dist;
    float vel, acc;
    float t;
    float a, b, c, den;

    if (pm->ps->pm_flags & PMF_BACKWARDS_JUMP) {
        PM_ForceLegsAnim(LEGS_LANDB);
    } else {
        PM_ForceLegsAnim(LEGS_LAND);
    }

    pm->ps->legsTimer = TIMER_LAND;

    dist = pm->ps->origin[2] - pml.previous_origin[2];
    vel = pml.previous_velocity[2];
    acc = -pm->ps->gravity;

    a = acc / 2;
    b = vel;
    c = -dist;

    den = b * b - 4 * a * c;
    if (den < 0) {
        return;
    }
    t = (-b - sqrt(den)) / (2 * a);

    delta = vel + t * acc;
    delta = delta * delta * 0.0001;
    if (pm->ps->pm_flags & PMF_DUCKED) {
        delta *= 2;
    }

    if (pm->waterlevel == 3) {
        return;
    }

    if (pm->waterlevel == 2) {
        delta *= 0.25;
    }
    if (pm->waterlevel == 1) {
        delta *= 0.5;
    }

    if (delta < 1) {
        return;
    }

    if (!(pml.groundTrace.surfaceFlags & SURF_NODAMAGE)) {
        if (delta > 60) {
            PM_AddEvent(EV_FALL_FAR);
        } else if (delta > 40) {
            if (pm->ps->stats[STAT_HEALTH] > 0) {
                PM_AddEvent(EV_FALL_MEDIUM);
            }
        } else if (delta > 7) {
            PM_AddEvent(EV_FALL_SHORT);
        } else if (!pm->noFootsteps) {
            PM_AddEvent(PM_FootstepForSurface());
        }
    }

    pm->ps->bobCycle = 0;
}

static int PM_CorrectAllSolid(trace_t* trace) {
    int i, j, k;
    vec3_t point;

    if (pm->debugLevel) {
        Com_Printf("%i:allsolid\n", c_pmove);
    }

    for (i = -1; i <= 1; i++) {
        for (j = -1; j <= 1; j++) {
            for (k = -1; k <= 1; k++) {
                point[0] = pm->ps->origin[0] + (float)i;
                point[1] = pm->ps->origin[0] + (float)j;
                point[2] = pm->ps->origin[0] + (float)k;
                pm->trace(trace, point, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
                if (!trace->allsolid) {
                    point[0] = pm->ps->origin[0];
                    point[1] = pm->ps->origin[1];
                    point[2] = pm->ps->origin[2] - 0.25;

                    pm->trace(trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
                    pml.groundTrace = *trace;
                    return qtrue;
                }
            }
        }
    }

    pm->ps->groundEntityNum = ENTITYNUM_NONE;
    pml.groundPlane = qfalse;
    pml.walking = qfalse;

    return qfalse;
}

static void PM_GroundTraceMissed(void) {
    trace_t trace;
    vec3_t point;

    if (pm->ps->groundEntityNum != ENTITYNUM_NONE) {
        if (pm->debugLevel) {
            Com_Printf("%i:lift\n", c_pmove);
        }

        VectorCopy(pm->ps->origin, point);
        point[2] -= 64;

        pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
        if (trace.fraction == 1.0) {
            if (pm->cmd.forwardmove >= 0) {
                PM_ForceLegsAnim(LEGS_JUMP);
                pm->ps->pm_flags &= ~PMF_BACKWARDS_JUMP;
            } else {
                PM_ForceLegsAnim(LEGS_JUMPB);
                pm->ps->pm_flags |= PMF_BACKWARDS_JUMP;
            }
        }
    }

    pm->ps->groundEntityNum = ENTITYNUM_NONE;
    pml.groundPlane = qfalse;
    pml.walking = qfalse;
}

static void PM_GroundTrace(void) {
    vec3_t point;
    trace_t trace;

    point[0] = pm->ps->origin[0];
    point[1] = pm->ps->origin[1];
    point[2] = pm->ps->origin[2] - 0.25;

    pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, point, pm->ps->clientNum, pm->tracemask);
    pml.groundTrace = trace;

    if (trace.allsolid) {
        if (!PM_CorrectAllSolid(&trace))
            return;
    }

    if (trace.fraction == 1.0) {
        PM_GroundTraceMissed();
        pml.groundPlane = qfalse;
        pml.walking = qfalse;
        return;
    }

    if (pm->ps->velocity[2] > 0 && DotProduct(pm->ps->velocity, trace.plane.normal) > 10) {
        if (pm->debugLevel) {
            Com_Printf("%i:kickoff\n", c_pmove);
        }
        if (pm->cmd.forwardmove >= 0) {
            PM_ForceLegsAnim(LEGS_JUMP);
            pm->ps->pm_flags &= ~PMF_BACKWARDS_JUMP;
        } else {
            PM_ForceLegsAnim(LEGS_JUMPB);
            pm->ps->pm_flags |= PMF_BACKWARDS_JUMP;
        }

        pm->ps->groundEntityNum = ENTITYNUM_NONE;
        pml.groundPlane = qfalse;
        pml.walking = qfalse;
        return;
    }

    if (trace.plane.normal[2] < MIN_WALK_NORMAL) {
        if (pm->debugLevel) {
            Com_Printf("%i:steep\n", c_pmove);
        }
        pm->ps->groundEntityNum = ENTITYNUM_NONE;
        pml.groundPlane = qtrue;
        pml.walking = qfalse;
        return;
    }

    pml.groundPlane = qtrue;
    pml.walking = qtrue;

    if (pm->ps->pm_flags & PMF_TIME_WATERJUMP) {
        pm->ps->pm_flags &= ~(PMF_TIME_WATERJUMP | PMF_TIME_LAND);
        pm->ps->pm_time = 0;
    }

    if (pm->ps->groundEntityNum == ENTITYNUM_NONE) {
        if (pm->debugLevel) {
            Com_Printf("%i:Land\n", c_pmove);
        }

        PM_CrashLand();

        if (pml.previous_velocity[2] < -200) {
            pm->ps->pm_flags |= PMF_TIME_LAND;
            pm->ps->pm_time = 250;
        }
    }

    pm->ps->groundEntityNum = trace.entityNum;

    PM_AddTouchEnt(trace.entityNum);
}

static void PM_SetWaterLevel(void) {
    vec3_t point;
    int cont;

    pm->waterlevel = 0;

    point[0] = pm->ps->origin[0];
    point[1] = pm->ps->origin[1];
    point[2] = pm->ps->origin[2] + MINS_Z + 1;
    cont = pm->pointcontents(point, pm->ps->clientNum);

    pm->watertype = 0;
    if (cont & MASK_WATER) {
        int sample = (pm->ps->viewheight - MINS_Z) / 2;
        pm->watertype = cont;
        pm->waterlevel = 1;
        point[2] = pm->ps->origin[2] + MINS_Z + sample;
        cont = pm->pointcontents(point, pm->ps->clientNum);
        if (cont & MASK_WATER) {
            pm->waterlevel = 2;
            point[2] = pm->ps->origin[2] + pm->ps->viewheight;
            cont = pm->pointcontents(point, pm->ps->clientNum);
            if (cont & MASK_WATER) {
                pm->waterlevel = 3;
            }
        }
    }
}

static void PM_CheckDuck(void) {
    trace_t trace;

    if (pm->ps->powerups[PW_INVULNERABILITY]) {
        if (pm->ps->pm_flags & PMF_INVULEXPAND) {
            VectorSet(pm->mins, -42, -42, -42);
            VectorSet(pm->maxs, 42, 42, 42);
        } else {
            VectorSet(pm->mins, -15, -15, MINS_Z);
            VectorSet(pm->maxs, 15, 15, 16);
        }
        pm->ps->pm_flags |= PMF_DUCKED;
        pm->ps->viewheight = CROUCH_VIEWHEIGHT;
        return;
    }
    pm->ps->pm_flags &= ~PMF_INVULEXPAND;

    pm->mins[0] = -15;
    pm->mins[1] = -15;

    pm->maxs[0] = 15;
    pm->maxs[1] = 15;

    pm->mins[2] = MINS_Z;

    if (pm->ps->pm_type == PM_DEAD) {
        pm->maxs[2] = -8;
        pm->ps->viewheight = DEAD_VIEWHEIGHT;
        return;
    }

    if (pm->cmd.upmove < 0) {
        pm->ps->pm_flags |= PMF_DUCKED;
        if (pm->ps->crouchTime == 0) {
            pm->ps->crouchTime = pm->cmd.serverTime;
        }
    } else {
        if (pm->ps->pm_flags & PMF_DUCKED) {
            pm->maxs[2] = 32;
            pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, pm->ps->origin, pm->ps->clientNum, pm->tracemask);
            if (!trace.allsolid)
                pm->ps->pm_flags &= ~PMF_DUCKED;
        }
    }

    if (pm->ps->pm_flags & PMF_DUCKED) {
        pm->maxs[2] = 16;
        pm->ps->viewheight = CROUCH_VIEWHEIGHT;
    } else {
        pm->maxs[2] = 32;
        pm->ps->viewheight = DEFAULT_VIEWHEIGHT;
    }
}

static void PM_Footsteps(void) {
    float bobmove;
    int old;
    qboolean footstep;

    pm->xyspeed = sqrt(pm->ps->velocity[0] * pm->ps->velocity[0] + pm->ps->velocity[1] * pm->ps->velocity[1]);

    if (pm->ps->groundEntityNum == ENTITYNUM_NONE) {
        if (pm->ps->powerups[PW_INVULNERABILITY]) {
            PM_ContinueLegsAnim(LEGS_IDLECR);
        }
        if (pm->waterlevel > 1) {
            PM_ContinueLegsAnim(LEGS_SWIM);
        }
        return;
    }

    if (!pm->cmd.forwardmove && !pm->cmd.rightmove) {
        if (pm->xyspeed < 5) {
            pm->ps->bobCycle = 0;
            if (pm->ps->pm_flags & PMF_DUCKED) {
                PM_ContinueLegsAnim(LEGS_IDLECR);
            } else {
                PM_ContinueLegsAnim(LEGS_IDLE);
            }
        }
        return;
    }

    footstep = qfalse;

    if (pm->ps->pm_flags & PMF_DUCKED) {
        bobmove = 0.5;
        if (pm->ps->pm_flags & PMF_BACKWARDS_RUN) {
            PM_ContinueLegsAnim(LEGS_BACKCR);
        } else {
            PM_ContinueLegsAnim(LEGS_WALKCR);
        }
    } else if (pm->cmd.buttons & BUTTON_WALKING) {
        bobmove = 0.3f;
        if (pm->ps->pm_flags & PMF_BACKWARDS_RUN) {
            PM_ContinueLegsAnim(LEGS_BACKWALK);
        } else {
            PM_ContinueLegsAnim(LEGS_WALK);
        }
    } else {
        bobmove = 0.4f;
        if (pm->ps->pm_flags & PMF_BACKWARDS_RUN) {
            PM_ContinueLegsAnim(LEGS_BACK);
        } else {
            PM_ContinueLegsAnim(LEGS_RUN);
        }
        footstep = qtrue;
    }

    old = pm->ps->bobCycle;
    pm->ps->bobCycle = (int)(old + bobmove * pml.msec) & 255;
    if (((old + 64) ^ (pm->ps->bobCycle + 64)) & 128) {
        if (pm->waterlevel == 0) {
            if (footstep && !pm->noFootsteps) {
                PM_AddEvent(PM_FootstepForSurface());
            }
        } else if (pm->waterlevel == 1) {
            PM_AddEvent(EV_FOOTSPLASH);
        } else if (pm->waterlevel == 2) {
            PM_AddEvent(EV_SWIM);
        }
    }
}

static void PM_WaterEvents(void) {
    if (!pml.previous_waterlevel && pm->waterlevel) {
        PM_AddEvent(EV_WATER_TOUCH);
    }

    if (pml.previous_waterlevel && !pm->waterlevel) {
        PM_AddEvent(EV_WATER_LEAVE);
    }

    if (pm->ps->pm_type != PM_DEAD) {
        if (pml.previous_waterlevel != 3 && pm->waterlevel == 3) {
            PM_AddEvent(EV_WATER_UNDER);
        }

        if (!pm->ps->powerups[PW_BATTLESUIT] && pml.previous_waterlevel == 3 && pm->waterlevel != 3) {
            PM_AddEvent(EV_WATER_CLEAR);
        }
    }
}

static void PM_BeginWeaponChange(int weapon) {
    if (weapon <= WP_NONE || weapon > WP_NUM_WEAPONS) {
        return;
    }

    if (!(pm->ps->stats[STAT_WEAPONS] & (1 << weapon))) {
        return;
    }

    if (pm->ps->weaponstate == WEAPON_DROPPING) {
        return;
    }

    PM_AddEvent(EV_CHANGE_WEAPON);

    if (weapon == WP_NUM_WEAPONS) {
        PM_StartTorsoAnim(TORSO_STAND2);
        pm->ps->weaponstate = WEAPON_READY;
        pm->ps->weapon = weapon;
        return;
    }

    pm->ps->weaponstate = WEAPON_DROPPING;
    pm->ps->weaponTime += PM_Q3APromode() ? 0 : pm_weaponDropTime;
    PM_StartTorsoAnim(TORSO_DROP);
}

static void PM_FinishWeaponChange(void) {
    int weapon;

    weapon = pm->cmd.weapon;
    if (weapon < WP_NONE || weapon > WP_NUM_WEAPONS) {
        weapon = WP_NONE;
    }

    if (!(pm->ps->stats[STAT_WEAPONS] & (1 << weapon))) {
        weapon = WP_NONE;
    }

    pm->ps->weapon = weapon;
    pm->ps->weaponstate = WEAPON_RAISING;
    pm->ps->weaponTime += PM_Q3APromode() ? 0 : pm_weaponRaiseTime;
    PM_StartTorsoAnim(TORSO_RAISE);
}

static void PM_TorsoAnimation(void) {
    if (pm->ps->weaponstate == WEAPON_READY) {
        if (pm->ps->weapon == WP_GAUNTLET || pm->ps->weapon == WP_NUM_WEAPONS) {
            PM_ContinueTorsoAnim(TORSO_STAND2);
        } else {
            PM_ContinueTorsoAnim(TORSO_STAND);
        }
        return;
    }
}

static void PM_Weapon(void) {
    int addTime;

    if (pm->ps->pm_flags & PMF_ZOOM) {
        return;
    }

    if (pm->ps->pm_flags & PMF_RESPAWNED) {
        return;
    }

    if (pm->ps->stats[STAT_HEALTH] <= 0) {
        pm->ps->weapon = WP_NONE;
        return;
    }

    if ((pm->cmd.buttons & BUTTON_ATTACK)
        && !(pm->ps->pm_flags & PMF_FROZEN)
        && (pm->ps->ammo[pm->ps->weapon] != 0 || pm->ps->weapon == WP_GRAPPLING_HOOK)) {
        pm->ps->eFlags |= EF_FIRING;
    }

    if (pm->cmd.buttons & BUTTON_USE_HOLDABLE) {
        if (!(pm->ps->pm_flags & PMF_USE_ITEM_HELD)) {
            int tag = bg_itemlist[pm->ps->stats[STAT_HOLDABLE_ITEM]].giTag;

            pm->ps->pm_flags |= PMF_USE_ITEM_HELD;
            if (tag != HI_FLIGHT
                && !(tag == HI_MEDKIT && pm->ps->stats[STAT_HEALTH] >= (pm->ps->stats[STAT_MAX_HEALTH] + 25))) {
                PM_AddEvent(EV_USE_ITEM0 + tag);
                pm->ps->stats[STAT_HOLDABLE_ITEM] = 0;
            }
            return;
        }
    } else {
        pm->ps->pm_flags &= ~PMF_USE_ITEM_HELD;
    }

    if (pm->q3aPhysics.osp) {
        if (pm->ps->stats[Q3A_STAT_OSP_RAIL_DELAY] > 0) {
            pm->ps->stats[Q3A_STAT_OSP_RAIL_DELAY] -= pml.msec;
        }
        if (pm->ps->stats[Q3A_STAT_OSP_WEAPON_DELAY] > 0) {
            pm->ps->stats[Q3A_STAT_OSP_WEAPON_DELAY] -= pml.msec;
        }
    }
    if (pm->ps->weaponTime > 0) {
        pm->ps->weaponTime -= pml.msec;
    }

    if (pm->ps->weaponTime <= 0 || pm->ps->weaponstate != WEAPON_FIRING) {
        if (pm->ps->weapon != pm->cmd.weapon) {
            PM_BeginWeaponChange(pm->cmd.weapon);
        }
    }

    if (pm->ps->weaponTime > 0) {
        return;
    }

    if (pm->ps->weaponstate == WEAPON_DROPPING) {
        PM_FinishWeaponChange();
        return;
    }

    if (pm->q3aPhysics.osp && pm->ps->weapon == WP_RAILGUN &&
        pm->ps->stats[Q3A_STAT_OSP_RAIL_DELAY] > 0) {
        return;
    }
    if (pm->ps->weaponstate == WEAPON_RAISING) {
        pm->ps->weaponstate = WEAPON_READY;
        if (pm->ps->weapon == WP_GAUNTLET || pm->ps->weapon == WP_NUM_WEAPONS) {
            PM_StartTorsoAnim(TORSO_STAND2);
        } else {
            PM_StartTorsoAnim(TORSO_STAND);
        }
        return;
    }

    if (pm->ps->weapon == WP_NUM_WEAPONS) {
        return;
    }

    if (!(pm->cmd.buttons & BUTTON_ATTACK) || (pm->ps->pm_flags & PMF_FROZEN)) {
        pm->ps->weaponTime = 0;
        pm->ps->weaponstate = WEAPON_READY;
        return;
    }

    if (pm->ps->pm_flags & PMF_TIME_GRAPPLE) {
        pm->ps->weaponTime = 0;
        pm->ps->weaponstate = WEAPON_READY;
        pm->ps->eFlags &= ~EF_FIRING;
        pm->ps->pm_flags &= ~PMF_TIME_GRAPPLE;
        return;
    }

    if (pm->ps->weapon == WP_GAUNTLET) {
        if (!pm->gauntletHit) {
            pm->ps->weaponTime = 0;
            pm->ps->weaponstate = WEAPON_READY;
            return;
        }
        PM_StartTorsoAnim(TORSO_ATTACK2);
    } else {
        PM_StartTorsoAnim(TORSO_ATTACK);
    }

    pm->ps->weaponstate = WEAPON_FIRING;

    if (!pm->ps->ammo[pm->ps->weapon]) {
        PM_AddEvent(EV_NOAMMO);
        pm->ps->weaponTime += PM_Q3APromode() ? 100 : 500;
        return;
    }

    if (pm->ps->ammo[pm->ps->weapon] != -1) {
        pm->ps->ammo[pm->ps->weapon]--;
    }

    PM_AddEvent(EV_FIRE_WEAPON);

    addTime = bg_weaponReloadTime[pm->ps->weapon];

    if (pm->q3aPhysics.osp) {
        int mode = pm->q3aPhysics.ospMode;
        qboolean cpma = (mode & Q3A_OSP_CPMA) != 0;
        if (pm->ps->weapon == WP_GRENADE_LAUNCHER && !cpma && (mode & Q3A_OSP_PROMODE)) {
            addTime = 700;
        } else if (pm->ps->weapon == WP_LIGHTNING && cpma) {
            addTime = 66;
        } else if (pm->ps->weapon == WP_RAILGUN) {
            addTime = (mode & Q3A_OSP_FAST_RAIL) ? 1000 : cpma ? 1250 : 1500;
            pm->ps->stats[Q3A_STAT_OSP_RAIL_DELAY] = cpma ? 1250 : 1500;
        }
        pm->ps->stats[Q3A_STAT_OSP_WEAPON_DELAY] =
            (mode & Q3A_OSP_WEAPON_DELAY) ? ((mode & Q3A_OSP_FAST_RAIL) ? 100 : 200) : 0;
        if (pm->ps->powerups[PW_HASTE]) {
            if (pm->ps->weapon == WP_RAILGUN) {
                pm->ps->stats[Q3A_STAT_OSP_RAIL_DELAY] /= 1.3f;
            }
            pm->ps->stats[Q3A_STAT_OSP_WEAPON_DELAY] /= 1.3f;
        }
    }

    if (pm->ps->powerups[PW_HASTE]) {
        addTime /= 1.3f;
    }

    pm->ps->weaponTime += addTime;
}

static void PM_Animate(void) {
    if (pm->cmd.buttons & BUTTON_GESTURE) {
        if (pm->ps->torsoTimer == 0) {
            PM_StartTorsoAnim(TORSO_GESTURE);
            pm->ps->torsoTimer = TIMER_GESTURE;
            PM_AddEvent(EV_TAUNT);
        }
    } else if (pm->cmd.buttons & BUTTON_GETFLAG) {
        if (pm->ps->torsoTimer == 0) {
            PM_StartTorsoAnim(TORSO_GETFLAG);
            pm->ps->torsoTimer = 600;
        }
    } else if (pm->cmd.buttons & BUTTON_GUARDBASE) {
        if (pm->ps->torsoTimer == 0) {
            PM_StartTorsoAnim(TORSO_GUARDBASE);
            pm->ps->torsoTimer = 600;
        }
    } else if (pm->cmd.buttons & BUTTON_PATROL) {
        if (pm->ps->torsoTimer == 0) {
            PM_StartTorsoAnim(TORSO_PATROL);
            pm->ps->torsoTimer = 600;
        }
    } else if (pm->cmd.buttons & BUTTON_FOLLOWME) {
        if (pm->ps->torsoTimer == 0) {
            PM_StartTorsoAnim(TORSO_FOLLOWME);
            pm->ps->torsoTimer = 600;
        }
    } else if (pm->cmd.buttons & BUTTON_AFFIRMATIVE) {
        if (pm->ps->torsoTimer == 0) {
            PM_StartTorsoAnim(TORSO_AFFIRMATIVE);
            pm->ps->torsoTimer = 600;
        }
    } else if (pm->cmd.buttons & BUTTON_NEGATIVE) {
        if (pm->ps->torsoTimer == 0) {
            PM_StartTorsoAnim(TORSO_NEGATIVE);
            pm->ps->torsoTimer = 600;
        }
    }
}

static void PM_DropTimers(void) {
    if (pm->ps->pm_time) {
        if (pml.msec >= pm->ps->pm_time) {
            pm->ps->pm_flags &= ~PMF_ALL_TIMES;
            pm->ps->pm_time = 0;
        } else {
            pm->ps->pm_time -= pml.msec;
        }
    }

    if (pm->ps->legsTimer > 0) {
        pm->ps->legsTimer -= pml.msec;
        if (pm->ps->legsTimer < 0) {
            pm->ps->legsTimer = 0;
        }
    }

    if (pm->ps->torsoTimer > 0) {
        pm->ps->torsoTimer -= pml.msec;
        if (pm->ps->torsoTimer < 0) {
            pm->ps->torsoTimer = 0;
        }
    }
}

void PM_UpdateViewAngles(playerState_t* ps, const usercmd_t* cmd) {
    short temp;
    int i;

    if (ps->pm_type == PM_INTERMISSION || ps->pm_type == PM_TUTORIAL) {
        return;
    }

    if (ps->pm_type != PM_SPECTATOR && (ps->stats[STAT_HEALTH] <= 0 || (ps->pm_flags & PMF_FOLLOW))) {
        return;
    }

    for (i = 0; i < 3; i++) {
        temp = cmd->angles[i] + ps->delta_angles[i];
        if (i == PITCH) {
            if (temp > 16000) {
                ps->delta_angles[i] = 16000 - cmd->angles[i];
                temp = 16000;
            } else if (temp < -16000) {
                ps->delta_angles[i] = -16000 - cmd->angles[i];
                temp = -16000;
            }
        }
        ps->viewangles[i] = SHORT2ANGLE(temp);
    }
}

// OSP2-BE PM_FinalizeVelocity. Keep the division order used by qagame.
static void PM_FinalizeVelocity(void) {
    const q3aPhysics_t* physics = &pm->q3aPhysics;
    int fps = physics->lockFps;
    if ((fps || physics->accurate) && pm->ps->stats[STAT_HEALTH] > 0) {
        float amount = fps ? 0.2f : 0.5f;
        float factor;
        int i;

        if (!fps) {
            fps = physics->accurate == 2 ? 125 : 75;
            if (VectorLengthSquared(pm->ps->velocity) < 0.25f) {
                VectorClear(pm->ps->velocity);
                return;
            }
        }
        factor = (float)pml.msec / (1000.0f / (float)fps);
        for (i = 0; i < 3; i++) {
            float velocity = pm->ps->velocity[i];
            if (fabsf(velocity - pml.previous_velocity[i]) > amount / factor) {
                pm->ps->velocity[i] += velocity < 0.0f ? -amount * factor : amount * factor;
            }
        }
    } else if (!physics->floatVelocity && !(pm->ps->powerups[PW_FLIGHT] && !pml.groundPlane)) {
        trap_SnapVector(pm->ps->velocity);
    }
}

void PmoveSingle(pmove_t* pmove) {
    pm = pmove;

    c_pmove++;

    pm->numtouch = 0;
    pm->watertype = 0;
    pm->waterlevel = 0;

    PM_SetMovementConfig();

    if (pm->ps->stats[STAT_HEALTH] <= 0 && !pm->ps->powerups[PW_FREEZE]) {
        pm->tracemask &= ~CONTENTS_BODY;
    }

    if (abs(pm->cmd.forwardmove) > 64 || abs(pm->cmd.rightmove) > 64) {
        pm->cmd.buttons &= ~BUTTON_WALKING;
    }

    if (pm->cmd.buttons & BUTTON_TALK) {
        pm->ps->eFlags |= EF_TALK;
    } else {
        pm->ps->eFlags &= ~EF_TALK;
    }

    pm->ps->eFlags &= ~EF_FIRING;

    if (pm->ps->stats[STAT_HEALTH] > 0 &&
        !(pm->cmd.buttons & (BUTTON_ATTACK | BUTTON_USE_HOLDABLE))) {
        pm->ps->pm_flags &= ~PMF_RESPAWNED;
    }

    if (pmove->cmd.buttons & BUTTON_TALK) {
        pmove->cmd.buttons = BUTTON_TALK;
        pmove->cmd.forwardmove = 0;
        pmove->cmd.rightmove = 0;
        pmove->cmd.upmove = 0;
    }

    memset(&pml, 0, sizeof(pml));

    pml.msec = pmove->cmd.serverTime - pm->ps->commandTime;
    if (pml.msec < 1) {
        pml.msec = 1;
    } else if (pml.msec > 200) {
        pml.msec = 200;
    }
    pm->ps->commandTime = pmove->cmd.serverTime;

    VectorCopy(pm->ps->origin, pml.previous_origin);

    VectorCopy(pm->ps->velocity, pml.previous_velocity);

    pml.frametime = pml.msec * 0.001;

    PM_UpdateViewAngles(pm->ps, &pm->cmd);

    AngleVectors(pm->ps->viewangles, pml.forward, pml.right, pml.up);

    if (pm->cmd.upmove < 10) {
        pm->ps->pm_flags &= ~PMF_JUMP_HELD;
    }

    if (pm->cmd.forwardmove < 0) {
        pm->ps->pm_flags |= PMF_BACKWARDS_RUN;
    } else if (pm->cmd.forwardmove > 0 || (pm->cmd.forwardmove == 0 && pm->cmd.rightmove)) {
        pm->ps->pm_flags &= ~PMF_BACKWARDS_RUN;
    }

    if (pm->ps->pm_type >= PM_DEAD) {
        pm->cmd.forwardmove = 0;
        pm->cmd.rightmove = 0;
        pm->cmd.upmove = 0;
    }

    if (pm->ps->pm_type == PM_SPECTATOR) {
        PM_CheckDuck();
        PM_FlyMove();
        PM_DropTimers();
        return;
    }

    if (pm->ps->pm_type == PM_NOCLIP) {
        PM_NoclipMove();
        PM_DropTimers();
        return;
    }

    if (pm->ps->pm_type == PM_FREEZE) {
        return;
    }

    if (pm->ps->pm_type == PM_TUTORIAL) {
        return;
    }

    if (pm->ps->pm_type == PM_INTERMISSION) {
        return;
    }

    PM_SetWaterLevel();
    pml.previous_waterlevel = pmove->waterlevel;

    PM_CheckDuck();

    PM_GroundTrace();

    if (pml.groundPlane && !BG_Q3MSKMovement(&pm->q3aPhysics) &&
        (pm->q3aPhysics.ratFlags & Q3A_RAT_NOOVERBOUNCE) &&
        DotProduct(pm->ps->velocity, pml.groundTrace.plane.normal) < 0.0f) {
        PM_ClipVelocity(pm->ps->velocity, pml.groundTrace.plane.normal,
                        pm->ps->velocity, OVERCLIP);
    }
    if (pm->ps->pm_type == PM_DEAD) {
        PM_DeadMove();
    }
    PM_DropTimers();

    if (pm->q3aPhysics.osp && !BG_Q3MSKMovement(&pm->q3aPhysics)) {
        if (pm->ps->stats[Q3A_STAT_OSP_PHYS] > 0) {
            pm->ps->stats[Q3A_STAT_OSP_PHYS] -= pml.msec;
        } else {
            pm->ps->stats[Q3A_STAT_OSP_STEP] = 0;
        }
    }
    if (pm->ps->powerups[PW_FLIGHT]) {
        PM_FlyMove();
    } else if (pm->ps->pm_flags & PMF_GRAPPLE_PULL) {
        PM_GrappleMove();
        PM_AirMove();
    } else if (pm->ps->pm_flags & PMF_TIME_WATERJUMP) {
        PM_WaterJumpMove();
    } else if (pm->waterlevel > 1) {
        PM_WaterMove();
    } else if (pml.walking) {
        PM_WalkMove();
    } else {
        PM_AirMove();
    }

    PM_Animate();

    PM_GroundTrace();
    PM_SetWaterLevel();

    PM_Weapon();

    PM_TorsoAnimation();

    PM_Footsteps();

    PM_WaterEvents();
    PM_FinalizeVelocity();
}

void Pmove(pmove_t* pmove) {
    int finalTime;

    finalTime = pmove->cmd.serverTime;

    if (finalTime < pmove->ps->commandTime) {
        return;
    }

    if (finalTime > pmove->ps->commandTime + 1000) {
        pmove->ps->commandTime = finalTime - 1000;
    }

    pmove->ps->pmove_framecount = (pmove->ps->pmove_framecount + 1) & ((1 << PS_PMOVEFRAMECOUNTBITS) - 1);

    while (pmove->ps->commandTime != finalTime) {
        int msec;
        int maxMsec = 66;
        if (pmove->fixedMsec > 0) {
            maxMsec = pmove->fixedMsec;
        }

        msec = finalTime - pmove->ps->commandTime;

        if (msec > maxMsec) {
            msec = maxMsec;
        }
        pmove->cmd.serverTime = pmove->ps->commandTime + msec;
        PmoveSingle(pmove);

        if (pmove->ps->pm_flags & PMF_JUMP_HELD) {
            pmove->cmd.upmove = 20;
        }
    }
}
