/*
Team-task markers from OSP2-BE. Included only for cgame_q3a.
The packed tt values stay bit-identical with OSP2-BE clients.
*/
#ifndef CG_TEAMTASKS_H
#define CG_TEAMTASKS_H

#define MAX_TEAMTASK_MARKS 32
#define MAX_SELWHEEL_ELEMENTS 10
#define CG_TEAMTASKFILTER_DEFAULT_FILE "teamtaskfilter"

#define CG_TEAMTASK_ENABLED (1 << 0)
#define CG_TEAMTASK_MARKSOUND (1 << 1)
#define CG_TEAMTASK_ONDEATH (1 << 2)
#define CG_TEAMTASK_HUDMARKER (1 << 3)
#define CG_TEAMTASK_SHOWNAME (1 << 4)
#define CG_TEAMTASK_UNIQUECOLORS (1 << 5)
#define CG_TEAMTASK_SHOWDISTANCE (1 << 6)
#define CG_TEAMTASK_SHOWWITHOUTHOVER (1 << 7)

/* OSP marker ids. Vanilla team orders stay 0..7 in clientInfo_t.teamTask. */
typedef enum {
    OSPTASK_NONE,
    OSPTASK_OFFENSE,
    OSPTASK_DEFENCE,
    OSPTASK_WATCH,
    OSPTASK_PLAYERDEAD,
    OSPTASK_YES,
    OSPTASK_NO,
    OSPTASK_LOCATION,
    OSPTASK_TARGET,
    OSPTASK_REDARMOR,
    OSPTASK_MEGAHEALTH,
    OSPTASK_MEDIC,
    OSPTASK_FROZEN_ALLY,
    OSPTASK_FROZEN_ENEMY,
    OSPTASK_HERE_ALIVE,
    OSPTASK_HERE_DEAD,
    OSPTASK_WARN_ALIVE,
    OSPTASK_WARN_DEAD,
    OSPTASK_QUADDAMAGE,
    OSPTASK_REGENERATION,
    OSPTASK_BATTLESUIT,
    OSPTASK_HASTE,
    OSPTASK_YELLOWARMOR,
    OSPTASK_HEALTH,
    OSPTASK_HERE_FLAG,
    OSPTASK_REDFLAG,
    OSPTASK_BLUEFLAG,
    OSPTASK_REDFLAG_CARRIER,
    OSPTASK_BLUEFLAG_CARRIER,
    OSPTASK_THANKS
} ospTask_t;

typedef struct {
    vec3_t origin;
    int markType;
    int startTime;
    int endTime;
    qhandle_t shader;
    vec4_t color;
    qhandle_t markerShader;
    vec4_t markerColor;
    qhandle_t worldSpriteShader;
    int clientNum;
    qboolean isOverhead;
    qboolean isPickup;
} teamTaskMark_t;

typedef struct {
    int tokens;
    int maxTokens;
    int refillTime;
    int lastTime;
} tokenBucket_t;

typedef struct {
    const char* name;
    const char* altName;
    int taskType;
    qboolean isOverhead;
    qboolean isSelectable;
    void (*action)(void);
    const char* command;
} teamTaskCommand_t;

typedef struct cgs_teamMarkers_s {
    int numTeamTaskMarks;
    teamTaskMark_t teamTaskMarks[MAX_TEAMTASK_MARKS];

    tokenBucket_t sendCommandBucketFast;
    tokenBucket_t sendCommandBucket;
    tokenBucket_t sendCommandBucketFlood;
    tokenBucket_t sendCommandBucketHere;
    tokenBucket_t sendCommandBucketWarn;

    float ttwheelMarkX;
    float ttwheelMarkY;
    int lastCmdNum;
    int lastCmdAngles[3];
    int lastMovementTime;
    int ttwheelHoveredIcon;
    int ttwheelSelectedIcon;
    int ttwheelElementCount;
    qhandle_t ttwheelElementShaders[MAX_SELWHEEL_ELEMENTS];
    void (*ttwheelElementActions[MAX_SELWHEEL_ELEMENTS])(void);
    char ttwheelElementCommands[MAX_SELWHEEL_ELEMENTS][MAX_STRING_CHARS];
    vec4_t teamTaskThemeColor;

    int smartTargetType;
    vec3_t smartTargetPos;
    int smartTargetTime;
    int smartTargetEntityNum;

    vec3_t deathPosition;
    qboolean deathPositionValid;
    vec3_t allyDeathPosition[MAX_CLIENTS];
    qboolean allyDeathPositionValid[MAX_CLIENTS];

    int pickupItemType;
    vec3_t pickupItemPosition;
    int pickupItemTime;

    qboolean sensitivityAdjusted;
    float savedSensitivity;
    float savedWheelSensitivity;
    float adjustedWheelSensitivity;

    qboolean supportedServer;
    qboolean packRoundNextFrame;
    qboolean packLocalDeathNextFrame;
    int packHereDeadClientMask0;
    int packHereDeadClientMask1;

    int markDurationMs;
    qboolean drawTeamTasks;
    qboolean teamTaskEnabled;
    int teamTaskFlags;
    qboolean clientHasOverhead[MAX_CLIENTS];
    qboolean markHasPickupNear[MAX_TEAMTASK_MARKS];
    float teamTaskFade;
    float teamTaskFadeRadius;
    float teamTaskScale;
    float teamTaskIconMinSize;
    float teamTaskOpaque;
    float sentPosX;
    float sentPosY;
    int hudMarkerMaxDistInt;
    float hudMarkerMaxDistValue;
    float hudMarkerMaxScale;
    float hudMarkerMinScale;
    float hudMarkerSize;
    int numFrozenAllyMarks;
    vec3_t frozenAllyMarkOrigin[MAX_TEAMTASK_MARKS];
    qboolean clientHasFrozenAllyMarkNear[MAX_CLIENTS];
} cgs_teamMarkers_t;

