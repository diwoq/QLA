/*
cg_teamtasks_cmds.c
Ported from OSP2-BE. Active only in cgame_q3a.
*/
#include "cg_local.h"

#ifdef CGAME_Q3A


int Quantize(float value, float minVal, float maxVal, int bits)
{
	int levels;
	float normalized;
	int quantized;

	levels = (1 << bits) - 1;
	if (value <= minVal)
		return 0;
	if (value >= maxVal)
		return levels;
	normalized = (value - minVal) / (maxVal - minVal);
	quantized = (int)(normalized * levels + 0.5f);
	return quantized;
}

float Dequantize(int quantized, float minVal, float maxVal, int bits)
{
	int levels;
	float normalized;

	levels = (1 << bits) - 1;
	normalized = (float)quantized / (float)levels;
	return minVal + normalized * (maxVal - minVal);
}

qboolean CG_Q3AUnfreezeGamename(void)
{
	return !Q_stricmp(Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), "gamename"), "unfreeze");
}

void CG_DrawPicWithColor(float x, float y, float w, float h, const vec4_t color, qhandle_t shader)
{
	if (!shader)
		return;
	trap_R_SetColor(color);
	CG_AdjustFrom640(&x, &y, &w, &h);
	trap_R_DrawStretchPic(x, y, w, h, 0, 0, 1, 1, shader);
	trap_R_SetColor(NULL);
}

void CG_OSPDrawStringNew(float x, float y, const char* string, const vec4_t setColor,
                         vec4_t shadowColor, float charWidth, float charHeight, int maxWidth,
                         int flags, int fontIndex, vec4_t background, vec4_t border, vec4_t borderColor)
{
	(void)shadowColor;
	(void)maxWidth;
	(void)fontIndex;
	(void)background;
	(void)border;
	(void)borderColor;
	if (!string || !string[0])
		return;
	if ((flags & 0x8) && charWidth > 0.0f)
		x -= CG_DrawStrlen(string) * charWidth * 0.5f;
	CG_DrawStringExt((int)x, (int)y, string, setColor, qfalse, qtrue,
	                 (int)charWidth > 0 ? (int)charWidth : SMALLCHAR_WIDTH,
	                 (int)charHeight > 0 ? (int)charHeight : SMALLCHAR_HEIGHT, 0);
}

void QDECL CG_PrintOnce(const char* msg, ...)
{
	va_list argptr;
	char text[1024];
	static char last[1024];

	va_start(argptr, msg);
	Q_vsnprintf(text, sizeof(text), msg, argptr);
	va_end(argptr);
	if (!Q_stricmp(text, last))
		return;
	Q_strncpyz(last, text, sizeof(last));
	CG_Printf("%s", text);
}

const char* CG_LoadLine(const char* ptr, char* out, int outSize)
{
	const char* result;
	int size;

	if (!ptr)
		return ptr;
	result = strchr(ptr, 0x0d);
	if (!result) {
		result = strchr(ptr, 0x0a);
		if (!result)
			result = strchr(ptr, 0);
	}
	if (!result)
		return result;
	size = (int)(result - ptr);
	if (size >= outSize)
		size = outSize - 1;
	memcpy(out, ptr, size);
	out[size] = '\0';
	if (*result == '\r')
		result++;
	if (*result == '\n')
		result++;
	return result;
}

void CG_StringMakeEscapeCharRAW(const char* in, char* out, int max)
{
	int i, l;
	qboolean fix_color = qfalse;

	l = 0;
	for (i = 0; in[i] && l < max - 5; ++i) {
		out[l++] = in[i];
		if (fix_color) {
			out[l++] = '^';
			out[l++] = '7';
			out[l++] = in[i];
			fix_color = qfalse;
		}
		if (in[i] == '^') {
			out[l++] = '^';
			if ((in[i + 1] >= '0' && in[i + 1] <= '9') ||
			    (in[i + 1] >= 'a' && in[i + 1] <= 'z') ||
			    (in[i + 1] >= 'A' && in[i + 1] <= 'Z'))
				fix_color = qtrue;
		}
	}
	out[l] = '\0';
}

qboolean CG_IsClientFreeFloat(void)
{
	return cg.snap && cg.snap->ps.pm_type == PM_SPECTATOR;
}

qboolean CG_GetDeadInFreeze(int clientNum)
{
	(void)clientNum;
	return qfalse;
}

float CG_TanHalfFov(float fovDegrees)
{
	return tan(fovDegrees * (float)M_PI / 360.0f);
}

static void CG_TaskFovTrig(float* tanX, float* tanY, float* sinX, float* cosX, float* sinY, float* cosY)
{
	float halfX = cg.refdef.fov_x * (float)M_PI / 360.0f;
	float halfY = cg.refdef.fov_y * (float)M_PI / 360.0f;

	*sinX = sin(halfX);
	*cosX = cos(halfX);
	*sinY = sin(halfY);
	*cosY = cos(halfY);
	*tanX = *sinX / *cosX;
	*tanY = *sinY / *cosY;
}

qboolean CG_WorldToScreen(const vec3_t world, float* x, float* y)
{
	vec3_t trans;
	float px, py, z, tanX, tanY, invZ, xc, yc;
	float sinX, cosX, sinY, cosY;

	VectorSubtract(world, cg.refdef.vieworg, trans);
	px = DotProduct(trans, cg.refdef.viewaxis[1]);
	py = DotProduct(trans, cg.refdef.viewaxis[2]);
	z = DotProduct(trans, cg.refdef.viewaxis[0]);
	if (z <= 0.001f)
		return qfalse;
	CG_TaskFovTrig(&tanX, &tanY, &sinX, &cosX, &sinY, &cosY);
	xc = (float)SCREEN_WIDTH * 0.5f;
	yc = (float)SCREEN_HEIGHT * 0.5f;
	invZ = 1.0f / z;
	*x = xc - px * (xc / tanX) * invZ;
	*y = yc - py * (yc / tanY) * invZ;
	return qtrue;
}

void CG_ColorWhitenSmart(vec3_t rgb, float* alpha, float strength)
{
	float luminance, factor, absStrength;
	qboolean dark;

	(void)alpha;
	if (strength == 0.0f)
		return;
	dark = strength < 0.0f;
	absStrength = dark ? -strength : strength;
	luminance = rgb[0] * 0.299f + rgb[1] * 0.587f + rgb[2] * 0.114f;
	factor = dark ? absStrength * luminance : absStrength * (1.0f - luminance);
	if (factor <= 0.0f)
		return;
	if (factor > 1.0f)
		factor = 1.0f;
	if (dark) {
		rgb[0] -= rgb[0] * factor;
		rgb[1] -= rgb[1] * factor;
		rgb[2] -= rgb[2] * factor;
	} else {
		rgb[0] += (1.0f - rgb[0]) * factor;
		rgb[1] += (1.0f - rgb[1]) * factor;
		rgb[2] += (1.0f - rgb[2]) * factor;
	}
}


qboolean CG_ComputeHudBorderWorldPos(vec3_t origin, float markerRadius, float offsetScale, vec3_t outWorldPos)
{
	vec3_t dir;
	float front, left, up;
	vec3_t flu;
	float r;
		float tanX, tanY, cosX, cosY, sinX, sinY;
	float phi, cosPhi, sinPhi;
	float dist, ratio;
	float circleSz;
	float rX, rY;
	float h1, h2, len;
	float edgeRadius;
	vec3_t offset;
	vec3_t middleOfPlane;
	vec3_t planeAxis[2];

	VectorSubtract(origin, cg.refdef.vieworg, dir);
	front = DotProduct(dir, cg.refdef.viewaxis[0]);
	left = DotProduct(dir, cg.refdef.viewaxis[1]);
	up = DotProduct(dir, cg.refdef.viewaxis[2]);
	flu[0] = front;
	flu[1] = left;
	flu[2] = up;

	r = VectorLength(flu);
	if (r < 0.001f)
	{
		return qfalse;
	}

	CG_TaskFovTrig(&tanX, &tanY, &sinX, &cosX, &sinY, &cosY);

	/* Inside the view: the azimuth is within the horizontal half-angle and the elevation
	   within the vertical one. Compared by tangent and sine, no angles needed. */
	if (front > 0.0f && fabs(flu[1]) < front * tanX && fabs(flu[2]) < r * sinY)
	{
		return qfalse;
	}

	dist = 8.0f;
	circleSz = 100.0f;
	ratio = tanY / tanX;

	phi = atan2(-flu[2], flu[1]);
	edgeRadius = markerRadius;
	if (edgeRadius < 0.1f)
	{
		edgeRadius = 0.1f;
	}

	VectorScale(cg.refdef.viewaxis[0], dist, middleOfPlane);
	rX = dist / cosX;
	rY = dist / cosY;
	VectorScale(cg.refdef.viewaxis[1], rX * sinX - edgeRadius, planeAxis[0]);
	VectorScale(cg.refdef.viewaxis[2], -(rY * sinY - edgeRadius), planeAxis[1]);

	cosPhi = cos(phi);
	sinPhi = sin(phi);
	if (fabs(cosPhi) < 0.001f)
	{
		cosPhi = (cosPhi >= 0.0f) ? 0.001f : -0.001f;
	}
	if (fabs(sinPhi) < 0.001f)
	{
		sinPhi = (sinPhi >= 0.0f) ? 0.001f : -0.001f;
	}

	r = cosPhi * circleSz;
	VectorScale(planeAxis[0], r, offset);
	r = sinPhi * circleSz / ratio;
	VectorMA(offset, r, planeAxis[1], offset);

	h1 = fabs(rX * sinX - edgeRadius) / fabs(cosPhi);
	h2 = fabs(rY * sinY - edgeRadius) / fabs(sinPhi);
	if (h2 < h1)
	{
		h1 = h2;
	}
	len = VectorLength(offset);
	if (len > h1)
	{
		VectorScale(offset, h1 / len, offset);
	}

	if (offsetScale > 0.0f && offsetScale < 1.0f)
	{
		VectorScale(offset, offsetScale, offset);
	}

	VectorAdd(middleOfPlane, offset, offset);
	VectorAdd(cg.refdef.vieworg, offset, outWorldPos);
	return qtrue;
}

