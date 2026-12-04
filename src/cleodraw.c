/* CLEO+'s drawing opcodes (0E1E, 0E62, 0E63): sprites and text queued for
 * one of its eleven draw events and drawn there once, as CLEO+ draws them.
 * Each event is a call the game makes while drawing; a stub around it draws
 * that event's queue before or after the call. The stubs go in with the
 * first queued item. */
#include "moonsamp.h"

enum {
    EV_BEFORE_DRAWING, EV_AFTER_DRAWING, EV_BEFORE_HUD, EV_AFTER_HUD, EV_BEFORE_RADAR, EV_AFTER_RADAR,
    EV_BEFORE_RADAR_OVERLAY, EV_AFTER_RADAR_OVERLAY, EV_BEFORE_BLIPS, EV_AFTER_BLIPS, EV_AFTER_FADE, EVENTS
};

#define MAX_SPRITES 256         /* per event and frame */
#define MAX_PRINTS  128
#define MAX_MASK    128         /* vertices, as CLEO+'s buffer */
#define MASK_FLOATS 4096        /* per event and frame */

#define RW_ENGINE      (*(uint8_t **)0xC97B24)
#define SCREEN_W       ((float)*(int32_t *)0xC17044)    /* RsGlobal.maximumWidth */
#define SCREEN_H       ((float)*(int32_t *)0xC17048)
#define NEAR_SCREEN_Z  (*(float *)0xC80460)
#define RECIP_NEAR_CLIP (*(float *)0xC80464)
#define SPRITE_VERTS   ((void *)0xC80468)               /* CSprite2d::maVertices */

enum {
    RS_RASTER = 1, RS_ADDRESS = 2, RS_PERSPECTIVE = 5, RS_ZTEST = 6, RS_SHADE = 7, RS_ZWRITE = 8,
    RS_FILTER = 9, RS_SRCBLEND = 10, RS_DESTBLEND = 11, RS_VERTEXALPHA = 12, RS_FOG = 14, RS_ALPHAFUNC = 30
};
enum { PRIM_TRISTRIP = 4, PRIM_TRIFAN = 5 };

typedef struct { float x, y, z, rhw; uint32_t color; float u, v; } Vertex;
typedef struct { uint8_t r, g, b, a; } Rgba;

typedef int (__cdecl *StateSetFn)(int, void *);
typedef int (__cdecl *Im2DFn)(int, void *, int);
typedef void (__cdecl *Verts8Fn)(float, float, float, float, float, float, float, float,
                                 const Rgba *, const Rgba *, const Rgba *, const Rgba *);
typedef void (__cdecl *VertsNFn)(int, const float *, const float *, const Rgba *);
typedef void (__cdecl *FontFFn)(float);
typedef void (__cdecl *FontIFn)(int);
typedef void (__cdecl *FontScaleFn)(float, float);
typedef void (__cdecl *FontColorFn)(Rgba);
typedef void (__cdecl *FontBackFn)(int, int);
typedef void (__cdecl *PrintFn)(float, float, const char *);
typedef void (__cdecl *InsertNumbersFn)(const char *, int, int, int, int, int, int, char *);
typedef void (__cdecl *InsertKeysFn)(char *);

#define SetVertices8         ((Verts8Fn)0x727590)
#define SetVerticesN         ((VertsNFn)0x727890)
#define Font_SetScale        ((FontScaleFn)0x719380)
#define Font_SetColor        ((FontColorFn)0x719430)
#define Font_SetFontStyle    ((FontIFn)0x719490)
#define Font_SetWrapx        ((FontFFn)0x7194D0)
#define Font_SetCentreSize   ((FontFFn)0x7194E0)
#define Font_SetRightWrap    ((FontFFn)0x7194F0)
#define Font_SetDropColor    ((FontColorFn)0x719510)
#define Font_SetDropShadow   ((FontIFn)0x719570)
#define Font_SetEdge         ((FontIFn)0x719590)
#define Font_SetProportional ((FontIFn)0x7195B0)
#define Font_SetBackground   ((FontBackFn)0x7195C0)
#define Font_SetBackColor    ((FontColorFn)0x7195E0)
#define Font_SetJustify      ((FontIFn)0x719600)
#define Font_SetOrientation  ((FontIFn)0x719610)
#define Font_PrintString     ((PrintFn)0x71A700)
#define InsertNumberInString ((InsertNumbersFn)0x69DE90)
#define InsertControlKeys    ((InsertKeysFn)0x69E160)

