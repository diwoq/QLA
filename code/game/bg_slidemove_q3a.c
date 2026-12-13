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

#define MAX_CLIP_PLANES 5
qboolean PM_SlideMove(qboolean gravity) {
    int bumpcount, numbumps;
    vec3_t dir;
    float d;
    int numplanes;
    vec3_t planes[MAX_CLIP_PLANES];
    vec3_t primal_velocity;
    vec3_t clipVelocity;
    int i, j, k;
    trace_t trace;
    vec3_t end;
    float time_left;
    float into;
    vec3_t endVelocity;
    vec3_t endClipVelocity;

    numbumps = 4;

    VectorCopy(pm->ps->velocity, primal_velocity);

    if (gravity) {
        VectorCopy(pm->ps->velocity, endVelocity);
        endVelocity[2] -= pm->ps->gravity * pml.frametime;
        pm->ps->velocity[2] = (pm->ps->velocity[2] + endVelocity[2]) * 0.5;
        primal_velocity[2] = endVelocity[2];
        if (pml.groundPlane) {
            PM_ClipVelocity(pm->ps->velocity, pml.groundTrace.plane.normal,
                            pm->ps->velocity, OVERCLIP);
        }
    }

    time_left = pml.frametime;

    if (pml.groundPlane) {
        numplanes = 1;
        VectorCopy(pml.groundTrace.plane.normal, planes[0]);
    } else {
        numplanes = 0;
    }

    VectorNormalize2(pm->ps->velocity, planes[numplanes]);
    numplanes++;

    for (bumpcount = 0; bumpcount < numbumps; bumpcount++) {
        VectorMA(pm->ps->origin, time_left, pm->ps->velocity, end);

        pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, end, pm->ps->clientNum, pm->tracemask);

        if (trace.allsolid) {
            pm->ps->velocity[2] = 0;
            return qtrue;
        }

        if (trace.fraction > 0) {
            VectorCopy(trace.endpos, pm->ps->origin);
        }

        if (trace.fraction == 1) {
            break;
        }

        PM_AddTouchEnt(trace.entityNum);

        time_left -= time_left * trace.fraction;

        if (numplanes >= MAX_CLIP_PLANES) {
            VectorClear(pm->ps->velocity);
            return qtrue;
        }

        for (i = 0; i < numplanes; i++) {
            if (DotProduct(trace.plane.normal, planes[i]) > 0.99) {
                VectorAdd(trace.plane.normal, pm->ps->velocity, pm->ps->velocity);
                break;
            }
        }
        if (i < numplanes) {
            continue;
        }
        VectorCopy(trace.plane.normal, planes[numplanes]);
        numplanes++;

        for (i = 0; i < numplanes; i++) {
            into = DotProduct(pm->ps->velocity, planes[i]);
            if (into >= 0.1) {
                continue;
            }

            if (-into > pml.impactSpeed) {
                pml.impactSpeed = -into;
            }

            PM_ClipVelocity(pm->ps->velocity, planes[i], clipVelocity, OVERCLIP);

            if (gravity) {
                PM_ClipVelocity(endVelocity, planes[i], endClipVelocity, OVERCLIP);
            }

            for (j = 0; j < numplanes; j++) {
                if (j == i) {
                    continue;
                }
                if (DotProduct(clipVelocity, planes[j]) >= 0.1) {
                    continue;
                }

                PM_ClipVelocity(clipVelocity, planes[j], clipVelocity, OVERCLIP);

                if (gravity) {
                    PM_ClipVelocity(endClipVelocity, planes[j], endClipVelocity, OVERCLIP);
                }

                if (DotProduct(clipVelocity, planes[i]) >= 0) {
                    continue;
                }

                CrossProduct(planes[i], planes[j], dir);
                VectorNormalize(dir);
                d = DotProduct(dir, pm->ps->velocity);
                VectorScale(dir, d, clipVelocity);

                if (gravity) {
                    CrossProduct(planes[i], planes[j], dir);
                    VectorNormalize(dir);
                    d = DotProduct(dir, endVelocity);
                    VectorScale(dir, d, endClipVelocity);
                }

                for (k = 0; k < numplanes; k++) {
                    if (k == i || k == j) {
                        continue;
                    }
                    if (DotProduct(clipVelocity, planes[k]) >= 0.1) {
                        continue;
                    }

                    VectorClear(pm->ps->velocity);
                    return qtrue;
                }
            }

            VectorCopy(clipVelocity, pm->ps->velocity);

            if (gravity) {
                VectorCopy(endClipVelocity, endVelocity);
            }

            break;
        }
    }

    if (gravity) {
        VectorCopy(endVelocity, pm->ps->velocity);
    }

    if (pm->ps->pm_time) {
        VectorCopy(primal_velocity, pm->ps->velocity);
    }

    return (bumpcount != 0);
}