void CG_HudBorderMarker(vec3_t origin, vec4_t color, float radius, qhandle_t shader, int baseAngle)
{
	vec3_t dir;
	float front, left, up;
	vec3_t flu;
	vec3_t worldPos;
	float hfov_x;
	float tanX;
	float phi;
	float markerRadius;
	refEntity_t ent;

	if (!shader)
	{
		return;
	}

	(void)hfov_x;
	tanX = CG_TanHalfFov(cg.refdef.fov_x);
	markerRadius = 0.5f * radius * tanX;
	if (markerRadius < 0.1f)
	{
		markerRadius = 0.1f;
	}

	if (!CG_ComputeHudBorderWorldPos(origin, markerRadius, 1.0f, worldPos))
	{
		return;
	}

	VectorSubtract(origin, cg.refdef.vieworg, dir);
	front = DotProduct(dir, cg.refdef.viewaxis[0]);
	left = DotProduct(dir, cg.refdef.viewaxis[1]);
	up = DotProduct(dir, cg.refdef.viewaxis[2]);
	flu[0] = front;
	flu[1] = left;
	flu[2] = up;
	phi = atan2(-flu[2], flu[1]);

	memset(&ent, 0, sizeof(ent));
	ent.reType = RT_SPRITE;
	ent.renderfx = RF_FIRST_PERSON | RF_DEPTHHACK;
	ent.rotation = phi / (float)M_PI * 180.0f + (float)baseAngle;
	ent.radius = markerRadius;
	ent.customShader = shader;
	ent.shaderRGBA[0] = (byte)(color[0] * 255.0f);
	ent.shaderRGBA[1] = (byte)(color[1] * 255.0f);
	ent.shaderRGBA[2] = (byte)(color[2] * 255.0f);
	ent.shaderRGBA[3] = (byte)(color[3] * 168.0f);
	VectorCopy(worldPos, ent.origin);

	trap_R_AddRefEntityToScene(&ent);
}
centity_t* CG_Q3AFrozenBodyForClient(int clientNum)
{
	int i;

	if (!cgs.q3aFreeze || clientNum < 0 || clientNum >= MAX_CLIENTS)
		return NULL;
	for (i = MAX_CLIENTS; i < MAX_GENTITIES; i++)
	{
		centity_t* cent;

		cent = &cg_entities[i];
		if (cent->currentValid && CG_Q3AFrozenBodyOwner(&cent->currentState) == clientNum)
			return cent;
	}
	return NULL;
}

void CG_DrawRotatedPic(float x, float y, float w, float h, qhandle_t shader, float angle, const vec4_t color)
{
	refEntity_t ent;
	float dist;
	vec3_t centerPos;
	float radius;
	float dx;
	float dy;
	float offsetX;
	float offsetY;
	vec3_t rightOffset;
	vec3_t upOffset;
	int r, g, b, a;

	if (!shader)
	{
		return;
	}

	// Initialize entity
	memset(&ent, 0, sizeof(ent));

	// Convert color to byte values
	r = (int)(color[0] * 255.0f);
	g = (int)(color[1] * 255.0f);
	b = (int)(color[2] * 255.0f);
	a = (int)(color[3] * 255.0f);

	if (r > 255) r = 255;
	if (g > 255) g = 255;
	if (b > 255) b = 255;
	if (a > 255) a = 255;
	if (r < 0) r = 0;
	if (g < 0) g = 0;
	if (b < 0) b = 0;
	if (a < 0) a = 0;

	// Calculate FOV

	// Calculate position based on screen coordinates
	// Convert screen position to 3D position in front of camera
	dist = 64.0f; // Distance in front of camera

	// Offset from center of screen (in 640x480 coordinates)
	dx = x - (float)SCREEN_WIDTH * 0.5f;
	dy = y - (float)SCREEN_HEIGHT * 0.5f;

	// Convert screen offset to 3D offset on plane in front of camera
	offsetX = dx * CG_TanHalfFov(cg.refdef.fov_x) / (SCREEN_WIDTH * 0.5f) * dist;
	offsetY = -dy * CG_TanHalfFov(cg.refdef.fov_y) / (SCREEN_HEIGHT * 0.5f) * dist; // Negative because screen Y increases downward

	// Start from center position in front of camera
	VectorScale(cg.refdef.viewaxis[0], dist, centerPos);

	// Add right offset (viewaxis[1] is right vector)
	VectorScale(cg.refdef.viewaxis[1], offsetX, rightOffset);

	// Add up offset (viewaxis[2] is up vector)
	VectorScale(cg.refdef.viewaxis[2], offsetY, upOffset);

	// Combine all offsets
	VectorAdd(cg.refdef.vieworg, centerPos, ent.origin);
	VectorAdd(ent.origin, rightOffset, ent.origin);
	VectorAdd(ent.origin, upOffset, ent.origin);

	// Calculate size based on screen size and FOV
	// Convert screen width to 3D radius
	radius = w * 0.5f * CG_TanHalfFov(cg.refdef.fov_x) / (SCREEN_WIDTH * 0.5f) * dist;
	ent.radius = radius;

	if (ent.radius < 0.1f)
	{
		ent.radius = 0.1f;
	}

	// Set sprite entity properties
	ent.reType = RT_SPRITE;
	ent.renderfx = RF_FIRST_PERSON | RF_DEPTHHACK;
	ent.rotation = angle; // Rotation in degrees (clockwise)
	ent.customShader = shader;
	ent.shaderRGBA[0] = r;
	ent.shaderRGBA[1] = g;
	ent.shaderRGBA[2] = b;
	ent.shaderRGBA[3] = a;

	// Add to main 3D scene (must be called before trap_R_RenderScene)
	trap_R_AddRefEntityToScene(&ent);
}
qboolean CG_CrosshairSolidClearToPoint(const vec3_t start, const vec3_t endPoint)
{
	trace_t trace;

	if (!start || !endPoint)
	{
		return qfalse;
	}

	CG_Trace(&trace, start, vec3_origin, vec3_origin, endPoint,
	         cg.snap ? cg.snap->ps.clientNum : -1, CONTENTS_SOLID);
	return trace.fraction >= 0.99f;
}

qboolean CG_CrosshairInspectingWorldPoint(const vec3_t worldPoint, float radius)
{
	vec3_t  start;
	vec3_t  delta;
	vec3_t  closest;
	float   along;
	float   perpSq;
	float   radiusSq;

	if (!cg.snap || !worldPoint || radius <= 0.0f)
	{
		return qfalse;
	}

	VectorCopy(cg.refdef.vieworg, start);
	if (!CG_CrosshairSolidClearToPoint(start, worldPoint))
	{
		return qfalse;
	}

	VectorSubtract(worldPoint, start, delta);
	along = DotProduct(delta, cg.refdef.viewaxis[0]);
	if (along <= 0.0f)
	{
		return qfalse;
	}

	VectorMA(start, along, cg.refdef.viewaxis[0], closest);
	perpSq = DistanceSquared(worldPoint, closest);
	radiusSq = radius * radius;
	return perpSq <= radiusSq;
}