typedef struct {
    void *texture;
    float ax, ay, bx, by, angle, depth;
    Rgba rgba;
    int mask_count;             /* vertices */
    float *mask;
} Sprite;

typedef struct {
    char text[128];
    float x, y, w, h, wrap;
    uint8_t fix_ar, style, prop, outline, shadow, justify, align, background;
    Rgba color, drop, back;
} Print;

static struct {
    Sprite sprites[MAX_SPRITES];
    Print prints[MAX_PRINTS];
    float mask[MASK_FLOATS];
    int num_sprites, num_prints, num_mask;
    int drew;                   /* drawn since the last tick */
} queues[EVENTS];

static Vertex mask_verts[MAX_MASK];

/* Calls the stubs wrap: each draws one event's queue before the call and
 * one after it (-1 for none). A jmp site is a tail call: "after" is when
 * the function it jumps to returns. */
static const struct { uint32_t site; int8_t before, after; } sites[] = {
    { 0x53E293, EV_BEFORE_DRAWING, EV_AFTER_DRAWING },              /* Render2dStuff's empty call */
    { 0x53E298, -1, EV_BEFORE_HUD },                                /* CPickups::RenderPickUpText */
    { 0x53E52B, -1, EV_AFTER_HUD },                                 /* jmp CFont::DrawFonts */
    { 0x58FC53, EV_BEFORE_RADAR, EV_AFTER_RADAR },                  /* CHud::DrawRadar */
    { 0x5759E4, EV_BEFORE_RADAR_OVERLAY, EV_AFTER_RADAR_OVERLAY },  /* CRadar::DrawRadarGangOverlay */
    { 0x5869BF, EV_BEFORE_RADAR_OVERLAY, EV_AFTER_RADAR_OVERLAY },
    { 0x58AA2D, EV_BEFORE_BLIPS, EV_AFTER_BLIPS },                  /* jmp CRadar::DrawBlips */
    { 0x575B44, EV_BEFORE_BLIPS, EV_AFTER_BLIPS },
    { 0x53EB9D, -1, EV_AFTER_FADE },                                /* DoFade */
};
#define NUM_SITES (sizeof sites / sizeof sites[0])
static uint32_t returns[NUM_SITES];

static float fsin(float x) { float r; __asm__("fsin" : "=t"(r) : "0"(x)); return r; }
static float fcos(float x) { float r; __asm__("fcos" : "=t"(r) : "0"(x)); return r; }

static void state(int which, uintptr_t value)
{
    ((StateSetFn)AT(RW_ENGINE, 0x20, void *))(which, (void *)value);
}

static void im2d(int prim, void *v, int n)
{
    ((Im2DFn)AT(RW_ENGINE, 0x30, void *))(prim, v, n);
}