#define CG_IS_DEAD() (cg.snap && (cg.snap->ps.pm_type == PM_DEAD || cg.snap->ps.stats[STAT_HEALTH] <= 0))
#define CG_IS_LOCAL_CLIENT_SPECTATOR() (cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR)
#define CG_IS_LOCAL_CLIENT_ON_SCREEN() (cg.snap && cg.snap->ps.clientNum == cg.clientNum)
#define CG_IS_LOCAL_CLIENT_1STPOS_FROZEN() (cg.snap && cg.snap->ps.clientNum == cg.clientNum && cg.snap->ps.pm_type == PM_FREEZE)
#define CG_IS_ENEMY_SIMPLE(ci) \
    ((ci) != &cgs.clientinfo[cg.clientNum] && cgs.gametype >= GT_TEAM && (ci)->infoValid && \
     (ci)->team != TEAM_SPECTATOR && (ci)->team != cgs.clientinfo[cg.clientNum].team)
#define CG_IS_FROZEN_ENTITY(cent) ((cent) && CG_Q3AFrozenBodyOwner(&(cent)->currentState) >= 0)
#define CG_AdjustFrom640_Old(x, y, w, h, wide) CG_AdjustFrom640((x), (y), (w), (h))
#define DS_HCENTER 0x8
#define DS_PROPORTIONAL 0x10
#define DS_SHADOW 0x20

extern vmCvar_t cg_teamTask;
extern vmCvar_t cg_teamTaskMarkTime;
extern vmCvar_t cg_teamTaskScale;
extern vmCvar_t cg_teamTaskOpaque;
extern vmCvar_t cg_teamTaskFade;
extern vmCvar_t cg_teamTaskFadeRadius;
extern vmCvar_t cg_teamTaskWheel;
extern vmCvar_t cg_teamTaskWheelSet;
extern vmCvar_t cg_teamTaskWheelSensitivity;
extern vmCvar_t cg_teamTaskWheelScale;
extern vmCvar_t cg_teamTaskThemeColor;
extern vmCvar_t cg_teamTaskSmartDefault;
extern vmCvar_t cg_teamTaskHudMarkerMaxDist;
extern vmCvar_t cg_teamTaskHudMarkerSize;
extern vmCvar_t cg_teamTaskHudMarkerMaxScale;
extern vmCvar_t cg_teamTaskHudMarkerMinScale;
extern vmCvar_t cg_teamTaskIconMinSize;
extern vmCvar_t cg_teamTaskNewSounds;
extern vmCvar_t cg_teamTaskSentPos;
extern vmCvar_t sensitivity;
extern vmCvar_t m_pitch;

void CG_TeamTaskUpdateFrame(void);
void CG_DrawTeamTaskMarks(void);
void CG_DrawTeamTaskSentMarks(void);
void CG_DrawTeamTaskBorderHudMarkers(void);
void CG_AddTeamTaskOverheadSprites(void);
void CG_DrawSelwheelIcons(void);
void CG_DrawSelwheelPointers(void);
void CG_UpdateAndDrawSelwheelMark(void);
void CG_SelwheelMarkStart(void);
void CG_SelwheelMarkStop(void);
void CG_SelwheelMarkClose(void);
void CG_SelwheelParseTeamTaskWheel(void);
qboolean CG_Q3ATeamTaskGrabMouse(void);
qboolean CG_Q3AUnfreezeGamename(void);

