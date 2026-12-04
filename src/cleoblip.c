/* CLEO+'s CLEO blips (0E2A, 0E2B): radar and map blips with any texture
 * and alpha, outside the game's blip list, so not saved and not counted
 * against its limit. Drawn as CLEO+ draws them, from a hook in
 * CRadar::DrawBlips (0x58810C) before the game's own blips; it goes in with
 * the first blip. A game restart clears them. */
#include "moonsamp.h"

#define MAX_BLIPS 1000

#define SCREEN_W        ((float)*(int32_t *)0xC17044)
#define SCREEN_H        ((float)*(int32_t *)0xC17048)
#define DRAWING_MAP     (*(uint8_t *)0xBA67A1)          /* FrontEndMenuManager.m_bDrawingMap */
#define ZONES_REVEALED  (*(int32_t *)0xBA372C)
#define ZONES_VISITED   ((uint8_t *)0xBA3730)           /* 10 x 10 */
#define SCRIPT_SPRITES  ((void **)0xA94B68)             /* CTheScripts::ScriptSprites, 128 */
/* Read from the code that uses them, as CLEO+ does, so a mod that moves or
 * resizes them is followed. */
#define BLIP_SPRITES    (*(void ***)0x5827EB)           /* CRadar::RadarBlipSprites */
#define AR_WIDTH        (**(float **)0x586041)
#define AR_HEIGHT       (**(float **)0x58605A)
#define BLIP_SIZE       (**(float **)0x586060)
#define ZONES_TO_REVEAL (*(uint8_t *)0x583B12)

#define RADAR_SPRITE_NONE      0
#define RADAR_SPRITE_PROPERTYG 36

typedef struct { float x, y; } V2;
typedef struct { uint8_t r, g, b, a; } Rgba;
typedef void (__cdecl *ToRadarFn)(V2 *, const V2 *);
typedef float (__cdecl *LimitFn)(V2 *);
typedef void (__cdecl *LimitToMapFn)(float *, float *);
typedef uint8_t (__cdecl *DisplayFn)(int, int8_t);
typedef void (__cdecl *LegendFn)(uint8_t, int);
typedef void (__fastcall *SpriteDrawFn)(void *, void *, const float *, const Rgba *);

#define TransformRealWorldPointToRadarSpace ((ToRadarFn)0x583530)
#define TransformRadarPointToScreenSpace    ((ToRadarFn)0x583480)
#define LimitRadarPoint                     ((LimitFn)0x5832F0)
#define LimitToMap                          ((LimitToMapFn)0x583350)
#define DisplayThisBlip                     ((DisplayFn)0x583B40)
#define AddBlipToLegendList                 ((LegendFn)0x5859F0)
#define Sprite2d_Draw                       ((SpriteDrawFn)0x728350)   /* CSprite2d::Draw(const CRect &, const CRGBA &) */

typedef struct {
    void *texture;              /* a CSprite2d: just its texture */
    int used, sprite_id;        /* -1 for a texture of the script's own */
    V2 pos;
    Rgba color;
    int short_distance;
} Blip;

static Blip blips[MAX_BLIPS];
static int num_blips;           /* highest slot used + 1 */
static int always_revealed, vhud;

static int revealed(const Blip *b)
{
    float x = b->pos.x, y = b->pos.y;
    if (!DRAWING_MAP || ZONES_REVEALED >= ZONES_TO_REVEAL)
        return 1;
    x = x < -2999.0f ? -2999.0f : x > 2999.0f ? 2999.0f : x;
    y = y < -2999.0f ? -2999.0f : y > 2999.0f ? 2999.0f : y;
    return ZONES_VISITED[(int)((x + 3000.0f) / 600.0f) * 10 + 9 - (int)((y + 3000.0f) / 600.0f)] != 0;
}

static void draw_blip(Blip *b, float x, float y)
{
    float size = BLIP_SIZE, w, h, rect[4];
    int shown = b->sprite_id != -1 ? b->sprite_id : RADAR_SPRITE_PROPERTYG;
    int legend = b->sprite_id != -1 ? b->sprite_id : RADAR_SPRITE_NONE;
    if (DRAWING_MAP) {
        x *= SCREEN_W * 0.0015625f;
        y *= SCREEN_H * 0.002232143f;
        LimitToMap(&x, &y);
    } else if (vhud) {
        size = 6.0f;
    }
    w = SCREEN_W * AR_WIDTH * size;
    h = SCREEN_H * AR_HEIGHT * size;
    if (!DisplayThisBlip(shown, -99))
        return;
    rect[0] = x - w, rect[1] = h + y, rect[2] = w + x, rect[3] = y - h;     /* CRect: left, bottom, right, top */
    Sprite2d_Draw(&b->texture, NULL, rect, &b->color);
    if (legend != RADAR_SPRITE_NONE)
        AddBlipToLegendList(0, legend);
}