static void draw_sprite(const Sprite *sp)
{
    static const float tex[8] = { 0, 0, 1, 0, 0, 1, 1, 1 };
    uintptr_t raster = sp->texture ? (uintptr_t)AT(sp->texture, 0, void *) : 0;
    float v[8], cx, cy, dx, dy, c, s;
    int i;
    if (sp->mask_count > 0) {
        if (sp->mask) {
            state(RS_RASTER, 0);
            state(RS_SRCBLEND, 5);
            state(RS_DESTBLEND, 6);
            state(RS_FOG, 0);
            state(RS_FILTER, 2);
            state(RS_SHADE, 1);
            state(RS_ZTEST, 0);
            state(RS_ZWRITE, 1);
            state(RS_VERTEXALPHA, 1);
            state(RS_ALPHAFUNC, 8);
            for (i = 0; i < sp->mask_count; i++) {
                mask_verts[i].x = sp->mask[i * 2];
                mask_verts[i].y = sp->mask[i * 2 + 1];
                mask_verts[i].z = NEAR_SCREEN_Z + sp->depth;
                mask_verts[i].rhw = RECIP_NEAR_CLIP;
                mask_verts[i].color = 0;
            }
            state(RS_RASTER, raster);
            im2d(PRIM_TRISTRIP, mask_verts, sp->mask_count);
        }
        state(RS_FOG, 0);
        state(RS_SRCBLEND, 5);
        state(RS_DESTBLEND, 6);
        state(RS_FILTER, 2);
        state(RS_SHADE, 1);
        state(RS_ZTEST, 1);
        state(RS_ZWRITE, 0);
        state(RS_VERTEXALPHA, 1);
        state(RS_ADDRESS, 3);
        state(RS_PERSPECTIVE, 0);
        state(RS_ALPHAFUNC, 5);
    } else {
        state(RS_FOG, 0);
        state(RS_SRCBLEND, 5);
        state(RS_DESTBLEND, 6);
        state(RS_FILTER, 2);
        state(RS_SHADE, 1);
        state(RS_VERTEXALPHA, 1);
        state(RS_ADDRESS, 2);
        state(RS_PERSPECTIVE, 0);
    }
    cx = (sp->bx + sp->ax) * 0.5f;
    cy = (sp->by + sp->ay) * 0.5f;
    dx = cx - sp->ax;
    dy = cy - sp->ay;
    c = fcos(sp->angle);
    s = fsin(sp->angle);
    v[0] = -c * dx + s * dy + cx;  v[1] = -s * dx - c * dy + cy;
    v[2] = s * dy + c * dx + cx;   v[3] = s * dx - c * dy + cy;
    v[4] = -c * dx - s * dy + cx;  v[5] = c * dy - s * dx + cy;
    v[6] = c * dx - s * dy + cx;   v[7] = s * dx + c * dy + cy;
    if (sp->mask_count > 0) {
        NEAR_SCREEN_Z += sp->depth;
        SetVerticesN(4, v, tex, &sp->rgba);
        NEAR_SCREEN_Z -= sp->depth;
        state(RS_RASTER, raster);
        im2d(PRIM_TRISTRIP, SPRITE_VERTS, 4);
    } else {
        SetVertices8(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], &sp->rgba, &sp->rgba, &sp->rgba, &sp->rgba);
        state(RS_RASTER, raster);
        im2d(PRIM_TRIFAN, SPRITE_VERTS, 4);
    }
}

static void fix_aspect(float *x, float *y)
{
    *x /= SCREEN_W / (SCREEN_H * 1.33333333f);
    *y /= 1.07142857f;
}

static void draw_print(const Print *p)
{
    char text[400];
    float w = p->w, h = p->h, mw = SCREEN_W * 0.0015625f, mh = SCREEN_H * 0.002232143f;
    if (p->fix_ar)
        fix_aspect(&w, &h);
    Font_SetScale(w * mw, h * mh);
    Font_SetFontStyle(p->style);
    Font_SetProportional(p->prop);
    Font_SetJustify(p->justify);
    Font_SetOrientation(p->align);
    if (p->outline || p->shadow) {
        if (p->outline)
            Font_SetEdge(p->outline);
        else
            Font_SetDropShadow(p->shadow);
        Font_SetDropColor(p->drop);
    } else {
        Font_SetEdge(0);
        Font_SetDropShadow(0);
    }
    Font_SetBackground(p->background, 0);
    if (p->background)
        Font_SetBackColor(p->back);
    Font_SetColor(p->color);
    if (p->align == 1)
        Font_SetWrapx(p->wrap * mw);
    else if (p->align == 0)
        Font_SetCentreSize(p->wrap * mw);
    else if (p->align == 2)
        Font_SetRightWrap(p->wrap * mw);
    InsertNumberInString(p->text, -1, -1, -1, -1, -1, -1, text);
    InsertControlKeys(text);
    Font_PrintString(p->x * mw, p->y * mh, text);
}

static void __cdecl draw_event(int ev)
{
    int i, masked = 0;
    if (ev < 0 || ev >= EVENTS)
        return;
    queues[ev].drew = 1;
    for (i = 0; i < queues[ev].num_sprites; i++) {
        draw_sprite(&queues[ev].sprites[i]);
        masked |= queues[ev].sprites[i].mask_count > 0;
    }
    if (queues[ev].num_sprites) {
        state(RS_RASTER, 0);
        if (masked) {                   /* 2D draws without the depth buffer */
            state(RS_ZTEST, 0);
            state(RS_ZWRITE, 0);
        }
    }
    for (i = 0; i < queues[ev].num_prints; i++)
        draw_print(&queues[ev].prints[i]);
    queues[ev].num_sprites = queues[ev].num_prints = queues[ev].num_mask = 0;
}