void PM_StepSlideMove(qboolean gravity) {
    vec3_t start_o, start_v;
    trace_t trace;
    vec3_t up, down;
    float stepSize;
    const float actualStepHeight = STEPSIZE;
    qboolean lock = BG_Q3MSKMovement(&pm->q3aPhysics);
    qboolean ospStep = pm->q3aPhysics.osp && !lock;
    float upVelocity;

    VectorCopy(pm->ps->origin, start_o);
    VectorCopy(pm->ps->velocity, start_v);

    if (PM_SlideMove(gravity) == 0) {
        return;
    }

    if (ospStep && (pm->ps->pm_flags & PMF_GRAPPLE_PULL)) {
        return;
    }
    VectorCopy(start_o, down);
    down[2] -= actualStepHeight;
    pm->trace(&trace, start_o, pm->mins, pm->maxs, down, pm->ps->clientNum, pm->tracemask);
    upVelocity = pm->ps->velocity[2];
    if (lock && upVelocity > 0.0f && upVelocity < 1.0f / 64.0f) {
        upVelocity = 0.0f;
    }
    if (upVelocity > 0.0f && (trace.fraction == 1.0f || trace.plane.normal[2] < 0.7f)) {
        int mode = pm->q3aPhysics.ospMode;
        int jumpLimit = (mode & Q3A_OSP_CPMA) ? 380 : (mode & Q3A_OSP_PROMODE) ? 370 : 270;
        if (!ospStep || upVelocity > jumpLimit || pm->ps->stats[Q3A_STAT_OSP_PHYS] <= 0) {
            return;
        }
    }

    VectorCopy(start_o, up);
    up[2] += actualStepHeight;

    pm->trace(&trace, ospStep ? up : start_o, pm->mins, pm->maxs, up, pm->ps->clientNum, pm->tracemask);
    if (trace.allsolid) {
        if (pm->debugLevel) {
            Com_Printf("%i:bend can't step\n", c_pmove);
        }
        return;
    }

    if (ospStep) {
        stepSize = actualStepHeight;
        VectorCopy(up, pm->ps->origin);
    } else {
        stepSize = trace.endpos[2] - start_o[2];
        VectorCopy(trace.endpos, pm->ps->origin);
    }
    VectorCopy(start_v, pm->ps->velocity);

    PM_SlideMove(gravity);

    VectorCopy(pm->ps->origin, down);
    down[2] -= stepSize;
    pm->trace(&trace, pm->ps->origin, pm->mins, pm->maxs, down, pm->ps->clientNum, pm->tracemask);
    if (!trace.allsolid) {
        VectorCopy(trace.endpos, pm->ps->origin);
    }

    if (trace.fraction < 1.0f) {
        if (ospStep && pm->ps->stats[Q3A_STAT_OSP_STEP]) {
            // OSP clips only XY during a double jump.
            vec3_t clipped;
            PM_ClipVelocity(pm->ps->velocity, trace.plane.normal, clipped, OVERCLIP);
            pm->ps->velocity[0] = clipped[0];
            pm->ps->velocity[1] = clipped[1];
            return;
        }
        PM_ClipVelocity(pm->ps->velocity, trace.plane.normal, pm->ps->velocity, OVERCLIP);
    }
    if (pm->ps->pm_type != PM_DEAD && pm->ps->origin[2] - start_o[2] > 2.0f) {
        float delta = pm->ps->origin[2] - start_o[2];
        PM_AddEvent(delta < 7.0f ? EV_STEP_4 : delta < 11.0f ? EV_STEP_8 : delta < 15.0f ? EV_STEP_12 : EV_STEP_16);
    }
}