int CG_CrosshairTarget(vec3_t itemPos)
{
	trace_t trace;
	vec3_t start, end;
	centity_t* cent;
	clientInfo_t* ci;
	int frozenClientNum;

	VectorCopy(cg.refdef.vieworg, start);
	VectorMA(start, 131072, cg.refdef.viewaxis[0], end);

	/* Use MASK_SHOT to detect both players and items */
	CG_Trace(&trace, start, vec3_origin, vec3_origin, end,
	         cg.snap->ps.clientNum, MASK_SHOT);

	// Check if looking at a frozen entity
	if (trace.entityNum >= MAX_CLIENTS && trace.entityNum < MAX_GENTITIES)
	{
		cent = &cg_entities[trace.entityNum];
		if (CG_Q3AFrozenBodyOwner(&cent->currentState) >= 0)
		{
			frozenClientNum = CG_Q3AFrozenBodyOwner(&cent->currentState);
			if (frozenClientNum >= 0 && frozenClientNum < MAX_CLIENTS)
			{
				ci = &cgs.clientinfo[frozenClientNum];
				if (ci->infoValid)
				{
					VectorCopy(cent->lerpOrigin, itemPos);
					itemPos[2] += 24.0f; /* Offset above frozen body */
					if (CG_IS_ENEMY_SIMPLE(ci))
					{
						return 6;  // frozen enemy
					}
					else
					{
						return 5;  // frozen ally
					}
				}
			}
		}
	}

	// Check if looking at a player
	if (trace.entityNum < MAX_CLIENTS)
	{
		centity_t* playerCent;

		ci = &cgs.clientinfo[trace.entityNum];
		if (!ci->infoValid)
		{
			return 1;  // nothing (invalid)
		}

		// Check for flag carriers in CTF mode
		if (cgs.gametype == GT_CTF)
		{
			// Get player entity to check powerups
			playerCent = &cg_entities[trace.entityNum];
			if (playerCent && playerCent->currentValid)
			{
				// Check if player has red flag
				if (playerCent->currentState.powerups & (1 << PW_REDFLAG))
				{
					VectorCopy(playerCent->lerpOrigin, itemPos);
					itemPos[2] += 24.0f;
					return 13;  // red flag carrier
				}
				// Check if player has blue flag
				if (playerCent->currentState.powerups & (1 << PW_BLUEFLAG))
				{
					VectorCopy(playerCent->lerpOrigin, itemPos);
					itemPos[2] += 24.0f;
					return 14;  // blue flag carrier
				}
			}
		}

		if (CG_IS_ENEMY_SIMPLE(ci))
		{
			return 2;  // enemy
		}
		return 1;  // nothing (ally)
	}

	{
		int i;
		centity_t* checkCent;
		gitem_t* checkItem;
		int checkItemIndex;
		vec3_t itemOrigin;
		vec3_t mins, maxs;
		trace_t hboxTrace;
		float hbox_height, hbox_size_xy;
		clipHandle_t cmodel;

		for (i = 0; i < MAX_GENTITIES; i++)
		{
			checkCent = &cg_entities[i];
			if (checkCent->currentState.eType != ET_ITEM)
				continue;
			/* Skip items that are picked up or removed (same checks as in CG_Item) */
			if (!checkCent->currentState.modelindex || (checkCent->currentState.eFlags & EF_NODRAW))
				continue;
			if (!checkCent->currentValid)
				continue;

			checkItemIndex = checkCent->currentState.modelindex;
			if (checkItemIndex >= 1 && checkItemIndex < bg_numItems)
			{
				checkItem = &bg_itemlist[checkItemIndex];
				if (checkItem->classname && (
				            !Q_stricmp(checkItem->classname, "item_armor_body") ||
				            !Q_stricmp(checkItem->classname, "item_health_mega") ||
				            !Q_stricmp(checkItem->classname, "item_quad") ||
				            !Q_stricmp(checkItem->classname, "item_regen") ||
				            !Q_stricmp(checkItem->classname, "item_enviro") ||
				            !Q_stricmp(checkItem->classname, "item_haste") ||
				            !Q_stricmp(checkItem->classname, "item_armor_combat") ||
				            !Q_stricmp(checkItem->classname, "item_health") ||
				            !Q_stricmp(checkItem->classname, "item_health_large") ||
				            (cgs.gametype == GT_CTF && (
				                 !Q_stricmp(checkItem->classname, "team_CTF_redflag") ||
				                 !Q_stricmp(checkItem->classname, "team_CTF_blueflag")))))
				{
					/* Get item position (before bob), used for hitbox trace and visibility */
					VectorCopy(checkCent->lerpOrigin, itemOrigin);
					hbox_size_xy = 16.0f;
					mins[0] = mins[1] = -hbox_size_xy;
					mins[2] = -8.0f;
					maxs[0] = maxs[1] = hbox_size_xy;
					if (cgs.gametype == GT_CTF && checkItem->giType == IT_TEAM &&
					        (checkItem->giTag == PW_REDFLAG || checkItem->giTag == PW_BLUEFLAG))
						hbox_height = 60.0f;
					else
						hbox_height = 40.0f;
					maxs[2] = hbox_height;

					cmodel = trap_CM_TempBoxModel(mins, maxs);
					trap_CM_TransformedBoxTrace(&hboxTrace, start, end,
					                            vec3_origin, vec3_origin, cmodel,
					                            MASK_SHOT, itemOrigin, vec3_origin);

					if (hboxTrace.fraction < 1.0f)
					{
						if (CG_CrosshairSolidClearToPoint(start, itemOrigin))
						{
							VectorCopy(itemOrigin, itemPos);

							/* Use giType/giTag/quantity instead of Q_stricmp */
							if (checkItem->giType == IT_POWERUP)
							{
								switch (checkItem->giTag)
								{
									case PW_QUAD:
										return 7;   /* quaddamage */
									case PW_REGEN:
										return 8;   /* regeneration */
									case PW_BATTLESUIT:
										return 9;   /* battlesuit */
									case PW_HASTE:
										return 10;  /* haste */
									default:
										break;
								}
							}
							else if (checkItem->giType == IT_TEAM && cgs.gametype == GT_CTF)
							{
								if (checkItem->giTag == PW_REDFLAG)  return 15;  /* red flag */
								if (checkItem->giTag == PW_BLUEFLAG) return 16;  /* blue flag */
							}
							else if (checkItem->giType == IT_ARMOR)
							{
								if (checkItem->quantity >= 100) return 3;   /* red armor */
								if (checkItem->quantity >= 50)  return 11;  /* yellow armor */
							}
							else if (checkItem->giType == IT_HEALTH)
							{
								if (checkItem->quantity >= 100) return 4;  /* megahealth */
								return 12;  /* health 25 and 50 */
							}
						}
					}
				}
			}
		}
	}
	return 1;  // nothing
}
void CG_TeamTaskMark(vec3_t coord, int markType, int clientNum, int toClient)
{
	teamTaskMark_t* mark;
	vec3_t center;
	int i;
	int writeIndex;
	centity_t* cent;
	qboolean playerAvailable;
	qboolean isOverheadMark;
	qboolean isHereWarnDead;
	qboolean isTopSlotMark;

	if (!cg.teamMarkers.teamTaskEnabled || !markType)
		return;

	if (0)
	{
		if (cg.teamMarkers.teamTaskFlags & CG_TEAMTASK_MARKSOUND)
		{
			sfxHandle_t soundToPlay;

			soundToPlay = 0;
			if (cg_teamTaskNewSounds.integer & 1 && cgs.media.pingSimpleSoundNew)
			{
				soundToPlay = cgs.media.pingSimpleSoundNew;
			}
			else if (cgs.media.pingSimpleSound)
			{
				soundToPlay = cgs.media.pingSimpleSound;
			}
			if (soundToPlay)
			{
				trap_S_StartLocalSound(soundToPlay, CHAN_ANNOUNCER);
			}
		}
		return;
	}

	/* One pack pass: remove marks to be replaced before adding new (O(n) not O(n²)) */
	isOverheadMark = (markType == OSPTASK_YES || markType == OSPTASK_NO || markType == OSPTASK_THANKS ||
	                  markType == OSPTASK_MEDIC || markType == OSPTASK_HERE_ALIVE);
	isHereWarnDead = (markType == OSPTASK_HERE_DEAD || markType == OSPTASK_WARN_DEAD);
	/* Top/overhead slot: own FP overlay + overhead sprites — one active per client */
	isTopSlotMark = (isOverheadMark || toClient == 1 ||
	                 markType == OSPTASK_HERE_FLAG || isHereWarnDead);
	if (clientNum >= 0 && clientNum < MAX_CLIENTS && cg.teamMarkers.numTeamTaskMarks > 0)
	{
		writeIndex = 0;
		for (i = 0; i < cg.teamMarkers.numTeamTaskMarks; i++)
		{
			mark = &cg.teamMarkers.teamTaskMarks[i];
			/* Remove: same client+type, same client top-slot group, PLAYERDEAD when adding HERE/WARN_DEAD */
			if (mark->clientNum == clientNum &&
			        (mark->markType == markType ||
			         (isTopSlotMark && (mark->isOverhead || mark->isPickup ||
			                           mark->markType == OSPTASK_HERE_FLAG ||
			                           mark->markType == OSPTASK_HERE_DEAD ||
			                           mark->markType == OSPTASK_WARN_DEAD)) ||
			         (isHereWarnDead && mark->markType == OSPTASK_PLAYERDEAD)))
			{
				continue;
			}
			if (writeIndex != i)
			{
				cg.teamMarkers.teamTaskMarks[writeIndex] = cg.teamMarkers.teamTaskMarks[i];
			}
			writeIndex++;
		}
		cg.teamMarkers.numTeamTaskMarks = writeIndex;
	}

	/* Check if we have space for new mark */
	if (cg.teamMarkers.numTeamTaskMarks >= MAX_TEAMTASK_MARKS)
	{
		/* Remove oldest mark */
		for (i = 0; i < MAX_TEAMTASK_MARKS - 1; i++)
		{
			cg.teamMarkers.teamTaskMarks[i] = cg.teamMarkers.teamTaskMarks[i + 1];
		}
		cg.teamMarkers.numTeamTaskMarks = MAX_TEAMTASK_MARKS - 1;
	}

	mark = &cg.teamMarkers.teamTaskMarks[cg.teamMarkers.numTeamTaskMarks];
	cg.teamMarkers.numTeamTaskMarks++;

	/* Store markType directly (no overhead flag anymore) */
	mark->markType = markType;

	/* Check if this is an overhead mark type (YES, NO, THANKS, MEDIC, or HERE_ALIVE) - if so, track player dynamically */
	/* Also check for pickup marks (isPickup=true) - they should track player if available */
	playerAvailable = qfalse;
	if ((isOverheadMark || (toClient == 1)) && clientNum >= 0 && clientNum < MAX_CLIENTS)
	{
		/* Special case for local player - use predicted player entity */
		if (clientNum == cg.clientNum)
		{
			cent = &cg.predictedPlayerEntity;
			/* Player is available - use their position above head */
			VectorCopy(cent->lerpOrigin, mark->origin);
			mark->origin[2] += 48.0f; /* Offset above head */
			playerAvailable = qtrue;
		}
		else
		{
			/* Try to find player entity */
			for (i = 0; i < MAX_GENTITIES; i++)
			{
				cent = &cg_entities[i];
				if (cent->currentState.eType == ET_PLAYER &&
				        cent->currentState.clientNum == clientNum &&
				        cent->currentValid)
				{
					/* Player is available - use their position above head */
					VectorCopy(cent->lerpOrigin, mark->origin);
					mark->origin[2] += 48.0f; /* Offset above head */
					playerAvailable = qtrue;
					break;
				}
			}
		}
	}

	/* If player not available or not an overhead/pickup mark, use coordinates from message */
	/* Note: WARN_ALIVE coordinates are set inline in CG_ClientInfoUpdateTeamTask do_aim_point (cg_players.c) */
	if (!playerAvailable)
	{
		VectorCopy(coord, center);
		VectorCopy(center, mark->origin);
	}

	mark->startTime = cg.time;
	mark->endTime = cg.time + cg.teamMarkers.markDurationMs;
	mark->clientNum = clientNum; /* Always store sender's clientNum (whose mark it is) */
	mark->isOverhead = isOverheadMark;
	mark->isPickup = (toClient == 1); /* True if this is a pickup mark (toClient=1) */



	CG_GetTeamTaskMarkerShaderAndColor(mark->markType, &mark->shader, mark->color, qfalse, mark->clientNum, mark->isPickup, &mark->worldSpriteShader);
	CG_GetTeamTaskMarkerShaderAndColor(mark->markType, &mark->markerShader, mark->markerColor, qtrue, mark->clientNum, mark->isPickup, NULL);


	/* Play sound when mark appears */

	/* our own mark sent from a killcam replay: no sound over it, the mark at the top says it went out */
	if ((cg.teamMarkers.teamTaskFlags & CG_TEAMTASK_MARKSOUND) &&
	        qtrue)
	{
		sfxHandle_t soundToPlay;
		soundToPlay = 0;

		if (markType == OSPTASK_PLAYERDEAD && cgs.media.pingDeathSound)
		{
			soundToPlay = cgs.media.pingDeathSound;
		}
		else if (markType == OSPTASK_YES)
		{
			if (cg_teamTaskNewSounds.integer & 2 && cgs.media.pingAcceptSoundNew)
			{
				soundToPlay = cgs.media.pingAcceptSoundNew;
			}
			else if (cgs.media.pingAcceptSound)
			{
				soundToPlay = cgs.media.pingAcceptSound;
			}
		}
		else if (markType == OSPTASK_NO)
		{
			if (cg_teamTaskNewSounds.integer & 4 && cgs.media.pingDenySoundNew)
			{
				soundToPlay = cgs.media.pingDenySoundNew;
			}
			else if (cgs.media.pingDenySound)
			{
				soundToPlay = cgs.media.pingDenySound;
			}
		}
		else if (mark->isPickup && cgs.media.pingPickupSound)
		{
			soundToPlay = cgs.media.pingPickupSound;
		}
		else if ((markType == OSPTASK_WARN_ALIVE || markType == OSPTASK_WARN_DEAD) && cgs.media.pingAttentionSound)
		{
			soundToPlay = cgs.media.pingAttentionSound;
		}
		else
		{
			if (cg_teamTaskNewSounds.integer & 1 && cgs.media.pingSimpleSoundNew)
			{
				soundToPlay = cgs.media.pingSimpleSoundNew;
			}
			else if (cgs.media.pingSimpleSound)
			{
				soundToPlay = cgs.media.pingSimpleSound;
			}
		}

		if (soundToPlay)
		{
			trap_S_StartLocalSound(soundToPlay, CHAN_ANNOUNCER);
		}
	}
}
void CG_MuteTasks_f(void)
{
	int p;

	if (trap_Argc() < 2)
	{
		CG_TeamTaskFilterDump();
		CG_Printf("\nusage: %s <player ID>\n", CG_Argv(0));
		return;
	}

	p = atoi(CG_Argv(1));
	if (p < MAX_CLIENTS && cgs.clientinfo[p].infoValid)
	{
		CG_TeamTaskFilterAddName(cgs.clientinfo[p].name);
		CG_TeamTaskFilterSaveFile(CG_TEAMTASKFILTER_DEFAULT_FILE);
		CG_Printf("\n^1Player %s team tasks are muted\n", cgs.clientinfo[p].name);
	}
	else
	{
		CG_Printf("\n^1Wrong player ID\n");
	}
}

