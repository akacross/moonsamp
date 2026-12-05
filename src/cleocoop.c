/* CLEO+'s second player (0EA0-0EA2): a ped of the script's becomes player
 * 2, CWorld::Players[1], with its own pad, the cooperative camera and
 * optionally separate cars. As CLEO+, the ped is made a CPlayerPed in place
 * (vtable, player data, initial state); 0EA1 turns it back. Unlike CLEO+,
 * the ped gets its own vtable and ped type back, not CPed's and mission 1.
 * Nothing happens while the slot holds a ped already (SA-MP may use it),
 * and 0EA1 only turns back the ped 0EA0 made. */
#include "moonsamp.h"

#define PLAYERS          (*(uint8_t **)0x56E227)     /* CWorld::Players, as FindPlayerPed reads it */
#define PLAYER_SIZE      0x190
#define PLAYER_DATA      0x04                        /* CPlayerInfo::m_PlayerData */
#define PLAYER_STATE     0xDC
#define SEPARATE_CARS    (*(uint8_t *)0x96A8B3)      /* CGameLogic::bPlayersCanBeInSeparateCars */
#define PLAY_IDLES       (*(int32_t *)0xC0BC10)
#define THE_CAMERA       ((void *)0xB6F028)
#define VT_PLAYER_PED    0x86D168

#define PED_FLAGS4       0x478
#define PED_INTELLIGENCE 0x47C
#define PED_PLAYER_DATA  0x480
#define PED_VEHICLE      0x58C
#define PED_TYPE         0x598
#define PED_ACCURACY     0x71A
#define PED_TARGETED     0x79C                       /* CPlayerPed::m_pPlayerTargettedPed */
#define PED_7A0          0x7A0
#define INT_TASKS        0x04                        /* CPedIntelligence::m_TaskMgr */
#define INT_DM_PEDS      0xC4
#define INT_DM_RADIUS    0xC8
#define CAR_PASSENGERS   0x484
#define CAR_MAX_PASS     0x488

#define PED_TYPE_PLAYER1 0
#define PED_TYPE_PLAYER2 1

typedef void (THISCALL *ThisFn)(void *);

#define GetPedAt             ((void *(__cdecl *)(int))0x54FF90)
#define AllocateData         ((ThisFn)0x571880)
#define PlayerSetInitial     ((void (THISCALL *)(void *, int))0x60CD20)
#define ClearWeaponTarget    ((ThisFn)0x609C80)
#define GetAnimBlockIndex    ((int (__cdecl *)(const char *))0x4D3990)
#define StartCoopCamera      ((ThisFn)0x50C260)
#define RestoreWithJumpCut   ((ThisFn)0x50BAB0)
#define FlushIntelligence    ((ThisFn)0x601DA0)
#define IntelligenceInit     ((void (THISCALL *)(void *, void *))0x607140)
#define TaskNew              ((void *(__cdecl *)(size_t))0x61A5A0)
#define FacialInit           ((void *(THISCALL *)(void *))0x690D20)
#define StandStillInit       ((void *(THISCALL *)(void *, int, int, int, float))0x62F310)
#define SetTaskSecondary     ((void (THISCALL *)(void *, void *, int))0x681B60)
#define SetTask              ((void (THISCALL *)(void *, void *, int, int))0x681AF0)
#define PlayerInfoDestroy    ((ThisFn)0x45B110)

static uint8_t *second;      /* the ped 0EA0 made player 2 */
static void *old_vtable;
static int32_t old_type;
static int fix_cars;

static uint8_t *player(int i) { return PLAYERS + i * PLAYER_SIZE; }

static float *entity_pos(uint8_t *e)
{
    uint8_t *m = AT(e, 0x14, uint8_t *);
    return m ? (float *)(m + 0x30) : (float *)(e + 0x04);
}