static uint8_t *emit_event(uint8_t *t, int ev)
{
    if (ev < 0)
        return t;
    *t++ = 0x60; *t++ = 0x9C;                               /* pushad, pushfd */
    *t++ = 0x6A; *t++ = (uint8_t)ev;                        /* push ev */
    *t++ = 0xE8; *(int32_t *)t = (int32_t)((uint8_t *)(void *)draw_event - (t + 4)); t += 4;
    *t++ = 0x83; *t++ = 0xC4; *t++ = 0x04;                  /* add esp, 4 */
    *t++ = 0x9D; *t++ = 0x61;                               /* popfd, popad */
    return t;
}

/* Wraps each site's call (or tail jmp) in a stub: the before event, the
 * call with the caller's own arguments (its return address kept aside), the
 * after event, back. The target is whatever the site called, so another
 * mod's hook stays in the chain. */
static int install(void)
{
    static int tried, ok;
    uint8_t *code, *t;
    size_t i;
    int n = 0;
    if (tried)
        return ok;
    tried = 1;
    if (!(code = t = VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)))
        return 0;
    for (i = 0; i < NUM_SITES; i++) {
        uint8_t *site = (uint8_t *)(uintptr_t)sites[i].site, *at = t, patch[5];
        uint32_t target;
        if (site[0] != 0xE8 && site[0] != 0xE9) {
            ms_log("cleoplus: %08lX is %02X, not a call; its draw events are off", (DWORD)sites[i].site, site[0]);
            continue;
        }
        target = sites[i].site + 5 + *(int32_t *)(site + 1);
        t = emit_event(t, sites[i].before);
        *t++ = 0x8F; *t++ = 0x05; *(uint32_t **)t = &returns[i]; t += 4;           /* pop [return] */
        *t++ = 0xE8; *(int32_t *)t = (int32_t)(target - (uint32_t)(uintptr_t)(t + 4)); t += 4;
        t = emit_event(t, sites[i].after);
        *t++ = 0xFF; *t++ = 0x35; *(uint32_t **)t = &returns[i]; t += 4;           /* push [return] */
        *t++ = 0xC3;
        patch[0] = site[0];
        *(int32_t *)(patch + 1) = (int32_t)(at - (site + 5));
        if (ms_patch(site, patch, 5))
            n++;
    }
    ok = n > 0;
    ms_log("cleoplus: %d of %d draw event calls hooked", n, (int)NUM_SITES);
    return ok;
}

/* Once a frame, before the scripts: a queue whose event didn't come last
 * frame (the radar hidden, the menu up) is dropped, so nothing is drawn
 * late and no queue keeps a texture that is gone. */
void cleodraw_tick(void)
{
    int ev;
    for (ev = 0; ev < EVENTS; ev++) {
        if (!queues[ev].drew)
            queues[ev].num_sprites = queues[ev].num_prints = queues[ev].num_mask = 0;
        queues[ev].drew = 0;
    }
}

/* Before a texture is freed (0D7D): its queued sprites go. */
void cleodraw_forget(void *texture)
{
    int ev, i, n;
    for (ev = 0; ev < EVENTS; ev++) {
        for (i = n = 0; i < queues[ev].num_sprites; i++)
            if (queues[ev].sprites[i].texture != texture)
                queues[ev].sprites[n++] = queues[ev].sprites[i];
        queues[ev].num_sprites = n;
    }
}

/* 0E1E draw_texture_plus texture drawEvent posX posY sizeX sizeY angle depth
 * fixAr maskVertCount maskVertArray red green blue alpha */