void CG_UnMuteTasks_f(void)
{
	int p;

	if (trap_Argc() < 2)
	{
		CG_TeamTaskFilterDump();
		CG_Printf("\nusage: %s <player ID>\n", CG_Argv(0));
		return;
	}

	p = atoi(CG_Argv(1));
	if (p < MAX_CLIENTS && cgs.clientinfo[p].infoValid)
	{
		CG_TeamTaskFilterDeleteName(cgs.clientinfo[p].name);
		CG_TeamTaskFilterSaveFile(CG_TEAMTASKFILTER_DEFAULT_FILE);
		CG_Printf("\n^2Player %s team tasks are unmuted\n", cgs.clientinfo[p].name);
	}
	else
	{
		CG_Printf("\n^1Wrong player ID\n");
	}
}

void CG_SendTeamTaskMark(int toClient, int templateID)
{
	int packed;
	int x;
	int y;
	int z;
	trace_t trace;
	vec3_t start;
	vec3_t end;

	if (!cg_teamTask.integer)
	{
		return;
	}
	if (cgs.gametype < GT_TEAM)
	{
		CG_PrintOnce("^3There are no teams\n");
		return;
	}
	if (!CG_IsTeamTaskSupported())
	{
		return;
	}
	if (0)
	{
		return;
	}
	if (cg.intermissionStarted)
	{
		return;
	}
	if (!CG_IS_LOCAL_CLIENT_ON_SCREEN())
	{
		return;
	}
	if (CG_IS_DEAD())
	{
		return;
	}
	/* Freeze death-cam: only tHere/tWarn dead path (AtPosition) */
	if (CG_IS_LOCAL_CLIENT_1STPOS_FROZEN())
	{
		return;
	}
	/* Check if we are in spectator/following mode */
	if (cg.predictedPlayerState.pm_type == PM_SPECTATOR)
	{
		return;
	}
	/* Check if local player is spectator */
	if (cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR)
	{
		return;
	}

	/* Anti-flood check 1: fast limit (not more than once per 150ms) */
	if (!TokenBucket_Consume(&cg.teamMarkers.sendCommandBucketFast, cg.time))
	{
		return; /* anti-flood: too many commands sent in short time */
	}
	/* Anti-flood check 2: bucket limit (6 tokens, 800ms refill) */
	if (!TokenBucket_Consume(&cg.teamMarkers.sendCommandBucket, cg.time))
	{
		return; /* anti-flood: bucket limit exceeded */
	}
	/* Anti-flood check 3: flood protection (16 tokens, 1100ms refill) */
	if (!TokenBucket_Consume(&cg.teamMarkers.sendCommandBucketFlood, cg.time))
	{
		return; /* anti-flood: flood protection activated */
	}

	/* Use view direction for positioning (like original) */
	VectorCopy(cg.refdef.vieworg, start);
	VectorMA(start, 131072, cg.refdef.viewaxis[0], end);

	CG_Trace(&trace, start, vec3_origin, vec3_origin, end,
	         cg.snap->ps.clientNum, CONTENTS_SOLID);

	// x = Quantize(trace.endpos[0], cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MIN : -3000, cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MAX : 3000, 7);
	// y = Quantize(trace.endpos[1], cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MIN : -3000, cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MAX : 3000, 7);
	// z = Quantize(trace.endpos[2], cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MIN : -3000, cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MAX : 3000, 7);

	x = Quantize(trace.endpos[0], -3000, 3000, 7);
	y = Quantize(trace.endpos[1], -3000, 3000, 7);
	z = Quantize(trace.endpos[2], -3000, 3000, 7);
	/* Static mark at trace position */
	packed = CG_TeamTaskPack(0, templateID, x, y, z);
	trap_SendClientCommand(va("teamtask %i", packed));
	trap_SendClientCommand("teamtask 0");
}

void CG_SendTeamTaskMarkOverhead(int toClient, int templateID)
{
	int packed;
	int x;
	int y;
	int z;
	vec3_t playerPos;

	if (!cg_teamTask.integer)
	{
		return;
	}
	if (cgs.gametype < GT_TEAM)
	{
		CG_PrintOnce("^3There are no teams\n");
		return;
	}
	if (!CG_IsTeamTaskSupported())
	{
		return;
	}
	if (0)
	{
		return;
	}
	if (cg.intermissionStarted)
	{
		return;
	}
	if (!CG_IS_LOCAL_CLIENT_ON_SCREEN())
	{
		return;
	}
	if (CG_IS_DEAD())
	{
		return;
	}
	/* Freeze death-cam: only tHere/tWarn dead path (AtPosition) */
	if (CG_IS_LOCAL_CLIENT_1STPOS_FROZEN())
	{
		return;
	}
	/* Check if we are in spectator/following mode */
	if (cg.predictedPlayerState.pm_type == PM_SPECTATOR)
	{
		return;
	}
	/* Check if local player is spectator */
	if (cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR)
	{
		return;
	}

	/* Anti-flood check 1: fast limit (not more than once per 150ms) */
	if (!TokenBucket_Consume(&cg.teamMarkers.sendCommandBucketFast, cg.time))
	{
		return; /* anti-flood: too many commands sent in short time */
	}
	/* Anti-flood check 2: bucket limit (6 tokens, 800ms refill) */
	if (!TokenBucket_Consume(&cg.teamMarkers.sendCommandBucket, cg.time))
	{
		return; /* anti-flood: bucket limit exceeded */
	}
	/* Anti-flood check 3: flood protection (16 tokens, 1100ms refill) */
	if (!TokenBucket_Consume(&cg.teamMarkers.sendCommandBucketFlood, cg.time))
	{
		return; /* anti-flood: flood protection activated */
	}

	/* Get local player position and add offset above head */
	VectorCopy(cg.predictedPlayerState.origin, playerPos);
	playerPos[2] += 48.0f; /* Offset above head */

	// x = Quantize(playerPos[0], cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MIN : -3000, cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MAX : 3000, 7);
	// y = Quantize(playerPos[1], cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MIN : -3000, cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MAX : 3000, 7);
	// z = Quantize(playerPos[2], cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MIN : -3000, cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MAX : 3000, 7);

	x = Quantize(playerPos[0], -3000, 3000, 7);
	y = Quantize(playerPos[1], -3000, 3000, 7);
	z = Quantize(playerPos[2], -3000, 3000, 7);

	/* Send to all (0 = broadcast) - templateID is already correct (YES/NO) */
	packed = CG_TeamTaskPack(toClient, templateID, x, y, z);
	trap_SendClientCommand(va("teamtask %i", packed));
	trap_SendClientCommand("teamtask 0");
}

void CG_SendTeamTaskMarkAtPosition(int toClient, int templateID, vec3_t position, qboolean ignoreDead)
{
	int packed;
	int x;
	int y;
	int z;

	if (!cg_teamTask.integer)
	{
		return;
	}
	if (cgs.gametype < GT_TEAM)
	{
		return;
	}
	if (!CG_IsTeamTaskSupported())
	{
		return;
	}
	if (0)
	{
		return;
	}
	if (cg.intermissionStarted)
	{
		return;
	}
	if (!ignoreDead)
	{
		if (!CG_IS_LOCAL_CLIENT_ON_SCREEN())
		{
			return;
		}
	}
	if (!ignoreDead && CG_IS_DEAD())
	{
		return;
	}
	/*
	 * Freeze death-cam: tHere/tWarn dead + PLAYERDEAD (server also rewrites/allows).
	 * Blocks smart/pickup/crosshair spam while pinned on ice.
	 */
	if (CG_IS_LOCAL_CLIENT_1STPOS_FROZEN()
	        && templateID != OSPTASK_HERE_DEAD
	        && templateID != OSPTASK_WARN_DEAD
	        && templateID != OSPTASK_PLAYERDEAD)
	{
		return;
	}
	/* Anti-flood check 1: fast limit (not more than once per 150ms) */
	if (!TokenBucket_Consume(&cg.teamMarkers.sendCommandBucketFast, cg.time))
	{
		return; /* anti-flood: too many commands sent in short time */
	}
	/* Anti-flood check 2: bucket limit (6 tokens, 800ms refill) */
	if (!TokenBucket_Consume(&cg.teamMarkers.sendCommandBucket, cg.time))
	{
		return; /* anti-flood: bucket limit exceeded */
	}
	/* Anti-flood check 3: flood protection (16 tokens, 1100ms refill) */
	if (!TokenBucket_Consume(&cg.teamMarkers.sendCommandBucketFlood, cg.time))
	{
		return; /* anti-flood: flood protection activated */
	}

	// x = Quantize(position[0], cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MIN : -3000, cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MAX : 3000, 7);
	// y = Quantize(position[1], cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MIN : -3000, cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MAX : 3000, 7);
	// z = Quantize(position[2], cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MIN : -3000, cg_teamTaskVersion.integer == 1 ? OSPTASK_COORD_MAX : 3000, 7);

	x = Quantize(position[0], -3000, 3000, 7);
	y = Quantize(position[1], -3000, 3000, 7);
	z = Quantize(position[2], -3000, 3000, 7);

	packed = CG_TeamTaskPack(toClient, templateID, x, y, z);
	trap_SendClientCommand(va("teamtask %i", packed));
	trap_SendClientCommand("teamtask 0");
}

