/* CLEO+'s render objects (0E2E-0E31, 0E35-0E37, 0E3A, 0F02-0F04): a model
 * or special model drawn on a ped's bone or on an object each time the game draws that
 * owner, without being an entity of its own. Drawn where CLEO+ draws them:
 * after CEntity::Render in CPed::Render (0x5E77FC, 0x5E780A), and inside
 * CEntity::Render before its effects for objects (0x5343B2). The hooks go in
 * with the first render object. Handles are not pointers: a slot index and a
 * generation, so a stale handle never reaches a newer object. */
#include "moonsamp.h"

#define MAX_RENDER 1024

#define PED_POOL      0xB74490
#define OBJ_POOL      0xB7449C
#define PED_SLOT      0x7C4
#define OBJ_SLOT      0x19C               /* CCutsceneObject-sized */
#define TYPE_PED      3
#define TYPE_OBJECT   4

#define ENT_MATRIX    0x14
#define ENT_RWOBJECT  0x18
#define ENT_FLAGS     0x1C                /* bit 7: visible */
#define ENT_TYPE      0x36                /* & 7 */
#define PED_IN_CAR    0x46D               /* bit 0 */
#define PED_HEALTH    0x540
#define PED_SLOT_ACTIVE 0x718
#define OBJ_HEALTH    0x154
#define MI_RWOBJECT   0x1C
#define FRAME_MODELLING 0x10              /* RwMatrix: right, up, at, pos, 16 bytes each */
#define ATOMIC_RENDER 0x48

#define MODEL_INFOS   (*(uint8_t ***)0x403DA7)    /* SA-MP R5 moves the array */
#define MODEL_COUNT   (*(int32_t *)0x407106 < 10000 ? 20000 : *(int32_t *)0x407106)  /* as cleoplus.c reads it */

typedef struct { float x, y, z; } V3;
typedef void *(__cdecl *CreateFn)(void);
typedef void *(__cdecl *ObjFn)(void *);
typedef void *(__cdecl *SetFrameFn)(void *, void *);
typedef void *(__cdecl *TransformFn)(V3 *, const V3 *, int, const void *);
typedef void *(__cdecl *RotateFn)(void *, const V3 *, float, int);
typedef void *(__cdecl *ScaleFn)(void *, const V3 *, int);
typedef int (__cdecl *IndexFn)(void *, int);
typedef void (THISCALL *RefFn)(void *);
typedef void *(THISCALL *InstanceFn)(void *);
typedef int (THISCALL *RwTypeFn)(void *);

#define RwFrameCreate                 ((CreateFn)0x7F0410)
#define RwFrameDestroy                ((ObjFn)0x7F05A0)
#define RwFrameUpdateObjects          ((ObjFn)0x7F0910)
#define RwFrameRotate                 ((RotateFn)0x7F1010)
#define RwFrameScale                  ((ScaleFn)0x7F0ED0)
#define RwV3dTransformPoints          ((TransformFn)0x7EDD90)
#define RpAtomicClone                 ((ObjFn)0x749E60)
#define RpAtomicDestroy               ((ObjFn)0x749DC0)
#define RpAtomicSetFrame              ((SetFrameFn)0x74BF20)
#define RpClumpDestroy                ((ObjFn)0x74A310)
#define RpClumpRender                 ((ObjFn)0x749B20)
#define GetAnimHierarchyFromSkinClump ((ObjFn)0x734A40)
#define RpHAnimIDGetIndex             ((IndexFn)0x7C51A0)
#define ModelAddRef                   ((RefFn)0x4C4BA0)
#define ModelRemoveRef                ((RefFn)0x4C4BB0)
#define AXES                          ((const V3 *)0x8D2E00)       /* X, Y, Z */
#define VT_RW_MODEL_TYPE              9
#define VT_CREATE_INSTANCE            11
#define RP_ATOMIC                     1
#define COMBINE_PRECONCAT             1

