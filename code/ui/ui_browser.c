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
#include "ui_web.h"

#define BR_TITLE_H SM_TITLE_H
#define BR_SECTION_H (2 * SM_Len(10.0f) + SM_WEB_BUTTON_H)
#define BR_FILTERS_H 154.0f
#define BR_SPACING SM_LenBorder(1.0f)
#define BR_HEAD_H SM_LineHeight(10.6667f, 1.6f)
#define BR_ROW_H BR_RowHeight()
#define BR_ROW_STEP (BR_RowHeight() + BR_SPACING)
#define BR_SCROLLBAR SM_Len(8.0f)
#define BR_BUTTON_H 30.0f
#define BR_SELECT_H 36.0f

#define BR_MAX_TAGS 32
#define BR_MAX_FILTER_TAGS 16
#define BR_MAX_TAGLIST 128
#define BR_TAG_LEN 32
#define BR_ELLIPSIS "\xe2\x80\xa6"

typedef enum {
    BR_HIT_NONE,
    BR_HIT_TOGGLE,
    BR_HIT_GAME,
    BR_HIT_COPIES,
    BR_HIT_ADDRESS,
    BR_HIT_COPY_TRACK,
    BR_HIT_COPY_THUMB,
    BR_HIT_REFRESH_ALL,
    BR_HIT_QUICK_REFRESH,
    BR_HIT_STOP_REFRESH,
    BR_HIT_SORT,
    BR_HIT_ROW,
    BR_HIT_PLAY,
    BR_HIT_TAG,
    BR_HIT_TRACK,
    BR_HIT_THUMB,
    BR_HIT_CHECK,
    BR_HIT_SELECT,
    BR_HIT_OPTION,
    BR_HIT_TAGBOX,
    BR_HIT_TAGREMOVE,
    BR_HIT_JOIN,
    BR_HIT_PLAYERS,
    BR_HIT_MENU_ITEM,
    BR_HIT_OVERLAY,
    BR_HIT_DIALOG,
    BR_HIT_MODAL_CLOSE,
    BR_HIT_MODAL_JOIN,
    BR_HIT_MODAL_PLAYERS,
    BR_HIT_PASS_FIELD,
    BR_HIT_PASS_OK,
    BR_HIT_PASS_CANCEL
} brHitType_t;

typedef enum { BR_SORT_NAME, BR_SORT_GAMETYPE, BR_SORT_MAP, BR_SORT_PLAYERS, BR_SORT_PING } brSort_t;

typedef enum { BR_CHECK_VAC, BR_CHECK_PASSWORD, BR_CHECK_EMPTY, BR_CHECK_FULL } brCheck_t;

typedef enum { BR_DROP_NONE, BR_DROP_TYPE, BR_DROP_PING, BR_DROP_TAGS } brDrop_t;

typedef enum { BR_MODAL_NONE, BR_MODAL_INFO, BR_MODAL_PASSWORD } brModal_t;

#define BR_TYPE_CLUB 5
#define BR_LEGACY_Q3A 6
#define BR_QL 1
#define BR_Q3A 2
#define BR_BOTH (BR_QL | BR_Q3A)
static const char* const brTypes[] = {"Internet", "LAN", "Friends", "Favorites", "History", "Quake Club"};
static const int brTypeOrder[] = {BR_TYPE_CLUB, 0, 1, 2, 3, 4};
static const char* const brQ3AGametypes[] = {
    "Free For All", "Tournament", "Single Player", "Team Deathmatch", "Capture the Flag",
    "One Flag CTF", "Overload", "Harvester",
};
static const int brPings[] = {0, 25, 50, 75, 100, 150, 200};

static const struct {
    qboolean team;
    const char* condition;
} brGametypes[] = {
    {qfalse, "fraglimit"},    {qfalse, "fraglimit"},    {qfalse, NULL},        {qtrue, "fraglimit"},
    {qtrue, "roundlimit"},    {qtrue, "capturelimit"},  {qtrue, "capturelimit"}, {qfalse, NULL},
    {qtrue, "capturelimit"},  {qtrue, "roundlimit"},    {qtrue, "scorelimit"}, {qtrue, NULL},
    {qfalse, "roundlimit"},
};

typedef struct {
    int index;
    char address[MAX_ADDRESSLENGTH];
    char name[64];
    char map[64];
    char gametype[64];
    char tags[BR_MAX_TAGS][BR_TAG_LEN];
    int numTags;
    int players;
    int maxPlayers;
    int ping;
    qboolean password;
    qboolean vac;
    qboolean verified;
    qboolean q3a;
    char cleanName[64];
    int mode;
    int first, copies;
    int mins[3];
    float minsScale;
} brServer_t;

typedef struct {
    float main, players, ping, width;
} brCols_t;

static brServer_t brServers[MAX_GLOBAL_SERVERS];
static int brNumServers;
static int brOrder[MAX_GLOBAL_SERVERS];
static int brNumOrder;
static int brMembers[MAX_GLOBAL_SERVERS];
static char brPicks[64][MAX_ADDRESSLENGTH];
static int brNumPicks;
static char brTagList[BR_MAX_TAGLIST][BR_TAG_LEN];
static int brNumTagList;

static struct {
    char tags[BR_MAX_FILTER_TAGS][BR_TAG_LEN];
    int numTags;
    int type, games;
    qboolean empty, full, vac, password;
    int ping;
    int sort;
    qboolean reverse;
} brf;

static struct {
    qboolean loaded;
    qboolean showFilters;

    float scroll;
    float view, content;
    qboolean scrollDrag;
    float scrollGrab;
    int lastBuild;
    int requestedGames;
    int shownRows;

    qboolean hasSelected;
    brServer_t selected;
    int details;
    char rules[8192];
    char players[4096];
    float playersScroll;
    qboolean detailsForModal;
    int q3aDetailsDeadline;

    int dropdown;
    float dropScroll;
    char tagInput[BR_TAG_LEN];
    qboolean tagFocus;

    int copyFirst, copyCount;
    float copyX, copyY, copyOffset, copyGrab;
    qboolean copyDrag;
    qboolean menuOpen;
    float menuX, menuY;
    brServer_t menuServer;

    int modal;
    brServer_t modalServer;
    qboolean modalInfo;
    int modalDetails;
    char modalRules[8192];
    char modalPlayers[4096];
    float modalPlayersScroll;
    int modalRefresh;
    char password[64];
} br;

static const vec4_t brBlack80 = {0, 0, 0, 0.8f};
static const vec4_t brBlack75 = {0, 0, 0, 0.75f};
static const vec4_t brBlack60 = {0, 0, 0, 0.6f};
static const vec4_t brOverlay20 = {0, 0, 0, 0.2f};
static const vec4_t brSection = SM_RGB(25, 25, 25);
static const vec4_t brHead = SM_RGB(17, 17, 17);
static const vec4_t brHeadText = SM_RGB(238, 238, 238);
static const vec4_t brRowText = SM_RGB(204, 204, 204);
static const vec4_t brRowHover = SM_RGB(30, 30, 30);
static const vec4_t brRowSelected = SM_RGB(50, 50, 50);
static const vec4_t brDesc = SM_RGB(85, 85, 85);
static const vec4_t brPingText = SM_RGB(221, 221, 221);
static const vec4_t brLink = SM_RGB(30, 174, 219);
static const vec4_t brLinkHover = SM_RGB(15, 160, 206);
static const vec4_t brDisabled = SM_RGB(34, 34, 34);
static const vec4_t brDisabledText = SM_RGB(51, 51, 51);
static const vec4_t brYellow = SM_RGB(247, 209, 0);
static const vec4_t brPlayHover = {75 / 255.0f, 75 / 255.0f, 75 / 255.0f, 0.8f};
static const vec4_t brSelect = SM_RGB(51, 51, 51);
static const vec4_t brSelectHover = SM_RGB(68, 68, 68);
static const vec4_t brSelectText = SM_RGB(170, 170, 170);
static const vec4_t brOption = SM_RGB(187, 187, 187);
static const vec4_t brOptionFocus = SM_RGB(34, 34, 34);
static const vec4_t brField = SM_RGB(15, 15, 15);
static const vec4_t brFieldBorder = SM_RGB(51, 51, 51);
static const vec4_t brPlaceholder = SM_RGB(119, 119, 119);
static const vec4_t brTagRemove = SM_RGB(134, 32, 32);
static const vec4_t brCheckOn = SM_RGB(0, 117, 255);
static const vec4_t brCheckOff = SM_RGB(118, 118, 118);
static const vec4_t brWhite = {1, 1, 1, 1};
static const vec4_t brBlack = {0, 0, 0, 1};
static const vec4_t brThumb = SM_RGB(51, 51, 51);
static const vec4_t brThumbHover = SM_RGB(153, 153, 153);
static const vec4_t brInfo = SM_RGB(238, 238, 238);
static const vec4_t brRed = SM_RGB(204, 51, 51);
static const vec4_t brBlue = SM_RGB(0, 102, 153);
static const vec4_t brDialog = SM_RGB(30, 30, 30);

#define SM_FA_FILTER_ICON 0xf0b0
#define SM_FA_SORT_ASC 0xf0de
#define SM_FA_SORT_DESC 0xf0dd
#define SM_FA_CHEVRON_CIRCLE_RIGHT 0xf138
#define SM_FA_ANGLE_DOUBLE_RIGHT 0xf101
#define SM_FA_ANGLE_DOUBLE_LEFT 0xf100
#define SM_FA_TIMES_CIRCLE 0xf057
#define SM_FA_CHECK 0xf00c

#define BR_MAX_SHOTS 128

static struct {
    char path[MAX_QPATH + 32];
    qhandle_t shot;
} brShots[BR_MAX_SHOTS];
static int brNumShots;

static qhandle_t BR_GameIcon(int game) {
    static qhandle_t icons[2];
    int i = game == BR_QL ? 0 : 1;
    if (!icons[i]) {
        // The explicit shader and ui/ioql image path enable filtered UI mipmaps.
        icons[i] = trap_R_RegisterShaderNoMip(i ? "ui/ioql/browser/q3a" : "ui/ioql/browser/ql");
    }
    return icons[i];
}

static qhandle_t BR_Shot(const char* size, const char* map, qboolean q3a) {
    char path[MAX_QPATH + 32];
    int i;

    if (q3a) {
        if (!map || !map[0]) {
            return trap_R_RegisterShaderNoMip("ui/browser/q3a_loadscreen.png");
        }
        if (strpbrk(map, "/\\:") || strstr(map, "..")) {
            return BR_Shot(size, NULL, qtrue);
        }
        Com_sprintf(path, sizeof(path), "q3a/levelshots/%s", map);
    } else {
        Com_sprintf(path, sizeof(path), "webui/img/levelshots/%s/%s.jpg", size, map && map[0] ? map : "default");
    }
    Q_strlwr(path);
    for (i = 0; i < brNumShots; i++) {
        if (!strcmp(brShots[i].path, path)) {
            break;
        }
    }
    if (i == brNumShots) {
        if (brNumShots == BR_MAX_SHOTS) {
            brNumShots = 0;
        }
        i = brNumShots++;
        Q_strncpyz(brShots[i].path, path, sizeof(brShots[i].path));
        brShots[i].shot = trap_R_RegisterShaderNoMip(path);
    }
    if (!brShots[i].shot && map && map[0]) {
        return BR_Shot(size, NULL, q3a);
    }
    return brShots[i].shot;
}

static qhandle_t BR_Quality(int ping) {
    static qhandle_t shots[4];
    int q = ping <= 60 ? 3 : ping <= 100 ? 2 : 1;

    if (!shots[q]) {
        shots[q] = trap_R_RegisterShaderNoMip(va("webui/img/quality/%i.png", q));
    }
    return shots[q];
}

#define BR_MAX_ARENAS 512

static struct {
    char sysname[64];
    char name[64];
} brArenas[BR_MAX_ARENAS];
static int brNumArenas = -1;

static int BR_ArenaCompare(const void* a, const void* b) {
    return Q_stricmp((const char*)a, (const char*)b);
}

static const char* BR_MapName(const char* map) {
    const char* found;

    if (brNumArenas < 0) {
        int count = trap_Arena_Count();
        int i;

        brNumArenas = 0;
        for (i = 0; i < count && brNumArenas < BR_MAX_ARENAS; i++) {
            if (trap_Arena_Value(i, "sysname", brArenas[brNumArenas].sysname, sizeof(brArenas[0].sysname)) &&
                brArenas[brNumArenas].sysname[0]) {
                trap_Arena_Value(i, "name", brArenas[brNumArenas].name, sizeof(brArenas[0].name));
                brNumArenas++;
            }
        }
        qsort(brArenas, brNumArenas, sizeof(brArenas[0]), BR_ArenaCompare);
    }
    found = (const char*)bsearch(map, brArenas, brNumArenas, sizeof(brArenas[0]), BR_ArenaCompare);
    return found && found[sizeof(brArenas[0].sysname)] ? found + sizeof(brArenas[0].sysname) : map;
}

static void BR_DefaultFilters(void) {
    Com_Memset(&brf, 0, sizeof(brf));
    brf.games = BR_BOTH;
    brf.vac = qtrue;
    brf.password = qtrue;
    brf.sort = BR_SORT_PING;
}

static void BR_SaveFilters(void) {
    char info[MAX_INFO_STRING];
    char tags[BR_MAX_FILTER_TAGS * BR_TAG_LEN];
    int i;

    info[0] = '\0';
    tags[0] = '\0';
    for (i = 0; i < brf.numTags; i++) {
        if (i) {
            Q_strcat(tags, sizeof(tags), ",");
        }
        Q_strcat(tags, sizeof(tags), brf.tags[i]);
    }
    Info_SetValueForKey(info, "games", va("%i", brf.games));
    Info_SetValueForKey(info, "expanded", va("%i", br.showFilters));
    Info_SetValueForKey(info, "type", va("%i", brf.type));
    Info_SetValueForKey(info, "empty", va("%i", brf.empty));
    Info_SetValueForKey(info, "full", va("%i", brf.full));
    Info_SetValueForKey(info, "vac", va("%i", brf.vac));
    Info_SetValueForKey(info, "password", va("%i", brf.password));
    Info_SetValueForKey(info, "ping", va("%i", brf.ping));
    Info_SetValueForKey(info, "sort", va("%i", brf.sort));
    Info_SetValueForKey(info, "reverse", va("%i", brf.reverse));
    Info_SetValueForKey(info, "tags", tags);
    trap_Cvar_Set("ui_browserFilters", info);
}

static void BR_LoadFilters(void) {
    char info[MAX_INFO_STRING];
    char tags[MAX_INFO_VALUE];
    char* p;

    BR_DefaultFilters();
    trap_Cvar_Register(NULL, "ui_browserFilters", "", CVAR_ARCHIVE);
    trap_Cvar_VariableStringBuffer("ui_browserFilters", info, sizeof(info));
    if (!info[0]) {
        return;
    }
    brf.type = (int)Com_Clamp(0, BR_LEGACY_Q3A, atoi(Info_ValueForKey(info, "type")));
    brf.games = atoi(Info_ValueForKey(info, "games")) & BR_BOTH;
    if (!brf.games) {
        brf.games = brf.type == BR_LEGACY_Q3A ? BR_Q3A : BR_BOTH;
    }
    if (brf.type == BR_LEGACY_Q3A) {
        brf.type = 0;
    }
    br.showFilters = (qboolean)(atoi(Info_ValueForKey(info, "expanded")) != 0);
    brf.empty = (qboolean)(atoi(Info_ValueForKey(info, "empty")) != 0);
    brf.full = (qboolean)(atoi(Info_ValueForKey(info, "full")) != 0);
    brf.vac = (qboolean)(atoi(Info_ValueForKey(info, "vac")) != 0);
    brf.password = (qboolean)(atoi(Info_ValueForKey(info, "password")) != 0);
    brf.ping = atoi(Info_ValueForKey(info, "ping"));
    brf.sort = (int)Com_Clamp(BR_SORT_NAME, BR_SORT_PING, atoi(Info_ValueForKey(info, "sort")));
    brf.reverse = (qboolean)(atoi(Info_ValueForKey(info, "reverse")) != 0);
    Q_strncpyz(tags, Info_ValueForKey(info, "tags"), sizeof(tags));
    for (p = strtok(tags, ","); p && brf.numTags < BR_MAX_FILTER_TAGS; p = strtok(NULL, ",")) {
        Q_strncpyz(brf.tags[brf.numTags++], p, BR_TAG_LEN);
    }
}

static void BR_AddFilterTag(const char* tag) {
    int i;

    if (!tag || !tag[0] || brf.numTags == BR_MAX_FILTER_TAGS) {
        return;
    }
    for (i = 0; i < brf.numTags; i++) {
        if (!strcmp(brf.tags[i], tag)) {
            return;
        }
    }
    Q_strncpyz(brf.tags[brf.numTags++], tag, BR_TAG_LEN);
    BR_SaveFilters();
}