void CG_TeamTaskMarkOffense(void)
{
	CG_SendTeamTaskMark(0, OSPTASK_OFFENSE);
}

void CG_TeamTaskMarkDefence(void)
{
	CG_SendTeamTaskMark(0, OSPTASK_DEFENCE);
}

void CG_TeamTaskMarkWatch(void)
{
	CG_SendTeamTaskMark(0, OSPTASK_WATCH);
}

void CG_TeamTaskMarkYes(void)
{
	CG_SendTeamTaskMarkOverhead(0, OSPTASK_YES);
}

void CG_TeamTaskMarkNo(void)
{
	CG_SendTeamTaskMarkOverhead(0, OSPTASK_NO);
}

void CG_TeamTaskMarkThanks(void)
{
	CG_SendTeamTaskMarkOverhead(0, OSPTASK_THANKS);
}

void CG_TeamTaskMarkMedic(void)
{
	CG_SendTeamTaskMarkOverhead(0, OSPTASK_MEDIC);
}

void CG_TeamTaskMarkLocation(void)
{
	CG_SendTeamTaskMark(0, OSPTASK_LOCATION);
}

void CG_TeamTaskMarkHere(void)
{
	centity_t* cent;
	vec3_t backupPosition;
	qboolean backUpPositionValid;

	backUpPositionValid = qfalse;
	if (cgs.gametype < GT_TEAM)
	{
		CG_PrintOnce("^3There are no teams\n");
		return;
	}
	/* Check cooldown for tHere command (2 seconds) */
	if (!TokenBucket_Consume(&cg.teamMarkers.sendCommandBucketHere, cg.time))
	{
		return;
	}

	cent = CG_Q3AFrozenBodyForClient(cg.clientNum);
	if (cent)
	{
		VectorCopy(cent->lerpOrigin, backupPosition);
		backupPosition[2] += 24.0f;
		backUpPositionValid = qtrue;
	}

	if (CG_TeamTaskShouldUseDeadHereWarn())
	{
		if (cg.teamMarkers.deathPositionValid)
		{
			CG_SendTeamTaskMarkAtPosition(0, OSPTASK_HERE_DEAD, cg.teamMarkers.deathPosition, qtrue);
		}
		else if (backUpPositionValid)
		{
			CG_SendTeamTaskMarkAtPosition(0, OSPTASK_HERE_DEAD, backupPosition, qtrue);
		}
		else
		{
			/* Player is dead/spectating but no death position available */
			CG_Printf("^3No death position available\n");
		}
		return;
	}


	/* Check if we're currently alive */
	if (cg.predictedPlayerState.pm_type != PM_SPECTATOR && cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR)
	{
		/* Check if player has flag in CTF mode */
		if (cgs.gametype == GT_CTF &&
		        (cg.predictedPlayerState.powerups[PW_REDFLAG] || cg.predictedPlayerState.powerups[PW_BLUEFLAG]))
		{
			/* Player has flag - send HERE_FLAG with current position */
			CG_SendTeamTaskMarkAtPosition(0, OSPTASK_HERE_FLAG, cg.predictedPlayerState.origin, qfalse);
		}
		else
		{
			/* Player is alive without flag - send HERE_ALIVE with current position */
			CG_SendTeamTaskMarkAtPosition(0, OSPTASK_HERE_ALIVE, cg.predictedPlayerState.origin, qfalse);
		}
	}
	else
	{
		if (cg.teamMarkers.deathPositionValid)
		{
			CG_SendTeamTaskMarkAtPosition(0, OSPTASK_HERE_DEAD, cg.teamMarkers.deathPosition, qtrue);
		}
		else if (backUpPositionValid)
		{
			CG_SendTeamTaskMarkAtPosition(0, OSPTASK_HERE_DEAD, backupPosition, qtrue);
		}
		else
		{
			/* Player is dead/spectating but no death position available */
			CG_Printf("^3No death position available\n");
		}
	}
}

void CG_TeamTaskMarkWarn(void)
{
	centity_t* cent;
	vec3_t backupPosition;
	qboolean backUpPositionValid;

	backUpPositionValid = qfalse;
	if (cgs.gametype < GT_TEAM)
	{
		CG_PrintOnce("^3There are no teams\n");
		return;
	}

	cent = CG_Q3AFrozenBodyForClient(cg.clientNum);
	if (cent)
	{
		VectorCopy(cent->lerpOrigin, backupPosition);
		backupPosition[2] += 24.0f;
		backUpPositionValid = qtrue;
	}

	if (CG_TeamTaskShouldUseDeadHereWarn())
	{
		/* Check cooldown for tWarn DEAD command (2 seconds) */
		if (!TokenBucket_Consume(&cg.teamMarkers.sendCommandBucketWarn, cg.time))
		{
			return;
		}

		/* Player is dead - send WARN_DEAD with death coordinates (same as HERE_DEAD) */
		if (cg.teamMarkers.deathPositionValid)
		{
			CG_SendTeamTaskMarkAtPosition(0, OSPTASK_WARN_DEAD, cg.teamMarkers.deathPosition, qtrue);
		}
		else if (backUpPositionValid)
		{
			CG_SendTeamTaskMarkAtPosition(0, OSPTASK_WARN_DEAD, backupPosition, qtrue);
		}
		else
		{
			/* Player is dead/spectating but no death position available */
			CG_Printf("^3No death position available\n");
		}
		return;
	}

	/* Check if we're currently alive */
	if (cg.predictedPlayerState.pm_type != PM_SPECTATOR && cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR)
	{
		/* Player is alive - send WARN_ALIVE using view direction (like tAttack) */
		CG_SendTeamTaskMark(0, OSPTASK_WARN_ALIVE);
		return;
	}
	else
	{
		/* Check cooldown for tWarn DEAD command (2 seconds) */
		if (!TokenBucket_Consume(&cg.teamMarkers.sendCommandBucketWarn, cg.time))
		{
			return;
		}

		/* Player is dead/spectating - send WARN_DEAD */
		if (cg.teamMarkers.deathPositionValid)
		{
			CG_SendTeamTaskMarkAtPosition(0, OSPTASK_WARN_DEAD, cg.teamMarkers.deathPosition, qtrue);
		}
		else if (backUpPositionValid)
		{
			CG_SendTeamTaskMarkAtPosition(0, OSPTASK_WARN_DEAD, backupPosition, qtrue);
		}
		else
		{
			/* Player is dead/spectating but no death position available */
			CG_Printf("^3No death position available\n");
		}
	}
}

void CG_TeamTaskMarkPickup(void)
{
	int itemType;
	int markType;

	if (cgs.gametype < GT_TEAM)
	{
		CG_PrintOnce("^3There are no teams\n");
		return;
	}

	/* Check if we're observing ourselves (not spectating another player) */
	if (!CG_IS_LOCAL_CLIENT_ON_SCREEN())
	{
		return;
	}

	/* Check if we have a valid pickup item (within 5 seconds) */
	if (cg.teamMarkers.pickupItemType == 0)
	{
		return;
	}

	/* Check if pickup item is still valid (5 seconds = 5000ms) */
	if ((cg.time - cg.teamMarkers.pickupItemTime) > 5000)
	{
		cg.teamMarkers.pickupItemType = 0;
		return;
	}

	itemType = cg.teamMarkers.pickupItemType;
	if (itemType == OSPTASK_MEGAHEALTH || itemType == OSPTASK_REDARMOR || itemType == OSPTASK_YELLOWARMOR)
	{
		markType = itemType;
		/* Send teamTask with toClient=1 flag to indicate this is a pickup mark */
		CG_SendTeamTaskMarkAtPosition(1, markType, cg.teamMarkers.pickupItemPosition, qfalse);
	}
	else
	{
		CG_Printf("^3Invalid pickup item type\n");
	}
}

void CG_TeamTaskMarkShowDead(void)
{
	int i;
	int client;
	clientInfo_t* ci;

	if (!cg.teamMarkers.teamTaskEnabled)
	{
		return;
	}
	if (cgs.gametype < GT_TEAM)
	{
		CG_PrintOnce("^3There are no teams\n");
		return;
	}
	if (0)
	{
		return;
	}
	if (cg.intermissionStarted)
	{
		return;
	}
	if (!CG_IS_LOCAL_CLIENT_ON_SCREEN())
	{
		return;
	}
	if (CG_IS_DEAD())
	{
		return;
	}
	if (cg.predictedPlayerState.pm_type == PM_SPECTATOR)
	{
		return;
	}
	if (cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR)
	{
		return;
	}
	if (!(cg_teamTask.integer & CG_TEAMTASK_ONDEATH))
	{
		return;
	}

	for (i = 0; i < numSortedTeamPlayers; i++)
	{
		client = sortedTeamPlayers[i];
		if (client < 0 || client >= MAX_CLIENTS)
		{
			continue;
		}
		if (client == cg.clientNum)
		{
			continue;
		}
		ci = &cgs.clientinfo[client];
		if (ci->health > 0)
		{
			continue;
		}
		if (!cg.teamMarkers.allyDeathPositionValid[client])
		{
			continue;
		}
		CG_TeamTaskMark(cg.teamMarkers.allyDeathPosition[client], OSPTASK_PLAYERDEAD, client, 0);
	}
}