typedef struct {
    int used, owner_type;
    int32_t owner;                  /* the owner's pool handle */
    int32_t special;                /* a special model it holds, or 0 */
    uint16_t gen;
    void *clump, *frame, *atomic;
    int model, bone;
    V3 offset, rot, scale;
    float dist[4];
    uint8_t visible, hide_dead, hide_weapon, hide_car;
} RObj;

static RObj objs[MAX_RENDER];
static int high;                    /* highest slot used + 1 */

static void *pool_at(uint32_t pool_ptr, int slot, int32_t handle)
{
    uint8_t *pool = *(uint8_t **)(uintptr_t)pool_ptr;
    int i = handle >> 8;
    if (!pool || handle < 0 || i >= AT(pool, 8, int32_t) || AT(pool, 4, uint8_t *)[i] != (uint8_t)handle)
        return NULL;
    return AT(pool, 0, uint8_t *) + i * slot;
}

static int32_t pool_handle(uint32_t pool_ptr, int slot, uint8_t *e)
{
    uint8_t *pool = *(uint8_t **)(uintptr_t)pool_ptr, *base;
    int i;
    if (!pool || e < (base = AT(pool, 0, uint8_t *)))
        return -1;
    i = (int)((e - base) / slot);
    if (i >= AT(pool, 8, int32_t) || (AT(pool, 4, uint8_t *)[i] & 0x80))
        return -1;
    return i << 8 | AT(pool, 4, uint8_t *)[i];
}

static void *owner_of(const RObj *r)
{
    return r->owner_type == TYPE_PED ? pool_at(PED_POOL, PED_SLOT, r->owner) : pool_at(OBJ_POOL, OBJ_SLOT, r->owner);
}

static void release(RObj *r)
{
    uint8_t *mi = r->model >= 0 && r->model < MODEL_COUNT ? MODEL_INFOS[r->model] : NULL;
    if (mi)
        ModelRemoveRef(mi);         /* CLEO+ meant to, but never does */
    if (r->special)
        cleospecial_release(r->special);
    if (r->clump)
        RpClumpDestroy(r->clump);
    if (r->atomic)
        RpAtomicDestroy(r->atomic);
    if (r->frame)
        RwFrameDestroy(r->frame);
    r->used = 0, r->special = 0;
    r->clump = r->frame = r->atomic = NULL;
    while (high > 0 && !objs[high - 1].used)
        high--;
}

static void draw(RObj *r, const void *matrix)
{
    void *clump = r->special ? cleospecial_clump(r->special) : r->clump;
    uint8_t *frame = clump ? AT(clump, 4, uint8_t *) : r->frame;    /* RwObject::parent */
    float *m;
    V3 p = r->offset;
    if (!frame)
        return;
    m = (float *)(frame + FRAME_MODELLING);
    memcpy(m, matrix, 64);
    RwV3dTransformPoints(&p, &p, 1, matrix);
    m[12] = p.x, m[13] = p.y, m[14] = p.z;
    if (r->rot.x != 0.0f || r->rot.y != 0.0f || r->rot.z != 0.0f) {
        RwFrameRotate(frame, &AXES[0], r->rot.x, COMBINE_PRECONCAT);
        RwFrameRotate(frame, &AXES[1], r->rot.y, COMBINE_PRECONCAT);
        RwFrameRotate(frame, &AXES[2], r->rot.z, COMBINE_PRECONCAT);
    }
    if (r->scale.x != 1.0f || r->scale.y != 1.0f || r->scale.z != 1.0f)
        RwFrameScale(frame, &r->scale, COMBINE_PRECONCAT);
    /* the fields CLEO+ writes: at.x, at.z, pos.x, pos.y */
    if (r->dist[0] != 0.0f) m[8] = r->dist[0];
    if (r->dist[1] != 0.0f) m[10] = r->dist[1];
    if (r->dist[2] != 0.0f) m[12] = r->dist[2];
    if (r->dist[3] != 0.0f) m[13] = r->dist[3];
    RwFrameUpdateObjects(frame);
    if (clump)
        RpClumpRender(clump);
    else if (r->atomic)
        AT(r->atomic, ATOMIC_RENDER, ObjFn)(r->atomic);
}