/* 0EA0 set_char_second_player %1d% enable_camera %2d% separate_cars %3d% */
int8_t __stdcall cleocoop_0EA0(Script *s)
{
    uint8_t *ped, *info, *in;
    int camera, separate;
    script_collect(s, 3);
    ped = GetPedAt(ScriptParams[0].i);
    camera = ScriptParams[1].i;
    separate = ScriptParams[2].i;
    info = player(1);
    if (ped && !AT(info, 0, void *) && ped != AT(player(0), 0, uint8_t *) &&
        AT(ped, 0, uint32_t) != VT_PLAYER_PED) {
        old_vtable = AT(ped, 0, void *);
        old_type = AT(ped, PED_TYPE, int32_t);
        AT(ped, PED_TYPE, int32_t) = PED_TYPE_PLAYER1;
        AT(ped, 0, uint32_t) = VT_PLAYER_PED;
        AT(ped, PED_PLAYER_DATA, void *) = info + PLAYER_DATA;
        AllocateData(info + PLAYER_DATA);
        PlayerSetInitial(ped, 0);
        ClearWeaponTarget(ped);
        PLAY_IDLES = GetAnimBlockIndex("playidles");
        AT(ped, PED_TARGETED, void *) = NULL;
        AT(ped, PED_7A0, int32_t) = 0;
        in = AT(ped, PED_INTELLIGENCE, uint8_t *);
        AT(in, INT_DM_RADIUS, float) = 30.0f;
        AT(in, INT_DM_PEDS, uint32_t) = 2;
        AT(ped, PED_FLAGS4, uint32_t) &= ~0x200000u;
        AT(info, 0, void *) = ped;
        second = ped;
        AT(ped, PED_TYPE, int32_t) = PED_TYPE_PLAYER2;
        AT(ped, PED_ACCURACY, uint8_t) = 100;
        AT(info, PLAYER_STATE, uint8_t) = 0;
    }
    if (camera)
        StartCoopCamera(THE_CAMERA);
    if (separate) {
        SEPARATE_CARS = 1;
        fix_cars = 1;
    }
    return 0;
}

/* 0EA1 disable_second_player_restore_camera %1d% */
int8_t __stdcall cleocoop_0EA1(Script *s)
{
    uint8_t *info = player(1), *ped = AT(info, 0, uint8_t *), *in;
    void *task;
    int restore = script_int(s);
    if (!ped || ped != second)
        return 0;
    AT(ped, 0, void *) = old_vtable;
    AT(info, 0, void *) = NULL;
    AT(ped, PED_TARGETED, void *) = NULL;
    AT(ped, PED_7A0, int32_t) = 0;
    AT(ped, PED_PLAYER_DATA, void *) = NULL;
    in = AT(ped, PED_INTELLIGENCE, uint8_t *);
    FlushIntelligence(in);
    IntelligenceInit(in, ped);
    if ((task = TaskNew(0x20)) != NULL)
        SetTaskSecondary(in + INT_TASKS, FacialInit(task), 3);
    if ((task = TaskNew(0x20)) != NULL)
        SetTask(in + INT_TASKS, StandStillInit(task, 0, 1, 0, 8.0f), 0, 1);
    PlayerInfoDestroy(info);
    AT(ped, PED_TYPE, int32_t) = old_type;
    second = NULL;
    if (restore)
        RestoreWithJumpCut(THE_CAMERA);
    SEPARATE_CARS = 0;
    fix_cars = 0;
    return 0;
}

/* 0EA2 fix_two_players_separated_cars %1d% */
int8_t __stdcall cleocoop_0EA2(Script *s)
{
    int fix = script_int(s) != 0;
    if (fix_cars && fix)
        SEPARATE_CARS = 0;
    fix_cars = fix;
    return 0;
}

/* Within 5 m the players share a car when it has room; apart they may not. */
void cleocoop_tick(void)
{
    uint8_t *p0, *p1, *c0, *c1, *car;
    float d[3];
    int k;
    if (second && AT(player(1), 0, uint8_t *) != second)
        second = NULL;
    if (!fix_cars || !(p0 = AT(player(0), 0, uint8_t *)) || !(p1 = AT(player(1), 0, uint8_t *)))
        return;
    for (k = 0; k < 3; k++)
        d[k] = entity_pos(p0)[k] - entity_pos(p1)[k];
    if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] >= 25.0f) {
        SEPARATE_CARS = 1;
        return;
    }
    c0 = AT(p0, PED_VEHICLE, uint8_t *);
    c1 = AT(p1, PED_VEHICLE, uint8_t *);
    if (!c0 && !c1) {
        SEPARATE_CARS = 1;
    } else if (c0 && c0 == c1) {
        SEPARATE_CARS = 0;
    } else if (!c0 != !c1) {
        car = c0 ? c0 : c1;
        SEPARATE_CARS = AT(car, CAR_PASSENGERS, uint8_t) < AT(car, CAR_MAX_PASS, uint8_t) - 1 ? 0 : 1;
    }
}

void cleocoop_restart(void)
{
    second = NULL;
    fix_cars = 0;
}