void CG_TeamTaskMark(vec3_t coord, int markType, int clientNum, int toClient);
void CG_TeamTaskMarkOffense(void);
void CG_TeamTaskMarkDefence(void);
void CG_TeamTaskMarkWatch(void);
void CG_TeamTaskMarkYes(void);
void CG_TeamTaskMarkNo(void);
void CG_TeamTaskMarkThanks(void);
void CG_TeamTaskMarkMedic(void);
void CG_TeamTaskMarkLocation(void);
void CG_TeamTaskMarkHere(void);
void CG_TeamTaskMarkWarn(void);
void CG_TeamTaskMarkPickup(void);
void CG_TeamTaskMarkShowDead(void);
void CG_TeamTaskMarkSend(void);
void CG_SendTeamTaskMarkAtPosition(int toClient, int templateID, vec3_t position, qboolean ignoreDead);
void CG_MuteTasks_f(void);
void CG_UnMuteTasks_f(void);
void CG_TeamTaskHelp_f(void);
void CG_TeamTaskClients_f(void);
void CG_HandlePlayerDeathTeamTask(int target, qboolean isUnfreezeEvent);
void CG_TeamTaskStoreAllyDeathPosition(int clientNum, vec3_t coord);
void CG_TeamTaskUnpack(int packed, int senderClientID, int* toClient, int* templateID, int* x, int* y, int* z);
qboolean CG_TeamTaskFilterIsNameMuted(const char* name);
void CG_TeamTaskFilterLoadFile(const char* filename);
void QDECL CG_PrintOnce(const char* msg, ...);
const char* CG_LoadLine(const char* ptr, char* out, int outSize);
void CG_StringMakeEscapeCharRAW(const char* in, char* out, int max);
qboolean CG_IsClientFreeFloat(void);
qboolean CG_GetDeadInFreeze(int clientNum);
int CG_CrosshairTarget(vec3_t itemPos);
qhandle_t CG_GetTeamTaskShaderByType(int taskType);
void CG_GetTeamTaskMarkerShaderAndColor(int markType, qhandle_t* shader, vec4_t color, qboolean useMarkerShader,
                                        int clientNum, qboolean isPickup, qhandle_t* worldSpriteShaderOut);
void CG_DrawRotatedPic(float x, float y, float w, float h, qhandle_t shader, float angle, const vec4_t color);
void CG_OSPDrawStringNew(float x, float y, const char* string, const vec4_t setColor,
                         vec4_t shadowColor, float charWidth, float charHeight, int maxWidth,
                         int flags, int fontIndex, vec4_t background, vec4_t border, vec4_t borderColor);
qhandle_t CG_GetPickupShader(void);
teamTaskCommand_t* CG_GetTeamTaskCommandByName(const char* name);
void CG_Q3AReceiveTeamTask(int clientNum, int packed);
void CG_Q3ARegisterTeamTaskMedia(void);
void CG_Q3ARegisterTeamTaskSounds(void);
void CG_Q3ATeamTasksInit(void);
void CG_NotifyTeamTaskServerSupportOnMapLoad(void);
void CG_Q3ATeamTaskApplyTheme(void);
float Dequantize(int quantized, float minVal, float maxVal, int bits);
void TokenBucket_Init(tokenBucket_t* b, int maxTokens, int refillTime, int now);
qboolean TokenBucket_Consume(tokenBucket_t* b, int now);
int TokenBucket_TimeToNext(tokenBucket_t* b, int now);
int CG_TeamTaskPack(int toClient, int templateID, int x, int y, int z);
qboolean CG_IsTeamTaskSupported(void);
qboolean CG_TeamTaskShouldUseDeadHereWarn(void);
void CG_TeamTaskFilterDump(void);
void CG_TeamTaskFilterAddName(const char* name);
void CG_TeamTaskFilterDeleteName(const char* name);
void CG_TeamTaskFilterSaveFile(const char* filename);
qboolean CG_WorldToScreen(const vec3_t world, float* x, float* y);
void CG_ColorWhitenSmart(vec3_t rgb, float* alpha, float strength);
float CG_TanHalfFov(float fovDegrees);
qboolean CG_ComputeHudBorderWorldPos(vec3_t origin, float markerRadius, float offsetScale, vec3_t outWorldPos);
void CG_HudBorderMarker(vec3_t origin, vec4_t color, float radius, qhandle_t shader, int baseAngle);
void CG_DrawTeamTaskBorderMarker(teamTaskMark_t* mark);
centity_t* CG_Q3AFrozenBodyForClient(int clientNum);

#endif