static void __cdecl draw_on_ped(uint8_t *ped)
{
    void *hier;
    int32_t h;
    int i, k;
    if (!high || !(ped[ENT_FLAGS] & 0x80) || !AT(ped, ENT_RWOBJECT, void *)
        || (h = pool_handle(PED_POOL, PED_SLOT, ped)) < 0)
        return;
    hier = NULL;
    for (i = 0; i < high; i++) {
        RObj *r = &objs[i];
        if (!r->used || r->owner_type != TYPE_PED || r->owner != h || !r->visible)
            continue;
        if ((r->hide_car && (ped[PED_IN_CAR] & 1)) || (r->hide_dead && AT(ped, PED_HEALTH, float) <= 0.0f)
            || (r->hide_weapon && ped[PED_SLOT_ACTIVE] > 0))
            continue;
        if (!hier && !(hier = GetAnimHierarchyFromSkinClump(AT(ped, ENT_RWOBJECT, void *))))
            return;
        if ((k = RpHAnimIDGetIndex(hier, r->bone)) < 0 || k >= AT(hier, 4, int32_t))
            continue;       /* CLEO+ reads before the matrices for a bone the model lacks */
        draw(r, AT(hier, 8, uint8_t *) + k * 64);
    }
}

static void __cdecl draw_on_entity(uint8_t *e)
{
    void *matrix;
    int32_t h;
    int i;
    if (!high || (e[ENT_TYPE] & 7) != TYPE_OBJECT || !(matrix = AT(e, ENT_MATRIX, void *))
        || (h = pool_handle(OBJ_POOL, OBJ_SLOT, e)) < 0)
        return;
    for (i = 0; i < high; i++) {
        RObj *r = &objs[i];
        if (r->used && r->owner_type == TYPE_OBJECT && r->owner == h && r->visible
            && !(r->hide_dead && AT(e, OBJ_HEALTH, float) <= 0.0f))
            draw(r, matrix);
    }
}

static uint8_t *emit_call(uint8_t *t, uint32_t to)
{
    *t++ = 0xE8;
    *(int32_t *)t = (int32_t)(to - (uint32_t)(uintptr_t)(t + 4));
    return t + 4;
}

/* Points the call at site to code; returns what it called, 0 if it isn't a call. */
static uint32_t redirect(uint32_t site, uint8_t *code)
{
    uint8_t *at = (uint8_t *)(uintptr_t)site, c[5] = { 0xE8 };
    uint32_t old;
    if (at[0] != 0xE8)
        return 0;
    old = site + 5 + *(int32_t *)(at + 1);
    *(int32_t *)(c + 1) = (int32_t)(code - (at + 5));
    return ms_patch(at, c, 5) ? old : 0;
}

/* Another mod's redirect at a site stays in the chain: the stubs call or
 * jump on to whatever the site called. */
static int install(void)
{
    static const uint32_t ped_sites[2] = { 0x5E77FC, 0x5E780A };
    static int tried, ok;
    uint8_t *code, *t;
    int i;
    if (tried)
        return ok;
    tried = 1;
    if (!(code = t = VirtualAlloc(NULL, 256, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)))
        return 0;
    for (i = 0; i < 2; i++) {
        uint8_t *site = (uint8_t *)(uintptr_t)ped_sites[i], *stub = t;
        if (site[0] != 0xE8) {
            ms_log("cleoplus: %08X is not a call; render objects are not drawn on some peds", ped_sites[i]);
            continue;
        }
        *t++ = 0x51;                                            /* push ecx: the ped */
        t = emit_call(t, ped_sites[i] + 5 + *(int32_t *)(site + 1));
        t = emit_call(t, (uint32_t)(uintptr_t)(void *)draw_on_ped);
        *t++ = 0x83; *t++ = 0xC4; *t++ = 0x04;                  /* add esp, 4 */
        *t++ = 0xC3;
        if (redirect(ped_sites[i], stub))
            ok = 1;
    }
    {
        uint8_t *site = (uint8_t *)0x5343B2, *stub = t;
        if (site[0] == 0xE8) {
            *t++ = 0x51; *t++ = 0x51;                           /* push ecx twice: kept, and the entity */
            t = emit_call(t, (uint32_t)(uintptr_t)(void *)draw_on_entity);
            *t++ = 0x83; *t++ = 0xC4; *t++ = 0x04;
            *t++ = 0x59;                                        /* pop ecx */
            *t++ = 0xE9;
            *(int32_t *)t = (int32_t)(0x5343B2 + 5 + *(int32_t *)(site + 1) - (uint32_t)(uintptr_t)(t + 4));
            t += 4;
            if (redirect(0x5343B2, stub))
                ok = 1;
        } else {
            ms_log("cleoplus: 005343B2 is not a call; render objects are not drawn on objects");
        }
    }
    return ok;
}