static void __cdecl draw_blips(void)
{
    int i;
    for (i = 0; i < num_blips; i++) {
        Blip *b = &blips[i];
        V2 radar, screen;
        float distance;
        if (!b->used)
            continue;
        TransformRealWorldPointToRadarSpace(&radar, &b->pos);
        distance = LimitRadarPoint(&radar);
        if ((!b->short_distance || distance <= 1.0f || DRAWING_MAP) && (always_revealed || revealed(b))) {
            TransformRadarPointToScreenSpace(&screen, &radar);
            draw_blip(b, screen.x, screen.y);
        }
    }
}

/* At the start of the game's blip loop, mov dword ptr [esp+64h], 0. */
static int install(void)
{
    static const uint8_t site[8] = { 0xC7, 0x44, 0x24, 0x64, 0, 0, 0, 0 };
    static int tried, ok;
    uint8_t *code, *t, jmp[8] = { 0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90 };
    if (tried)
        return ok;
    tried = 1;
    always_revealed = GetModuleHandleA("samp.dll") || *(uint8_t *)0x586F17 == 0x90;
    vhud = GetModuleHandleA("V_HUD_by_DK22Pac.asi") || GetModuleHandleA("VHud.asi");
    if (memcmp((void *)0x58810C, site, 8) != 0) {
        ms_log("cleoplus: 0058810C is patched by something else; CLEO blips are not drawn");
        return 0;
    }
    if (!(code = t = VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)))
        return 0;
    *t++ = 0x60; *t++ = 0x9C;                               /* pushad, pushfd */
    *t++ = 0xE8; *(int32_t *)t = (int32_t)((uint8_t *)(void *)draw_blips - (t + 4)); t += 4;
    *t++ = 0x9D; *t++ = 0x61;                               /* popfd, popad */
    memcpy(t, site, 8); t += 8;
    *t++ = 0xE9; *(int32_t *)t = (int32_t)(0x588114 - (uint32_t)(uintptr_t)(t + 4)); t += 4;
    *(int32_t *)(jmp + 1) = (int32_t)(code - (uint8_t *)0x588111);
    ok = ms_patch((void *)0x58810C, jmp, 8);
    return ok;
}

static Blip *blip_of(uint32_t handle)
{
    Blip *b = (Blip *)(uintptr_t)handle;
    if (b < blips || b >= blips + MAX_BLIPS || (uint8_t *)b != (uint8_t *)blips + (b - blips) * sizeof *b || !b->used)
        return NULL;
    return b;
}

void cleoblip_clear(void)
{
    memset(blips, 0, sizeof blips);
    num_blips = 0;
}

/* 0E2A add_cleo_blip rwTextureOrRadarSprite x y short rgba -> handle: a
 * radar sprite id, -n for the script's sprite slot n (LOAD_SPRITE), or a
 * texture pointer. 0 when there's no room. */
int8_t __stdcall cleoblip_0E2A(Script *s)
{
    int32_t id;
    Blip *b = NULL;
    int i;
    script_collect(s, 8);
    for (i = 0; i < MAX_BLIPS && blips[i].used; i++)
        ;
    if (i < MAX_BLIPS && install()) {
        b = &blips[i];
        id = ScriptParams[0].i;
        if (id < 0 && id > -10000) {
            b->texture = id >= -128 ? SCRIPT_SPRITES[-id - 1] : NULL;
            b->sprite_id = -1;
        } else if ((uint32_t)id > 0x10000) {
            b->texture = (void *)(uintptr_t)(uint32_t)id;
            b->sprite_id = -1;
        } else {
            b->texture = id < 64 ? BLIP_SPRITES[id] : NULL;     /* past the stock 64 is not a sprite */
            b->sprite_id = id;
        }
        b->pos.x = ScriptParams[1].f, b->pos.y = ScriptParams[2].f;
        b->short_distance = ScriptParams[3].i != 0;
        b->color.r = (uint8_t)ScriptParams[4].i, b->color.g = (uint8_t)ScriptParams[5].i;
        b->color.b = (uint8_t)ScriptParams[6].i, b->color.a = (uint8_t)ScriptParams[7].i;
        b->used = 1;
        if (i >= num_blips)
            num_blips = i + 1;
    }
    ScriptParams[0].p = b;
    script_store(s, 1);
    return 0;
}

/* 0E2B remove_cleo_blip handle */
int8_t __stdcall cleoblip_0E2B(Script *s)
{
    Blip *b = blip_of((uint32_t)script_int(s));
    if (b)
        b->used = 0;
    while (num_blips > 0 && !blips[num_blips - 1].used)
        num_blips--;
    return 0;
}