void CG_TeamTaskMarkSend(void)
{
	int targetType;
	int markType;
	trace_t trace;
	vec3_t start;
	vec3_t end;
	vec3_t enemyPos;
	vec3_t itemPos;
	int i;
	centity_t* cent;

	if (!cg_teamTask.integer)
	{
		return;
	}
	if (0)
	{
		return;
	}
	if (!CG_IS_LOCAL_CLIENT_ON_SCREEN())
	{
		return;
	}
	if (CG_IS_DEAD())
	{
		return;
	}

	/* Check if we have a saved target from wheel opening (valid for 500ms) */
	if ((cg_teamTaskWheel.integer & 2) &&
	        cg.teamMarkers.smartTargetTime > 0 &&
	        (cg.time - cg.teamMarkers.smartTargetTime) < 500 &&
	        cg.teamMarkers.smartTargetType != 1)
	{
		/* Use saved target */
		targetType = cg.teamMarkers.smartTargetType;
		VectorCopy(cg.teamMarkers.smartTargetPos, itemPos);
	}
	else
	{
		/* Check what we're aiming at using CG_CrosshairTarget */
		/* Returns: 1 = nothing, 2 = enemy, 3 = red armor, 4 = megahealth, 5 = frozen ally, 6 = frozen enemy, 7 = quaddamage, 8 = regeneration, 9 = battlesuit, 10 = haste, 11 = yellow armor, 12 = health */
		/* If item found, itemPos contains item center position */
		targetType = CG_CrosshairTarget(itemPos);
	}

	switch (targetType)
	{
		case 5: /* frozen ally */
			/* Use saved frozen position if available, otherwise use current itemPos */
			if ((cg_teamTaskWheel.integer & 2) &&
			        cg.teamMarkers.smartTargetTime > 0 &&
			        (cg.time - cg.teamMarkers.smartTargetTime) < 500 &&
			        cg.teamMarkers.smartTargetType == 5)
			{
				VectorCopy(cg.teamMarkers.smartTargetPos, itemPos);
			}
			CG_SendTeamTaskMarkAtPosition(0, OSPTASK_FROZEN_ALLY, itemPos, qfalse);
			return;
		case 6: /* frozen enemy */
			/* Use saved frozen position if available, otherwise use current itemPos */
			if ((cg_teamTaskWheel.integer & 2) &&
			        cg.teamMarkers.smartTargetTime > 0 &&
			        (cg.time - cg.teamMarkers.smartTargetTime) < 500 &&
			        cg.teamMarkers.smartTargetType == 6)
			{
				VectorCopy(cg.teamMarkers.smartTargetPos, itemPos);
			}
			CG_SendTeamTaskMarkAtPosition(0, OSPTASK_FROZEN_ENEMY, itemPos, qfalse);
			return;
		case 2: /* enemy */
		{
			/* Check if we're using saved target */
			if ((cg_teamTaskWheel.integer & 2) &&
			        cg.teamMarkers.smartTargetTime > 0 &&
			        (cg.time - cg.teamMarkers.smartTargetTime) < 500 &&
			        cg.teamMarkers.smartTargetType == 2)
			{
				/* Use saved enemy position */
				VectorCopy(cg.teamMarkers.smartTargetPos, enemyPos);
				CG_SendTeamTaskMarkAtPosition(0, OSPTASK_TARGET, enemyPos, qfalse);
				return;
			}

			/* For enemy, get their position and mark at their body (+24 height) */
			VectorCopy(cg.refdef.vieworg, start);
			VectorMA(start, 131072, cg.refdef.viewaxis[0], end);

			CG_Trace(&trace, start, vec3_origin, vec3_origin, end,
			         cg.snap->ps.clientNum, CONTENTS_SOLID | CONTENTS_BODY);

			/* Check if we hit a player */
			if (trace.entityNum >= 0 && trace.entityNum < MAX_CLIENTS)
			{
				/* Find player entity and get their position */
				for (i = 0; i < MAX_GENTITIES; i++)
				{
					cent = &cg_entities[i];
					if (cent->currentState.eType == ET_PLAYER &&
					        cent->currentState.clientNum == trace.entityNum &&
					        cent->currentValid)
					{
						/* Use enemy player position with +24 height offset */
						VectorCopy(cent->lerpOrigin, enemyPos);
						enemyPos[2] += 24.0f;
						CG_SendTeamTaskMarkAtPosition(0, OSPTASK_TARGET, enemyPos, qfalse);
						return;
					}
				}
			}
			/* Fallback: if enemy entity not found, use trace endpos */
			VectorCopy(trace.endpos, enemyPos);
			enemyPos[2] += 24.0f;
			CG_SendTeamTaskMarkAtPosition(0, OSPTASK_TARGET, enemyPos, qfalse);
			return;
		}
		case 3: /* red armor */
			markType = OSPTASK_REDARMOR;
			/* Use saved item position if available, otherwise use current itemPos */
			if ((cg_teamTaskWheel.integer & 2) &&
			        cg.teamMarkers.smartTargetTime > 0 &&
			        (cg.time - cg.teamMarkers.smartTargetTime) < 500 &&
			        cg.teamMarkers.smartTargetType == 3)
			{
				VectorCopy(cg.teamMarkers.smartTargetPos, itemPos);
			}
			CG_SendTeamTaskMarkAtPosition(0, markType, itemPos, qfalse);
			return;
		case 4: /* megahealth */
			markType = OSPTASK_MEGAHEALTH;
			/* Use saved item position if available, otherwise use current itemPos */
			if ((cg_teamTaskWheel.integer & 2) &&
			        cg.teamMarkers.smartTargetTime > 0 &&
			        (cg.time - cg.teamMarkers.smartTargetTime) < 500 &&
			        cg.teamMarkers.smartTargetType == 4)
			{
				VectorCopy(cg.teamMarkers.smartTargetPos, itemPos);
			}
			CG_SendTeamTaskMarkAtPosition(0, markType, itemPos, qfalse);
			return;
		case 7: /* quaddamage */
			markType = OSPTASK_QUADDAMAGE;
			/* Use saved item position if available, otherwise use current itemPos */
			if ((cg_teamTaskWheel.integer & 2) &&
			        cg.teamMarkers.smartTargetTime > 0 &&
			        (cg.time - cg.teamMarkers.smartTargetTime) < 500 &&
			        cg.teamMarkers.smartTargetType == 7)
			{
				VectorCopy(cg.teamMarkers.smartTargetPos, itemPos);
			}
			CG_SendTeamTaskMarkAtPosition(0, markType, itemPos, qfalse);
			return;
		case 8: /* regeneration */
			markType = OSPTASK_REGENERATION;
			/* Use saved item position if available, otherwise use current itemPos */
			if ((cg_teamTaskWheel.integer & 2) &&
			        cg.teamMarkers.smartTargetTime > 0 &&
			        (cg.time - cg.teamMarkers.smartTargetTime) < 500 &&
			        cg.teamMarkers.smartTargetType == 8)
			{
				VectorCopy(cg.teamMarkers.smartTargetPos, itemPos);
			}
			CG_SendTeamTaskMarkAtPosition(0, markType, itemPos, qfalse);
			return;
		case 9: /* battlesuit */
			markType = OSPTASK_BATTLESUIT;
			/* Use saved item position if available, otherwise use current itemPos */
			if ((cg_teamTaskWheel.integer & 2) &&
			        cg.teamMarkers.smartTargetTime > 0 &&
			        (cg.time - cg.teamMarkers.smartTargetTime) < 500 &&
			        cg.teamMarkers.smartTargetType == 9)
			{
				VectorCopy(cg.teamMarkers.smartTargetPos, itemPos);
			}
			CG_SendTeamTaskMarkAtPosition(0, markType, itemPos, qfalse);
			return;
		case 10: /* haste */
			markType = OSPTASK_HASTE;
			/* Use saved item position if available, otherwise use current itemPos */
			if ((cg_teamTaskWheel.integer & 2) &&
			        cg.teamMarkers.smartTargetTime > 0 &&
			        (cg.time - cg.teamMarkers.smartTargetTime) < 500 &&
			        cg.teamMarkers.smartTargetType == 10)
			{
				VectorCopy(cg.teamMarkers.smartTargetPos, itemPos);
			}
			CG_SendTeamTaskMarkAtPosition(0, markType, itemPos, qfalse);
			return;
		case 11: /* yellow armor */
			markType = OSPTASK_YELLOWARMOR;
			/* Use saved item position if available, otherwise use current itemPos */
			if ((cg_teamTaskWheel.integer & 2) &&
			        cg.teamMarkers.smartTargetTime > 0 &&
			        (cg.time - cg.teamMarkers.smartTargetTime) < 500 &&
			        cg.teamMarkers.smartTargetType == 11)
			{
				VectorCopy(cg.teamMarkers.smartTargetPos, itemPos);
			}
			CG_SendTeamTaskMarkAtPosition(0, markType, itemPos, qfalse);
			return;
		case 12: /* health */
			markType = OSPTASK_HEALTH;
			/* Use saved item position if available, otherwise use current itemPos */
			if ((cg_teamTaskWheel.integer & 2) &&
			        cg.teamMarkers.smartTargetTime > 0 &&
			        (cg.time - cg.teamMarkers.smartTargetTime) < 500 &&
			        cg.teamMarkers.smartTargetType == 12)
			{
				VectorCopy(cg.teamMarkers.smartTargetPos, itemPos);
			}
			CG_SendTeamTaskMarkAtPosition(0, markType, itemPos, qfalse);
			return;
		case 13: /* red flag carrier (CTF) */
			if (cgs.gametype == GT_CTF)
			{
				/* Use saved position if available, otherwise use current itemPos */
				if ((cg_teamTaskWheel.integer & 2) &&
				        cg.teamMarkers.smartTargetTime > 0 &&
				        (cg.time - cg.teamMarkers.smartTargetTime) < 500 &&
				        cg.teamMarkers.smartTargetType == 13)
				{
					VectorCopy(cg.teamMarkers.smartTargetPos, itemPos);
				}
				CG_SendTeamTaskMarkAtPosition(0, OSPTASK_REDFLAG_CARRIER, itemPos, qfalse);
				return;
			}
			break;
		case 14: /* blue flag carrier (CTF) */
			if (cgs.gametype == GT_CTF)
			{
				/* Use saved position if available, otherwise use current itemPos */
				if ((cg_teamTaskWheel.integer & 2) &&
				        cg.teamMarkers.smartTargetTime > 0 &&
				        (cg.time - cg.teamMarkers.smartTargetTime) < 500 &&
				        cg.teamMarkers.smartTargetType == 14)
				{
					VectorCopy(cg.teamMarkers.smartTargetPos, itemPos);
				}
				CG_SendTeamTaskMarkAtPosition(0, OSPTASK_BLUEFLAG_CARRIER, itemPos, qfalse);
				return;
			}
			break;
		case 15: /* red flag (CTF) */
			if (cgs.gametype == GT_CTF)
			{
				/* Use saved item position if available, otherwise use current itemPos */
				if ((cg_teamTaskWheel.integer & 2) &&
				        cg.teamMarkers.smartTargetTime > 0 &&
				        (cg.time - cg.teamMarkers.smartTargetTime) < 500 &&
				        cg.teamMarkers.smartTargetType == 15)
				{
					VectorCopy(cg.teamMarkers.smartTargetPos, itemPos);
				}
				CG_SendTeamTaskMarkAtPosition(0, OSPTASK_REDFLAG, itemPos, qfalse);
				return;
			}
			break;
		case 16: /* blue flag (CTF) */
			if (cgs.gametype == GT_CTF)
			{
				/* Use saved item position if available, otherwise use current itemPos */
				if ((cg_teamTaskWheel.integer & 2) &&
				        cg.teamMarkers.smartTargetTime > 0 &&
				        (cg.time - cg.teamMarkers.smartTargetTime) < 500 &&
				        cg.teamMarkers.smartTargetType == 16)
				{
					VectorCopy(cg.teamMarkers.smartTargetPos, itemPos);
				}
				CG_SendTeamTaskMarkAtPosition(0, OSPTASK_BLUEFLAG, itemPos, qfalse);
				return;
			}
			break;
		default: /* nothing or other */
		{
			teamTaskCommand_t* cmd;
			int defaultType;

			// Get default type from cvar (string name)
			cmd = CG_GetTeamTaskCommandByName(cg_teamTaskSmartDefault.string);

			// Check if command is valid and selectable
			if (cmd && cmd->isSelectable)
			{
				defaultType = cmd->taskType;
			}
			else
			{
				// Invalid name, overhead command, or auto-selected commands
				// Use LOCATION as fallback
				defaultType = OSPTASK_LOCATION;
			}

			markType = defaultType;
			CG_SendTeamTaskMark(0, markType);
			return;
		}
	}
}