static void BR_RemoveFilterTag(int index) {
    if (index < 0 || index >= brf.numTags) {
        return;
    }
    memmove(brf.tags[index], brf.tags[index + 1], (brf.numTags - index - 1) * sizeof(brf.tags[0]));
    brf.numTags--;
    BR_SaveFilters();
}

static qboolean BR_Filtered(const brServer_t* s) {
    int i, j;

    if (!(brf.games & (s->q3a ? BR_Q3A : BR_QL))) {
        return qtrue;
    }
    if (!s->q3a && brf.type == BR_TYPE_CLUB && !s->verified) {
        return qtrue;
    }
    if (brf.empty && s->players == 0) {
        return qtrue;
    }
    if (brf.full && s->players >= s->maxPlayers) {
        return qtrue;
    }
    if (brf.ping > 0 && s->ping > brf.ping) {
        return qtrue;
    }
    if (brf.vac && !s->q3a && !s->vac) {
        return qtrue;
    }
    if (brf.password && s->password) {
        return qtrue;
    }
    for (i = 0; i < brf.numTags; i++) {
        for (j = 0; j < s->numTags; j++) {
            if (!Q_stricmp(s->tags[j], brf.tags[i])) {
                break;
            }
        }
        if (j == s->numTags && strcmp(s->map, brf.tags[i])) {
            return qtrue;
        }
    }
    return qfalse;
}

static int BR_SortCompare(const void* a, const void* b) {
    const brServer_t* x = &brServers[*(const int*)a];
    const brServer_t* y = &brServers[*(const int*)b];
    int c = 0;

    switch (brf.sort) {
        case BR_SORT_NAME:
            if (x->q3a || y->q3a) {
                c = Q_stricmp(x->q3a ? x->cleanName : x->name, y->q3a ? y->cleanName : y->name);
            } else {
                c = strcmp(x->name, y->name);
            }
            break;
        case BR_SORT_GAMETYPE:
            c = strcmp(x->gametype, y->gametype);
            break;
        case BR_SORT_MAP:
            c = strcmp(x->map, y->map);
            break;
        case BR_SORT_PLAYERS:
            c = x->players - y->players;
            break;
        default:
            c = x->ping - y->ping;
            break;
    }
    if (!c) {
        c = *(const int*)a - *(const int*)b;
    }
    return c;
}

static int BR_TagCompare(const void* a, const void* b) {
    return strcmp((const char*)a, (const char*)b);
}