static RObj *robj_of(int32_t handle)
{
    int i = (handle & 0xFFFF) - 1;
    if (i < 0 || i >= MAX_RENDER || !objs[i].used || objs[i].gen != (uint16_t)((uint32_t)handle >> 16))
        return NULL;
    return &objs[i];
}

/* A model id, or a special model's handle when special is set. */
static int32_t create(int type, int32_t owner, int model, int special, int bone, const float *pr)
{
    static uint16_t gen;
    uint8_t *mi = NULL;
    void *src = NULL;
    RObj *r;
    int i;
    for (i = 0; i < MAX_RENDER && objs[i].used; i++)
        ;
    if (i == MAX_RENDER || !(special ? cleospecial_clump(model) != NULL
                                     : model >= 0 && model < MODEL_COUNT && (mi = MODEL_INFOS[model])
                                       && (src = AT(mi, MI_RWOBJECT, void *))) || !install())
        return 0;
    if (type == TYPE_PED ? !pool_at(PED_POOL, PED_SLOT, owner) : !pool_at(OBJ_POOL, OBJ_SLOT, owner))
        return 0;
    r = &objs[i];
    memset(r, 0, sizeof *r);
    if (special) {
        cleospecial_hold(model);
        r->special = model;
        model = -1;
    } else if (((RwTypeFn)(*(void ***)mi)[VT_RW_MODEL_TYPE])(mi) == RP_ATOMIC) {
        if (!(r->frame = RwFrameCreate()))
            return 0;
        if (!(r->atomic = RpAtomicClone(src))) {
            RwFrameDestroy(r->frame);
            return 0;
        }
        RpAtomicSetFrame(r->atomic, r->frame);
    } else if (!(r->clump = ((InstanceFn)(*(void ***)mi)[VT_CREATE_INSTANCE])(mi))) {
        return 0;
    }
    if (mi)
        ModelAddRef(mi);
    gen = gen == 0x7FFF ? 1 : gen + 1;
    r->used = 1, r->gen = gen;
    r->owner_type = type, r->owner = owner;
    r->model = model, r->bone = bone;
    r->offset.x = pr[0], r->offset.y = pr[1], r->offset.z = pr[2];
    r->rot.x = pr[3], r->rot.y = pr[4], r->rot.z = pr[5];
    r->scale.x = r->scale.y = r->scale.z = 1.0f;
    r->visible = 1;
    if (i >= high)
        high = i + 1;
    return (int32_t)gen << 16 | (i + 1);
}

/* Each frame: a render object goes with its owner, as in CLEO+. */
void cleorender_tick(void)
{
    int i;
    for (i = 0; i < high; i++)
        if (objs[i].used && !owner_of(&objs[i]))
            release(&objs[i]);
}

void cleorender_clear(void)
{
    int i;
    for (i = 0; i < high; i++)
        if (objs[i].used)
            release(&objs[i]);
    high = 0;
}

static float pf(int k) { return ScriptParams[k].f; }