qboolean CG_Q3ATeamTaskGrabMouse(void)
{
	return cg.ttwheelMarkActive && !(cg_teamTaskWheel.integer & 16);
}

void CG_Q3ATeamTaskApplyTheme(void)
{
	const char* s;
	vec4_t color;
	int hex;

	s = cg_teamTaskThemeColor.string;
	color[3] = 1.0f;
	if (!Q_stricmp(s, "blue"))
	{
		color[0] = 0.0f;
		color[1] = 0.0f;
		color[2] = 1.0f;
	}
	else if (!Q_stricmp(s, "green"))
	{
		color[0] = 0.0f;
		color[1] = 1.0f;
		color[2] = 0.0f;
	}
	else if (!Q_stricmp(s, "yellow"))
	{
		color[0] = 1.0f;
		color[1] = 1.0f;
		color[2] = 0.0f;
	}
	else if (!Q_stricmp(s, "cyan"))
	{
		color[0] = 0.0f;
		color[1] = 1.0f;
		color[2] = 1.0f;
	}
	else if (!Q_stricmp(s, "magenta") || !Q_stricmp(s, "pink"))
	{
		color[0] = 1.0f;
		color[1] = 0.0f;
		color[2] = 1.0f;
	}
	else if (!Q_stricmp(s, "white"))
	{
		color[0] = 1.0f;
		color[1] = 1.0f;
		color[2] = 1.0f;
	}
	else if (!Q_stricmp(s, "black"))
	{
		color[0] = 0.0f;
		color[1] = 0.0f;
		color[2] = 0.0f;
	}
	else if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
	{
		hex = (int)strtol(s, NULL, 16);
		color[0] = ((hex >> 16) & 255) / 255.0f;
		color[1] = ((hex >> 8) & 255) / 255.0f;
		color[2] = (hex & 255) / 255.0f;
	}
	else
	{
		color[0] = 1.0f;
		color[1] = 0.0f;
		color[2] = 0.0f;
	}
	Vector4Copy(color, cg.teamMarkers.teamTaskThemeColor);
}

/* Attack, defence, watch, location, warn and here-flag. Flag marks only outside CTF, where OSP has no flag entity to snap to. */
static qboolean CG_TeamTaskUsesAimPoint(int templateID)
{
	if (templateID == OSPTASK_OFFENSE || templateID == OSPTASK_DEFENCE ||
	        templateID == OSPTASK_WATCH || templateID == OSPTASK_LOCATION ||
	        templateID == OSPTASK_WARN_ALIVE || templateID == OSPTASK_HERE_FLAG)
		return qtrue;
	if (cgs.gametype == GT_CTF)
		return qfalse;
	return templateID == OSPTASK_REDFLAG || templateID == OSPTASK_BLUEFLAG ||
	       templateID == OSPTASK_REDFLAG_CARRIER || templateID == OSPTASK_BLUEFLAG_CARRIER;
}

/* 7-bit coords land ~47 units off the surface. If the sender's view is available, trace along it. */
static void CG_TeamTaskApplyAimPoint(int clientNum, vec3_t coord)
{
	vec3_t start;
	vec3_t end;
	vec3_t axis[3];
	trace_t trace;
	centity_t* cent;

	if (clientNum == cg.clientNum)
	{
		/* On a Q3A server this value is PM_SPINTERMISSION. */
		if (cg.predictedPlayerState.pm_type == PM_DEAD ||
		        cg.predictedPlayerState.pm_type == PM_TUTORIAL)
			return;
		VectorCopy(cg.refdef.vieworg, start);
		VectorMA(start, 131072, cg.refdef.viewaxis[0], end);
		CG_Trace(&trace, start, vec3_origin, vec3_origin, end, clientNum, CONTENTS_SOLID);
		VectorCopy(trace.endpos, coord);
		return;
	}

	cent = &cg_entities[clientNum];
	if (cent->currentState.eType != ET_PLAYER || cent->currentState.clientNum != clientNum ||
	        (cent->currentState.eFlags & EF_DEAD) || !cent->currentValid)
		return;
	AnglesToAxis(cent->currentState.apos.trBase, axis);
	VectorCopy(cent->currentState.pos.trBase, start);
	start[2] += DEFAULT_VIEWHEIGHT;
	VectorMA(start, 131072, axis[0], end);
	CG_Trace(&trace, start, vec3_origin, vec3_origin, end, clientNum, CONTENTS_SOLID);
	VectorCopy(trace.endpos, coord);
}

void CG_Q3AReceiveTeamTask(int clientNum, int packed)
{
	int qx;
	int qy;
	int qz;
	int templateID;
	int toClient;
	vec3_t coord;
	clientInfo_t* ci;

	/* 0..7 are vanilla team orders. A packed mark is any other int, including negatives: the pack XOR sets bit 31. */
	if (packed >= 0 && packed <= 7)
		return;
	if (cgs.gametype < GT_TEAM || CG_Q3AUnfreezeGamename() || !cg_teamTask.integer)
		return;
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
		return;
	if (CG_IS_LOCAL_CLIENT_SPECTATOR())
		return;

	ci = &cgs.clientinfo[clientNum];
	if (ci->infoValid && CG_IS_ENEMY_SIMPLE(ci))
		return;
	if (CG_TeamTaskFilterIsNameMuted(ci->name))
		return;

	if (!cg.teamMarkers.teamTaskEnabled)
		cg.teamMarkers.teamTaskEnabled = qtrue;

	CG_TeamTaskUnpack(packed, clientNum, &toClient, &templateID, &qx, &qy, &qz);
	if (templateID == 0)
		return;

	coord[0] = Dequantize(qx, -3000.0f, 3000.0f, 7);
	coord[1] = Dequantize(qy, -3000.0f, 3000.0f, 7);
	coord[2] = Dequantize(qz, -3000.0f, 3000.0f, 7);
	if (CG_TeamTaskUsesAimPoint(templateID))
		CG_TeamTaskApplyAimPoint(clientNum, coord);
	if (templateID == OSPTASK_PLAYERDEAD)
		CG_TeamTaskStoreAllyDeathPosition(clientNum, coord);
	CG_TeamTaskMark(coord, templateID, clientNum, toClient);
}