static qboolean BR_Space(char c) {
    return (qboolean)(c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f');
}

static void BR_ParseTags(brServer_t* s, const char* tags) {
    const char* raw[BR_MAX_TAGS];
    int rawLen[BR_MAX_TAGS];
    const char* p = tags;
    int i;

    s->numTags = 0;
    while (s->numTags < BR_MAX_TAGS) {
        const char* end = strchr(p, ',');
        int len = end ? (int)(end - p) : (int)strlen(p);

        if (len > 0) {
            for (i = 0; i < s->numTags; i++) {
                if (rawLen[i] == len && !strncmp(raw[i], p, len)) {
                    break;
                }
            }
            if (i == s->numTags) {
                const char* a = p;
                const char* b = p + len;

                while (a < b && BR_Space(*a)) {
                    a++;
                }
                while (b > a && BR_Space(b[-1])) {
                    b--;
                }
                raw[s->numTags] = p;
                rawLen[s->numTags] = len;
                Q_strncpyz(s->tags[s->numTags++], a, (int)(b - a) + 1 < BR_TAG_LEN ? (int)(b - a) + 1 : BR_TAG_LEN);
            }
        }
        if (!end) {
            break;
        }
        p = end + 1;
    }
}

static void BR_AddToTagList(const char* tag) {
    int i;

    for (i = 0; i < brNumTagList; i++) {
        if (!strcmp(brTagList[i], tag)) {
            return;
        }
    }
    if (brNumTagList < BR_MAX_TAGLIST) {
        Q_strncpyz(brTagList[brNumTagList++], tag, BR_TAG_LEN);
    }
}

// Only Q3A addresses sharing the same name, map and numeric mode are interchangeable.
static int BR_GroupCompare(const brServer_t* a, const brServer_t* b) {
    int c = Q_stricmp(a->cleanName, b->cleanName);
    if (!c) {
        c = strcmp(a->map, b->map);
    }
    return c ? c : (a->mode > b->mode) - (a->mode < b->mode);
}

static int BR_MemberCompare(const void* a, const void* b) {
    const brServer_t* x = &brServers[*(const int*)a];
    const brServer_t* y = &brServers[*(const int*)b];
    int c = BR_GroupCompare(x, y);
    if (!c) {
        c = x->ping - y->ping;
    }
    return c ? c : strcmp(x->address, y->address);
}

static void BR_RememberAddress(const char* address) {
    int i;
    for (i = 0; i < brNumPicks && strcmp(brPicks[i], address); i++) {
    }
    if (i == brNumPicks && brNumPicks < ARRAY_LEN(brPicks)) {
        brNumPicks++;
    }
    if (i >= brNumPicks) {
        i = brNumPicks - 1;
    }
    memmove(brPicks + 1, brPicks, i * sizeof(brPicks[0]));
    Q_strncpyz(brPicks[0], address, sizeof(brPicks[0]));
}

static void BR_GroupServers(void) {
    int i, j, count = 0;
    brNumOrder = 0;
    for (i = 0; i < brNumServers; i++) {
        brServer_t* s = &brServers[i];
        s->copies = 1;
        s->minsScale = 0;
        if (BR_Filtered(s)) {
            continue;
        }
        if (s->q3a) {
            brMembers[count++] = i;
        } else {
            brOrder[brNumOrder++] = i;
        }
    }
    qsort(brMembers, count, sizeof(brMembers[0]), BR_MemberCompare);
    for (i = 0; i < count; i = j) {
        int head = brMembers[i], best = brNumPicks;
        const brServer_t* first = &brServers[head];
        for (j = i; j < count; j++) {
            const brServer_t* member = &brServers[brMembers[j]];
            int p;
            if (BR_GroupCompare(first, member)) {
                break;
            }
            for (p = 0; p < best; p++) {
                if (!strcmp(member->address, brPicks[p])) {
                    head = brMembers[j];
                    best = p;
                    break;
                }
            }
        }
        brServers[head].first = i;
        brServers[head].copies = j - i;
        brOrder[brNumOrder++] = head;
    }
}

/* Q3A hostnames, as in OSP's server list: ^0-^9 and ^Xrrggbb stay,
   the sort digit after the first digit code is dropped, effect codes do not apply. */
static int BR_HostnameCode(const char* src) {
    int i;

    if (src[0] != '^' || src[1] == '\0') {
        return 0;
    }
    if (src[1] >= '0' && src[1] <= '9') {
        return 2;
    }
    if (src[1] != 'X' && src[1] != 'x') {
        return 0;
    }
    for (i = 2; i < 8; i++) {
        char c = src[i];

        if (c == '\0' || !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
            return 0;
        }
    }
    return 8;
}

static void BR_CopyHostname(char* dst, int size, const char* src) {
    char* end = dst + size - 1;
    qboolean firstDigit = qtrue;

    while (*src && dst < end) {
        int len = BR_HostnameCode(src);

        if (len > 0) {
            const char* code = src;
            qboolean digit = (qboolean)(src[1] >= '0' && src[1] <= '9');

            src += len;
            if (firstDigit && digit) {
                if (*src >= '0' && *src <= '9') {
                    src++;
                }
                firstDigit = qfalse;
            }
            if (dst + len > end) {
                break;
            }
            while (len--) {
                *dst++ = *code++;
            }
            continue;
        }
        if (*src == '^') {
            src++;
            continue;
        }
        if (*src >= ' ' && *src <= '~') {
            *dst++ = *src++;
            continue;
        }
        src++;
    }
    *dst = '\0';
}

static int BR_Utf8Len(const char* s) {
    unsigned char c = (unsigned char)*s;
    int n = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
    int i;

    for (i = 1; i < n; i++) {
        if (((unsigned char)s[i] & 0xc0) != 0x80) {
            return 1;
        }
    }
    return n;
}

static void BR_VisibleName(const char* text, char* dst, int size) {
    int o = 0;

    while (*text && o < size - 1) {
        int n = BR_HostnameCode(text);

        if (n) {
            text += n;
            continue;
        }
        n = BR_Utf8Len(text);
        if (o + n >= size) {
            break;
        }
        memcpy(dst + o, text, n);
        o += n;
        text += n;
    }
    dst[o] = '\0';
}

static qboolean BR_HasHostnameColor(const char* text) {
    while (*text) {
        int n = BR_HostnameCode(text);

        if (n) {
            return qtrue;
        }
        text++;
    }
    return qfalse;
}

static void BR_ApplyHostnameCode(const char* code, int len, const float* base, vec4_t out) {
    if (len == 8) {
        int rgb = -1;

        Q_OSPColorToken(code, &rgb);
        if (rgb >= 0) {
            Q_UnpackRGB(rgb, out);
            out[3] = base[3];
            return;
        }
    }
    Vector4Copy(Q_ColorFromCodeIndex(Q_ColorCodeIndex(code[1], qtrue)), out);
    out[3] = base[3];
}

static float BR_RangeAdvance(int font, float size, const char* text, int begin, int end, qboolean bold) {
    float w = 0;
    int i = begin;

    while (i < end && text[i]) {
        int n = BR_HostnameCode(text + i);
        int run;

        if (n && i + n <= end) {
            i += n;
            continue;
        }
        run = i;
        while (i < end && text[i] && text[i] != '^') {
            i++;
        }
        if (i == run) {
            i++;
        }
        w += SM_AdvanceRaw(font, size, text + run, i - run, bold);
    }
    return w;
}

static int BR_FitHostnameBytes(int font, float size, const char* text, int begin, int end, float width, qboolean bold) {
    int i = begin;
    int best = begin;

    if (width <= 0) {
        return begin;
    }
    while (i < end && text[i]) {
        int n = BR_HostnameCode(text + i);
        int next;

        if (n && i + n <= end) {
            i += n;
            best = i;
            continue;
        }
        next = i + (text[i] == '^' ? 1 : BR_Utf8Len(text + i));
        if (next > end) {
            next = end;
        }
        if (BR_RangeAdvance(font, size, text, begin, next, bold) > width) {
            break;
        }
        i = next;
        best = i;
    }
    return best;
}

static float BR_PaintHostname(float x, float baseline, int font, float size, const float* base, const char* text,
                              int begin, int end, qboolean bold, const float* paint) {
    vec4_t color;
    int i = 0;
    float at = x;

    Vector4Copy(base, color);
    while (i < begin && text[i]) {
        int n = BR_HostnameCode(text + i);

        if (n) {
            if (!paint) {
                BR_ApplyHostnameCode(text + i, n, base, color);
            }
            i += n;
            continue;
        }
        i += text[i] == '^' ? 1 : BR_Utf8Len(text + i);
    }
    i = begin;
    while (i < end && text[i]) {
        int n = BR_HostnameCode(text + i);
        int run;

        if (n && i + n <= end) {
            if (!paint) {
                BR_ApplyHostnameCode(text + i, n, base, color);
            }
            i += n;
            continue;
        }
        run = i;
        while (i < end && text[i] && text[i] != '^') {
            i++;
        }
        if (i == run) {
            i++;
        }
        SM_TextRaw(at, baseline, font, size, paint ? paint : color, text + run, i - run, bold);
        at += SM_AdvanceRaw(font, size, text + run, i - run, bold);
    }
    return at - x;
}

static void BR_FitHostname(float x, float baseline, int font, float size, const float* color, const char* text,
                           float width, qboolean bold) {
    int total = (int)strlen(text);
    int cut;
    float ellipsis;

    if (BR_RangeAdvance(font, size, text, 0, total, bold) <= width) {
        BR_PaintHostname(x, baseline, font, size, color, text, 0, total, bold, NULL);
        return;
    }
    ellipsis = SM_AdvanceRaw(font, size, BR_ELLIPSIS, -1, bold);
    cut = BR_FitHostnameBytes(font, size, text, 0, total, width - ellipsis, bold);
    x += BR_PaintHostname(x, baseline, font, size, color, text, 0, cut, bold, NULL);
    SM_TextRaw(x, baseline, font, size, color, BR_ELLIPSIS, -1, bold);
}

static int BR_WrapHostname(int font, float size, const char* text, float width, int* starts, int* lens, qboolean bold) {
    int total = (int)strlen(text);
    int pos = 0;
    int lines = 0;

    if (BR_RangeAdvance(font, size, text, 0, total, bold) <= width) {
        starts[0] = 0;
        lens[0] = total;
        return total ? 1 : 0;
    }
    while (pos < total && lines < SM_MAX_LINES) {
        int fit = -1;
        int end;

        while (pos < total && text[pos] == ' ') {
            pos++;
        }
        if (pos >= total) {
            break;
        }
        end = pos;
        while (end < total) {
            int next = end;

            while (next < total && text[next] == ' ') {
                next++;
            }
            while (next < total && text[next] != ' ') {
                int n = BR_HostnameCode(text + next);

                next += (n && next + n <= total) ? n : (text[next] == '^' ? 1 : BR_Utf8Len(text + next));
            }
            if (fit >= 0 && BR_RangeAdvance(font, size, text, pos, next, bold) > width) {
                break;
            }
            fit = next;
            end = next;
        }
        if (fit < 0) {
            break;
        }
        starts[lines] = pos;
        lens[lines] = fit - pos;
        lines++;
        pos = fit;
    }
    return lines;
}

static void BR_ShadowHostname(float x, float baseline, int font, float size, const char* text, int begin, int len,
                              float width) {
    float off = SM_Len(2.0f);
    int end = begin + len;
    int cut = end;
    float ellipsis = SM_AdvanceRaw(font, size, BR_ELLIPSIS, -1, qfalse);
    qboolean trunc = qfalse;
    float used;

    if (end < begin) {
        return;
    }
    if (BR_RangeAdvance(font, size, text, begin, end, qfalse) > width) {
        cut = BR_FitHostnameBytes(font, size, text, begin, end, width - ellipsis, qfalse);
        trunc = qtrue;
    }
    used = BR_PaintHostname(x + off, baseline + off, font, size, brWhite, text, begin, cut, qfalse, brBlack);
    BR_PaintHostname(x, baseline, font, size, brWhite, text, begin, cut, qfalse, NULL);
    if (trunc) {
        SM_TextRaw(x + off + used, baseline + off, font, size, brBlack, BR_ELLIPSIS, -1, qfalse);
        SM_TextRaw(x + used, baseline, font, size, brWhite, BR_ELLIPSIS, -1, qfalse);
    }
}

static void BR_Collect(void) {
    char info[MAX_STRING_CHARS];
    int count = trap_LAN_GetServerCount(AS_GLOBAL);
    int i, j;

    brNumServers = 0;
    brNumTagList = 0;
    for (i = 0; i < count && brNumServers < MAX_GLOBAL_SERVERS; i++) {
        brServer_t* s = &brServers[brNumServers];

        trap_LAN_GetServerInfo(AS_GLOBAL, i, info, sizeof(info));
        s->q3a = (qboolean)(atoi(Info_ValueForKey(info, "q3a")) != 0);
        if (!info[0] || (s->q3a && atoi(Info_ValueForKey(info, "ping")) <= 0)) {
            continue;
        }
        s->index = i;
        trap_LAN_GetServerAddressString(AS_GLOBAL, i, s->address, sizeof(s->address));
        trap_LAN_ServerName(AS_GLOBAL, i, s->name, sizeof(s->name));
        Q_strncpyz(s->map, Info_ValueForKey(info, "mapname"), sizeof(s->map));
        Q_strncpyz(s->gametype, Info_ValueForKey(info, "gamedesc"), sizeof(s->gametype));
        s->players = atoi(Info_ValueForKey(info, "g_humanplayers"));
        if (s->q3a) {
            int mode = atoi(Info_ValueForKey(info, "gametype"));
            char raw[sizeof(s->name)];

            s->mode = mode;
            Q_strncpyz(raw, s->name, sizeof(raw));
            BR_CopyHostname(s->name, sizeof(s->name), raw);
            BR_VisibleName(s->name, s->cleanName, sizeof(s->cleanName));
            if (!s->cleanName[0]) {
                Q_strncpyz(s->name, s->address, sizeof(s->name));
                Q_strncpyz(s->cleanName, s->address, sizeof(s->cleanName));
            }
            Q_CleanStr(s->map);
            Q_strncpyz(s->gametype, mode >= 0 && mode < ARRAY_LEN(brQ3AGametypes)
                                       ? brQ3AGametypes[mode] : "Custom", sizeof(s->gametype));
            s->players = atoi(Info_ValueForKey(info, "clients"));
        }
        if (s->players < 0) {
            s->players = 0;
        }
        s->maxPlayers = atoi(Info_ValueForKey(info, "sv_maxclients"));
        s->ping = atoi(Info_ValueForKey(info, "ping"));
        s->password = (qboolean)(atoi(Info_ValueForKey(info, "g_needpass")) != 0);
        s->vac = (qboolean)(atoi(Info_ValueForKey(info, "sv_vac")) != 0);
        s->verified = (qboolean)(atoi(Info_ValueForKey(info, "verified")) != 0);
        BR_ParseTags(s, Info_ValueForKey(info, "tags"));
        s->minsScale = 0;
        for (j = 0; j < s->numTags; j++) {
            BR_AddToTagList(s->tags[j]);
        }
        brNumServers++;
    }
    qsort(brTagList, brNumTagList, sizeof(brTagList[0]), BR_TagCompare);

    for (i = 0; br.hasSelected && i < brNumServers; i++) {
        if (brServers[i].q3a == br.selected.q3a && !strcmp(brServers[i].address, br.selected.address)) {
            br.selected = brServers[i];
            break;
        }
    }

    BR_GroupServers();
    qsort(brOrder, brNumOrder, sizeof(brOrder[0]), BR_SortCompare);
    if (brf.reverse) {
        for (i = 0; i < brNumOrder / 2; i++) {
            int t = brOrder[i];

            brOrder[i] = brOrder[brNumOrder - 1 - i];
            brOrder[brNumOrder - 1 - i] = t;
        }
    }
}

static void BR_SetSource(void) {
    int source = brf.type == BR_TYPE_CLUB ? 0 : brf.type;
    UI_Browser_SetSource(brf.games == BR_Q3A ? GLOBAL_SOURCE_Q3A : source, (brf.games & BR_Q3A) != 0);
}

static void BR_CancelQ3ADetails(void) {
    if (br.detailsForModal && br.modalServer.q3a && br.modalDetails == UI_DETAILS_LOADING) {
        trap_LAN_ServerStatus(br.modalServer.address, NULL, 0);
    } else if (!br.detailsForModal && br.hasSelected && br.selected.q3a && br.details == UI_DETAILS_LOADING) {
        trap_LAN_ServerStatus(br.selected.address, NULL, 0);
    }
}

static void BR_RequestNewList(void) {
    BR_CancelQ3ADetails();
    brNumServers = 0;
    brNumOrder = 0;
    br.hasSelected = qfalse;
    br.details = UI_DETAILS_NONE;
    br.lastBuild = uiInfo.uiDC.realTime;
    br.scroll = 0;
    br.requestedGames = brf.games;
    BR_SetSource();
    UI_Home_ServerList(qtrue);
}

static qboolean BR_Refreshing(void) {
    return ((brf.games & BR_Q3A) && uiInfo.serverStatus.refreshActive) ||
           ((brf.games & BR_QL) && trap_LAN_SteamRefreshing());
}

static void BR_Connect(const brServer_t* s) {
    trap_Cmd_ExecuteText(EXEC_APPEND, va("connect %s%s\n", s->q3a ? "-q3a " : "-91 ", s->address));
}

static void BR_Join(const brServer_t* s) {
    if (s->password) {
        br.modal = BR_MODAL_PASSWORD;
        br.modalServer = *s;
        br.password[0] = '\0';
        return;
    }
    BR_Connect(s);
}

static void BR_RequestQ3ADetails(const brServer_t* s) {
    char status[BIG_INFO_STRING];

    trap_LAN_ServerStatus(s->address, NULL, 0);
    trap_LAN_ServerStatus(s->address, status, sizeof(status));
    br.q3aDetailsDeadline = uiInfo.uiDC.realTime + 3000;
}

static void BR_ShowDetails(const brServer_t* s) {
    BR_CancelQ3ADetails();
    br.hasSelected = qtrue;
    br.selected = *s;
    br.details = UI_DETAILS_LOADING;
    br.rules[0] = '\0';
    br.players[0] = '\0';
    br.playersScroll = 0;
    br.detailsForModal = qfalse;
    if (s->q3a) {
        BR_RequestQ3ADetails(s);
    } else if (!trap_LAN_SteamDetails(s->address)) {
        br.details = UI_DETAILS_FAILED;
    }
}

static char brPendingInfo[MAX_ADDRESSLENGTH];
static char brPendingName[64];

static void BR_ShowGameInfo(const brServer_t* s) {
    BR_CancelQ3ADetails();
    br.modal = BR_MODAL_INFO;
    br.modalServer = *s;
    br.modalInfo = qfalse;
    br.modalDetails = UI_DETAILS_LOADING;
    br.modalRules[0] = '\0';
    br.modalPlayers[0] = '\0';
    br.modalPlayersScroll = 0;
    br.modalRefresh = uiInfo.uiDC.realTime + 5000;
    br.detailsForModal = qtrue;
    if (s->q3a) {
        BR_RequestQ3ADetails(s);
    } else if (!trap_LAN_SteamDetails(s->address)) {
        br.modalDetails = UI_DETAILS_FAILED;
    }
}

static void BR_ApplyDetails(brServer_t* s, const char* info) {
    Q_strncpyz(s->name, Info_ValueForKey(info, "hostname"), sizeof(s->name));
    Q_strncpyz(s->map, Info_ValueForKey(info, "mapname"), sizeof(s->map));
    Q_strncpyz(s->gametype, Info_ValueForKey(info, "gamedesc"), sizeof(s->gametype));
    s->players = atoi(Info_ValueForKey(info, "g_humanplayers"));
    if (s->players < 0) {
        s->players = 0;
    }
    s->maxPlayers = atoi(Info_ValueForKey(info, "sv_maxclients"));
    s->ping = atoi(Info_ValueForKey(info, "ping"));
    s->password = (qboolean)(atoi(Info_ValueForKey(info, "g_needpass")) != 0);
    s->vac = (qboolean)(atoi(Info_ValueForKey(info, "sv_vac")) != 0);
    BR_ParseTags(s, Info_ValueForKey(info, "tags"));
}

static qboolean BR_ModalReady(void) {
    return br.modalInfo || br.modalDetails == UI_DETAILS_DONE;
}

static int BR_PollQ3ADetails(brServer_t* s, char* rules, int rulesSize, char* players, int playersSize) {
    char status[BIG_INFO_STRING];
    char* row;
    int used = 0;

    if (uiInfo.uiDC.realTime >= br.q3aDetailsDeadline) {
        trap_LAN_ServerStatus(s->address, NULL, 0);
        return UI_DETAILS_FAILED;
    }
    if (!trap_LAN_ServerStatus(s->address, status, sizeof(status))) {
        return UI_DETAILS_LOADING;
    }
    // The engine adds a separator after the info string and before each player.
    row = status;
    while (*row == '\\' && row[1] && row[1] != '\\') {
        char* value = strchr(row + 1, '\\');

        row = value ? strchr(value + 1, '\\') : NULL;
        if (!row) {
            break;
        }
    }
    if (row && row[0] == '\\' && row[1] == '\\') {
        *row++ = '\0';
        row++;
    } else {
        row = NULL;
    }
    Q_strncpyz(rules, status, rulesSize);
    s->password |= atoi(Info_ValueForKey(rules, "g_needpass")) != 0;
    while (row && *row) {
        char* next = strchr(row, '\\');
        char* name;
        char* end;
        long score, ping;

        if (!next) {
            break;
        }
        *next++ = '\0';
        score = strtol(row, &end, 10);
        ping = strtol(end, &name, 10);
        if (end != row && name != end && *name == ' ' && name[1] == '"') {
            int i;

            name += 2;
            end = strrchr(name, '"');
            if (end) {
                *end = '\0';
            }
            for (i = 0; name[i] && i < 63; i++) {
                if ((unsigned char)name[i] < ' ') {
                    name[i] = ' ';
                }
            }
            name[i] = '\0';
            if (used + i + 32 >= playersSize) {
                break;
            }
            Com_sprintf(players + used, playersSize - used, "%s\t%ld\t%ld\n", i ? name : "Unnamed", score, ping);
            used += (int)strlen(players + used);
        }
        row = next;
    }
    return UI_DETAILS_DONE;
}

static void BR_PollDetails(void) {
    static char rules[8192];
    static char players[4096];
    static char info[MAX_INFO_STRING];
    int state;

    if (br.detailsForModal && br.modalServer.q3a) {
        if (br.modal == BR_MODAL_INFO && br.modalDetails == UI_DETAILS_LOADING) {
            br.modalDetails = BR_PollQ3ADetails(&br.modalServer, br.modalRules, sizeof(br.modalRules),
                                               br.modalPlayers, sizeof(br.modalPlayers));
        }
        return;
    }
    if (!br.detailsForModal && br.hasSelected && br.selected.q3a) {
        if (br.details == UI_DETAILS_LOADING) {
            br.details = BR_PollQ3ADetails(&br.selected, br.rules, sizeof(br.rules), br.players, sizeof(br.players));
        }
        return;
    }
    state = trap_LAN_SteamDetailsGet(rules, sizeof(rules), players, sizeof(players));

    if (br.detailsForModal) {
        if (br.modal != BR_MODAL_INFO) {
            return;
        }
        if (trap_LAN_SteamDetailsInfo(info, sizeof(info))) {
            BR_ApplyDetails(&br.modalServer, info);
            br.modalInfo = qtrue;
        }
        if (state == UI_DETAILS_DONE) {
            Q_strncpyz(br.modalRules, rules, sizeof(br.modalRules));
            br.modalDetails = UI_DETAILS_DONE;
        } else if (state == UI_DETAILS_FAILED && br.modalDetails != UI_DETAILS_DONE) {
            br.modalDetails = UI_DETAILS_FAILED;
        }
        if (players[0]) {
            Q_strncpyz(br.modalPlayers, players, sizeof(br.modalPlayers));
        }
        if (uiInfo.uiDC.realTime > br.modalRefresh) {
            br.modalRefresh = uiInfo.uiDC.realTime + 5000;
            trap_LAN_SteamDetails(br.modalServer.address);
        }
        return;
    }
    if (br.details != UI_DETAILS_LOADING) {
        if (br.details == UI_DETAILS_DONE && players[0] && !br.players[0]) {
            Q_strncpyz(br.players, players, sizeof(br.players));
        }
        return;
    }
    if (state == UI_DETAILS_DONE) {
        Q_strncpyz(br.rules, rules, sizeof(br.rules));
        Q_strncpyz(br.players, players, sizeof(br.players));
        br.details = UI_DETAILS_DONE;
    } else if (state == UI_DETAILS_FAILED) {
        br.details = UI_DETAILS_FAILED;
    }
}

static float BR_Width(float size, const char* text, qboolean bold) {
    return SM_AdvanceRaw(FONT_SANS, size, text, -1, bold);
}

static void BR_TextIn(float x, float lineTop, float lineHeight, float size, const float* color, const char* text,
                      qboolean bold, const smRect_t* clip) {
    float baseline = SM_Baseline(FONT_SANS, size, lineTop, lineHeight);

    if (clip && !SM_TextInside(baseline, size, clip)) {
        return;
    }
    SM_TextRaw(x, baseline, FONT_SANS, size, color, text, -1, bold);
}

static void BR_TextFit(float x, float baseline, float size, const float* color, const char* text, float width,
                       qboolean bold, int font) {
    char buf[256];
    int n;

    if (SM_AdvanceRaw(font, size, text, -1, bold) <= width) {
        SM_TextRaw(x, baseline, font, size, color, text, -1, bold);
        return;
    }
    width -= SM_AdvanceRaw(font, size, "...", -1, bold);
    for (n = (int)strlen(text); n > 0 && SM_AdvanceRaw(font, size, text, n, bold) > width; n--) {
    }
    Q_strncpyz(buf, text, n + 1 < (int)sizeof(buf) ? n + 1 : (int)sizeof(buf));
    Q_strcat(buf, sizeof(buf), "...");
    SM_TextRaw(x, baseline, font, size, color, buf, -1, bold);
}

static void BR_Border(float x, float y, float w, float h, float t, const float* color, const smRect_t* clip) {
    SM_Fill(x, y, w, t, color, clip);
    SM_Fill(x, y + h - t, w, t, color, clip);
    SM_Fill(x, y + t, t, h - 2 * t, color, clip);
    SM_Fill(x + w - t, y + t, t, h - 2 * t, color, clip);
}

static float BR_ButtonWidth(const char* label) {
    return SM_WebButtonWidth(label);
}

static void BR_Button(float x, float y, const char* label, qboolean disabled, int hit, int index,
                      const smRect_t* clip) {
    float w = SM_WebButtonWidth(label);

    SM_WebButton(x, y, w, label, disabled, SM_Over(hit, index), clip);
    if (!disabled) {
        SM_Hit(x, y, w, SM_WEB_BUTTON_H, hit, index, clip);
    }
}

static float BR_TagWidth(const char* tag) {
    return BR_Width(10.6667f, tag, qfalse) + 2 * SM_Len(3.0f) + 2 * SM_LenBorder(1.0f);
}

static float BR_TagHeight(void) {
    return SM_NormalLine(FONT_SANS, 10.6667f) + 2 * SM_LenBorder(1.0f);
}

static void BR_Tag(float x, float y, const char* tag, const smRect_t* clip) {
    float w = BR_TagWidth(tag);
    float edge = SM_LenBorder(1.0f);
    float baseline = y + edge + SM_Ascent(FONT_SANS, 10.6667f);

    SM_Fill(x, y, w, BR_TagHeight(), brHead, clip);
    BR_Border(x, y, w, BR_TagHeight(), edge, brBlack, clip);
    if (!clip || SM_TextInside(baseline, 10.6667f, clip)) {
        SM_TextRaw(x + edge + SM_Len(3.0f), baseline, FONT_SANS, 10.6667f, brHeadText, tag, -1, qfalse);
    }
}

static int BR_Px(float v) {
    return (int)floorf(v * smScale + 0.5f);
}

static float BR_Middle(float room, float height) {
    return (float)((BR_Px(room) - BR_Px(height)) / 2) / smScale;
}

static int BR_WordsMin(float size, const char* text, qboolean bold) {
    char word[256];
    int best = 0;

    while (*text) {
        int n = 0;

        while (*text == ' ') {
            text++;
        }
        while (text[n] && text[n] != ' ') {
            n++;
        }
        if (n) {
            int w;

            Q_strncpyz(word, text, n + 1 < (int)sizeof(word) ? n + 1 : (int)sizeof(word));
            w = BR_Px(BR_Width(size, word, bold));
            best = w > best ? w : best;
        }
        text += n;
    }
    return best;
}

static const int* BR_Mins(brServer_t* s) {
    char text[160];
    int w;

    if (s->minsScale == smScale) {
        return s->mins;
    }
    s->mins[0] = BR_Px(2 * SM_Len(5.0f) + SM_Len(79.0f));
    if (s->q3a && BR_HasHostnameColor(s->name)) {
        char shown[64];

        BR_VisibleName(s->name, shown, sizeof(shown));
        w = BR_WordsMin(14.6667f, shown[0] ? shown : s->name, qtrue);
    } else {
        w = BR_WordsMin(14.6667f, s->name, qtrue);
    }
    s->mins[0] = w > s->mins[0] ? w : s->mins[0];
    if (s->password) {
        w = BR_Px(SM_IconWidth(14.6667f, SM_FA_LOCK));
        s->mins[0] = w > s->mins[0] ? w : s->mins[0];
    }
    Com_sprintf(text, sizeof(text), "%s: %s", s->gametype, BR_MapName(s->map));
    w = BR_WordsMin(12.0f, text, qfalse);
    s->mins[0] = w > s->mins[0] ? w : s->mins[0];

    Com_sprintf(text, sizeof(text), "%i / %i", s->players, s->maxPlayers);
    s->mins[1] = BR_WordsMin(13.3333f, text, qfalse);

    s->mins[2] = 0;
    if (s->ping > 0) {
        s->mins[2] = BR_Px(SM_Len(16.0f));
        w = BR_Px(BR_Width(13.3333f, va("%i", s->ping), qfalse));
        s->mins[2] = w > s->mins[2] ? w : s->mins[2];
    }
    if (s->copies > 1) {
        s->mins[2] += BR_Px(SM_Len(48));
    }
    s->minsScale = smScale;
    return s->mins;
}

static brCols_t BR_Columns(float inner) {
    static const float pct[3] = {80.0f, 10.0f, 10.0f};
    int tw = BR_Px(inner);
    int indent = BR_Px(SM_Len(3.0f));
    int mins[3], w[3];
    int avail, i, k;
    brCols_t c;

    mins[0] = 0;
    mins[1] = indent + BR_Px(BR_Width(10.6667f, "Players", qfalse));
    mins[2] = indent + BR_Px(BR_Width(10.6667f, "Ping", qfalse));
    for (i = 0; i < brNumOrder; i++) {
        const int* m = BR_Mins(&brServers[brOrder[i]]);

        for (k = 0; k < 3; k++) {
            mins[k] = m[k] > mins[k] ? m[k] : mins[k];
        }
    }

    avail = tw;
    for (k = 0; k < 3; k++) {
        w[k] = mins[k];
        avail -= w[k];
    }
    if (avail > 0) {
        for (k = 0; k < 3; k++) {
            int p = (int)((float)tw * pct[k] / 100.0f);
            int cw = mins[k] > p ? mins[k] : p;

            avail += w[k] - cw;
            w[k] = cw;
        }
    }
    if (avail > 0) {
        int total = 3;

        for (k = 2; k >= 0; k--) {
            int add = avail / total;

            avail -= add;
            total--;
            w[k] += add;
        }
    } else if (avail < 0) {
        int beyond = 0;

        for (k = 2; k >= 0; k--) {
            beyond += w[k] - mins[k];
        }
        for (k = 2; k >= 0 && beyond > 0; k--) {
            int diff = w[k] - mins[k];
            int reduce = avail * diff / beyond;

            w[k] += reduce;
            avail -= reduce;
            beyond -= diff;
            if (avail >= 0) {
                break;
            }
        }
    }
    if (w[0] + w[1] + w[2] > tw) {
        int shot = BR_Px(2 * SM_Len(5.0f) + SM_Len(79.0f));

        w[0] = tw - w[1] - w[2] > shot ? tw - w[1] - w[2] : shot;
    }

    c.main = w[0] / smScale;
    c.players = w[1] / smScale;
    c.ping = w[2] / smScale;
    c.width = (w[0] + w[1] + w[2]) / smScale;
    return c;
}

static void BR_Check(float x, float y, const char* label, qboolean on, int check, const smRect_t* clip) {
    if (on) {
        SM_Fill(x, y, 13, 13, brCheckOn, clip);
        SM_Icon(x + 1.5f, y + 11, 10, brWhite, SM_FA_CHECK);
    } else {
        SM_Fill(x, y, 13, 13, brWhite, clip);
        BR_Border(x, y, 13, 13, 1, brCheckOff, clip);
    }
    BR_TextIn(x + 20, y - 3, 20, 15, brHeadText, label, qfalse, clip);
    SM_Hit(x, y - 3, 20 + BR_Width(15, label, qfalse), 20, BR_HIT_CHECK, check, clip);
}

static void BR_SelectBox(float x, float y, float w, const char* text, qboolean disabled, int drop,
                         const smRect_t* clip) {
    qboolean over = (qboolean)(!disabled && SM_Over(BR_HIT_SELECT, drop));

    SM_Fill(x, y, w, BR_SELECT_H, disabled ? brDisabled : over ? brSelectHover : brSelect, clip);
    {
        float baseline = SM_Baseline(FONT_SANS, 15, y + 8, 24);

        if (!clip || SM_TextInside(baseline, 15, clip)) {
            BR_TextFit(x + 10, baseline, 15, disabled ? brDisabledText : brSelectText, text, w - 52, qfalse,
                       FONT_SANS);
        }
    }
    if (!clip || (y + 18 >= clip->y && y + 23 <= clip->y + clip->h)) {
        SM_Arrow(x + w - 20, y + 18, br.dropdown == drop);
    }
    if (!disabled) {
        SM_Hit(x, y, w, BR_SELECT_H, BR_HIT_SELECT, drop, clip);
    }
}

static void BR_Scrollbar(float x, float top, float view, float content, float scroll) {
    float thumbH, thumbY;

    if (content <= view) {
        return;
    }
    thumbH = view * view / content;
    if (thumbH < 16) {
        thumbH = 16;
    }
    thumbY = top + (view - thumbH) * scroll / (content - view);
    SM_Hit(x, top, BR_SCROLLBAR, view, BR_HIT_TRACK, 0, NULL);
    SM_Fill(x, thumbY, BR_SCROLLBAR, thumbH,
            (SM_Over(BR_HIT_THUMB, 0) || br.scrollDrag) ? brThumbHover : brThumb, NULL);
    SM_Hit(x, thumbY, BR_SCROLLBAR, thumbH, BR_HIT_THUMB, 0, NULL);
}

static void BR_ListBar(float x, float top, float view, float content, float scroll) {
    float thumbH, thumbY;
    qboolean over;

    if (content <= view) {
        return;
    }
    thumbH = view * view / content;
    if (thumbH < 16) {
        thumbH = 16;
    }
    thumbY = top + (view - thumbH) * scroll / (content - view);
    over = smMX >= x && smMX < x + BR_SCROLLBAR && smMY >= thumbY && smMY < thumbY + thumbH;
    SM_Fill(x, thumbY, BR_SCROLLBAR, thumbH, over ? brThumbHover : brThumb, NULL);
}

static float BR_ClampScroll(float scroll) {
    if (scroll > br.content - br.view) {
        scroll = br.content - br.view;
    }
    return scroll < 0 ? 0 : scroll;
}

static float BR_SortBlock(void) {
    return SM_Len(3.0f) + SM_IconWidth(10.6667f, SM_FA_SORT_ASC);
}

static float BR_HeadLabel(float x, float lineTop, const char* label, int sort, const smRect_t* clip) {
    float w = BR_Width(10.6667f, va("%s ", label), qfalse);
    float baseline = SM_Baseline(FONT_SANS, 10.6667f, lineTop, BR_HEAD_H);

    if (SM_TextInside(baseline, 10.6667f, clip)) {
        SM_TextRaw(x, baseline, FONT_SANS, 10.6667f, brHeadText, label, -1, qfalse);
        if (brf.sort == sort) {
            SM_Icon(x + w + SM_Len(3.0f), baseline, 10.6667f, brHeadText,
                    brf.reverse ? SM_FA_SORT_DESC : SM_FA_SORT_ASC);
        }
    }
    if (brf.sort == sort) {
        w += BR_SortBlock();
    }
    SM_Hit(x, lineTop, w, BR_HEAD_H, BR_HIT_SORT, sort, clip);
    return w;
}

static qboolean BR_HeadWraps(float w, const char* label, int sort) {
    float full = BR_Width(10.6667f, va("%s ", label), qfalse) + BR_SortBlock();

    return (qboolean)(brf.sort == sort && BR_Px(full) > BR_Px(w - SM_Len(3.0f)));
}

static void BR_HeadCell(float x, float w, float top, float height, const char* label, int sort,
                        const smRect_t* clip) {
    float indent = SM_Len(3.0f);
    float line = BR_HEAD_H;
    float textW = BR_Width(10.6667f, label, qfalse);
    float spaced = BR_Width(10.6667f, va("%s ", label), qfalse);
    qboolean sorted = (qboolean)(brf.sort == sort);
    qboolean wrap = BR_HeadWraps(w, label, sort);
    float lineTop = top + (wrap ? 0 : BR_Middle(height, line));
    float tx = x + indent + SM_Center(w - indent, wrap ? spaced : sorted ? spaced + BR_SortBlock() : textW);
    float baseline = SM_Baseline(FONT_SANS, 10.6667f, lineTop, line);
    float bx = tx + spaced;
    float ibase = baseline;
    float left, right;

    if (wrap) {
        bx = x + SM_Center(w, BR_SortBlock());
        ibase = SM_Baseline(FONT_SANS, 10.6667f, lineTop + line, line);
    }
    if (SM_TextInside(baseline, 10.6667f, clip)) {
        SM_TextRaw(tx, baseline, FONT_SANS, 10.6667f, brHeadText, label, -1, qfalse);
    }
    if (sorted && SM_TextInside(ibase, 10.6667f, clip)) {
        SM_Icon(bx + indent, ibase, 10.6667f, brHeadText, brf.reverse ? SM_FA_SORT_DESC : SM_FA_SORT_ASC);
    }
    left = sorted && bx < tx ? bx : tx;
    right = sorted ? bx + BR_SortBlock() : tx + spaced;
    right = tx + spaced > right ? tx + spaced : right;
    SM_Hit(left, lineTop, right - left, wrap ? 2 * line : line, BR_HIT_SORT, sort, clip);
}

static void BR_DrawFilters(float left, float y, float width, const smRect_t* clip) {
    float colB = left + 10 + (width - 20) * 0.52f;
    float x;
    int i;

    SM_Fill(left, y, width, BR_FILTERS_H, brSection, clip);

    if (brf.games & BR_QL) {
        BR_Check(left + 10, y + 12, "VAC Enabled", brf.vac, BR_CHECK_VAC, clip);
    }
    BR_Check(left + 10, y + 36, "Hide Passworded Servers", brf.password, BR_CHECK_PASSWORD, clip);

    BR_Check(colB, y + 12, "Hide Empty Servers", brf.empty, BR_CHECK_EMPTY, clip);
    BR_Check(colB, y + 36, "Hide Full Servers", brf.full, BR_CHECK_FULL, clip);
    BR_TextIn(colB, y + 78, 20, 15, smText, "Maximum Ping", qfalse, clip);
    for (i = 0; i < (int)ARRAY_LEN(brPings) && brPings[i] != brf.ping; i++) {
    }
    BR_SelectBox(colB + BR_Width(15, "Maximum Ping ", qfalse), y + 58, 100,
                 i < (int)ARRAY_LEN(brPings) && brPings[i] ? va("%i", brPings[i]) : "None", qfalse, BR_DROP_PING,
                 clip);

    {
        float boxW = width - 20 - 200 - 3.75f;
        float boxY = y + 108;

        SM_Fill(left + 10, boxY, boxW, 32, brField, clip);
        BR_Border(left + 10, boxY, boxW, 32, 1, brFieldBorder, clip);
        SM_Hit(left + 10, boxY, boxW, 32, BR_HIT_TAGBOX, 0, clip);
        x = left + 10 + 4;
        for (i = 0; i < brf.numTags; i++) {
            float w = BR_TagWidth(brf.tags[i]) + 14;

            SM_Fill(x, boxY + 6, w, 18, brHead, clip);
            BR_Border(x, boxY + 6, w, 18, 1, brBlack, clip);
            BR_TextIn(x + 4, boxY + 6, 18, 10.6667f, brHeadText, brf.tags[i], qfalse, clip);
            SM_Icon(x + w - 13, SM_Baseline(FONT_SANS, 10.6667f, boxY + 6, 18), 11, brTagRemove, SM_FA_TIMES_CIRCLE);
            SM_Hit(x + w - 14, boxY + 6, 14, 18, BR_HIT_TAGREMOVE, i, clip);
            x += w + 5;
        }
        if (br.tagInput[0] || br.tagFocus) {
            float baseline = SM_Baseline(FONT_SANS, 15, boxY + 6, 20);

            SM_TextRaw(x + 3.75f, baseline, FONT_SANS, 15, brPlaceholder, br.tagInput, -1, qfalse);
            if (br.tagFocus && (uiInfo.uiDC.realTime / 500) % 2 == 0) {
                SM_Fill(x + 3.75f + BR_Width(15, br.tagInput, qfalse) + 1, boxY + 8, 1, 16, brHeadText, clip);
            }
        } else if (!brf.numTags) {
            BR_TextIn(x + 3.75f, boxY + 6, 20, 15, brPlaceholder, "Add a tag or map name", qfalse, clip);
        }
        BR_SelectBox(left + width - 10 - 200, boxY, 200, "Common Tags", brNumTagList == 0, BR_DROP_TAGS, clip);
    }
}

static void BR_DrawDropdown(float x, float y, float w) {
    int count, i;
    float rowH = br.dropdown == BR_DROP_TAGS ? 24.0f : 40.0f;
    float maxH = br.dropdown == BR_DROP_TAGS ? 400.0f : br.dropdown == BR_DROP_TYPE ? 240.0f : 200.0f;
    float h, content;
    smRect_t clip;

    count = br.dropdown == BR_DROP_TYPE ? (int)ARRAY_LEN(brTypes)
            : br.dropdown == BR_DROP_PING ? (int)ARRAY_LEN(brPings)
                                           : brNumTagList;
    content = count * rowH;
    h = content < maxH ? content : maxH;
    if (br.dropScroll > content - h) {
        br.dropScroll = content - h;
    }
    if (br.dropScroll < 0) {
        br.dropScroll = 0;
    }
    y -= 1;
    SM_Fill(x, y, w, h, brSelect, NULL);
    clip = SM_R(x, y, w, h);
    for (i = 0; i < count; i++) {
        float ry = y + i * rowH - br.dropScroll;
        const char* label;

        if (ry + rowH < y || ry > y + h) {
            continue;
        }
        label = br.dropdown == BR_DROP_TYPE ? brTypes[brTypeOrder[i]]
                : br.dropdown == BR_DROP_PING ? (brPings[i] ? va("%i", brPings[i]) : "None")
                                               : brTagList[i];
        if (SM_Over(BR_HIT_OPTION, i)) {
            SM_Fill(x, ry, w, rowH, brOptionFocus, &clip);
        }
        BR_TextIn(x + 10, ry + (rowH - 24) * 0.5f, 24, 15, SM_Over(BR_HIT_OPTION, i) ? brRowText : brOption, label,
                  qfalse, &clip);
        SM_Hit(x, ry, w, rowH, BR_HIT_OPTION, i, &clip);
    }
}

static float BR_RowHeight(void) {
    float shot = 2 * SM_Len(5.0f) + SM_Len(40.0f);
    float text = SM_LineHeight(14.6667f, 1.6f) + SM_Len(3.0f) + SM_LineHeight(15.0f, 1.6f);

    return shot > text ? shot : text;
}

static void BR_DrawRow(const brServer_t* s, int row, float x, float y, const brCols_t* cols, const smRect_t* clip) {
    qboolean over = SM_Over(BR_HIT_ROW, row) || SM_Over(BR_HIT_PLAY, row) ||
                    (smHasUnder && smUnder.type == BR_HIT_TAG && smUnder.index / BR_MAX_TAGS == row);
    qboolean selected = (qboolean)(br.hasSelected && br.selected.q3a == s->q3a && !strcmp(br.selected.address, s->address));
    float rowH = BR_RowHeight();
    float w = cols->width;
    float mainW = cols->main;
    float colW = cols->players;
    float pingW = cols->ping;
    float pad = SM_Len(5.0f);
    float margin = SM_Len(3.0f);
    float edge = SM_LenBorder(1.0f);
    float shotW = SM_Len(79.0f);
    float shotH = SM_Len(40.0f);
    float titleLine = SM_LineHeight(14.6667f, 1.6f);
    float lowTop = y + titleLine + margin;
    float tagBase = SM_Baseline(FONT_SANS, 15.0f, lowTop, SM_LineHeight(15.0f, 1.6f));
    float tagTop = tagBase - SM_Ascent(FONT_SANS, 10.6667f) - edge;
    float textX = x + 2 * pad + shotW;
    float cellLine = SM_LineHeight(13.3333f, 1.6f);
    float tx, tagsW, tagsMax, tagsX;
    char text[64];
    int starts[SM_MAX_LINES], lens[SM_MAX_LINES];
    int i, lines;

    SM_Fill(x, y, w, rowH, selected ? brRowSelected : over ? brRowHover : brBlack80, clip);
    SM_Hit(x, y, w, rowH, BR_HIT_ROW, row, clip);

    {
        smRect_t shot = SM_R(x + pad, y + pad, shotW, shotH);

        if (clip) {
            SM_Clip(&shot, clip);
        }
        SM_Pic(x + pad, y + pad, shotW, shotW * 270.0f / 480.0f, BR_Shot("sm", s->map, s->q3a), &shot);
        if (over) {
            float iconBase = SM_IconBaseline(28.0f, y + pad + SM_Len(6.0f), SM_LineHeight(28.0f, 1.0f));

            SM_Fill(x + pad, y + pad, shotW, shotH, SM_Over(BR_HIT_PLAY, row) ? brPlayHover : brBlack80, &shot);
            if (SM_TextInside(iconBase, 28, clip)) {
                SM_Icon(x + pad + SM_Len(28.0f), iconBase, 28, brYellow, SM_FA_CHEVRON_CIRCLE_RIGHT);
            }
            SM_Hit(x + pad, y + pad, shotW, shotH, BR_HIT_PLAY, row, &shot);
        }
    }

    tx = textX;
    {
        float baseline = SM_Baseline(FONT_SANS, 14.6667f, y, titleLine);

        if (s->q3a) {
            float side = SM_Len(18);
            SM_Pic(tx, y + BR_Middle(titleLine, side), side, side, BR_GameIcon(BR_Q3A), clip);
            tx += side + SM_Len(5);
        }
        if (s->password) {
            if (SM_TextInside(baseline, 14.6667f, clip)) {
                SM_Icon(tx, baseline, 14.6667f, brYellow, SM_FA_LOCK);
            }
            tx += SM_IconWidth(14.6667f, SM_FA_LOCK) + BR_Width(14.6667f, " ", qtrue);
        }
        if (SM_TextInside(baseline, 14.6667f, clip)) {
            float room = x + mainW - tx - pad;

            if (s->q3a && BR_HasHostnameColor(s->name)) {
                BR_FitHostname(tx, baseline, FONT_SANS, 14.6667f, brRowText, s->name, room, qtrue);
            } else {
                BR_TextFit(tx, baseline, 14.6667f, brRowText, s->name, room, qtrue, FONT_SANS);
            }
        }
    }

    tagsW = 0;
    for (i = 0; i < s->numTags; i++) {
        tagsW += BR_TagWidth(s->tags[i]) + 2 * margin;
    }
    tagsMax = (float)(int)(BR_Px(mainW) * 40.0f / 100.0f) / smScale - pad;
    tagsX = x + mainW - pad - (tagsW > tagsMax ? tagsMax : tagsW);
    {
        smRect_t tagClip = SM_R(tagsX, y, x + mainW - tagsX, rowH);
        float ellipsisX = x + mainW - pad - BR_Width(15.0f, BR_ELLIPSIS, qfalse);
        float ellipsisAt = ellipsisX;
        qboolean overflow = (qboolean)(tagsW > tagsMax);
        qboolean found = qfalse;
        float t = tagsX + margin;

        if (clip) {
            SM_Clip(&tagClip, clip);
        }
        for (i = 0; i < s->numTags && t < x + mainW; i++) {
            const char* tag = s->tags[i];
            float tw = BR_TagWidth(tag);
            float textX = t + edge + margin;
            int len = (int)strlen(tag);
            int shown = len;

            if (overflow && found) {
                shown = 0;
            } else if (overflow && ellipsisX <= textX) {
                shown = 0;
                found = qtrue;
            } else if (overflow && ellipsisX < textX + BR_Width(10.6667f, tag, qfalse)) {
                found = qtrue;
                for (shown = 0; shown < len && textX + SM_AdvanceRaw(FONT_SANS, 10.6667f, tag, shown + 1, qfalse) <=
                                                   ellipsisX;
                     shown++) {
                }
                ellipsisAt = shown ? textX + SM_AdvanceRaw(FONT_SANS, 10.6667f, tag, shown, qfalse)
                                   : (ellipsisX < textX ? ellipsisX : textX);
            }
            SM_Fill(t, tagTop, tw, BR_TagHeight(), brHead, &tagClip);
            BR_Border(t, tagTop, tw, BR_TagHeight(), edge, brBlack, &tagClip);
            if (shown && SM_TextInside(tagBase, 10.6667f, clip)) {
                SM_TextRaw(textX, tagBase, FONT_SANS, 10.6667f, brHeadText, tag, shown, qfalse);
            }
            SM_Hit(t, tagTop, tw, BR_TagHeight(), BR_HIT_TAG, row * BR_MAX_TAGS + i, &tagClip);
            t += tw + 2 * margin;
        }
        if (found && SM_TextInside(tagBase, 15.0f, clip)) {
            SM_TextRaw(ellipsisAt, tagBase, FONT_SANS, 15.0f, brRowText, BR_ELLIPSIS, -1, qfalse);
        }
    }

    Com_sprintf(text, sizeof(text), "%s: %s", s->gametype, BR_MapName(s->map));
    {
        float baseline = SM_Baseline(FONT_SANS, 12, lowTop, SM_LineHeight(12.0f, 1.6f));

        if (SM_TextInside(baseline, 12, clip)) {
            BR_TextFit(textX, baseline, 12, brDesc, text, tagsX - textX, qfalse, FONT_SANS);
        }
    }

    Com_sprintf(text, sizeof(text), "%i / %i", s->players, s->maxPlayers);
    lines = SM_Wrap(FONT_SANS, 13.3333f, text, colW, starts, lens);
    {
        float top = y + BR_Middle(rowH, lines * cellLine);

        for (i = 0; i < lines; i++) {
            char part[64];

            Q_strncpyz(part, text + starts[i], lens[i] + 1 < (int)sizeof(part) ? lens[i] + 1 : (int)sizeof(part));
            BR_TextIn(x + mainW + SM_Center(colW, BR_Width(13.3333f, part, qfalse)), top + i * cellLine, cellLine,
                      13.3333f, brRowText, part, qfalse, clip);
        }
    }
    if (s->ping > 0) {
        float icon = SM_Len(16.0f);
        float px = x + mainW + colW;
        float valueW, top, baseline;
        qboolean wrap;

        if (s->copies > 1) {
            float bw = SM_Len(44), bh = SM_Len(28), by = y + BR_Middle(rowH, bh);
            qboolean hover = SM_Over(BR_HIT_COPIES, row);
            SM_Fill(px, by, bw, bh, hover ? brSelectHover : brSelect, clip);
            BR_TextIn(px + SM_Len(5), by, bh, 12, brSelectText, va("%d", s->copies), qtrue, clip);
            if (SM_TextInside(SM_IconBaseline(12, by, bh), 12, clip)) {
                SM_Icon(px + bw - SM_Len(13), SM_IconBaseline(12, by, bh), 12, brSelectText, SM_FA_CARET_DOWN);
            }
            SM_Hit(px, by, bw, bh, BR_HIT_COPIES, row, clip);
            px += SM_Len(48);
            pingW -= SM_Len(48);
        }
        Com_sprintf(text, sizeof(text), "%i", s->ping);
        valueW = BR_Width(13.3333f, text, qfalse);
        wrap = (qboolean)(BR_Px(icon + BR_Width(13.3333f, " ", qfalse) + valueW) > BR_Px(pingW));
        top = y + BR_Middle(rowH, (wrap ? 2 : 1) * cellLine);
        baseline = SM_Baseline(FONT_SANS, 13.3333f, top, cellLine);
        if (wrap) {
            SM_Pic(px + SM_Center(pingW, icon), baseline + SM_Descent(FONT_SANS, 13.3333f) - icon, icon, icon,
                   BR_Quality(s->ping), clip);
            BR_TextIn(px + SM_Center(pingW, valueW), top + cellLine, cellLine, 13.3333f, brPingText, text, qfalse,
                      clip);
        } else {
            Com_sprintf(text, sizeof(text), " %i", s->ping);
            px += SM_Center(pingW, icon + BR_Width(13.3333f, text, qfalse));
            SM_Pic(px, baseline + SM_Descent(FONT_SANS, 13.3333f) - icon, icon, icon, BR_Quality(s->ping), clip);
            BR_TextIn(px + icon, top, cellLine, 13.3333f, brPingText, text, qfalse, clip);
        }
    }
}

static void BR_GameToggle(int game, float x, float y, const smRect_t* clip) {
    static const vec4_t dim = {0.5f, 0.5f, 0.5f, 0.55f};
    float box = SM_Len(40), side = SM_Len(32);
    qboolean over = SM_Over(BR_HIT_GAME, game);

    y += BR_Middle(BR_SECTION_H, box);
    if (over) {
        SM_Fill(x, y, box, box, brRowHover, clip);
    }
    SM_PicColor(x + (box - side) / 2, y + (box - side) / 2, side, side, BR_GameIcon(game),
                (brf.games & game) || over ? brWhite : dim, clip);
    if (brf.games & game) {
        SM_Fill(x + SM_Len(4), y + box - SM_Len(2), side, SM_LenBorder(2), brYellow, clip);
    }
    SM_Hit(x, y, box, box, BR_HIT_GAME, game, clip);
}

static void BR_DrawList(float left, float top, float width, float height) {
    float inner = width - BR_SCROLLBAR;
    float y = top - br.scroll;
    float sectionY, sourceY, sourceX, filtersY, tableY, headY, headH, rowsY;
    brCols_t cols;
    smRect_t clip = SM_R(left, top, inner, height);
    int i;

    SM_Fill(left, y, inner, BR_TITLE_H, brBlack80, &clip);
    {
        float baseline = SM_Baseline(FONT_DEFAULT, 32.0f, y + SM_H1_PAD, SM_H1_LINE);

        if (SM_TextInside(baseline, 32, &clip)) {
            SM_SetSpacing(SM_SPACING_H1);
            SM_TextRaw(left + SM_Len(6.4f), baseline, FONT_DEFAULT, 32.0f, smText, "Match Browser", -1, qfalse);
            SM_SetSpacing(0);
        }
    }

    sectionY = y + BR_TITLE_H + SM_Len(2.0f);
    SM_Fill(left, sectionY, inner, BR_SECTION_H, brSection, &clip);
    {
        qboolean over = SM_Over(BR_HIT_TOGGLE, 0);
        float pad = SM_Len(10.0f);
        float line = SM_LineHeight(15.0f, 1.6f);
        float baseline = SM_Baseline(FONT_SANS, 15, sectionY + pad, line);
        float lx = left + pad + SM_Len(5.0f);
        float tw = SM_IconWidth(15, SM_FA_FILTER_ICON) + BR_Width(15, " Change Filters", qfalse);

        if (SM_TextInside(baseline, 15, &clip)) {
            SM_Icon(lx, baseline, 15, over ? brLinkHover : brLink, SM_FA_FILTER_ICON);
            SM_TextRaw(lx + SM_IconWidth(15, SM_FA_FILTER_ICON), baseline, FONT_SANS, 15,
                    over ? brLinkHover : brLink, " Change Filters", -1, qfalse);
        }
        SM_Hit(left + pad, sectionY + pad, tw + 2 * SM_Len(5.0f), line, BR_HIT_TOGGLE, 0, &clip);
        BR_GameToggle(BR_QL, lx + tw + SM_Len(12), sectionY, &clip);
        BR_GameToggle(BR_Q3A, lx + tw + SM_Len(56), sectionY, &clip);
    }
    {
        float quickW = BR_ButtonWidth("Quick Refresh");
        float allW = BR_ButtonWidth("Refresh All");
        float quickX = left + inner - 2 * SM_Len(10.0f) - quickW;
        qboolean busy = BR_Refreshing();

        BR_Button(quickX - SM_Len(10.0f) - allW, sectionY + SM_Len(10.0f), "Refresh All", busy, BR_HIT_REFRESH_ALL, 0,
                  &clip);
        BR_Button(quickX, sectionY + SM_Len(10.0f), "Quick Refresh", busy, BR_HIT_QUICK_REFRESH, 0, &clip);
        if (busy) {
            float stopW = BR_ButtonWidth("Stop");

            BR_Button(quickX - 2 * SM_Len(10.0f) - allW - stopW, sectionY + SM_Len(10.0f), "Stop", qfalse,
                      BR_HIT_STOP_REFRESH, 0, &clip);
        }
    }

    sourceY = sectionY + BR_SECTION_H;
    sourceX = left + 10 + BR_Width(15, "Source", qfalse) + 10;
    filtersY = sourceY + BR_SELECT_H + 20;
    SM_Fill(left, sourceY, inner, filtersY - sourceY, brSection, &clip);
    BR_TextIn(left + 10, sourceY + 10, BR_SELECT_H, 15, smText, "Source", qfalse, &clip);
    BR_SelectBox(sourceX, sourceY + 10, 185, brTypes[brf.games == BR_Q3A ? 0 : brf.type],
                 brf.games == BR_Q3A, BR_DROP_TYPE, &clip);

    tableY = filtersY;
    if (br.showFilters) {
        BR_DrawFilters(left, tableY, inner, &clip);
        tableY += BR_FILTERS_H;
    }

    cols = BR_Columns(inner);
    headH = BR_HEAD_H;
    if (BR_HeadWraps(cols.players, "Players", BR_SORT_PLAYERS) || BR_HeadWraps(cols.ping, "Ping", BR_SORT_PING)) {
        headH *= 2;
    }
    headY = tableY + BR_SPACING;
    SM_Fill(left, headY, cols.width, headH, brHead, &clip);
    {
        float x = left + SM_Len(3.0f);
        float lineTop = headY + BR_Middle(headH, BR_HEAD_H);

        x += BR_HeadLabel(x, lineTop, "Match Name", BR_SORT_NAME, &clip);
        BR_TextIn(x, lineTop, BR_HEAD_H, 10.6667f, brHeadText, ",", qfalse, &clip);
        x += BR_Width(10.6667f, ",", qfalse) + SM_Len(8.0f);
        x += BR_HeadLabel(x, lineTop, "Gametype", BR_SORT_GAMETYPE, &clip);
        BR_TextIn(x, lineTop, BR_HEAD_H, 10.6667f, brHeadText, ",", qfalse, &clip);
        x += BR_Width(10.6667f, ",", qfalse) + SM_Len(8.0f);
        BR_HeadLabel(x, lineTop, "Arena", BR_SORT_MAP, &clip);

        BR_HeadCell(left + cols.main, cols.players, headY, headH, "Players", BR_SORT_PLAYERS, &clip);
        BR_HeadCell(left + cols.main + cols.players, cols.ping, headY, headH, "Ping", BR_SORT_PING, &clip);
    }

    rowsY = headY + headH + 2 * BR_SPACING;
    br.shownRows = brNumOrder;
    for (i = 0; i < brNumOrder; i++) {
        float ry = rowsY + i * BR_ROW_STEP;

        if (ry + BR_ROW_H < top || ry > top + height) {
            continue;
        }
        BR_DrawRow(&brServers[brOrder[i]], i, left, ry, &cols, &clip);
    }

    br.view = height;
    br.content = (rowsY + brNumOrder * BR_ROW_STEP) - (top - br.scroll);
    BR_Scrollbar(left + inner, top, height, br.content, br.scroll);

    if (br.dropdown == BR_DROP_TYPE) {
        BR_DrawDropdown(sourceX, sourceY + 10 + BR_SELECT_H, 185);
    } else if (br.dropdown != BR_DROP_NONE && br.showFilters) {
        float colB = left + 10 + (inner - 20) * 0.52f;

        if (br.dropdown == BR_DROP_PING) {
            BR_DrawDropdown(colB + BR_Width(15, "Maximum Ping ", qfalse), filtersY + 58 + BR_SELECT_H, 100);
        } else {
            BR_DrawDropdown(left + inner - 10 - 200, filtersY + 108 + BR_SELECT_H, 200);
        }
    }
}

static void BR_Loader(float x, float y) {
    float size = SM_Len(24.0f), thick = SM_LenBorder(4.0f);
    float r = (size - thick) * 0.5f;
    float cx = x + size * 0.5f, cy = y + size * 0.5f;
    float turn = (uiInfo.uiDC.realTime % 750) / 750.0f * 2 * M_PI;
    int i;

    for (i = 0; i < 36; i++) {
        float a = i * (2 * M_PI / 36);
        float rel = a - turn;

        rel = rel - 2 * M_PI * floor(rel / (2 * M_PI));
        if (rel > M_PI * 0.25f && rel < M_PI * 0.75f) {
            continue;
        }
        SM_Fill(cx + cos(a) * r - thick * 0.5f, cy + sin(a) * r - thick * 0.5f, thick, thick, brYellow, NULL);
    }
}

static void BR_Duration(int seconds, char* out, int size) {
    int d = seconds / 86400, h = (seconds / 3600) % 24, m = (seconds / 60) % 60, s = seconds % 60;

    if (d) {
        Com_sprintf(out, size, "%id %i:%02i:%02i", d, h, m, s);
    } else if (h) {
        Com_sprintf(out, size, "%i:%02i:%02i", h, m, s);
    } else if (m) {
        Com_sprintf(out, size, "%02i:%02i", m, s);
    } else {
        Com_sprintf(out, size, "%02i", s);
    }
}

static int BR_NiceDetails(const brServer_t* server, const char* rules, char out[4][64]) {
    int gametype = atoi(Info_ValueForKey(rules, "g_gametype"));
    qboolean known = (qboolean)(gametype >= 0 && gametype < (int)ARRAY_LEN(brGametypes));
    qboolean team = known && brGametypes[gametype].team;
    const char* condition = known ? brGametypes[gametype].condition : NULL;
    const char* v;
    int n = 0;

    if (server->q3a) {
        v = Info_ValueForKey(rules, "gamename");
        Com_sprintf(out[n++], 64, "Game: %s", *v ? v : "baseq3");
        Com_sprintf(out[n++], 64, "Address: %s", server->address);
        v = Info_ValueForKey(rules, gametype >= 4 ? "capturelimit" : "fraglimit");
        if (*v) {
            Com_sprintf(out[n++], 64, "%s: %s", gametype >= 4 ? "Capture Limit" : "Frag Limit", v);
        }
        v = Info_ValueForKey(rules, "timelimit");
        if (*v) {
            Com_sprintf(out[n++], 64, "Time Limit: %s", v);
        }
        return n;
    }

    Com_sprintf(out[n++], 64, "Game State: %s",
                !Q_stricmp(Info_ValueForKey(rules, "g_gamestate"), "IN_PROGRESS") ? "In Progress" : "Warmup");
    v = Info_ValueForKey(rules, "teamsize");
    Com_sprintf(out[n++], 64, "%s: %s", team ? "Team Size" : "Match Size", atoi(v) > 0 ? v : "Unlimited");
    if (condition && Info_ValueForKey(rules, condition)[0]) {
        const char* name = !strcmp(condition, "capturelimit") ? "Capture Limit"
                           : !strcmp(condition, "roundlimit")  ? "Round Limit"
                           : !strcmp(condition, "scorelimit")  ? "Score Limit"
                                                               : "Frag Limit";

        v = Info_ValueForKey(rules, condition);
        Com_sprintf(out[n++], 64, "%s: %s", name, atof(v) != 0 ? v : "Unlimited");
    }
    v = Info_ValueForKey(rules, "timelimit");
    Com_sprintf(out[n++], 64, "Time Limit: %s", atoi(v) > 0 ? v : "Unlimited");
    return n;
}

static const char* BR_NextPlayer(const char* p, char* name, int nameSize, char* line, int size) {
    const char* tab;
    int seconds;
    char time[32];
    int i, n;

    if (!p || !*p) {
        return NULL;
    }
    tab = strchr(p, '\t');
    if (!tab) {
        return NULL;
    }
    Q_strncpyz(name, p, (int)(tab - p) + 1 < nameSize ? (int)(tab - p) + 1 : nameSize);
    for (i = n = 0; name[i]; i++) {
        if ((unsigned char)name[i] >= ' ') {
            name[n++] = name[i];
        }
    }
    name[n] = '\0';
    tab = strchr(tab + 1, '\t');
    seconds = tab ? atoi(tab + 1) : 0;
    BR_Duration(seconds, time, sizeof(time));
    Com_sprintf(line, size, " (Time: %s)", time);
    p = strchr(p, '\n');
    return p ? p + 1 : NULL;
}

#define BR_MAX_PLAYER_AVATARS 64

static qhandle_t BR_PlayerAvatar(const char* name) {
    static struct {
        char name[64];
        char steamId[24];
        int time;
    } cache[BR_MAX_PLAYER_AVATARS];
    static int next;
    char clean[64], other[64], enabled[16];
    uiFriend_t f;
    int i, n;

    trap_Cvar_VariableStringBuffer("cg_drawProfileImages", enabled, sizeof(enabled));
    if (enabled[0] && !atoi(enabled)) {
        return 0;
    }
    for (i = 0; i < BR_MAX_PLAYER_AVATARS; i++) {
        if (cache[i].time && !strcmp(cache[i].name, name) && uiInfo.uiDC.realTime - cache[i].time < 10000) {
            break;
        }
    }
    if (i == BR_MAX_PLAYER_AVATARS) {
        i = next;
        next = (next + 1) % BR_MAX_PLAYER_AVATARS;
        Q_strncpyz(cache[i].name, name, sizeof(cache[i].name));
        cache[i].steamId[0] = '\0';
        cache[i].time = uiInfo.uiDC.realTime ? uiInfo.uiDC.realTime : 1;
        Q_strncpyz(clean, name, sizeof(clean));
        Q_CleanStr(clean);
        trap_Cvar_VariableStringBuffer("name", other, sizeof(other));
        Q_CleanStr(other);
        if (clean[0] && !Q_stricmp(clean, other)) {
            Q_strncpyz(cache[i].steamId, "self", sizeof(cache[i].steamId));
        }
        n = trap_SteamFriendCount();
        for (; !cache[i].steamId[0] && n > 0; n--) {
            if (trap_SteamFriendGet(n - 1, &f) && f.steamId[0]) {
                Q_strncpyz(other, f.name, sizeof(other));
                Q_CleanStr(other);
                if (clean[0] && !Q_stricmp(clean, other)) {
                    Q_strncpyz(cache[i].steamId, f.steamId, sizeof(cache[i].steamId));
                }
            }
        }
    }
    if (!cache[i].steamId[0]) {
        return 0;
    }
    return SM_Avatar(strcmp(cache[i].steamId, "self") ? cache[i].steamId : "");
}

static void BR_PlayerIn(float x, float lineTop, float lineHeight, float size, const float* color, const char* name,
                        const char* time, const smRect_t* clip) {
    float baseline = SM_Baseline(FONT_SANS, size, lineTop, lineHeight);

    if (clip && !SM_TextInside(baseline, size, clip)) {
        return;
    }
    SM_Text(x, baseline, FONT_SANS, size, color, name, -1, qfalse);
    SM_TextRaw(x + SM_Advance(FONT_SANS, size, name, -1), baseline, FONT_SANS, size, color, time, -1, qfalse);
}

static float BR_Scorebox(float x, float y, float w, const char* rules) {
    float size = 18.6667f;
    float padV = SM_Len(4.6667f), padH = SM_Len(14.0f), line = SM_LineHeight(size, 1.6f), b = SM_Len(30.0f);
    float h = 2 * padV + line;
    float half = (float)(int)(BR_Px(w) * 50.0f / 100.0f) / smScale;
    float baseline = SM_Baseline(FONT_DEFAULT, size, y + padV, line);
    const char* red = Info_ValueForKey(rules, "g_redScore");
    const char* blue = Info_ValueForKey(rules, "g_blueScore");
    float bx;

    SM_Fill(x, y, half, h, brBlack75, NULL);
    SM_Fill(x + half, y, half, h, brBlack75, NULL);
    bx = x + half - padH - b;
    SM_TextRaw(bx - SM_Advance(FONT_DEFAULT, size, "Red ", -1), baseline, FONT_DEFAULT, size, brRed, "Red ", -1,
               qfalse);
    SM_TextRaw(bx + b - SM_AdvanceBold(FONT_DEFAULT, size, red, -1, qtrue), baseline, FONT_DEFAULT, size, brRed, red,
               -1, qtrue);
    bx = x + half + padH;
    SM_TextRaw(bx, baseline, FONT_DEFAULT, size, brBlue, blue, -1, qtrue);
    SM_TextRaw(bx + b, baseline, FONT_DEFAULT, size, brBlue, " Blue", -1, qfalse);
    return h;
}

static void BR_ShadowLine(float x, float baseline, int font, float size, const char* text, int len, float width) {
    char buf[256];
    float off = SM_Len(2.0f);

    if (len < 0 || len > (int)sizeof(buf) - 4) {
        len = len < 0 ? (int)strlen(text) : (int)sizeof(buf) - 4;
        if (len > (int)sizeof(buf) - 4) {
            len = sizeof(buf) - 4;
        }
    }
    memcpy(buf, text, len);
    buf[len] = '\0';
    if (SM_AdvanceRaw(font, size, buf, -1, qfalse) > width) {
        float room = width - SM_AdvanceRaw(font, size, BR_ELLIPSIS, -1, qfalse);

        while (len > 0 && SM_AdvanceRaw(font, size, buf, len, qfalse) > room) {
            len--;
            while (len > 0 && ((unsigned char)buf[len] & 0xc0) == 0x80) {
                len--;
            }
        }
        Q_strncpyz(buf + len, BR_ELLIPSIS, (int)sizeof(buf) - len);
    }
    SM_TextRaw(x + off, baseline + off, font, size, brBlack, buf, -1, qfalse);
    SM_TextRaw(x, baseline, font, size, brWhite, buf, -1, qfalse);
}

static float BR_SpacedBold(float size, const char* text, float spacing) {
    float w = 0;

    for (; *text; text++) {
        w += SM_AdvanceBold(FONT_DEFAULT, size, text, 1, qtrue) + spacing;
    }
    return w;
}

static void BR_DrawQ3APlayers(float x, float y, float w, float height, const char* players, float* scroll, int hit) {
    const float line = SM_LineHeight(15.0f, 1.6f);
    const float scoreX = x + w * 0.62f;
    const float pingX = x + w * 0.81f;
    const char* row;
    float content = 0;
    int i;
    smRect_t clip;

    if (height < line * 2) {
        return;
    }
    if (!players[0]) {
        BR_TextIn(x + 10, y, line, 15, smText, "No players", qfalse, NULL);
        return;
    }
    SM_Fill(x, y, w, height, brBlack75, NULL);
    BR_TextIn(x + 10, y, line, 15, smText, "Player", qtrue, NULL);
    BR_TextIn(scoreX, y, line, 15, smText, "Score", qtrue, NULL);
    BR_TextIn(pingX, y, line, 15, smText, "Ping", qtrue, NULL);
    y += line;
    height -= line;
    for (row = players; (row = strchr(row, '\n')) != NULL; row++) {
        content += line;
    }
    *scroll = Com_Clamp(0, content > height ? content - height : 0, *scroll);
    clip = SM_R(x, y, w, height);
    SM_Hit(x, y, w, height, hit, 0, NULL);
    for (row = players, i = 0; *row; i++) {
        char name[64], score[16], ping[16];
        const char* end = strchr(row, '\n');
        float top = y + i * line - *scroll;
        float baseline = SM_Baseline(FONT_SANS, 15.0f, top, line);

        if (!end) {
            break;
        }
        if (SM_TextInside(baseline, 15, &clip) && sscanf(row, "%63[^\t]\t%15s\t%15s", name, score, ping) == 3) {
            int length = (int)strlen(name);

            while (length > 0 && SM_Advance(FONT_SANS, 15, name, length) > scoreX - x - 15) {
                length--;
            }
            SM_Text(x + 10, baseline, FONT_SANS, 15, smText, name, length, qfalse);
            BR_TextIn(scoreX, top, line, 15, smText, score, qfalse, &clip);
            BR_TextIn(pingX, top, line, 15, smText, ping, qfalse, &clip);
        }
        row = end + 1;
    }
    BR_ListBar(x + w - BR_SCROLLBAR, y, height, content, *scroll);
}

static void BR_DrawDetails(float x, float top, float w, float height) {
    const brServer_t* s = &br.selected;
    float lineB = SM_LineHeight(15.0f, 1.6f);
    float y = top;
    char text[128];

    if (!br.hasSelected) {
        return;
    }
    if (br.details == UI_DETAILS_FAILED) {
        BR_TextIn(x, top, lineB, 15, smText, "Failed to retrieve server details.", qfalse, NULL);
        return;
    }
    if (br.details == UI_DETAILS_LOADING) {
        BR_Loader(x + (float)(int)(BR_Px(w) * 50.0f / 100.0f) / smScale,
                  top + (float)(int)(BR_Px(height) * 15.0f / 100.0f) / smScale);
        return;
    }

    {
        float mapH = SM_Len(220.0f), pad = SM_Len(7.5f);
        float line1 = SM_LineHeight(24.0f, 1.2f), line4 = SM_LineHeight(18.6667f, 1.35f);
        float inner = w - 2 * pad;
        float scale = 1.0f, infoH, infoY, ly;
        int starts1[SM_MAX_LINES], lens1[SM_MAX_LINES], starts4[SM_MAX_LINES], lens4[SM_MAX_LINES];
        int n1, n4, rows, i;
        smRect_t box = SM_R(x, y, w, mapH);
        qhandle_t shot = BR_Shot("sm", s->map, s->q3a);

        SM_Fill(x, y, w, mapH, brHead, NULL);
        if (shot) {
            scale = BR_Px(w) / 480.0f > BR_Px(mapH) / 270.0f ? BR_Px(w) / 480.0f : BR_Px(mapH) / 270.0f;
            SM_Pic(x, y, (float)(int)(480.0f * scale) / smScale, (float)(int)(270.0f * scale) / smScale, shot, &box);
        }
        SM_SetSpacing(SM_SPACING_H1);
        n1 = s->q3a && BR_HasHostnameColor(s->name)
                 ? BR_WrapHostname(FONT_DEFAULT, 24.0f, s->name, inner, starts1, lens1, qfalse)
                 : SM_Wrap(FONT_DEFAULT, 24.0f, s->name, inner, starts1, lens1);
        SM_SetSpacing(SM_SPACING_H4);
        Com_sprintf(text, sizeof(text), "%s: %s", s->gametype, BR_MapName(s->map));
        n4 = SM_Wrap(FONT_SANS, 18.6667f, text, inner, starts4, lens4);
        SM_SetSpacing(0);
        infoH = 2 * pad + n1 * line1 + n4 * line4 + lineB;
        infoY = y + mapH - infoH;
        rows = BR_Px(infoH);
        for (i = 0; i < rows; i++) {
            float t = (i + 0.5f) / rows;
            vec4_t shade = {0, 0, 0, t < 0.45f ? 0.8f * t / 0.45f : 0.8f};

            SM_Fill(x, infoY + i / smScale, w, 1.0f / smScale, shade, &box);
        }
        ly = infoY + pad;
        SM_SetSpacing(SM_SPACING_H1);
        for (i = 0; i < n1; i++, ly += line1) {
            if (s->q3a && BR_HasHostnameColor(s->name)) {
                BR_ShadowHostname(x + pad, SM_Baseline(FONT_DEFAULT, 24.0f, ly, line1), FONT_DEFAULT, 24.0f, s->name,
                                  starts1[i], lens1[i], inner);
            } else {
                BR_ShadowLine(x + pad, SM_Baseline(FONT_DEFAULT, 24.0f, ly, line1), FONT_DEFAULT, 24.0f,
                              s->name + starts1[i], lens1[i], inner);
            }
        }
        SM_SetSpacing(SM_SPACING_H4);
        for (i = 0; i < n4; i++, ly += line4) {
            BR_ShadowLine(x + pad, SM_Baseline(FONT_SANS, 18.6667f, ly, line4), FONT_SANS, 18.6667f, text + starts4[i],
                          lens4[i], inner);
        }
        SM_SetSpacing(0);
        Com_sprintf(text, sizeof(text), "%i / %i players", s->players, s->maxPlayers);
        BR_ShadowLine(x + pad, SM_Baseline(FONT_SANS, 15.0f, ly, lineB), FONT_SANS, 15.0f, text, -1, inner);
        y += mapH;
    }

    {
        int gametype = atoi(Info_ValueForKey(br.rules, "g_gametype"));

        if (gametype >= 0 && gametype < (int)ARRAY_LEN(brGametypes) && brGametypes[gametype].team) {
            y += BR_Scorebox(x, y, w, br.rules);
        }
    }

    {
        float size = 21.3333f;
        float border = SM_LenBorder(2.0f), pad = SM_Len(5.3333f), line = SM_Len(30.0f);
        float h = 2 * (border + pad) + line;
        float spacing = SM_LetterSpacing(1.0f);
        float iw = SM_IconWidth(size, SM_FA_ANGLE_DOUBLE_RIGHT) + spacing;
        float tw = BR_SpacedBold(size, " JOIN MATCH ", spacing);
        float bx = x + border + pad + SM_Center(w - 2 * (border + pad), 2 * iw + tw);
        float baseline = SM_Baseline(FONT_DEFAULT, size, y + border + pad, line);
        qboolean over = SM_Over(BR_HIT_JOIN, 0);

        SM_Fill(x, y, w, h, over ? brPlayHover : brBlack80, NULL);
        BR_Border(x, y, w, h, border, brYellow, NULL);
        SM_Icon(bx, baseline, size, brYellow, SM_FA_ANGLE_DOUBLE_RIGHT);
        SM_SpacedText(bx + iw, baseline, FONT_DEFAULT, size, brYellow, " JOIN MATCH ", 1.0f, qtrue);
        SM_Icon(bx + iw + tw, baseline, size, brYellow, SM_FA_ANGLE_DOUBLE_LEFT);
        SM_Hit(x, y, w, h, BR_HIT_JOIN, 0, NULL);
        y += h;
    }

    {
        float margin = SM_Len(7.5f), padV = SM_Len(15.0f), padH = SM_Len(22.5f);
        char lines[4][64];
        int n = BR_NiceDetails(s, br.rules, lines);
        int starts[4][SM_MAX_LINES], lens[4][SM_MAX_LINES], count[4];
        float h = 2 * padV, ly;
        int i, j;

        for (i = 0; i < n; i++) {
            count[i] = SM_Wrap(FONT_SANS, 15.0f, lines[i], w - 2 * padH, starts[i], lens[i]);
            h += count[i] * lineB;
        }
        y += margin;
        SM_Fill(x, y, w, h, brBlack75, NULL);
        ly = y + padV;
        for (i = 0; i < n; i++) {
            for (j = 0; j < count[i]; j++, ly += lineB) {
                SM_TextRaw(x + padH, SM_Baseline(FONT_SANS, 15.0f, ly, lineB), FONT_SANS, 15.0f, brInfo,
                           lines[i] + starts[i][j], lens[i][j], qfalse);
            }
        }
        y += h + margin;
    }

    if (s->q3a) {
        BR_DrawQ3APlayers(x, y, w, Com_Clamp(0, SM_Len(300), top + height - y), br.players,
                         &br.playersScroll, BR_HIT_PLAYERS);
    } else if (br.players[0]) {
        float padV = SM_Len(15.0f), padH = SM_Len(22.5f), step = lineB + SM_Len(3.75f);
        int ascent = BR_Px(SM_Ascent(FONT_SANS, 15.0f));
        int bullet = (ascent * 2 / 3 + 1) / 2;
        float bulletY = (float)(3 * (ascent - ascent * 2 / 3) / 2) / smScale;
        float radius = bullet * 0.5f / smScale;
        float avatar = SM_Len(16.0f);
        const char* p = br.players;
        char name[64], line[128];
        float content, h;
        smRect_t clip;
        int n = 0;

        for (; *p; p++) {
            if (*p == '\n') {
                n++;
            }
        }
        content = 2 * padV + n * step;
        h = content < SM_Len(300.0f) ? content : SM_Len(300.0f);
        if (br.playersScroll > content - h) {
            br.playersScroll = content - h;
        }
        if (br.playersScroll < 0) {
            br.playersScroll = 0;
        }
        SM_Fill(x, y, w, h, brBlack75, NULL);
        SM_Hit(x, y, w, h, BR_HIT_PLAYERS, 0, NULL);
        clip = SM_R(x, y, w, h);
        p = br.players;
        n = 0;
        while (p && *p) {
            const char* next = BR_NextPlayer(p, name, sizeof(name), line, sizeof(line));
            float lt = y + padV + n * step - br.playersScroll;
            float cx = x + padH + radius, cy = lt + bulletY + radius;
            qhandle_t face = BR_PlayerAvatar(name);

            if (face) {
                SM_Pic(cx - avatar * 0.5f, cy - avatar * 0.5f, avatar, avatar, face, &clip);
            } else {
                SM_Circle(cx, cy, radius, brInfo, &clip);
            }
            BR_PlayerIn(x + padH + ascent / smScale, lt, lineB, 15, brInfo, name, line, &clip);
            n++;
            p = next;
        }
        BR_ListBar(x + w - BR_SCROLLBAR, y, h, content, br.playersScroll);
    }
}

static const char* BR_MenuItem(int i) {
    if (i == 0) {
        return "View Game Info";
    }
    return brf.type == 3 ? "Remove Favorite" : "Add Favorite";
}

static void BR_DrawMenu(void) {
    int count = br.menuServer.q3a ? 1 : 2;
    float w = 0, h = count * (15 * 1.6f + 7.5f);
    int i;

    SM_Fill(0, 0, smVW, smBottom, brOverlay20, NULL);
    SM_Hit(0, 0, smVW, smBottom, BR_HIT_OVERLAY, 0, NULL);
    for (i = 0; i < count; i++) {
        float iw = BR_Width(15, BR_MenuItem(i), qfalse) + 30;

        if (iw > w) {
            w = iw;
        }
    }
    SM_Fill(br.menuX, br.menuY, w, h, brWhite, NULL);
    for (i = 0; i < count; i++) {
        float iy = br.menuY + i * (15 * 1.6f + 7.5f);

        if (SM_Over(BR_HIT_MENU_ITEM, i)) {
            SM_Fill(br.menuX, iy, w, 15 * 1.6f + 7.5f, brYellow, NULL);
        }
        BR_TextIn(br.menuX + 15, iy + 3.75f, 24, 15, brBlack, BR_MenuItem(i), qfalse, NULL);
        SM_Hit(br.menuX, iy, w, 15 * 1.6f + 7.5f, BR_HIT_MENU_ITEM, i, NULL);
    }
}

static void BR_DrawGameInfo(void) {
    const brServer_t* s = &br.modalServer;
    float top = smBottom * 0.5f - 300;
    float left = smVW * 0.15f, width = smVW * 0.7f;
    float x = left + 15, y = top + 15;
    float w = width - 30;
    char text[128];

    SM_Fill(0, 0, smVW, smBottom, brBlack80, NULL);
    SM_Hit(0, 0, smVW, smBottom, BR_HIT_DIALOG, 0, NULL);
    SM_Fill(0, top, smVW, 600, brDialog, NULL);
    if (BR_ModalReady()) {
        smRect_t box = SM_R(0, top, smVW, 600);
        float shotH = smVW * 1080.0f / 1920.0f;

        SM_Pic(0, top + 300 - shotH * 0.5f, smVW, shotH, BR_Shot("lg", s->map, s->q3a), &box);
    }
    SM_Fill(left, top, width, 600, brBlack80, NULL);

    if (!BR_ModalReady()) {
        if (br.modalDetails == UI_DETAILS_FAILED) {
            BR_TextIn(x, top + 280, 24, 15, smText, "Failed to retrieve server details.", qfalse, NULL);
        } else {
            BR_Loader(left + width * 0.5f, top + 300);
        }
        BR_Button(x, y, "Close", qfalse, BR_HIT_MODAL_CLOSE, 0, NULL);
        return;
    }

    SM_TextRaw(x + w - SM_Advance(FONT_SANS, 32, "\xc3\x97", -1), SM_Baseline(FONT_SANS, 32, y, 18.6667f), FONT_SANS,
            32, brYellow, "\xc3\x97", -1, qfalse);
    SM_Hit(x + w - 24, y - 8, 24, 32, BR_HIT_MODAL_CLOSE, 0, NULL);
    SM_SetSpacing(SM_SPACING_H1);
    if (s->q3a && BR_HasHostnameColor(s->name)) {
        BR_FitHostname(x, SM_Baseline(FONT_DEFAULT, 48, y, 57.6f), FONT_DEFAULT, 48, smText, s->name, w - 40, qfalse);
    } else {
        BR_TextFit(x, SM_Baseline(FONT_DEFAULT, 48, y, 57.6f), 48, smText, s->name, w - 40, qfalse, FONT_DEFAULT);
    }
    y += 57.6f;
    Com_sprintf(text, sizeof(text), "%s on %s", s->gametype, BR_MapName(s->map));
    SM_TextRaw(x, SM_Baseline(SM_SansSerifFace(), 29.3333f, y, 36.6667f), SM_SansSerifFace(), 29.3333f, smText, text,
            -1, qfalse);
    SM_SetSpacing(0);
    y += 36.6667f;
    {
        float t = x;
        int i;

        for (i = 0; i < s->numTags; i++) {
            BR_Tag(t + 3, y + 4.5f, s->tags[i], NULL);
            t += BR_TagWidth(s->tags[i]) + 6;
        }
        y += 24 + 15;
    }
    if (s->ping > 0) {
        SM_Pic(x, y + 1, 16, 16, BR_Quality(s->ping), NULL);
        BR_TextIn(x + 16, y, 24, 15, smText, va(" %ims", s->ping), qfalse, NULL);
    }
    Com_sprintf(text, sizeof(text), "%i / %i players", s->players, s->maxPlayers);
    BR_TextIn(x + 75 + BR_Width(15, " ", qfalse), y, 24, 15, smText, text, qfalse, NULL);
    y += 24 + 30;

    {
        int gametype = atoi(Info_ValueForKey(br.modalRules, "g_gametype"));

        if (!s->q3a && gametype >= 0 && gametype < (int)ARRAY_LEN(brGametypes) && brGametypes[gametype].team) {
            const char* red = Info_ValueForKey(br.modalRules, "g_redScore");
            const char* blue = Info_ValueForKey(br.modalRules, "g_blueScore");
            float baseline = SM_Baseline(FONT_SANS, 15, y, 24);

            SM_TextRaw(x, baseline, FONT_SANS, 15, smText, "Red ", -1, qfalse);
            SM_TextRaw(x + SM_Advance(FONT_SANS, 15, "Red ", -1), baseline, FONT_SANS, 15, smText, red, -1, qtrue);
            baseline = SM_Baseline(FONT_SANS, 15, y + 24, 24);
            SM_TextRaw(x, baseline, FONT_SANS, 15, smText, blue, -1, qtrue);
            SM_TextRaw(x + SM_AdvanceBold(FONT_SANS, 15, blue, -1, qtrue), baseline, FONT_SANS, 15, smText, " Blue", -1,
                    qfalse);
            y += 48;
        }
    }

    BR_Button(x + w - BR_ButtonWidth("Join Match"), y + 365, "Join Match", qfalse, BR_HIT_MODAL_JOIN, 0, NULL);

    {
        char lines[4][64];
        int n = BR_NiceDetails(s, br.modalRules, lines);
        float half = w * 0.48f;
        const char* p = br.modalPlayers;
        char name[64], line[128];
        smRect_t clip = SM_R(x + w * 0.52f, y, half, 350);
        float content;
        int i;

        for (i = 0; i < n; i++) {
            char* colon = strchr(lines[i], ':');

            if (colon) {
                *colon = '\0';
                SM_TextRaw(x, SM_Baseline(FONT_SANS, 15, y + i * 34, 24), FONT_SANS, 15, smText, lines[i], -1, qtrue);
                SM_TextRaw(x + 150 + BR_Width(15, " ", qfalse), SM_Baseline(FONT_SANS, 15, y + i * 34, 24), FONT_SANS, 15,
                        smText, colon + 2, -1, qfalse);
            }
        }
        if (s->q3a) {
            BR_DrawQ3APlayers(clip.x, y, half, clip.h, br.modalPlayers, &br.modalPlayersScroll, BR_HIT_MODAL_PLAYERS);
            return;
        }
        for (n = 0; p && *p; p++) {
            if (*p == '\n') {
                n++;
            }
        }
        content = n * 34;
        if (br.modalPlayersScroll > content - 350) {
            br.modalPlayersScroll = content - 350;
        }
        if (br.modalPlayersScroll < 0) {
            br.modalPlayersScroll = 0;
        }
        SM_Hit(clip.x, clip.y, clip.w, clip.h, BR_HIT_MODAL_PLAYERS, 0, NULL);
        p = br.modalPlayers;
        for (i = 0; p && *p; i++) {
            const char* next = BR_NextPlayer(p, name, sizeof(name), line, sizeof(line));

            if (BR_PlayerAvatar(name)) {
                SM_Pic(clip.x, y + i * 34 - br.modalPlayersScroll + 4, 16, 16, BR_PlayerAvatar(name), &clip);
                BR_PlayerIn(clip.x + 22, y + i * 34 - br.modalPlayersScroll, 24, 15, smText, name, line, &clip);
            } else {
                BR_PlayerIn(clip.x, y + i * 34 - br.modalPlayersScroll, 24, 15, smText, name, line, &clip);
            }
            p = next;
        }
        BR_ListBar(clip.x + half - BR_SCROLLBAR, y, 350, content, br.modalPlayersScroll);
    }
}

static void BR_DrawPassword(void) {
    float top = smBottom * 0.5f - 150;
    float x = 10 + 15, y = top + 10 + 15;
    float w = smVW - 20 - 30;
    float by = top + 10 + 300 - 15 - BR_BUTTON_H;
    float okW = BR_ButtonWidth("OK");

    SM_Fill(0, 0, smVW, smBottom, brBlack80, NULL);
    SM_Hit(0, 0, smVW, smBottom, BR_HIT_DIALOG, 0, NULL);
    SM_Fill(0, top, smVW, 320, brDialog, NULL);
    SM_Fill(10, top + 10, smVW - 20, 300, brBlack80, NULL);
    SM_SetSpacing(SM_SPACING_H1);
    SM_TextRaw(x + 6.4f, SM_Baseline(FONT_DEFAULT, 32, y + 8, 38.4f), FONT_DEFAULT, 32, smText, "Match Requires Password",
            -1, qfalse);
    SM_SetSpacing(0);
    y += 8 + 38.4f + 8;
    BR_TextIn(x, y, 24, 15, smText, "This match is password protected. Enter password to continue.", qfalse, NULL);
    y += 24 + 15 + 24;
    SM_Fill(x, y, 200, 28, brField, NULL);
    BR_Border(x, y, 200, 28, 1, brFieldBorder, NULL);
    BR_TextIn(x + 6, y + 2, 24, 15, smText, br.password, qfalse, NULL);
    if ((uiInfo.uiDC.realTime / 500) % 2 == 0) {
        SM_Fill(x + 6 + BR_Width(15, br.password, qfalse) + 1, y + 6, 1, 16, smText, NULL);
    }
    SM_Hit(x, y, 200, 28, BR_HIT_PASS_FIELD, 0, NULL);
    BR_Button(x + w - okW, by, "OK", qfalse, BR_HIT_PASS_OK, 0, NULL);
    BR_Button(x + w - okW - BR_Width(15, " ", qfalse) - BR_ButtonWidth("Cancel"), by, "Cancel", qfalse,
              BR_HIT_PASS_CANCEL, 0, NULL);
}

static qboolean BR_Wide(void) {
    return !SM_Narrow();
}

static void BR_DrawPage(void) {
    float left = UI_Home_Left();
    float width = HM_CONTAINER_W;
    float top = HM_NAV_H;
    float bottom = UI_Home_FrameBottom();
    qboolean wide = BR_Wide();

    UI_Home_Backdrop();
    UI_Home_PageTop(HM_NAV_BROWSER);

    if (wide) {
        float px = floorf(width * smScale + 0.5f);
        float detailsX = (float)(int)(px * 68.0f / 100.0f) / smScale;

        BR_DrawList(left, top, (px - (float)(int)(px * 33.0f / 100.0f)) / smScale, bottom - top);
        BR_DrawDetails(left + detailsX, top, width - detailsX, bottom - top);
    } else {
        BR_DrawList(left, top, width, bottom - top);
    }
}

void UI_Browser_ShowGameInfo(const char* address, const char* name) {
    Q_strncpyz(brPendingInfo, address, sizeof(brPendingInfo));
    Q_strncpyz(brPendingName, name, sizeof(brPendingName));
    Menus_CloseAll();
    Menus_ActivateByName("browser");
}

void UI_Browser_Open(void) {
    if (!br.loaded) {
        br.loaded = qtrue;
        BR_LoadFilters();
    }
    br.scroll = 0;
    br.scrollDrag = qfalse;
    br.dropdown = BR_DROP_NONE;
    br.tagFocus = qfalse;
    br.menuOpen = qfalse;
    br.copyCount = 0;
    br.copyDrag = qfalse;
    br.modal = BR_MODAL_NONE;
    br.lastBuild = 0;
    if (brPendingInfo[0]) {
        brServer_t s;
        int i;

        Com_Memset(&s, 0, sizeof(s));
        Q_strncpyz(s.address, brPendingInfo, sizeof(s.address));
        Q_strncpyz(s.name, brPendingName, sizeof(s.name));
        for (i = 0; i < brNumServers; i++) {
            if (!Q_stricmp(brServers[i].address, brPendingInfo)) {
                s = brServers[i];
                break;
            }
        }
        brPendingInfo[0] = '\0';
        BR_ShowGameInfo(&s);
    }
    trap_Cvar_Set("ui_netSource", "2");
    trap_Cvar_Update(&ui_netSource);
    BR_SetSource();
    if (!brNumServers || trap_LAN_GetServerCount(AS_GLOBAL) <= 0) {
        BR_RequestNewList();
    } else {
        UI_Home_ServerList(qfalse);
    }
}

#define BR_VISIBLE_COPIES 10

static float BR_CopyThumbHeight(float height) {
    return MAX(SM_Len(24), height * BR_VISIBLE_COPIES / br.copyCount);
}

static void BR_DrawCopies(void) {
    int i, rows = MIN(br.copyCount, BR_VISIBLE_COPIES);
    int last = br.copyCount - rows;
    float w = SM_Len(320), line = SM_Len(30), height = rows * line;
    float x = Com_Clamp(0, smVW - w, br.copyX - w);
    float y = Com_Clamp(0, smBottom - height, br.copyY);
    float rowW = w - (last ? SM_Len(16) : 0);

    SM_Fill(0, 0, smVW, smBottom, brOverlay20, NULL);
    SM_Hit(0, 0, smVW, smBottom, BR_HIT_OVERLAY, 0, NULL);
    if (last) {
        float thumbH = BR_CopyThumbHeight(height);
        float travel = height - thumbH;
        float thumbY;
        if (br.copyDrag) {
            br.copyOffset = Com_Clamp(0, last, (smMY - y - br.copyGrab) * last / travel);
            if (!trap_Key_IsDown(K_MOUSE1)) {
                br.copyDrag = qfalse;
                br.copyOffset = floorf(br.copyOffset + 0.5f);
            }
        }
        thumbY = y + travel * br.copyOffset / last;
        SM_Fill(x + rowW, y, w - rowW, height, brHead, NULL);
        SM_Hit(x + rowW, y, w - rowW, height, BR_HIT_COPY_TRACK, 0, NULL);
        SM_Fill(x + rowW + SM_Len(2), thumbY, w - rowW - 2 * SM_Len(2), thumbH,
                br.copyDrag || SM_Over(BR_HIT_COPY_THUMB, 0) ? brThumbHover : brPlaceholder, NULL);
        SM_Hit(x + rowW, thumbY, w - rowW, thumbH, BR_HIT_COPY_THUMB, 0, NULL);
    }
    for (i = 0; i < rows; i++) {
        int index = brMembers[br.copyFirst + (int)(br.copyOffset + 0.5f) + i];
        const brServer_t* s = &brServers[index];
        float top = y + i * line;
        qboolean hover = !br.copyDrag && SM_Over(BR_HIT_ADDRESS, index);
        SM_Fill(x, top, rowW, line, hover ? brSelectHover : s->copies > 1 ? brRowSelected : brSection, NULL);
        if (s->copies > 1) {
            SM_Icon(x + SM_Len(6), SM_IconBaseline(13, top, line), 13, brYellow, SM_FA_CHECK);
        }
        BR_TextIn(x + SM_Len(26), top, line, 14, s->copies > 1 ? brYellow : brPingText,
                  va("%d ms", s->ping), qtrue, NULL);
        BR_TextFit(x + SM_Len(100), SM_Baseline(FONT_SANS, 14, top, line), 14, hover ? brHeadText : brRowText,
                   s->address, rowW - SM_Len(110), qfalse, FONT_SANS);
        SM_Hit(x, top, rowW, line, BR_HIT_ADDRESS, index, NULL);
    }
}

void UI_Browser_Paint(void) {
    SM_BeginFrame();

    // Keep member indices stable while the address menu is open.
    if (!br.copyCount && uiInfo.uiDC.realTime - br.lastBuild > 250) {
        br.lastBuild = uiInfo.uiDC.realTime;
        UI_Home_ServerList(qfalse);
        BR_Collect();
    }
    BR_PollDetails();

    if (br.scrollDrag) {
        if (!trap_Key_IsDown(K_MOUSE1)) {
            br.scrollDrag = qfalse;
        } else if (br.content > br.view) {
            float thumbH = br.view * br.view / br.content;

            if (thumbH < 16) {
                thumbH = 16;
            }
            br.scroll =
                BR_ClampScroll(br.scroll + (smMY - br.scrollGrab) * (br.content - br.view) / (br.view - thumbH));
            br.scrollGrab = smMY;
        }
    }
    br.scroll = BR_ClampScroll(br.scroll);

    BR_DrawPage();
    UI_Home_Banner();
    if (br.copyCount) {
        BR_DrawCopies();
    } else if (smHasUnder && smUnder.type == BR_HIT_GAME) {
        const char* title = smUnder.index == BR_QL ? "Quake Live" : "Quake III Arena";
        SM_Fill(smMX, smMY + 16, BR_Width(14, title, qfalse) + 16, 26, brBlack, NULL);
        BR_TextIn(smMX + 8, smMY + 16, 26, 14, brWhite, title, qfalse, NULL);
    }
    if (br.menuOpen) {
        BR_DrawMenu();
    }
    if (br.modal == BR_MODAL_INFO) {
        BR_DrawGameInfo();
    } else if (br.modal == BR_MODAL_PASSWORD) {
        BR_DrawPassword();
    }
    SM_EndFrame();
}

static void BR_SetCheck(int check) {
    switch (check) {
        case BR_CHECK_VAC:
            brf.vac = (qboolean)!brf.vac;
            break;
        case BR_CHECK_PASSWORD:
            brf.password = (qboolean)!brf.password;
            break;
        case BR_CHECK_EMPTY:
            brf.empty = (qboolean)!brf.empty;
            break;
        default:
            brf.full = (qboolean)!brf.full;
            break;
    }
    BR_SaveFilters();
    BR_Collect();
}

static void BR_ChooseOption(int option) {
    if (br.dropdown == BR_DROP_TYPE) {
        option = brTypeOrder[option];
        if (option != brf.type) {
            brf.type = option;
            BR_SaveFilters();
            BR_RequestNewList();
            br.dropdown = BR_DROP_NONE;
            return;
        }
    } else if (br.dropdown == BR_DROP_PING) {
        brf.ping = brPings[option];
        BR_SaveFilters();
    } else if (option < brNumTagList) {
        BR_AddFilterTag(brTagList[option]);
    }
    br.dropdown = BR_DROP_NONE;
    BR_Collect();
}

static void BR_Sort(int sort) {
    if (sort == brf.sort) {
        brf.reverse = (qboolean)!brf.reverse;
    } else {
        brf.sort = sort;
        brf.reverse = (qboolean)(sort == BR_SORT_PLAYERS);
    }
    BR_SaveFilters();
    BR_Collect();
}

static const brServer_t* BR_RowServer(int row) {
    if (row < 0 || row >= brNumOrder) {
        return NULL;
    }
    return &brServers[brOrder[row]];
}

static qboolean BR_TagKey(int key) {
    int len = (int)strlen(br.tagInput);

    if (key & K_CHAR_FLAG) {
        int c = key & ~K_CHAR_FLAG;

        if (c == 'h' - 'a' + 1) {
            if (len) {
                br.tagInput[len - 1] = '\0';
            } else if (brf.numTags) {
                BR_RemoveFilterTag(brf.numTags - 1);
                BR_Collect();
            }
            return qtrue;
        }
        if (c == ' ' || c == ',' || c == '\t' || c == '\r') {
            if (br.tagInput[0]) {
                BR_AddFilterTag(br.tagInput);
                br.tagInput[0] = '\0';
                BR_Collect();
            }
            return qtrue;
        }
        if (c < 32 || len >= BR_TAG_LEN - 1) {
            return qtrue;
        }
        br.tagInput[len] = (char)c;
        br.tagInput[len + 1] = '\0';
        return qtrue;
    }
    if (key == K_ENTER || key == K_KP_ENTER || key == K_TAB) {
        if (br.tagInput[0]) {
            BR_AddFilterTag(br.tagInput);
            br.tagInput[0] = '\0';
            BR_Collect();
        }
        return qtrue;
    }
    if (key == K_ESCAPE) {
        br.tagFocus = qfalse;
        return qtrue;
    }
    return qfalse;
}

static qboolean BR_PasswordKey(int key) {
    int len = (int)strlen(br.password);

    if (key & K_CHAR_FLAG) {
        int c = key & ~K_CHAR_FLAG;

        if (c == 'h' - 'a' + 1) {
            if (len) {
                br.password[len - 1] = '\0';
            }
        } else if (c >= 32 && len < (int)sizeof(br.password) - 1) {
            br.password[len] = (char)c;
            br.password[len + 1] = '\0';
        }
        return qtrue;
    }
    return qfalse;
}

static void BR_PasswordConfirm(void) {
    trap_Cvar_Set("password", br.password);
    BR_Connect(&br.modalServer);
    br.modal = BR_MODAL_NONE;
}

static void BR_CloseGameInfo(void) {
    if (br.modalServer.q3a) {
        if (br.hasSelected && br.selected.q3a && br.details == UI_DETAILS_LOADING) {
            BR_ShowDetails(&br.selected);
        } else {
            BR_CancelQ3ADetails();
        }
    }
    br.modal = BR_MODAL_NONE;
}

static void BR_ModalClick(const smHit_t* hit) {
    switch (hit ? hit->type : BR_HIT_NONE) {
        case BR_HIT_MODAL_CLOSE:
            BR_CloseGameInfo();
            break;
        case BR_HIT_MODAL_JOIN: {
            brServer_t s = br.modalServer;

            BR_CloseGameInfo();
            BR_Join(&s);
            break;
        }
        case BR_HIT_PASS_OK:
            BR_PasswordConfirm();
            break;
        case BR_HIT_PASS_CANCEL:
            br.modal = BR_MODAL_NONE;
            break;
        default:
            break;
    }
}

qboolean UI_Browser_HandleKey(int key) {
    const smHit_t* hit;

    if (br.modal == BR_MODAL_PASSWORD) {
        if (BR_PasswordKey(key)) {
            return qtrue;
        }
        if (key == K_ENTER || key == K_KP_ENTER) {
            BR_PasswordConfirm();
        } else if (key == K_ESCAPE) {
            br.modal = BR_MODAL_NONE;
        } else if (key == K_MOUSE1) {
            BR_ModalClick(SM_HitAt(smMX, smMY));
        }
        return qtrue;
    }
    if (br.modal == BR_MODAL_INFO) {
        if (key == K_ENTER || key == K_KP_ENTER) {
            brServer_t s = br.modalServer;

            BR_CloseGameInfo();
            BR_Join(&s);
        } else if (key == K_ESCAPE) {
            BR_CloseGameInfo();
        } else if (key == K_MOUSE1) {
            BR_ModalClick(SM_HitAt(smMX, smMY));
        } else if (key == K_MWHEELUP || key == K_MWHEELDOWN) {
            hit = SM_HitAt(smMX, smMY);

            if (hit && hit->type == BR_HIT_MODAL_PLAYERS) {
                br.modalPlayersScroll += (key == K_MWHEELUP ? -3 : 3) * BR_ROW_STEP * 0.5f;
            }
        }
        return qtrue;
    }

    if (br.copyCount) {
        if (key == K_MWHEELUP || key == K_MWHEELDOWN) {
            if (!br.copyDrag) {
                br.copyOffset = Com_Clamp(0, MAX(0, br.copyCount - BR_VISIBLE_COPIES),
                                          br.copyOffset + (key == K_MWHEELUP ? -1 : 1));
            }
        } else if (key == K_MOUSE1 || key == K_MOUSE2 || key == K_ESCAPE) {
            hit = SM_HitAt(smMX, smMY);
            if (key == K_MOUSE1 && hit && (hit->type == BR_HIT_COPY_THUMB || hit->type == BR_HIT_COPY_TRACK)) {
                br.copyGrab = hit->type == BR_HIT_COPY_THUMB ? smMY - hit->r.y : BR_CopyThumbHeight(hit->r.h) * 0.5f;
                br.copyDrag = qtrue;
                return qtrue;
            }
            br.copyDrag = qfalse;
            br.copyCount = 0;
            if (key == K_MOUSE1 && hit && hit->type == BR_HIT_ADDRESS) {
                const brServer_t* s = &brServers[hit->index];
                BR_RememberAddress(s->address);
                BR_ShowDetails(s);
                BR_Collect();
            }
        }
        return qtrue;
    }

    if (br.tagFocus && BR_TagKey(key)) {
        return qtrue;
    }
    if (key & K_CHAR_FLAG) {
        return qtrue;
    }

    if (br.menuOpen) {
        if (key == K_MOUSE1 || key == K_MOUSE2 || key == K_ESCAPE) {
            hit = SM_HitAt(smMX, smMY);
            br.menuOpen = qfalse;
            if (key == K_MOUSE1 && hit && hit->type == BR_HIT_MENU_ITEM) {
                if (hit->index == 0) {
                    BR_ShowGameInfo(&br.menuServer);
                } else {
                    trap_LAN_SteamFavorite(br.menuServer.address, (qboolean)(brf.type != 3));
                }
            }
        }
        return qtrue;
    }

    switch (key) {
        case K_MWHEELUP:
        case K_MWHEELDOWN: {
            float step = key == K_MWHEELUP ? -3 * BR_ROW_STEP : 3 * BR_ROW_STEP;

            hit = SM_HitAt(smMX, smMY);
            if (br.dropdown != BR_DROP_NONE && hit && hit->type == BR_HIT_OPTION) {
                br.dropScroll += step * 0.5f;
            } else if (hit && hit->type == BR_HIT_PLAYERS) {
                br.playersScroll += step * 0.5f;
            } else {
                br.scroll = BR_ClampScroll(br.scroll + step);
            }
            return qtrue;
        }
        case K_MOUSE1:
        case K_MOUSE2:
            break;
        case K_ESCAPE:
            if (br.dropdown != BR_DROP_NONE) {
                br.dropdown = BR_DROP_NONE;
                return qtrue;
            }
            return qfalse;
        default:
            return qfalse;
    }

    if (key == K_MOUSE1 && UI_Home_NavClick()) {
        return qtrue;
    }
    hit = SM_HitAt(smMX, smMY);

    if (key == K_MOUSE2) {
        const brServer_t* s = NULL;

        if (hit && (hit->type == BR_HIT_ROW || hit->type == BR_HIT_PLAY)) {
            s = BR_RowServer(hit->index);
        } else if (hit && hit->type == BR_HIT_TAG) {
            s = BR_RowServer(hit->index / BR_MAX_TAGS);
        }
        if (s) {
            br.menuServer = *s;
            br.menuOpen = qtrue;
            br.menuX = smMX + 5;
            br.menuY = smMY + 5;
        }
        return qtrue;
    }

    if (!hit || hit->type != BR_HIT_OPTION) {
        int wasOpen = br.dropdown;

        br.dropdown = BR_DROP_NONE;
        if (hit && hit->type == BR_HIT_SELECT && hit->index != wasOpen) {
            br.dropdown = hit->index;
            br.dropScroll = 0;
            return qtrue;
        }
        if (hit && hit->type == BR_HIT_SELECT) {
            return qtrue;
        }
    }
    br.tagFocus = (qboolean)(hit && (hit->type == BR_HIT_TAGBOX || hit->type == BR_HIT_TAGREMOVE));
    if (!hit) {
        return qtrue;
    }

    switch (hit->type) {
        case BR_HIT_GAME:
            if (brf.games != hit->index) {
                brf.games ^= hit->index;
                BR_SaveFilters();
                if (brf.games & ~br.requestedGames) {
                    BR_RequestNewList();
                } else {
                    if (br.hasSelected && !(brf.games & (br.selected.q3a ? BR_Q3A : BR_QL))) {
                        BR_CancelQ3ADetails();
                        br.hasSelected = qfalse;
                        br.details = UI_DETAILS_NONE;
                    }
                    br.scroll = 0;
                    BR_Collect();
                }
            }
            break;
        case BR_HIT_COPIES: {
            const brServer_t* s = BR_RowServer(hit->index);
            if (s && s->copies > 1) {
                br.copyFirst = s->first;
                br.copyCount = s->copies;
                br.copyOffset = 0;
                br.copyDrag = qfalse;
                br.copyX = smMX;
                br.copyY = smMY;
            }
            break;
        }
        case BR_HIT_TOGGLE:
            br.showFilters = (qboolean)!br.showFilters;
            BR_SaveFilters();
            break;
        case BR_HIT_REFRESH_ALL:
            BR_RequestNewList();
            break;
        case BR_HIT_QUICK_REFRESH:
            if (brf.games & BR_Q3A) {
                UI_Browser_Reping();
            }
            if (brf.games & BR_QL) {
                trap_LAN_SteamRefresh();
            }
            break;
        case BR_HIT_STOP_REFRESH:
            if (br.requestedGames & BR_Q3A) {
                UI_Browser_StopQ3ARefresh();
            }
            if (br.requestedGames & BR_QL) {
                trap_LAN_SteamStopRefresh();
            }
            break;
        case BR_HIT_SORT:
            BR_Sort(hit->index);
            break;
        case BR_HIT_ROW: {
            const brServer_t* s = BR_RowServer(hit->index);

            if (s) {
                if (!s->q3a || BR_Wide()) {
                    BR_ShowDetails(s);
                }
                if (!BR_Wide()) {
                    BR_ShowGameInfo(s);
                }
            }
            break;
        }
        case BR_HIT_PLAY: {
            const brServer_t* s = BR_RowServer(hit->index);

            if (s) {
                BR_Join(s);
            }
            break;
        }
        case BR_HIT_TAG: {
            const brServer_t* s = BR_RowServer(hit->index / BR_MAX_TAGS);

            if (s && hit->index % BR_MAX_TAGS < s->numTags) {
                BR_AddFilterTag(s->tags[hit->index % BR_MAX_TAGS]);
                BR_Collect();
            }
            break;
        }
        case BR_HIT_THUMB:
            br.scrollDrag = qtrue;
            br.scrollGrab = smMY;
            break;
        case BR_HIT_CHECK:
            BR_SetCheck(hit->index);
            break;
        case BR_HIT_OPTION:
            BR_ChooseOption(hit->index);
            break;
        case BR_HIT_TAGREMOVE:
            BR_RemoveFilterTag(hit->index);
            BR_Collect();
            break;
        case BR_HIT_JOIN:
            if (br.hasSelected) {
                BR_Join(&br.selected);
            }
            break;
        default:
            break;
    }
    return qtrue;
}
