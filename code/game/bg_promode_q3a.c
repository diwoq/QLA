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

// OSP2-BE CPM_UpdateSettings and CPM_PM_Aircontrol.
// CS 806 selects the rules. A q3msk movement lock changes movement only.
qboolean PM_Q3APromode(void) {
    return (pm->q3aPhysics.ospMode & (Q3A_OSP_PROMODE | Q3A_OSP_CPMA)) != 0;
}

static qboolean PM_Q3AAlternateWater(void) {
    return !BG_Q3MSKMovement(&pm->q3aPhysics) &&
           (pm->q3aPhysics.ospMode & (Q3A_OSP_PROMODE | Q3A_OSP_CQ3 | Q3A_OSP_CPMA));
}

void PM_SetMovementConfig(void) {
    qboolean water = PM_Q3AAlternateWater();
    qboolean promode = PM_Q3APromode();
    qboolean promodeMovement = promode && !BG_Q3MSKMovement(&pm->q3aPhysics);
    pm_airControl = promodeMovement ? 150.0f : 0.0f;
    pm_airAccel = 1.0f;
    pm_airStopAccel = promodeMovement ? 2.5f : 1.0f;
    pm_strafeAccel = promodeMovement ? 70.0f : 1.0f;
    pm_walkAccel = promodeMovement ? 15.0f : 10.0f;
    pm_wishSpeed = promodeMovement ? 30.0f : 400.0f;
    pm_wateraccelerate = water ? 5.0f : 4.0f;
    pm_waterfriction = water ? 0.5f : 1.0f;
    pm_waterSwimScale = water ? 0.54f : 0.5f;
    pm_waterWadeScale = water ? 0.585f : pm->q3aPhysics.osp ? 0.7f : 0.5f;
}

void PM_AirControl(vec3_t wishdir, float wishspeed) {
    float zspeed, speed, dot, k;
    int i;
    if ((pm->ps->movementDir != 0 && pm->ps->movementDir != 4) || wishspeed == 0) {
        return;
    }

    zspeed = pm->ps->velocity[2];
    pm->ps->velocity[2] = 0;
    speed = VectorNormalize(pm->ps->velocity);

    dot = DotProduct(pm->ps->velocity, wishdir);
    k = 32.0f * pm_airControl * dot * dot * pml.frametime;

    if (dot > 0) {
        for (i = 0; i < 2; i++) {
            pm->ps->velocity[i] = pm->ps->velocity[i] * speed + wishdir[i] * k;
        }
        VectorNormalize(pm->ps->velocity);
    }

    for (i = 0; i < 2; i++) {
        pm->ps->velocity[i] *= speed;
    }
    pm->ps->velocity[2] = zspeed;
}