/* 0E2E create_render_object_to_char_bone char model bone x y z rx ry rz -> handle */
int8_t __stdcall cleorender_0E2E(Script *s)
{
    float p[6];
    int k;
    script_collect(s, 9);
    for (k = 0; k < 6; k++)
        p[k] = pf(3 + k);
    ScriptParams[0].i = create(TYPE_PED, ScriptParams[0].i, ScriptParams[1].i, 0, ScriptParams[2].i, p);
    script_store(s, 1);
    return 0;
}

/* 0F03 create_render_object_to_object object model x y z rx ry rz -> handle */
int8_t __stdcall cleorender_0F03(Script *s)
{
    float p[6];
    int k;
    script_collect(s, 8);
    for (k = 0; k < 6; k++)
        p[k] = pf(2 + k);
    ScriptParams[0].i = create(TYPE_OBJECT, ScriptParams[0].i, ScriptParams[1].i, 0, -1, p);
    script_store(s, 1);
    return 0;
}

/* 0F02 create_render_object_to_char_bone_from_special char specialModel bone x y z rx ry rz -> handle */
int8_t __stdcall cleorender_0F02(Script *s)
{
    float p[6];
    int k;
    script_collect(s, 9);
    for (k = 0; k < 6; k++)
        p[k] = pf(3 + k);
    ScriptParams[0].i = create(TYPE_PED, ScriptParams[0].i, ScriptParams[1].i, 1, ScriptParams[2].i, p);
    script_store(s, 1);
    return 0;
}

/* 0F04 create_render_object_to_object_from_special object specialModel x y z rx ry rz -> handle */
int8_t __stdcall cleorender_0F04(Script *s)
{
    float p[6];
    int k;
    script_collect(s, 8);
    for (k = 0; k < 6; k++)
        p[k] = pf(2 + k);
    ScriptParams[0].i = create(TYPE_OBJECT, ScriptParams[0].i, ScriptParams[1].i, 1, -1, p);
    script_store(s, 1);
    return 0;
}

/* 0E2F delete_render_object handle */
int8_t __stdcall cleorender_0E2F(Script *s)
{
    RObj *r = robj_of(script_int(s));
    if (r)
        release(r);
    return 0;
}

/* 0E30 set_render_object_auto_hide handle dead weapon car */
int8_t __stdcall cleorender_0E30(Script *s)
{
    RObj *r;
    script_collect(s, 4);
    if ((r = robj_of(ScriptParams[0].i))) {
        r->hide_dead = ScriptParams[1].i != 0;
        r->hide_weapon = ScriptParams[2].i != 0;
        r->hide_car = ScriptParams[3].i != 0;
    }
    return 0;
}

/* 0E31 set_render_object_visible handle visible */
int8_t __stdcall cleorender_0E31(Script *s)
{
    RObj *r;
    script_collect(s, 2);
    if ((r = robj_of(ScriptParams[0].i)))
        r->visible = ScriptParams[1].i != 0;
    return 0;
}

static void set_v3(Script *s, int which)
{
    RObj *r;
    script_collect(s, 4);
    if ((r = robj_of(ScriptParams[0].i))) {
        V3 *v = which == 0 ? &r->offset : which == 1 ? &r->rot : &r->scale;
        v->x = pf(1), v->y = pf(2), v->z = pf(3);
    }
}

/* 0E35 set_render_object_position, 0E36 _rotation, 0E37 _scale: handle x y z */
int8_t __stdcall cleorender_0E35(Script *s) { set_v3(s, 0); return 0; }
int8_t __stdcall cleorender_0E36(Script *s) { set_v3(s, 1); return 0; }
int8_t __stdcall cleorender_0E37(Script *s) { set_v3(s, 2); return 0; }

/* 0E3A set_render_object_distortion handle a b c d */
int8_t __stdcall cleorender_0E3A(Script *s)
{
    RObj *r;
    int k;
    script_collect(s, 5);
    if ((r = robj_of(ScriptParams[0].i)))
        for (k = 0; k < 4; k++)
            r->dist[k] = pf(1 + k);
    return 0;
}