int8_t __stdcall cleodraw_0E1E(Script *s)
{
    Sprite *sp;
    float x, y, w, h, angle, mw = SCREEN_W * 0.0015625f, mh = SCREEN_H * 0.002232143f;
    int ev, count, i;
    const float *mask;
    script_collect(s, 15);
    ev = ScriptParams[1].i;
    if (ev < 0 || ev >= EVENTS || queues[ev].num_sprites >= MAX_SPRITES || !install())
        return 0;
    x = ScriptParams[2].f, y = ScriptParams[3].f, w = ScriptParams[4].f, h = ScriptParams[5].f;
    angle = ScriptParams[6].f;
    count = ScriptParams[9].i;
    mask = (const float *)ScriptParams[10].p;
    if (ScriptParams[8].i)
        fix_aspect(&w, &h);
    sp = &queues[ev].sprites[queues[ev].num_sprites];
    sp->mask = NULL;
    if (count > MAX_MASK)
        count = MAX_MASK;
    if (count > 0 && mask) {
        if (queues[ev].num_mask + count * 2 > MASK_FLOATS)
            return 0;
        sp->mask = &queues[ev].mask[queues[ev].num_mask];
        queues[ev].num_mask += count * 2;
        for (i = 0; i < count; i++) {
            sp->mask[i * 2] = mask[i * 2] * mw;
            sp->mask[i * 2 + 1] = mask[i * 2 + 1] * mh;
        }
    }
    if (count <= 0) {           /* CLEO+ turns the unmasked way round */
        angle += 180.0f;
        while (angle > 360.0f)
            angle -= 360.0f;
    }
    sp->texture = ScriptParams[0].p;
    sp->ax = (x - w * 0.5f) * mw;
    sp->ay = (y - h * 0.5f) * mh;
    sp->bx = (w * 0.5f + x) * mw;
    sp->by = (h * 0.5f + y) * mh;
    sp->angle = angle * 0.017453292f;
    sp->depth = ScriptParams[7].f;
    sp->mask_count = count;
    sp->rgba.r = (uint8_t)ScriptParams[11].i, sp->rgba.g = (uint8_t)ScriptParams[12].i;
    sp->rgba.b = (uint8_t)ScriptParams[13].i, sp->rgba.a = (uint8_t)ScriptParams[14].i;
    queues[ev].num_sprites++;
    return 0;
}

static Rgba collect_rgba(Script *s)
{
    Rgba c;
    script_collect(s, 4);
    c.r = (uint8_t)ScriptParams[0].i, c.g = (uint8_t)ScriptParams[1].i;
    c.b = (uint8_t)ScriptParams[2].i, c.a = (uint8_t)ScriptParams[3].i;
    return c;
}

/* The string and the six params both opcodes start with; NULL when the
 * event's queue can't take it (the rest of the params still read). */
static Print *print_start(Script *s)
{
    static Print spare;
    char text[128];
    Print *p = &spare;
    int ev;
    script_string(s, text, sizeof text);
    script_collect(s, 7);
    ev = ScriptParams[0].i;
    if (ev >= 0 && ev < EVENTS && queues[ev].num_prints < MAX_PRINTS && install())
        p = &queues[ev].prints[queues[ev].num_prints++];
    memcpy(p->text, text, sizeof text);
    p->x = ScriptParams[1].f, p->y = ScriptParams[2].f;
    p->w = ScriptParams[3].f, p->h = ScriptParams[4].f;
    p->fix_ar = (uint8_t)(ScriptParams[5].i != 0);
    p->style = (uint8_t)ScriptParams[6].i;
    return p == &spare ? NULL : p;
}

/* 0E62 draw_string text drawEvent posX posY sizeX sizeY fixAr font */
int8_t __stdcall cleodraw_0E62(Script *s)
{
    static const Rgba white = { 255, 255, 255, 255 }, black = { 0, 0, 0, 255 }, clear = { 0, 0, 0, 0 };
    Print *p = print_start(s);
    if (!p)
        return 0;
    p->prop = 1;
    p->align = 1;
    p->wrap = 640.0f;
    p->justify = 0;
    p->color = white;
    p->outline = 1;
    p->shadow = 0;
    p->drop = black;
    p->background = 0;
    p->back = clear;
    return 0;
}

/* 0E63 draw_string_ext text drawEvent posX posY sizeX sizeY fixAr font prop
 * align wrap justify rgba edge shadow dropRgba background backRgba */
int8_t __stdcall cleodraw_0E63(Script *s)
{
    static Print spare;
    Print *p = print_start(s);
    if (!p)
        p = &spare;
    script_collect(s, 4);
    p->prop = (uint8_t)ScriptParams[0].i;
    p->align = (uint8_t)ScriptParams[1].i;
    p->wrap = ScriptParams[2].f;
    p->justify = (uint8_t)ScriptParams[3].i;
    p->color = collect_rgba(s);
    script_collect(s, 2);
    p->outline = (uint8_t)ScriptParams[0].i;
    p->shadow = (uint8_t)ScriptParams[1].i;
    p->drop = collect_rgba(s);
    script_collect(s, 1);
    p->background = (uint8_t)ScriptParams[0].i;
    p->back = collect_rgba(s);
    return 0;
}