void CG_Q3ARegisterTeamTaskMedia(void)
{
	cgs.media.teamTasksAttack = trap_R_RegisterShader("teamTasks_attack");
	cgs.media.teamTasksDefence = trap_R_RegisterShader("teamTasks_defence");
	cgs.media.teamTasksWatch = trap_R_RegisterShader("teamTasks_watch");
	cgs.media.teamTasksDead = trap_R_RegisterShader("teamTasks_skull");
	cgs.media.teamTasksYes = trap_R_RegisterShader("teamTasks_yes");
	cgs.media.teamTasksNo = trap_R_RegisterShader("teamTasks_no");
	cgs.media.teamTasksThanks = trap_R_RegisterShader("teamTasks_thanks");
	cgs.media.teamTasksLocation = trap_R_RegisterShader("teamTasks_location");
	cgs.media.teamTasksTarget = trap_R_RegisterShader("teamTasks_target");
	cgs.media.teamTasksRedarmor = trap_R_RegisterShader("teamTasks_redarmor");
	cgs.media.teamTasksMegahealth = trap_R_RegisterShader("teamTasks_megahealth");
	cgs.media.teamTasksQuad = trap_R_RegisterShader("teamTasks_quad");
	cgs.media.teamTasksRegen = trap_R_RegisterShader("teamTasks_regen");
	cgs.media.teamTasksBattlesuit = trap_R_RegisterShader("teamTasks_battlesuit");
	cgs.media.teamTasksHaste = trap_R_RegisterShader("teamTasks_haste");
	cgs.media.teamTasksYellowarmor = trap_R_RegisterShader("teamTasks_yellowarmor");
	cgs.media.teamTasksHealth = trap_R_RegisterShader("teamTasks_health");
	cgs.media.teamTasksMedic = trap_R_RegisterShader("teamTasks_medic");
	cgs.media.teamTasksWarning = trap_R_RegisterShader("teamTasks_warning");
	cgs.media.teamTasksFlag = trap_R_RegisterShader("teamTasks_flag");
	cgs.media.teamTasksFlagcarrier = trap_R_RegisterShader("teamTasks_flagcarrier");
	cgs.media.teamTasksRedarmorPickup = trap_R_RegisterShader("teamTasks_redarmor_pickup");
	cgs.media.teamTasksMegahealthPickup = trap_R_RegisterShader("teamTasks_megahealth_pickup");
	cgs.media.teamTasksYellowarmorPickup = trap_R_RegisterShader("teamTasks_yellowarmor_pickup");
	cgs.media.teamTasksYesSprite = trap_R_RegisterShader("sprites/teamTasks/yes");
	cgs.media.teamTasksNoSprite = trap_R_RegisterShader("sprites/teamTasks/no");
	cgs.media.teamTasksThanksSprite = trap_R_RegisterShader("sprites/teamTasks/thanks");
	cgs.media.teamTasksLocationSprite = trap_R_RegisterShader("sprites/teamTasks/location");
	cgs.media.teamTasksMedicSprite = trap_R_RegisterShader("sprites/teamTasks/medic");
	cgs.media.teamTasksWarningSprite = trap_R_RegisterShader("sprites/teamTasks/warning");
	cgs.media.teamTasksFlagcarrierSprite = trap_R_RegisterShader("sprites/teamTasks/flagcarrier");
	cgs.media.teamTasksRedarmorPickupSprite = trap_R_RegisterShader("sprites/teamTasks/item_redarmor_pickup");
	cgs.media.teamTasksMegahealthPickupSprite = trap_R_RegisterShader("sprites/teamTasks/item_megahealth_pickup");
	cgs.media.teamTasksYellowarmorPickupSprite = trap_R_RegisterShader("sprites/teamTasks/item_yellowarmor_pickup");
	cgs.media.teamTasksAttack_marker = trap_R_RegisterShader("teamTasks_attack_m");
	cgs.media.teamTasksDefence_marker = trap_R_RegisterShader("teamTasks_defence_m");
	cgs.media.teamTasksWatch_marker = trap_R_RegisterShader("teamTasks_watch_m");
	cgs.media.teamTasksDead_marker = trap_R_RegisterShader("teamTasks_skull_m");
	cgs.media.teamTasksYes_marker = trap_R_RegisterShader("teamTasks_yes_m");
	cgs.media.teamTasksNo_marker = trap_R_RegisterShader("teamTasks_no_m");
	cgs.media.teamTasksThanks_marker = trap_R_RegisterShader("teamTasks_thanks_m");
	cgs.media.teamTasksLocation_marker = trap_R_RegisterShader("teamTasks_location_m");
	cgs.media.teamTasksTarget_marker = trap_R_RegisterShader("teamTasks_target_m");
	cgs.media.teamTasksRedarmor_marker = trap_R_RegisterShader("teamTasks_redarmor_m");
	cgs.media.teamTasksMegahealth_marker = trap_R_RegisterShader("teamTasks_megahealth_m");
	cgs.media.teamTasksQuad_marker = trap_R_RegisterShader("teamTasks_quad_m");
	cgs.media.teamTasksRegen_marker = trap_R_RegisterShader("teamTasks_regen_m");
	cgs.media.teamTasksBattlesuit_marker = trap_R_RegisterShader("teamTasks_battlesuit_m");
	cgs.media.teamTasksHaste_marker = trap_R_RegisterShader("teamTasks_haste_m");
	cgs.media.teamTasksYellowarmor_marker = trap_R_RegisterShader("teamTasks_yellowarmor_m");
	cgs.media.teamTasksHealth_marker = trap_R_RegisterShader("teamTasks_health_m");
	cgs.media.teamTasksMedic_marker = trap_R_RegisterShader("teamTasks_medic_m");
	cgs.media.teamTasksWarning_marker = trap_R_RegisterShader("teamTasks_warning_m");
	cgs.media.teamTasksFlag_marker = trap_R_RegisterShader("teamTasks_flag_m");
	cgs.media.teamTasksFlagcarrier_marker = trap_R_RegisterShader("teamTasks_flagcarrier_m");
	cgs.media.teamTasksFrozen_marker = trap_R_RegisterShader("teamTasks_frozen_m");
	cgs.media.teamTasksRedarmorPickup_marker = trap_R_RegisterShader("teamTasks_redarmor_pickup_m");
	cgs.media.teamTasksMegahealthPickup_marker = trap_R_RegisterShader("teamTasks_megahealth_pickup_m");
	cgs.media.teamTasksYellowarmorPickup_marker = trap_R_RegisterShader("teamTasks_yellowarmor_pickup_m");
	cgs.media.teamTasksCircle = trap_R_RegisterShader("teamTasks_circle");
	cgs.media.teamTasksSmart = trap_R_RegisterShader("teamTasks_smart");
	cgs.media.teamTasksWheelbg = trap_R_RegisterShader("teamTasks_wheelbg");
	cgs.media.teamTasksPointing = trap_R_RegisterShader("teamTasks_pointing");
	cgs.media.teamTasksUnknown = trap_R_RegisterShader("teamTasks_unknown");
	cgs.media.teamTasksPickupEmpty = trap_R_RegisterShader("teamTasks_pickupEmpty");
	cgs.media.frozenFoeTagShader = trap_R_RegisterShader("sprites/frozenFoeTag");
	/* Init parses the wheel before these handles exist, so every icon was stored as 0 and skipped. */
	CG_SelwheelParseTeamTaskWheel();
}

void CG_Q3ARegisterTeamTaskSounds(void)
{
	cgs.media.pingSimpleSound = trap_S_RegisterSound("sound/teamplay/ping-simple.wav", qfalse);
	cgs.media.pingSimpleSoundNew = trap_S_RegisterSound("sound/teamplay/ping-simple-new.wav", qfalse);
	cgs.media.pingAcceptSound = trap_S_RegisterSound("sound/teamplay/ping-accept.wav", qfalse);
	cgs.media.pingAcceptSoundNew = trap_S_RegisterSound("sound/teamplay/ping-accept-new.wav", qfalse);
	cgs.media.pingDenySound = trap_S_RegisterSound("sound/teamplay/ping-deny.wav", qfalse);
	cgs.media.pingDenySoundNew = trap_S_RegisterSound("sound/teamplay/ping-deny-new.wav", qfalse);
	cgs.media.pingPickupSound = trap_S_RegisterSound("sound/teamplay/ping-pickup.wav", qfalse);
	cgs.media.pingDeathSound = trap_S_RegisterSound("sound/teamplay/ping-death.wav", qfalse);
	cgs.media.pingAttentionSound = trap_S_RegisterSound("sound/teamplay/ping-attention.wav", qfalse);
}

void CG_Q3ATeamTasksInit(void)
{
	memset(&cg.teamMarkers, 0, sizeof(cg.teamMarkers));
	cg.teamMarkers.markDurationMs = 5000;
	cg.teamMarkers.ttwheelHoveredIcon = -1;
	cg.teamMarkers.ttwheelSelectedIcon = -1;
	Vector4Set(cg.teamMarkers.teamTaskThemeColor, 1.0f, 0.0f, 0.0f, 1.0f);
	Vector4Set(cgs.beRedTeamColor, 1.0f, 0.0f, 0.0f, 1.0f);
	Vector4Set(cgs.beBlueTeamColor, 0.0f, 0.0f, 1.0f, 1.0f);
	TokenBucket_Init(&cg.teamMarkers.sendCommandBucketFast, 1, 150, cg.time);
	TokenBucket_Init(&cg.teamMarkers.sendCommandBucket, 10, 600, cg.time);
	TokenBucket_Init(&cg.teamMarkers.sendCommandBucketFlood, 64, 1000, cg.time);
	TokenBucket_Init(&cg.teamMarkers.sendCommandBucketHere, 1, 2000, cg.time);
	TokenBucket_Init(&cg.teamMarkers.sendCommandBucketWarn, 1, 2000, cg.time);
	CG_SelwheelParseTeamTaskWheel();
	CG_TeamTaskFilterLoadFile(CG_TEAMTASKFILTER_DEFAULT_FILE);
	CG_Q3ATeamTaskApplyTheme();
}

void CG_TeamTaskHelp_f(void)
{
	CG_Printf("\n^5=== Team task marks ===\n\n");
	CG_Printf("^3Wheel:^7 bind a key to ^2+ttwheel^7. Hold it, move the mouse, release to send.\n");
	CG_Printf("  The view stays still while the wheel is open. ^3cg_teamTaskWheel^7 bit ^216^7 lets the view turn.\n");
	CG_Printf("  ^3cg_teamTaskWheelSet^7 chooses the icons. Default includes defence, here, medic, smart, yes, no, warn, pickup, thanks.\n\n");
	CG_Printf("^3Commands:^7 tAttack tDefence tWatch tLocation tYes tNo tThanks tMedic tHere tWarn tPickup tShowDead tSmart\n");
	CG_Printf("^3Mute:^7 mutetasks <id>  unmutetasks <id>  teamTaskClients\n");
	CG_Printf("^3Cvars:^7 names start with ^3cg_teamTask^7\n\n");
}

static void CG_TeamTaskClientsPrint(int team)
{
	int p;

	for (p = 0; p < MAX_CLIENTS; p++)
	{
		if (!cgs.clientinfo[p].infoValid || cgs.clientinfo[p].team != team)
			continue;
		CG_Printf("^7%2d %s\n", p, cgs.clientinfo[p].name);
	}
}

void CG_TeamTaskClients_f(void)
{
	if (cgs.gametype < GT_TEAM)
	{
		CG_Printf("^1Team tasks need a team gametype.\n");
		return;
	}
	CG_Printf("Server publishes tt: %s\n", cg.teamMarkers.supportedServer ? "yes" : "no");
	CG_TeamTaskClientsPrint(TEAM_RED);
	CG_TeamTaskClientsPrint(TEAM_BLUE);
}

#endif /* CGAME_Q3A */
