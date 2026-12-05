/* moonsamp's CLEO+ (src/cleoplus.c) under Wine, through moonsamp_run as
 * lib/cleoplus.lua calls it, with gta_sa.exe mapped (see run.sh). Peds,
 * cars and objects are fake ones in fake pools; what calls into the game
 * (tasks, streaming, object creation, the camera's matrix) is left to the
 * in-game test. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

typedef int (__cdecl *RunFn)(int, const char *, const int32_t *, int, int32_t *);

static int failed, passed;
static void check(int ok, const char *what)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (ok) passed++; else failed++;
}

static RunFn run_op;
static int32_t in[32], out[16];
static int cond;

static int32_t fi(float f) { int32_t i; memcpy(&i, &f, 4); return i; }
static float fo(int k) { float f; memcpy(&f, &out[k], 4); return f; }
static int32_t ptr(const void *p) { return (int32_t)(uintptr_t)p; }
static int close_to(float a, float b) { return fabsf(a - b) < 0.001f; }

static void op(int code, const char *types, int nout)
{
    memset(out, 0x55, sizeof out);
    cond = run_op(code, types, in, nout, out);
}

#define AT(p, off, T) (*(T *)((uint8_t *)(p) + (off)))

/* Fake CTasks: the vtable's GetSubTask (+8) and GetTaskType (+0x10). */
typedef struct FakeTask { void **vt; struct FakeTask *sub; int id; void *target[4]; } FakeTask;
static void *__attribute__((thiscall)) task_sub(FakeTask *t) { return t->sub; }
static int __attribute__((thiscall)) task_type(FakeTask *t) { return t->id; }
static void *task_vt[8] = { 0, 0, (void *)task_sub, 0, (void *)task_type };

static uint8_t peds[2 * 0x7C4], cars[2 * 0xA18], objs[2 * 0x19C];
static uint8_t ped_flags[2] = { 0x80, 0x01 }, car_flags[2] = { 0x80, 0x02 }, obj_flags[2] = { 0x80, 0x03 };
static struct { void *objects; uint8_t *flags; int size, first_free; }
    ped_pool = { peds, ped_flags, 2, 0 }, car_pool = { cars, car_flags, 2, 0 }, obj_pool = { objs, obj_flags, 2, 0 };
#define PED   (peds + 0x7C4)
#define CAR   (cars + 0xA18)
#define OBJ   (objs + 0x19C)   /* the pool holds CCutsceneObject-sized slots */
#define PED_H (1 << 8 | 0x01)
#define CAR_H (1 << 8 | 0x02)
#define OBJ_H (1 << 8 | 0x03)

/* Stands in for CWeapon::DoBulletImpact behind a redirected call. */
typedef void (__attribute__((thiscall)) *ImpactFn)(void *, void *, void *, void *, void *, void *, int);
static void *impact_self, *impact_victim;
static int impact_inc = -1;
static void __attribute__((thiscall)) fake_impact(void *self, void *owner, void *victim, void *start, void *end, void *cp, int inc)
{
    (void)owner; (void)start; (void)end; (void)cp;
    impact_self = self; impact_victim = victim; impact_inc = inc;
}

static uint32_t call_target(uint32_t site) { return site + 5 + *(int32_t *)(uintptr_t)(site + 1); }

/* A stand-in RenderWare engine and CFont::PrintString for the draw events. */
typedef struct { float x, y, z, rhw; uint32_t color; float u, v; } Vert;
static struct { int prim, n; Vert v0; } prims[16];
static int num_prims, rs[32], empty_at = -1, num_printed;
static char printed[64];
static float printed_x, printed_y;
static int __cdecl rw_state(int which, void *value) { if (which >= 0 && which < 32) rs[which] = (int)(intptr_t)value; return 1; }
static int __cdecl rw_im2d(int prim, Vert *v, int n)
{
    if (num_prims < 16) { prims[num_prims].prim = prim; prims[num_prims].n = n; prims[num_prims].v0 = v[0]; }
    num_prims++;
    return 1;
}
static int __cdecl rw_any(void) { return 1; }
static void __cdecl fake_empty(void) { empty_at = num_prims; }
static void __cdecl fake_print(float x, float y, const char *text)
{
    printed_x = x, printed_y = y;
    lstrcpynA(printed, text, sizeof printed);
    num_printed++;
}

/* Stand-ins for the RenderWare and model calls the render objects make. */
#define TC __attribute__((thiscall))
static float frames[4][20], clump_frame[20], bone_mats[3][16], rotate_angle[8], scale_by[3];
static uint8_t fake_atomic[0x60], fake_clump[0x40], fake_hier[0x20], fake_atomic_mi[0x40], fake_empty_mi[0x40], fake_clump_mi[0x40];
static void *atomic_frame, *updated, *rotate_axis[8], *rendered_entity, *effects_entity;
static int num_frames, num_rendered, num_rotates, num_scales, num_clumps, refs, instances;
static int frame_destroys, atomic_destroys, clump_destroys;
static void *__cdecl rw_frame_create(void) { return frames[num_frames++ & 3]; }
static int __cdecl rw_count_frame_destroy(void *f) { (void)f; frame_destroys++; return 1; }
static void *__cdecl rw_frame_update(void *f) { updated = f; return f; }
static void *__cdecl rw_frame_rotate(void *f, void *axis, float angle, int how)
{
    (void)how;
    if (num_rotates < 8) { rotate_axis[num_rotates] = axis; rotate_angle[num_rotates] = angle; }
    num_rotates++;
    return f;
}
static void *__cdecl rw_frame_scale(void *f, const float *v, int how) { (void)how; memcpy(scale_by, v, 12); num_scales++; return f; }
static void *__cdecl rw_transform(float *o, const float *p, int n, const float *m)
{
    float x = p[0], y = p[1], z = p[2];
    (void)n;
    o[0] = x * m[0] + y * m[4] + z * m[8] + m[12];
    o[1] = x * m[1] + y * m[5] + z * m[9] + m[13];
    o[2] = x * m[2] + y * m[6] + z * m[10] + m[14];
    return o;
}
static void *__cdecl atomic_render(void *a) { num_rendered++; return a; }
static void *__cdecl rw_atomic_clone(void *a) { (void)a; AT(fake_atomic, 0x48, void *) = (void *)atomic_render; return fake_atomic; }
static int __cdecl rw_count_atomic_destroy(void *a) { (void)a; atomic_destroys++; return 1; }
static void *__cdecl rw_atomic_set_frame(void *a, void *f) { atomic_frame = f; return a; }
static int __cdecl rw_count_clump_destroy(void *c) { (void)c; clump_destroys++; return 1; }
static void *__cdecl rw_clump_render(void *c) { num_clumps++; return c; }
static void *__cdecl rw_hierarchy(void *c) { (void)c; return fake_hier; }
static int __cdecl rw_bone_index(void *h, int id) { (void)h; return id == 2 ? 1 : id == 9 ? 7 : -1; }
static void TC mi_add_ref(void *mi) { (void)mi; refs++; }
static void TC mi_remove_ref(void *mi) { (void)mi; refs--; }
static void TC entity_render(void *e) { rendered_entity = e; }
static void TC entity_effects(void *e) { effects_entity = e; }
static int TC rw_type_atomic(void *mi) { (void)mi; return 1; }
static int TC rw_type_clump(void *mi) { (void)mi; return 2; }
static void *TC clump_instance(void *mi) { (void)mi; instances++; return fake_clump; }
static void *atomic_mi_vt[12] = { [4] = (void *)rw_type_atomic, [9] = (void *)rw_type_atomic };
static void *clump_mi_vt[12] = { [9] = (void *)rw_type_clump, [11] = (void *)clump_instance };

/* Stand-ins for the TXD store, RW streams and streaming the special models use. */
static uint8_t txd_defs[4 * 0x0C], txd_flags[4] = { 0x80, 0x80, 0x80, 0x80 };
static struct { void *objects; uint8_t *flags; int size, first_free; } txd_pool = { txd_defs, txd_flags, 4, 0 };
static char txd_named[32], txd_loaded_from[32], stream_name[32];
static int txd_loads, txd_current = -1, txd_pushed, txd_removed = -1, streams_closed, requested_id = -1, requested_flags;
static int col_set, unrequired = -1, removed_model = -1, resources_added, special_reads;
static char requested_name[32];
static uint8_t special_clump[0x40], fake_ped_mi[0x44], fake_template_mi[0x44];
static float special_frame[20];
static int __cdecl fake_find_txd(const char *name) { return txd_named[0] && !lstrcmpA(name, txd_named) ? 2 : -1; }
static int __cdecl fake_add_txd(const char *name) { lstrcpynA(txd_named, name, 32); txd_flags[2] = 0x01; return 2; }
static int __cdecl fake_load_txd(int i, const char *file)
{
    lstrcpynA(txd_loaded_from, file, 32);
    txd_loads++;
    AT(txd_defs, i * 0x0C, void *) = (void *)0x5000;
    return 1;
}
static void __cdecl fake_txd_add_ref(int i) { AT(txd_defs, i * 0x0C + 4, int16_t)++; }
static void __cdecl fake_txd_unref(int i) { AT(txd_defs, i * 0x0C + 4, int16_t)--; }
static void __cdecl fake_remove_txd(int i) { txd_removed = i; AT(txd_defs, i * 0x0C, void *) = NULL; }
static void __cdecl fake_push_txd(void) { txd_pushed++; }
static void __cdecl fake_pop_txd(void) { txd_pushed--; txd_current = -1; }
static void __cdecl fake_set_txd(int i) { txd_current = txd_pushed ? i : -100; }
static void *__cdecl fake_stream_open(int type, int access, const char *name)
{
    lstrcpynA(stream_name, name, 32);
    return type == 2 && access == 1 && !strstr(name, "missing") ? (void *)0x6000 : NULL;
}
static int __cdecl fake_stream_close(void *st, void *d) { (void)st; (void)d; streams_closed++; return 1; }
static int __cdecl fake_find_chunk(void *st, uint32_t type, void *a, void *b) { (void)st; (void)a; (void)b; return type == 0x10; }
static void *__cdecl fake_clump_read(void *st)
{
    (void)st;
    special_reads++;
    AT(special_clump, 4, void *) = special_frame;
    return txd_current == 2 ? special_clump : NULL;     /* textures bind to the special TXD */
}
static void *__cdecl fake_first_atomic(void *c) { (void)c; return (void *)0x7000; }
static void *__cdecl fake_add_ped(int id) { (*(void ***)0x403DA7)[id] = fake_ped_mi; return fake_ped_mi; }
static void TC fake_set_col(void *mi, void *col, int owns) { col_set = mi == fake_ped_mi && col == (void *)0x968DF0 && !owns; }
/* A store of SA-MP's: 319 ped models in its image, and the code that sets it up. */
static uint8_t samp_store[0x44] __attribute__((aligned(4)));
static void *samp_store_vt[8];
static struct __attribute__((packed)) {
    uint8_t cmp[2]; void *end; uint8_t rep[6]; uint8_t mov[6]; void *base;
} samp_store_setup __attribute__((used)) = { {0x81, 0xFA}, samp_store + 4 + 319 * 0x44, {0}, {0xC7, 0x05, 0xAD, 0x67, 0x4C, 0x00}, samp_store };
static void TC samp_store_init(void *mi) { (void)mi; }
static void __cdecl fake_request_special(int id, const char *name, int flags)
{
    requested_id = id, requested_flags = flags;
    lstrcpynA(requested_name, name, 32);
}
static void __cdecl fake_unrequire(int id) { unrequired = id; }
static void __cdecl fake_remove_model(int id) { removed_model = id; }
static void TC fake_add_resource(void *rm, int id, int type, void *s) { (void)rm; (void)id; (void)type; (void)s; resources_added++; }
static int TC rw_type_ped(void *mi) { (void)mi; return 0x5A5A0007; }   /* the game sets al only */
static void *ped_mi_vt[12] = { [4] = (void *)rw_type_ped };
static void *TC fake_find_item(void *dir, const char *name, uint32_t *off, uint32_t *size)
{
    (void)dir;
    *off = 1, *size = 1;
    return lstrcmpiA(name, "wmyst") && lstrcmpiA(name, "sweet") ? NULL : (void *)0x8000;
}

/* Script sprites, FX and the second player. */
static float fx_pos[3], fx_vel[3], fx_mult[7], fx_light;
static void *fx_self;
static int fx_adds;
static int __cdecl fake_thing_index(int ref, int type) { return ref == 0x10005 && type == 1 ? 5 : -1; }
static void TC fake_add_particle(void *self, const float *pos, const float *vel, float t, const float *mult,
                                 float rotz, float light, float limit, int local)
{
    (void)t; (void)rotz; (void)limit; (void)local;
    fx_self = self, fx_light = light, fx_adds++;
    memcpy(fx_pos, pos, 12), memcpy(fx_vel, vel, 12), memcpy(fx_mult, mult, 28);
}
static void *TC fake_find_fx(void *mgr, const char *name) { (void)mgr; return lstrcmpA(name, "explosion_large") ? NULL : (void *)0x1; }

static uint8_t coop_intel[0x100], coop_tasks[2][0x20];
static void *coop_alloc, *coop_initial, *coop_secondary, *coop_task0;
static int coop_cams, coop_restores, coop_flushed, coop_reinit, coop_destroyed, coop_tasks_made;
static void TC fake_alloc_data(void *d) { coop_alloc = d; }
static void TC fake_player_initial(void *ped, int group) { (void)group; coop_initial = ped; }
static void TC fake_clear_target(void *ped) { (void)ped; }
static int __cdecl fake_block_index(const char *name) { return lstrcmpA(name, "playidles") ? -1 : 42; }
static void TC fake_coop_cam(void *cam) { (void)cam; coop_cams++; }
static void TC fake_jump_cut(void *cam) { (void)cam; coop_restores++; }
static void TC fake_flush(void *in) { coop_flushed = in == coop_intel; }
static void TC fake_intel_init(void *in, void *ped) { coop_reinit = in == coop_intel && ped == PED; }
static void *__cdecl fake_task_new(size_t n) { (void)n; return coop_tasks[coop_tasks_made++ & 1]; }
static void *TC fake_facial(void *t) { return t; }
static void *TC fake_stand_still(void *t, int time, int looped, int idle, float blend) { (void)time; (void)looped; (void)idle; (void)blend; return t; }
static void TC fake_set_secondary(void *tm, void *t, int slot) { coop_secondary = tm == coop_intel + 4 && slot == 3 ? t : NULL; }
static void TC fake_set_task(void *tm, void *t, int slot, int force) { coop_task0 = tm == coop_intel + 4 && slot == 0 && force ? t : NULL; }
static void TC fake_player_destroy(void *info) { coop_destroyed = info == (void *)0xB7CF28; }

static void write_code(uint32_t at, const void *bytes, size_t n)
{
    DWORD old;
    VirtualProtect((void *)(uintptr_t)at, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy((void *)(uintptr_t)at, bytes, n);
    VirtualProtect((void *)(uintptr_t)at, n, old, &old);
}

static void jump_to(uint32_t at, void *fn)
{
    uint8_t j[5] = { 0xE9 };
    *(int32_t *)(j + 1) = (int32_t)((uint8_t *)fn - (uint8_t *)(uintptr_t)(at + 5));
    write_code(at, j, 5);
}

__declspec(dllexport) int run(void)
{
    HMODULE m;
    static uint8_t handling[0xE0], stats[0x40], matrix[0x48];
    setvbuf(stdout, NULL, _IONBF, 0);
    m = LoadLibraryA("moonsamp.asi");
    check(m != NULL, "moonsamp.asi loads");
    if (!m)
        return 1;
    run_op = (RunFn)(void *)GetProcAddress(m, "moonsamp_run");
    check(run_op != NULL, "it exports moonsamp_run");
    if (!run_op)
        return 1;
    *(void **)0xB74490 = &ped_pool;
    *(void **)0xB74494 = &car_pool;
    *(void **)0xB7449C = &obj_pool;

    /* ---- cars ---- */
    in[0] = CAR_H; in[1] = 1;
    op(0x0E61, "ii", 0);
    check(AT(CAR, 0x45C, uint16_t) == 0xFFFF, "0E61 alarm on: 0xFFFF");
    in[0] = CAR_H;
    op(0x0E00, "i", 1);
    check(out[0] == 1, "0E00 reads it back as 1");
    in[0] = CAR_H; in[1] = 2;
    op(0x0E61, "ii", 0);
    in[0] = CAR_H;
    op(0x0E00, "i", 1);
    check(AT(CAR, 0x45C, uint16_t) == 0xFFFE && out[0] == 2, "0E61 / 0E00 mode 2: 0xFFFE");
    in[0] = 0x7FFF;
    op(0x0E00, "i", 1);
    check(out[0] == -1, "0E00 of a bad handle is -1");

    in[0] = CAR_H;
    op(0x0E08, "i", 0);
    check(!cond, "0E08 not a mission car");
    in[0] = CAR_H;
    op(0x0E09, "i", 0);
    in[0] = CAR_H;
    op(0x0E08, "i", 0);
    check(cond && CAR[0x4A4] == 2, "0E09 marks it, 0E08 sees it");

    AT(CAR, 0x4C8, void *) = CAR;
    in[0] = CAR_H;
    op(0x0E59, "i", 1);
    check(cond && out[0] == CAR_H, "0E59 trailer handle");
    in[0] = CAR_H;
    op(0x0E5A, "i", 1);
    check(!cond && out[0] == -1, "0E5A no tractor: -1");

    AT(CAR, 0xD8, float) = 12.5f;
    AT(CAR, 0xEC, float) = 1; AT(CAR, 0xF0, float) = 2; AT(CAR, 0xF4, float) = 3;
    in[0] = CAR_H;
    op(0x0E65, "i", 1);
    check(cond && close_to(fo(0), 12.5f), "0E65 collision intensity");
    in[0] = CAR_H;
    op(0x0E66, "i", 3);
    check(close_to(fo(0), 1) && close_to(fo(1), 2) && close_to(fo(2), 3), "0E66 collision coordinates");

    CAR[0x41] = 0;
    in[0] = CAR_H;
    op(0x0E93, "i", 0);
    check(cond, "0E93 not on a surface: in the air");
    CAR[0x41] = 2;
    in[0] = CAR_H;
    op(0x0E93, "i", 0);
    check(!cond, "0E93 on a solid surface: not");

    CAR[0x42] = 0x04 | 0x80 | 0x20;
    in[0] = CAR_H;
    op(0x0EAD, "i", 5);
    check(out[0] == 1 && out[1] == 0 && out[2] == 1 && out[3] == 0 && out[4] == 1,
          "0EAD proofs: bullet, fire, explosion, collision, melee");

    AT(CAR, 0x14, void *) = matrix;
    in[0] = CAR_H; in[1] = fi(5); in[2] = fi(6); in[3] = fi(7);
    op(0x0EB4, "ifff", 0);
    check(close_to(AT(matrix, 0x30, float), 5) && close_to(AT(matrix, 0x38, float), 7), "0EB4 writes the matrix position");
    in[0] = ptr(CAR);
    op(0x0EEE, "i", 3);
    check(close_to(fo(0), 5) && close_to(fo(1), 6) && close_to(fo(2), 7), "0EEE coordinates by pointer");

    AT(CAR, 0x20, uint16_t) = 4321;
    in[0] = CAR_H;
    op(0x0EC9, "i", 1);
    check(out[0] == 4321, "0EC9 random seed");

    *(uint32_t *)0xB7CB7C = 10000;
    AT(CAR, 0x4D0, uint32_t) = 0;
    in[0] = CAR_H; in[1] = 500;
    op(0x0ECD, "ii", 0);
    check(AT(CAR, 0x4D0, uint32_t) == 10500, "0ECD don't delete until now + 500");
    in[0] = CAR_H; in[1] = 100;
    op(0x0ECD, "ii", 0);
    check(AT(CAR, 0x4D0, uint32_t) == 10500, "0ECD never shortens it");

    AT(CAR, 0x4C0, float) = 1000;
    in[0] = CAR_H;
    op(0x0ECF, "i", 1);
    check(out[0] == -1, "0ECF alive: -1");
    AT(CAR, 0x4C0, float) = 0;
    AT(CAR, 0x4D8, uint32_t) = 9000;
    in[0] = CAR_H;
    op(0x0ECF, "i", 1);
    check(out[0] == 1000, "0ECF dead for 1000 ms");

    in[0] = CAR_H; in[1] = 1;
    op(0x0EF6, "ib", 0);
    in[0] = CAR_H;
    op(0x0EF5, "i", 0);
    check(cond && (CAR[0x42A] & 2), "0EF6 / 0EF5 owned by the player");
    in[0] = CAR_H; in[1] = 0;
    op(0x0EF6, "ib", 0);
    in[0] = CAR_H;
    op(0x0EF5, "i", 0);
    check(!cond, "0EF6 clears it");

    AT(CAR, 0x384, void *) = handling;
    handling[0xDE] = 7;
    handling[0xCD] = 8;
    AT(handling, 0xD8, int32_t) = 35000;
    in[0] = CAR_H;
    op(0x0EF9, "i", 1);
    check(out[0] == 7, "0EF9 handling anim group");
    in[0] = CAR_H;
    op(0x0EFB, "i", 0);
    check(cond, "0EFB convertible flag");
    in[0] = CAR_H;
    op(0x0EFC, "i", 1);
    check(out[0] == 35000, "0EFC monetary value");

    AT(CAR, 0x49C, float) = 0.75f;
    AT(CAR, 0x4A0, float) = 0.25f;
    in[0] = CAR_H;
    op(0x0EFD, "i", 2);
    check(close_to(fo(0), 0.75f) && close_to(fo(1), 0.25f), "0EFD pedals");

    CAR[0xBA] = 9;
    AT(CAR, 0x12C, float) = 0.5f;
    in[0] = CAR_H;
    op(0x0E90, "i", 1);
    check(out[0] == 9, "0E90 contact surface");
    in[0] = CAR_H;
    op(0x0E91, "i", 1);
    check(close_to(fo(0), 0.5f), "0E91 contact brightness");

    AT(CAR, 0x648 + 4 * 3, void *) = matrix;
    in[0] = CAR_H; in[1] = 3;
    op(0x0E82, "ii", 0);
    check(cond, "0E82 has car node 3");
    in[0] = CAR_H; in[1] = 4;
    op(0x0E82, "ii", 0);
    check(!cond, "0E82 not node 4");

    /* ---- chars ---- */
    AT(PED, 0x598, int32_t) = 7;
    AT(PED, 0x540, float) = 50;
    AT(PED, 0x544, float) = 200;
    in[0] = PED_H;
    op(0x0E5C, "i", 1);
    check(close_to(fo(0), 25), "0E5C health percent of a ped");
    AT(PED, 0x598, int32_t) = 0;
    *(uint8_t *)(0xB7CD98 + 0x14F) = 100;
    in[0] = PED_H;
    op(0x0E5C, "i", 1);
    check(close_to(fo(0), 50), "0E5C a player's max health comes from CPlayerInfo");

    PED[0x718] = 2;
    AT(PED, 0x5A0 + 2 * 0x1C + 4, int32_t) = 1;
    AT(PED, 0x5A0 + 2 * 0x1C + 8, int32_t) = 17;
    in[0] = PED_H;
    op(0x0E8B, "i", 1);
    check(out[0] == 1, "0E8B active weapon state");
    in[0] = PED_H;
    op(0x0E8C, "i", 1);
    check(out[0] == 17, "0E8C active weapon clip");

    in[0] = PED_H;
    op(0x0EAA, "i", 0);
    in[0] = PED_H;
    op(0x0EAB, "i", 1);
    check(out[0] == 51, "0EAA arrests, 0EAB reads ped state 51");

    in[0] = PED_H;
    op(0x0ECE, "i", 1);
    check(out[0] == -1, "0ECE alive: -1");
    AT(PED, 0x530, int32_t) = 55;
    AT(PED, 0x750, uint32_t) = 7000;
    in[0] = PED_H;
    op(0x0ECE, "i", 1);
    check(out[0] == 3000, "0ECE dead for 3000 ms");

    AT(PED, 0x59C, void *) = stats;
    AT(stats, 0, int32_t) = 12;
    stats[0x24] = 60;
    in[0] = PED_H;
    op(0x0EB1, "i", 1);
    check(out[0] == 12, "0EB1 ped stat id");
    in[0] = PED_H;
    op(0x0EFA, "i", 1);
    check(out[0] == 60, "0EFA fear");

    /* in a car the ped's own flags read as in the air: its car answers */
    PED[0x41] = 0;
    AT(PED, 0x58C, void *) = CAR;
    CAR[0x41] = 2;
    PED[0x46D] |= 1;
    in[0] = PED_H;
    op(0x0E92, "i", 0);
    check(!cond, "0E92 in a car on the ground: not in the air");
    PED[0x46D] &= ~1;
    in[0] = PED_H;
    op(0x0E92, "i", 0);
    check(cond, "0E92 on foot with no ground flags: in the air");
    AT(PED, 0x58C, void *) = NULL;

    in[0] = PED_H;
    op(0x0EA4, "i", 0);
    check(!cond, "0EA4 not on fire");
    AT(PED, 0x730, void *) = stats;
    in[0] = PED_H;
    op(0x0EA4, "i", 0);
    check(cond, "0EA4 on fire");

    in[0] = PED_H;
    op(0x0EAF, "i", 0);
    check(cond, "0EAF no player data: the weapon is shown");
    {
        static uint8_t pdata[0x40];
        AT(PED, 0x480, void *) = pdata;
        in[0] = PED_H;
        op(0x0EAF, "i", 0);
        check(!cond, "0EAF render weapon off");
        pdata[0x35] = 0x10;
        in[0] = PED_H;
        op(0x0EAF, "i", 0);
        check(cond, "0EAF render weapon on");
    }

    in[0] = PED_H;
    op(0x0E0B, "i", 0);
    in[0] = PED_H;
    op(0x0E0A, "i", 0);
    check(cond && AT(PED, 0x484, uint32_t) == 2, "0E0B / 0E0A mission char");

    /* ---- objects ---- */
    in[0] = OBJ_H;
    op(0x0E0C, "i", 0);
    check(!cond, "0E0C not a mission object");
    in[0] = OBJ_H;
    op(0x0E0D, "i", 0);
    in[0] = OBJ_H;
    op(0x0E0C, "i", 0);
    check(cond && OBJ[0x13C] == 6, "0E0D marks it mission 2 (6), 0E0C sees it");

    /* ---- the world ---- */
    in[0] = 9;
    op(0x0E05, "i", 0);
    op(0x0E04, "", 1);
    check(out[0] == 9 && *(int16_t *)0xC8131C == 9, "0E05 / 0E04 next weather");
    in[0] = fi(0.4f);
    op(0x0E07, "f", 0);
    op(0x0E06, "", 1);
    check(close_to(fo(0), 0.4f), "0E07 / 0E06 rain");
    *(uint16_t *)0xC81318 = 0xFFFF;
    op(0x0EB0, "", 1);
    check(out[0] == -1, "0EB0 no forced weather: -1");
    *(uint16_t *)0xC81318 = 4;
    op(0x0EB0, "", 1);
    check(out[0] == 4, "0EB0 forced weather 4");

    *(int32_t *)0xA476AC = 0x200;
    *(uint8_t *)(0xA49960 + 0x200) = 0;
    op(0x0E1D, "", 0);
    check(!cond, "0E1D not on a mission");
    in[0] = 1;
    op(0x0F16, "b", 0);
    op(0x0E1D, "", 0);
    check(cond, "0F16 sets it, 0E1D sees it");
    {
        /* script space moved, as a limit adjuster's MAINsegmentSize does */
        static uint8_t moved[0x400];
        uint32_t native = *(uint32_t *)0x5D5380, at = (uint32_t)(uintptr_t)moved;
        DWORD old;
        VirtualProtect((void *)0x5D5380, 4, PAGE_EXECUTE_READWRITE, &old);
        *(uint32_t *)0x5D5380 = at;
        moved[0x200] = 0;
        op(0x0E1D, "", 0);
        check(!cond, "0E1D reads the moved script space, not 0xA49960");
        in[0] = 1;
        op(0x0F16, "b", 0);
        check(moved[0x200] == 1 && *(uint8_t *)(0xA49960 + 0x200) == 1, "0F16 writes the moved one, not 0xA49960");
        *(uint32_t *)0x5D5380 = native;
    }

    *(uint8_t *)(0x969130 + 5) = 1;
    in[0] = 5;
    op(0x0E5D, "i", 0);
    check(cond, "0E5D cheat 5 active");
    in[0] = 500;
    op(0x0E5D, "i", 0);
    check(!cond, "0E5D out of range: no");

    AT(0xC17040, 4, int32_t) = 1600;
    AT(0xC17040, 8, int32_t) = 900;
    in[0] = fi(100); in[1] = fi(100);
    op(0x0E0F, "ff", 2);
    check(close_to(fo(0), 75) && close_to(fo(1), 93.3333f), "0E0F aspect ratio at 1600x900");

    *(float *)(0xB6F028 + 0xBFC) = 128;
    op(0x0EC7, "", 1);
    check(cond && close_to(fo(0), 128), "0EC7 fade alpha");

    /* ---- the camera ---- */
    *(uint8_t *)(0xB6F028 + 0x59) = 1;
    op(0x0F12, "", 2);
    check(out[0] == 0xB6F028 && out[1] == 0xB6F028 + 0x174 + 0x238, "0F12 TheCamera and the active CCam");
    in[0] = fi(90); in[1] = fi(-10);
    op(0x0F15, "ff", 0);
    op(0x0F14, "", 2);
    check(close_to(fo(0), 90) && close_to(fo(1), -10), "0F15 / 0F14 rotation input round trip");
    *(int16_t *)(0xB6F028 + 0x174 + 0x238 + 0x0C) = 4;
    op(0x0E64, "", 1);
    check(out[0] == 4, "0E64 active camera mode");

    /* ---- pickups ---- */
    {
        uint8_t *start = *(uint8_t **)0x48ADC3, *p = start + 5 * *(uint8_t *)0x4590E1;
        AT(p, 0x10, int16_t) = 80; AT(p, 0x12, int16_t) = -160; AT(p, 0x14, int16_t) = 24;
        AT(p, 0x18, int16_t) = 1239;
        AT(p, 0x1A, uint16_t) = 3;
        p[0x1C] = 2;
        in[0] = fi(10); in[1] = fi(-20); in[2] = fi(3); in[3] = 1;
        op(0x0E33, "fffb", 1);
        check(cond && out[0] == (5 | 3 << 16), "0E33 the pickup at a coordinate");
        in[0] = 5 | 3 << 16;
        op(0x0E34, "i", 1);
        check(cond && out[0] == 1239, "0E34 its model");
        in[0] = 5 | 3 << 16;
        op(0x0E39, "i", 1);
        check(out[0] == 2, "0E39 its type");
        in[0] = 5 | 3 << 16;
        op(0x0E38, "i", 1);
        check(cond && out[0] == ptr(p), "0E38 its pointer");
        in[0] = 5 | 4 << 16;
        op(0x0E34, "i", 1);
        check(!cond && out[0] == -1, "0E34 a stale handle: -1");
    }

    /* ---- random numbers: MSVC rand() after srand(1) gives 41, 18467 ---- */
    in[0] = 1; in[1] = 0; in[2] = 100;
    op(0x0EBC, "iii", 1);
    check(out[0] == 41, "0EBC seed 1 in [0, 100): 41, as CLEO+");
    in[0] = 1; in[1] = 0; in[2] = 100;
    op(0x0EBC, "iii", 1);
    check(out[0] == 41, "0EBC the same seed gives the same number");
    in[0] = 1; in[1] = fi(0); in[2] = fi(1);
    op(0x0EBD, "iff", 1);
    check(close_to(fo(0), 41 / 32767.0f), "0EBD seed 1 in [0, 1)");

    /* ---- quats: NewOpcodes' scratch quat 1 ---- */
    in[0] = 1; in[1] = fi(0); in[2] = fi(1); in[3] = fi(0);
    op(0x0EB3, "ifff", 0);
    in[0] = 1;
    op(0x0D29, "i", 4);
    check(close_to(fo(0) * fo(0) + fo(1) * fo(1) + fo(2) * fo(2) + fo(3) * fo(3), 1), "0EB3 a unit quat, read with NewOpcodes' 0D29");

    /* ---- colpoints, by pointer ---- */
    {
        static float col[11] = { 1.5f, -2.5f, 3.5f };
        in[0] = ptr(col);
        op(0x0EE1, "i", 3);
        check(close_to(fo(0), 1.5f) && close_to(fo(1), -2.5f) && close_to(fo(2), 3.5f), "0EE1 colpoint coordinates by pointer");
    }

    /* ---- AI flags, from fake task trees ---- */
    {
        static uint8_t intel[0x40];
        static FakeTask gun = { task_vt, NULL, 1031 }, kill = { task_vt, NULL, 1000 }, anim = { task_vt, NULL, 401 };
        kill.target[1] = PED;      /* kill ped on foot: its target at +16 */
        PED[0x36] = 3;             /* entity type: a ped */
        gun.sub = &kill;
        AT(PED, 0x47C, void *) = intel;
        AT(intel, 4, void *) = &gun;              /* primary 0 */
        AT(intel, 4 + 5 * 4, void *) = &anim;     /* secondary 0 */
        in[0] = PED_H;
        op(0x0E46, "i", 0);
        check(cond, "0E46 using a gun");
        in[0] = PED_H;
        op(0x0E47, "i", 0);
        check(!cond, "0E47 not fighting");
        in[0] = PED_H; in[1] = 2;
        op(0x0E4B, "ii", 0);
        check(cond, "0E4B a named anim among the secondary tasks");
        in[0] = PED_H; in[1] = 1;
        op(0x0E4B, "ii", 0);
        check(!cond, "0E4B none among the primary ones");
        in[0] = PED_H;
        op(0x0E44, "i", 1);
        check(cond && out[0] == PED_H, "0E44 the kill task's target");
        in[0] = PED_H; in[1] = 1000;
        op(0x0E42, "ii", 0);
        check(cond, "0E42 finds a sub task");
        in[0] = PED_H; in[1] = 0;
        op(0x0E4C, "ii", 0);
        check(cond, "0E4C killing something is important");
        AT(PED, 0x47C, void *) = NULL;
    }

    /* ---- the camera lock patches the mouse reads, and puts them back ---- */
    {
        uint32_t before = *(uint32_t *)0x510C28;
        in[0] = 0;
        op(0x0E60, "b", 0);
        check(*(uint32_t *)0x510C28 != before && **(float **)0x510C28 == 0, "0E60 off: the reads point at zero");
        check(*(uint16_t *)0x50FB10 == 0x0DD8 && **(float **)0x50FB12 == 0, "the fmul at 0050FB10 keeps its opcode");
        in[0] = 1;
        op(0x0E60, "b", 0);
        check(*(uint32_t *)0x510C28 == before && *(uint32_t *)0x50FB12 == 0x85A5C4, "0E60 on: put back");
    }

    /* ---- save slot, first start, model names ---- */
    op(0x0E2C, "", 1);
    check(out[0] == -1, "0E2C before any game: -1");
    op(0x0E2D, "", 0);
    check(cond, "0E2D first start");
    in[0] = 400;
    op(0x0F17, "i", 1);
    check(out[0] != 0 && *(char *)(uintptr_t)out[0] == 0, "0F17 a name slot (empty: no IDE loaded here)");

    /* ---- damage: nothing taken ---- */
    in[0] = PED_H;
    op(0x0EB5, "i", 4);
    check(!cond && out[0] == 0, "0EB5 no damage this frame");
    check(*(uint8_t *)0x4B5AF9 == 0xE9 && *(uint8_t *)0x6D804F == 0xE9 && *(uint8_t *)0x4B4029 == 0xE9,
          "0EB5 hooked the damage code on first use");

    /* ---- script events, drained as cleoplus.lua does ---- */
    {
        typedef int (__cdecl *WantFn)(int);
        typedef int (__cdecl *EventsFn)(uint32_t *, int32_t *, int);
        WantFn want = (WantFn)(void *)GetProcAddress(m, "moonsamp_events_want");
        EventsFn drain = (EventsFn)(void *)GetProcAddress(m, "moonsamp_events");
        static int32_t ev[8 * 16];
        uint32_t cur, menu_cur, other;
        int n, i, lost;
        int16_t model1 = AT(PED, 0x22, int16_t);
        check(want && drain, "it exports moonsamp_events_want and moonsamp_events");
        if (want && drain) {
            check(want(0x0ED9) == -1 && want(0x0EDA) == -1 && want(0x0ED1) == -1,
                  "no event for 0ED9, the process events or the save confirmation");
            cur = (uint32_t)want(0x0ED3);
            check(drain(&cur, ev, 16) == 0, "char create on: the peds already there are no events");
            ped_flags[0] = 0x05; AT(peds, 0x22, int16_t) = 105;
            n = drain(&cur, ev, 16);
            check(n == 1 && ev[0] == 0x0ED3 && ev[1] == 0x005 && ev[2] == 105, "a ped in a free slot: 0ED3, its handle and model");
            check(drain(&cur, ev, 16) == 0, "and only once");
            ped_flags[1] = 0x80;
            n = drain(&cur, ev, 16);
            check(n == 1 && ev[0] == 0x0ED2 && ev[1] == PED_H && ev[2] == model1,
                  "a ped gone: 0ED2 (wanted with 0ED3), the handle it had and its model");
            ped_flags[1] = 0x02; AT(PED, 0x22, int16_t) = 7;
            drain(&cur, ev, 16);
            ped_flags[1] = 0x03;
            n = drain(&cur, ev, 16);
            check(n == 2 && ev[0] == 0x0ED2 && ev[1] == 0x102 && ev[8] == 0x0ED3 && ev[9] == 0x103,
                  "a slot freed and filled between looks: the delete, then the create");
            check(drain(&cur, ev, 16) == 0 && car_flags[1] == 0x02, "no car events: none asked for");

            menu_cur = (uint32_t)want(0x0ED8);
            *(uint8_t *)0xBA67A4 = 1;
            n = drain(&menu_cur, ev, 16);
            check(n == 1 && ev[0] == 0x0ED8 && ev[1] == 1, "the pause menu opens: 0ED8, just paused");
            check(drain(&menu_cur, ev, 16) == 0, "once, not every frame it stays open");
            *(uint8_t *)0xBA67A4 = 0;

            check(want(0x0EDE) >= 0 && *(uint8_t *)0x4B5AF9 == 0xE9, "char damage on: the damage hook is in");

            cur = (uint32_t)want(0x0ED3);
            other = cur;
            for (i = 0; i < 2100; i++) {
                ped_flags[1] = (uint8_t)(1 + i % 100);
                drain(&other, ev, 16);
            }
            n = drain(&cur, ev, 16);
            lost = n > 0 && ev[0] == 0 ? ev[1] : 0;
            check(n == 16 && lost == 4200 - 4096 && ev[8] == 0x0ED2,          /* 2100 slot changes, two events each */
                  "a script a whole ring behind: the count lost first, then the oldest kept");
            n = 0;
            while ((i = drain(&cur, ev, 16)) > 0)
                n += i;
            check(n == 4096 - 15 && drain(&cur, ev, 16) == 0, "and the rest of the ring after it");
            ped_flags[1] = 0x01;

            {
                static const uint32_t sites[5] = { 0x73CD92, 0x741199, 0x7411DF, 0x7412DF, 0x741E30 };
                static uint8_t building[0x40];
                static float colpoint[11] = { 12.5f, -3.0f, 40.25f };
                int32_t weapon = 31;
                uint8_t *site = (uint8_t *)(uintptr_t)sites[0];
                DWORD old;
                int hooked = 0;
                for (i = 0, n = 0; i < 5; i++)
                    n += *(uint8_t *)(uintptr_t)sites[i] == 0xE8 && call_target(sites[i]) == 0x73B550;
                check(n == 5, "the five DoBulletImpact calls are stock before 0EE0");
                VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old);
                *(int32_t *)(site + 1) = (int32_t)((uint8_t *)(void *)fake_impact - (site + 5));   /* another mod's redirect */
                cur = (uint32_t)want(0x0EE0);
                for (i = 0; i < 5; i++)
                    hooked += *(uint8_t *)(uintptr_t)sites[i] == 0xE8 && call_target(sites[i]) != 0x73B550
                              && call_target(sites[i]) != (uint32_t)(uintptr_t)(void *)fake_impact;
                check((int)cur >= 0 && hooked == 5, "bullet impact on: all five calls go through moonsamp");
                AT(PED, 0x36, uint8_t) = 3;
                AT(CAR, 0x36, uint8_t) = 2;
                building[0x36] = 1;
                while (drain(&cur, ev, 16) > 0) {}         /* the ped slot the last check left changed */
                ((ImpactFn)(uintptr_t)call_target(sites[0]))(&weapon, PED, CAR, colpoint, colpoint, colpoint, 7);
                n = drain(&cur, ev, 16);
                check(impact_self == &weapon && impact_victim == CAR && impact_inc == 7,
                      "the call goes on to the target the site had, its args intact");
                check(n == 1 && ev[0] == 0x0EE0 && ev[1] == PED_H && ev[2] == CAR_H && ev[3] == (3 | 2 << 8) && ev[4] == 31
                      && ((float *)ev)[5] == 12.5f && ((float *)ev)[6] == -3.0f && ((float *)ev)[7] == 40.25f,
                      "0EE0: owner, victim, their types, the weapon and where it hit");
                ((ImpactFn)(uintptr_t)call_target(sites[0]))(&weapon, NULL, building, colpoint, colpoint, colpoint, 0);
                n = drain(&cur, ev, 16);
                check(n == 1 && ev[1] == -1 && ev[2] == -1 && ev[3] == (0 | 1 << 8),
                      "no owner and a building hit: both handles -1, the building's type kept");
            }
        }
    }


    /* ---- CLEO+ drawing: 0E1E, 0E62, 0E63 ---- */
    {
        static const uint32_t draw_sites[9] = { 0x53E293, 0x53E298, 0x53E52B, 0x58FC53, 0x5759E4, 0x5869BF, 0x58AA2D, 0x575B44, 0x53EB9D };
        static void *engine[64];
        static float mask[8] = { 0, 0, 100, 0, 0, 100, 100, 100 };
        void *keep_engine = *(void **)0xC97B24;
        int32_t keep_w = *(int32_t *)0xC17044, keep_h = *(int32_t *)0xC17048;
        uint8_t *site = (uint8_t *)0x53E293, *print_at = (uint8_t *)0x71A700, keep_print[5];
        uint32_t stock[9];
        void (*frame)(void);
        DWORD old;
        int k, hooked = 0;
        for (k = 0; k < 64; k++)
            engine[k] = (void *)rw_any;
        engine[0x20 / 4] = (void *)rw_state;
        engine[0x30 / 4] = (void *)rw_im2d;
        *(void **)0xC97B24 = engine;
        *(int32_t *)0xC17044 = 640, *(int32_t *)0xC17048 = 448;
        for (k = 0; k < 9; k++)
            stock[k] = call_target(draw_sites[k]);
        VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old);
        *(int32_t *)(site + 1) = (int32_t)((uint8_t *)(void *)fake_empty - (site + 5));
        VirtualProtect(print_at, 5, PAGE_EXECUTE_READWRITE, &old);
        memcpy(keep_print, print_at, 5);
        print_at[0] = 0xE9;
        *(int32_t *)(print_at + 1) = (int32_t)((uint8_t *)(void *)fake_print - (print_at + 5));

        in[0] = 0, in[1] = 0, in[2] = fi(320), in[3] = fi(224), in[4] = fi(64), in[5] = fi(32), in[6] = fi(0), in[7] = fi(0);
        in[8] = 0, in[9] = 0, in[10] = 0, in[11] = 255, in[12] = 0, in[13] = 0, in[14] = 255;
        op(0x0E1E, "iiffffffiiiiiii", 0);
        in[0] = ptr("HELLO"), in[1] = 1, in[2] = fi(10), in[3] = fi(20), in[4] = fi(0.5f), in[5] = fi(1), in[6] = 0, in[7] = 1;
        op(0x0E62, "siffffii", 0);
        site = (uint8_t *)0x53E293;
        for (k = 0; k < 9; k++)
            hooked += call_target(draw_sites[k]) != stock[k] && (k != 0 || call_target(draw_sites[k]) != (uint32_t)(uintptr_t)(void *)fake_empty);
        check(hooked == 9, "0E1E: all nine draw event calls go through moonsamp");
        frame = (void (*)(void))(uintptr_t)call_target(0x53E293);
        frame();
        check(num_prims == 1 && prims[0].prim == 5 && prims[0].n == 4 && empty_at == 1,
              "a sprite for BeforeDrawing is drawn before Render2dStuff's call, which still runs");
        check(close_to(prims[0].v0.x, 352) && close_to(prims[0].v0.y, 208),         /* vertex 0 is SetVertices' third corner */
              "where CLEO+ puts it: turned half round when unmasked, 640x448 units");
        check(num_printed == 1 && strcmp(printed, "HELLO") == 0 && close_to(printed_x, 10) && close_to(printed_y, 20),
              "0E62: the text for AfterDrawing is printed after the call");
        num_prims = 0, num_printed = 0;
        frame();
        check(num_prims == 0 && num_printed == 0, "each is drawn once");

        in[0] = 0, in[1] = 1, in[2] = fi(50), in[3] = fi(50), in[4] = fi(100), in[5] = fi(100), in[6] = fi(0), in[7] = fi(0.5f);
        in[8] = 0, in[9] = 4, in[10] = ptr(mask), in[11] = in[12] = in[13] = in[14] = 255;
        op(0x0E1E, "iiffffffiiiiiii", 0);
        mask[0] = 999;                  /* copied when queued */
        frame();
        check(num_prims == 2 && prims[0].prim == 4 && prims[0].n == 4 && close_to(prims[0].v0.x, 0)
              && prims[1].prim == 4 && prims[1].n == 4,
              "a masked sprite: the mask strip as queued, then the sprite strip");
        check(rs[6] == 0 && rs[8] == 0 && rs[1] == 0, "the depth test and write are off again after it");

        in[0] = ptr("EXT"), in[1] = 1, in[2] = fi(5), in[3] = fi(6), in[4] = fi(1), in[5] = fi(1), in[6] = 0, in[7] = 2;
        in[8] = 1, in[9] = 2, in[10] = fi(600), in[11] = 0;
        in[12] = 255, in[13] = 255, in[14] = 0, in[15] = 255, in[16] = 0, in[17] = 2;
        in[18] = 0, in[19] = 0, in[20] = 0, in[21] = 255, in[22] = 1, in[23] = 0, in[24] = 0, in[25] = 0, in[26] = 128;
        op(0x0E63, "siffffiiiifiiiiiiiiiiiiiiii", 0);
        num_printed = 0;
        frame();
        check(num_printed == 1 && strcmp(printed, "EXT") == 0 && close_to(printed_x, 5), "0E63 reads its 27 params and prints");
        memset(in, 0, sizeof in);
        in[0] = 0x5000, in[1] = 0;      /* a texture 0D7D frees before the draw */
        op(0x0E1E, "iiffffffiiiiiii", 0);
        in[0] = 0x5000;
        op(0x0D7D, "i", 0);
        num_prims = 0;
        frame();
        check(num_prims == 0, "0D7D drops a queued sprite with the texture it frees");
        in[0] = 0, in[1] = 11;
        op(0x0E1E, "iiffffffiiiiiii", 0);
        in[0] = ptr("X"), in[1] = -1;
        op(0x0E62, "siffffii", 0);
        num_prims = num_printed = 0;
        frame();
        check(num_prims == 0 && num_printed == 0, "a draw event out of range queues nothing");

        memcpy(print_at, keep_print, 5);
        *(void **)0xC97B24 = keep_engine;
        *(int32_t *)0xC17044 = keep_w, *(int32_t *)0xC17048 = keep_h;
    }

    /* ---- CLEO blips: 0E2A, 0E2B ---- */
    {
        static void *engine[64];
        void *keep_engine = *(void **)0xC97B24, *keep_sprite = *(void **)0xA94B68, *keep_player;
        uint8_t *site = (uint8_t *)0x58810C, *stub;
        uint32_t h1, h2, h3;
        void (*draw)(void);
        int k;
        check(memcmp(site, "\xC7\x44\x24\x64\0\0\0\0", 8) == 0, "CRadar::DrawBlips starts its loop at 0058810C");
        for (k = 0; k < 64; k++)
            engine[k] = (void *)rw_any;
        engine[0x20 / 4] = (void *)rw_state;
        engine[0x30 / 4] = (void *)rw_im2d;
        *(void **)0xC97B24 = engine;
        keep_player = *(void **)0xB7CD98;
        *(void **)0xB7CD98 = PED;                       /* DisplayThisBlip asks the player's area */
        memset(in, 0, sizeof in);
        in[0] = 3, in[1] = fi(100), in[2] = fi(-200), in[3] = 0, in[4] = 255, in[5] = 0, in[6] = 0, in[7] = 200;
        op(0x0E2A, "iffiiiii", 1);
        h1 = (uint32_t)out[0];
        check(h1 != 0 && site[0] == 0xE9, "0E2A: a handle, and the blip loop goes through moonsamp");
        stub = site + 5 + *(int32_t *)(site + 1);
        check(stub[0] == 0x60 && stub[2] == 0xE8 && memcmp(stub + 9, "\xC7\x44\x24\x64\0\0\0\0", 8) == 0
              && stub + 22 + *(int32_t *)(stub + 18) == (uint8_t *)0x588114,
              "the stub draws, then does the mov it replaced and goes back");
        *(void **)0xA94B68 = (void *)0x7000;
        in[0] = -1;
        op(0x0E2A, "iffiiiii", 1);
        h2 = (uint32_t)out[0];
        check(h2 && *(void **)(uintptr_t)h2 == (void *)0x7000, "-1: the texture of script sprite slot 1");
        in[0] = 0x123456;
        op(0x0E2A, "iffiiiii", 1);
        h3 = (uint32_t)out[0];
        check(h3 && *(void **)(uintptr_t)h3 == (void *)0x123456, "past 0x10000: a texture pointer");
        in[0] = (int32_t)h2;
        op(0x0E2B, "i", 0);
        in[0] = (int32_t)h3;
        op(0x0E2B, "i", 0);
        draw = (void (*)(void))(void *)(stub + 7 + *(int32_t *)(stub + 3));
        num_prims = 0;
        draw();
        check(num_prims == 1 && prims[0].prim == 5 && prims[0].n == 4, "one blip left after 0E2B, drawn as a sprite");
        in[0] = (int32_t)h1;
        op(0x0E2B, "i", 0);
        op(0x0E2B, "i", 0);
        in[0] = 0x1234;
        op(0x0E2B, "i", 0);
        num_prims = 0;
        draw();
        check(num_prims == 0, "none after removing it; a stale or bad handle is ignored");
        *(void **)0xA94B68 = keep_sprite;
        *(void **)0xC97B24 = keep_engine;
        *(void **)0xB7CD98 = keep_player;
    }
    /* ---- render objects: 0E2E, 0E2F, 0E30, 0E31, 0E35-0E37, 0E3A, 0F03 ---- */
    {
        static const uint32_t fakes[] = { 0x7F0410, 0x7F05A0, 0x7F0910, 0x7F1010, 0x7F0ED0, 0x7EDD90, 0x749E60,
                                          0x749DC0, 0x74BF20, 0x74A310, 0x749B20, 0x734A40, 0x7C51A0, 0x4C4BA0,
                                          0x4C4BB0, 0x534310, 0x5342B0 };
        void *fns[] = { (void *)rw_frame_create, (void *)rw_count_frame_destroy, (void *)rw_frame_update, (void *)rw_frame_rotate,
                        (void *)rw_frame_scale, (void *)rw_transform, (void *)rw_atomic_clone, (void *)rw_count_atomic_destroy,
                        (void *)rw_atomic_set_frame, (void *)rw_count_clump_destroy, (void *)rw_clump_render, (void *)rw_hierarchy,
                        (void *)rw_bone_index, (void *)mi_add_ref, (void *)mi_remove_ref, (void *)entity_render, (void *)entity_effects };
        uint8_t saved[sizeof fakes / sizeof fakes[0]][5];
        uint8_t **infos = *(uint8_t ***)0x403DA7, *keep_infos[3];
        uint8_t *ped_stub, *ped_stub2, *obj_stub, *tramp, keep_ped_flag = ped_flags[1], keep_obj_flag = obj_flags[1];
        static float obj_matrix[18];
        typedef void (TC *EntityFn)(void *);
        void (*tick)(void) = NULL;
        int32_t h1, h2, h3, h4;
        size_t k;
        check(call_target(0x5E77FC) == 0x534310 && call_target(0x5E780A) == 0x534310 && call_target(0x5343B2) == 0x5342B0,
              "CPed::Render calls CEntity::Render at 005E77FC and 005E780A; it calls its effects at 005343B2");
        for (k = 0; k < sizeof fakes / sizeof fakes[0]; k++) {
            memcpy(saved[k], (void *)(uintptr_t)fakes[k], 5);
            jump_to(fakes[k], fns[k]);
        }
        keep_infos[0] = infos[1337], keep_infos[1] = infos[1338], keep_infos[2] = infos[1339];
        infos[1337] = fake_atomic_mi, infos[1338] = fake_empty_mi, infos[1339] = fake_clump_mi;
        AT(fake_atomic_mi, 0, void *) = atomic_mi_vt, AT(fake_atomic_mi, 0x1C, void *) = fake_atomic;
        AT(fake_empty_mi, 0, void *) = atomic_mi_vt;
        AT(fake_clump_mi, 0, void *) = clump_mi_vt, AT(fake_clump_mi, 0x1C, void *) = fake_clump;
        AT(fake_clump, 4, void *) = clump_frame;
        ped_flags[1] = 0x01, obj_flags[1] = 0x03;
        PED[0x1C] |= 0x80;
        AT(PED, 0x18, void *) = fake_clump;
        AT(PED, 0x540, float) = 100;
        PED[0x718] = 0;
        PED[0x46D] &= ~1;
        memset(bone_mats, 0, sizeof bone_mats);
        bone_mats[1][0] = bone_mats[1][5] = bone_mats[1][10] = 1;
        bone_mats[1][12] = 10, bone_mats[1][13] = 20, bone_mats[1][14] = 30;
        AT(fake_hier, 4, int32_t) = 3, AT(fake_hier, 8, void *) = bone_mats;

        memset(in, 0, sizeof in);
        in[0] = PED_H, in[1] = 1337, in[2] = 2, in[3] = fi(1), in[8] = fi(90);
        op(0x0E2E, "iiiffffff", 1);
        h1 = out[0];
        check(h1 != 0 && refs == 1 && atomic_frame == frames[0], "0E2E: a handle; the atomic is cloned onto a frame and its model held");
        check(call_target(0x5E77FC) != 0x534310 && call_target(0x5E780A) != 0x534310 && call_target(0x5343B2) != 0x5342B0,
              "and the three calls go through moonsamp");
        ped_stub = (uint8_t *)(uintptr_t)call_target(0x5E77FC);
        ped_stub2 = (uint8_t *)(uintptr_t)call_target(0x5E780A);
        obj_stub = (uint8_t *)(uintptr_t)call_target(0x5343B2);
        in[0] = 0x7F01;
        op(0x0E2E, "iiiffffff", 1);
        check(out[0] == 0, "0E2E of a bad char: 0");
        in[0] = PED_H, in[1] = 1338;
        op(0x0E2E, "iiiffffff", 1);
        check(out[0] == 0, "0E2E of a model not loaded: 0");
        in[1] = 1400;
        op(0x0E2E, "iiiffffff", 1);
        check(out[0] == 0 && refs == 1, "0E2E of a model with no info: 0, nothing held");

        num_rendered = num_rotates = num_scales = 0;
        rendered_entity = NULL;
        ((EntityFn)(void *)ped_stub)(PED);
        check(rendered_entity == PED && num_rendered == 1, "the ped is drawn, then its render object");
        check(close_to(frames[0][4 + 12], 11) && close_to(frames[0][4 + 13], 20) && close_to(frames[0][4 + 14], 30)
              && close_to(frames[0][4], 1), "on the bone's matrix, moved by the offset");
        check(num_rotates == 3 && rotate_axis[0] == (void *)0x8D2E00 && rotate_axis[2] == (void *)0x8D2E18
              && close_to(rotate_angle[2], 90) && num_scales == 0 && updated == frames[0],
              "turned about X, Y and Z (90 about Z), not scaled, the frame updated");
        in[0] = h1, in[1] = 0, in[2] = 1, in[3] = 0;
        op(0x0E30, "iiii", 0);
        PED[0x718] = 3;
        num_rendered = 0;
        ((EntityFn)(void *)ped_stub2)(PED);
        check(num_rendered == 0, "0E30 weapon: hidden while the ped holds a weapon");
        PED[0x718] = 0;
        in[0] = h1, in[1] = 0;
        op(0x0E31, "ii", 0);
        ((EntityFn)(void *)ped_stub2)(PED);
        check(num_rendered == 0, "0E31 off: not drawn");
        in[1] = 1;
        op(0x0E31, "ii", 0);
        in[0] = h1, in[1] = fi(2), in[2] = fi(2), in[3] = fi(2);
        op(0x0E37, "ifff", 0);
        in[1] = fi(0), in[2] = fi(0), in[3] = fi(0);
        op(0x0E36, "ifff", 0);
        in[1] = fi(0), in[2] = fi(1), in[3] = fi(0);
        op(0x0E35, "ifff", 0);
        in[1] = 0, in[2] = 0, in[3] = fi(5), in[4] = 0;
        op(0x0E3A, "iffff", 0);
        num_rotates = num_scales = 0;
        ((EntityFn)(void *)ped_stub2)(PED);
        check(num_rendered == 1 && num_rotates == 0 && num_scales == 1 && close_to(scale_by[0], 2),
              "0E36 to zero: no turn; 0E37: scaled by 2");
        check(close_to(frames[0][4 + 12], 5) && close_to(frames[0][4 + 13], 21),
              "0E35 moves the offset; 0E3A's third value replaces pos.x, as in CLEO+");
        in[0] = PED_H, in[1] = 1337, in[2] = 9;
        memset(in + 3, 0, 6 * 4);
        op(0x0E2E, "iiiffffff", 1);
        h2 = out[0];
        num_rendered = 0;
        ((EntityFn)(void *)ped_stub2)(PED);
        check(h2 && num_rendered == 1, "a bone past the hierarchy's nodes: not drawn, the others still are");

        memset(obj_matrix, 0, sizeof obj_matrix);
        obj_matrix[0] = obj_matrix[5] = obj_matrix[10] = 1;
        obj_matrix[12] = 100, obj_matrix[13] = 200, obj_matrix[14] = 300;
        AT(OBJ, 0x14, void *) = obj_matrix;
        OBJ[0x36] = 4;
        AT(OBJ, 0x154, float) = 1000;
        memset(in, 0, sizeof in);
        in[0] = OBJ_H, in[1] = 1339, in[4] = fi(2);
        op(0x0F03, "iiffffff", 1);
        h3 = out[0];
        check(h3 && refs == 3 && instances == 1, "0F03: a handle; the clump model gives an instance");
        num_clumps = 0, effects_entity = NULL;
        ((EntityFn)(void *)obj_stub)(OBJ);
        check(num_clumps == 1 && effects_entity == OBJ && close_to(clump_frame[4 + 14], 302) && close_to(clump_frame[4 + 12], 100),
              "drawn on the object's matrix, on the clump's own frame, then the object's effects");
        num_clumps = 0;
        ((EntityFn)(void *)obj_stub)(PED);
        check(num_clumps == 0 && num_rendered == 1, "the effects hook draws nothing on a ped");
        in[0] = h3, in[1] = 1, in[2] = 0, in[3] = 0;
        op(0x0E30, "iiii", 0);
        AT(OBJ, 0x154, float) = 0;
        ((EntityFn)(void *)obj_stub)(OBJ);
        check(num_clumps == 0, "0E30 dead: hidden on a broken object");

        in[0] = h2;
        op(0x0E2F, "i", 0);
        check(refs == 2 && atomic_destroys == 1 && frame_destroys == 1, "0E2F frees the atomic and its frame, lets go of the model");
        op(0x0E2F, "i", 0);
        check(atomic_destroys == 1, "a second 0E2F of it does nothing");
        in[0] = PED_H, in[1] = 1337, in[2] = 2;
        op(0x0E2E, "iiiffffff", 1);
        h4 = out[0];
        check(h4 && h4 != h2 && (h4 & 0xFFFF) == (h2 & 0xFFFF), "its slot is reused under a new handle");
        in[0] = h2, in[1] = 0;
        op(0x0E31, "ii", 0);
        num_rendered = 0;
        ((EntityFn)(void *)ped_stub2)(PED);
        check(num_rendered == 2, "the old handle no longer reaches it");

        tramp = *(uint8_t *)0x561931 == 0xE9 ? (uint8_t *)(uintptr_t)(0x561936 + *(int32_t *)0x561932) : NULL;
        if (tramp && tramp[2] == 0xE8)
            tick = (void (*)(void))(void *)(tramp + 7 + *(int32_t *)(tramp + 3));
        check(tick != NULL, "the CTimer::Update trampoline calls the tick");
        if (tick) {
            ped_flags[1] = 0x02;
            tick();
            check(refs == 1 && atomic_destroys == 3 && clump_destroys == 0, "the ped gone: the next frame frees its two");
            num_rendered = 0;
            ((EntityFn)(void *)ped_stub2)(PED);
            check(num_rendered == 0, "and nothing is drawn on the ped now in its slot");
            obj_flags[1] = 0x04;
            tick();
            check(refs == 0 && clump_destroys == 1, "the object gone: its clump is freed");
        }

        /* ---- special models and characters: 0F00, 0F01, 0F05, 0F02, 0F04, 0E9A, 0E9B ---- */
        {
            static const uint32_t sfakes[] = { 0x731850, 0x731C80, 0x7320B0, 0x731A00, 0x731A70, 0x731E90, 0x7316A0,
                                               0x7316B0, 0x7319C0, 0x7ECEF0, 0x7ECE20, 0x7ED2D0, 0x74B420, 0x734820,
                                               0x4C67A0, 0x4C4BC0, 0x409D10, 0x409C90, 0x4089A0, 0x4704B0, 0x5324A0 };
            void *sfns[] = { (void *)fake_find_txd, (void *)fake_add_txd, (void *)fake_load_txd, (void *)fake_txd_add_ref,
                             (void *)fake_txd_unref, (void *)fake_remove_txd, (void *)fake_push_txd, (void *)fake_pop_txd,
                             (void *)fake_set_txd, (void *)fake_stream_open, (void *)fake_stream_close, (void *)fake_find_chunk,
                             (void *)fake_clump_read, (void *)fake_first_atomic, (void *)fake_add_ped, (void *)fake_set_col,
                             (void *)fake_request_special, (void *)fake_unrequire, (void *)fake_remove_model, (void *)fake_add_resource,
                             (void *)fake_find_item };
            uint8_t ssaved[sizeof sfakes / sizeof sfakes[0]][5];
            void *keep_txd_pool = *(void **)0xC8800C, *keep_extra_dir = *(void **)0x8E48D0;
            uint8_t *keep_290 = infos[290], *keep_1500 = infos[1500];
            int32_t s1, s2, r1;
            int destroys0;
            for (k = 0; k < sizeof sfakes / sizeof sfakes[0]; k++) {
                memcpy(ssaved[k], (void *)(uintptr_t)sfakes[k], 5);
                jump_to(sfakes[k], sfns[k]);
            }
            *(void **)0xC8800C = &txd_pool;
            *(void **)0x8E48D0 = (void *)0x9000;
            ped_flags[1] = 0x01, obj_flags[1] = 0x03;

            memset(in, 0, sizeof in);
            in[0] = ptr("cleo\\hat"), in[1] = ptr("cleo\\hat");
            op(0x0F00, "ss", 1);
            s1 = out[0];
            check(cond && s1 != 0, "0F00: a handle and true");
            check(!lstrcmpA(txd_named, "cleo\\hat.txd") && !lstrcmpA(txd_loaded_from, "cleo\\hat.txd") && !lstrcmpA(stream_name, "cleo\\hat.dff"),
                  "the TXD slot named and loaded with .txd, the DFF opened with .dff");
            check(AT(txd_defs, 2 * 0x0C + 4, int16_t) == 1 && txd_pushed == 0 && txd_current == -1 && streams_closed == 1,
                  "the TXD held once; the current TXD pushed, set and popped; the stream closed");
            in[0] = s1;
            op(0x0F05, "i", 3);
            check(out[0] == ptr(special_clump) && out[1] == 0x7000 && out[2] == 2, "0F05: the clump, its first atomic, the TXD slot");
            in[0] = ptr("cleo\\hat"), in[1] = ptr("cleo\\hat");
            op(0x0F00, "ss", 1);
            s2 = out[0];
            check(cond && s2 && s2 != s1 && txd_loads == 1 && AT(txd_defs, 2 * 0x0C + 4, int16_t) == 2,
                  "loaded again: a new handle, the TXD shared, not loaded twice");
            in[0] = ptr("cleo\\missing");
            op(0x0F00, "ss", 1);
            check(!cond && out[0] == 0 && AT(txd_defs, 2 * 0x0C + 4, int16_t) == 2 && txd_removed == -1,
                  "a DFF that isn't there: false, 0, the TXD let go of again");

            memset(in, 0, sizeof in);
            in[0] = PED_H, in[1] = s1, in[2] = 2, in[5] = fi(0.5f);
            op(0x0F02, "iiiffffff", 1);
            r1 = out[0];
            num_clumps = 0;
            ((EntityFn)(void *)ped_stub2)(PED);
            check(r1 && num_clumps == 1 && close_to(special_frame[4 + 14], 30.5f) && close_to(special_frame[4 + 12], 10),
                  "0F02: the special clump drawn on the bone, on its own frame");
            in[0] = OBJ_H, in[1] = 0x12345;
            op(0x0F04, "iiffffff", 1);
            check(out[0] == 0, "0F04 of a bad special model: 0");
            destroys0 = clump_destroys;
            in[0] = s1;
            op(0x0F01, "i", 0);
            check(clump_destroys == destroys0, "0F01 while a render object holds it: kept");
            in[0] = r1;
            op(0x0E2F, "i", 0);
            check(clump_destroys == destroys0 + 1 && AT(txd_defs, 2 * 0x0C + 4, int16_t) == 1 && txd_removed == -1,
                  "the render object gone: the clump freed alone, the shared TXD kept");
            in[0] = s1;
            op(0x0F05, "i", 3);
            check(out[0] == 0 && out[1] == 0 && out[2] == -1, "0F05 of a removed handle: 0, 0, -1");
            in[0] = s2;
            op(0x0F01, "i", 0);
            check(clump_destroys == destroys0 + 2 && txd_removed == 2 && AT(txd_defs, 2 * 0x0C, void *) == NULL,
                  "the last one removed: the TXD freed");

            AT(fake_template_mi, 0x24, int32_t) = 118;
            AT(fake_template_mi, 0x30, uint16_t) = 0x1234;
            AT(fake_template_mi, 0x3E, int16_t) = 77;
            infos[290] = fake_template_mi, infos[1500] = NULL;
            AT(fake_ped_mi, 0, void *) = ped_mi_vt;
            memset(in, 0, sizeof in);
            in[0] = 1500, in[1] = ptr("claude");
            op(0x0E9A, "is", 0);
            check(requested_id == -1 && infos[1500] == NULL,
                  "0E9A of a name the special models don't have: nothing, no model added (SA-MP's story skins)");
            in[0] = 1500, in[1] = ptr("wmyst");
            op(0x0E9A, "is", 0);
            check(infos[1500] == fake_ped_mi && col_set && AT(fake_ped_mi, 0x28, uint32_t) == 4 && AT(fake_ped_mi, 0x2C, uint32_t) == 41,
                  "0E9A of a free id: a ped model with the ped collision, civilian, stat 41");
            in[0] = ptr("sweet");
            op(0x0E9D, "i", 0);
            check(cond, "a string passed as a char * reaches a handler that reads only its buffer (0E9D)");
            check(AT(fake_ped_mi, 0x24, int32_t) == 118 && AT(fake_ped_mi, 0x30, uint16_t) == 0x1234 && AT(fake_ped_mi, 0x3E, int16_t) == 77,
                  "its anims, cars and voice from model 290");
            check(requested_id == 1500 && requested_flags == 0x0C && !lstrcmpA(requested_name, "wmyst") && resources_added == 0,
                  "requested as a special model, kept and mission required; no script resource from Lua");
            requested_id = -1;
            in[0] = 1500, in[1] = ptr("sweet");
            op(0x0E9A, "is", 0);
            check(requested_id == 1500 && !lstrcmpA(requested_name, "sweet"),
                  "0E9A of an id that already has a ped model: requested (the model type is a byte in al)");
            requested_id = -1;
            in[0] = 1337;
            op(0x0E9A, "is", 0);
            check(requested_id == -1, "0E9A of a model that isn't a ped: nothing");
            {
                int32_t keep_count = *(int32_t *)0xB478F8;
                uint8_t keep_fn[5];
                memcpy(keep_fn, (void *)0x4C67A0, 5);
                write_code(0x4C67A0, "\xA1\xF8\x78\xB4\x00", 5);     /* the stock AddPedModel's first mov */
                *(int32_t *)0xB478F8 = 278;
                in[0] = 1501;
                op(0x0E9A, "is", 0);
                check(requested_id == -1 && infos[1501] == NULL, "0E9A with the stock 278 ped models used: nothing");
                {
                    uint8_t keep_base[4];
                    void *keep_slot = *(void **)(0xA9B0C8 + 1502 * 4);
                    void *base = samp_store;
                    memcpy(keep_base, (void *)0x4C67AD, 4);
                    write_code(0x4C67AD, &base, 4);
                    samp_store_vt[6] = (void *)samp_store_init;
                    *(void **)samp_store = samp_store_vt;
                    *(int32_t *)0xB478F8 = 319;
                    in[0] = 1502;
                    op(0x0E9A, "is", 0);
                    check(requested_id == -1, "0E9A with SA-MP's store of 319 full: nothing");
                    *(int32_t *)0xB478F8 = 0;
                    op(0x0E9A, "is", 0);
                    check(requested_id == 1502 && *(void **)(0xA9B0C8 + 1502 * 4) == samp_store && *(int32_t *)0xB478F8 == 1,
                          "0E9A with room in SA-MP's store: added there (the stock code, the store's base patched)");
                    requested_id = -1;
                    base = samp_store + 4;
                    write_code(0x4C67AD, &base, 4);
                    in[0] = 1503;
                    op(0x0E9A, "is", 0);
                    check(requested_id == -1, "0E9A with a moved store whose size isn't known: nothing");
                    write_code(0x4C67AD, keep_base, 4);
                    *(void **)(0xA9B0C8 + 1502 * 4) = keep_slot;
                }
                *(int32_t *)0xB478F8 = keep_count;
                write_code(0x4C67A0, keep_fn, 5);
            }
            AT(fake_ped_mi, 8, uint16_t) = 0;
            in[0] = 1337;
            op(0x0E9B, "i", 0);
            check(unrequired == -1 && removed_model == -1, "0E9B of an id never loaded as a special character: nothing");
            in[0] = 1500;
            op(0x0E9B, "i", 0);
            check(unrequired == 1500 && removed_model == 1500, "0E9B: no longer required, and removed with no refs");

            for (k = 0; k < sizeof sfakes / sizeof sfakes[0]; k++)
                write_code(sfakes[k], ssaved[k], 5);
            *(void **)0xC8800C = keep_txd_pool;
            *(void **)0x8E48D0 = keep_extra_dir;
            infos[290] = keep_290, infos[1500] = keep_1500;
        }

        /* ---- script sprites (0E3C), FX (0EBF-0EC1), the second player (0EA0-0EA2) ---- */
        {
            static const uint32_t cfakes[] = { 0x4839A0, 0x4AA440, 0x4A9360, 0x571880, 0x60CD20, 0x609C80, 0x4D3990,
                                               0x50C260, 0x50BAB0, 0x601DA0, 0x607140, 0x61A5A0, 0x690D20, 0x62F310,
                                               0x681B60, 0x681AF0, 0x45B110 };
            void *cfns[] = { (void *)fake_thing_index, (void *)fake_add_particle, (void *)fake_find_fx, (void *)fake_alloc_data,
                             (void *)fake_player_initial, (void *)fake_clear_target, (void *)fake_block_index, (void *)fake_coop_cam,
                             (void *)fake_jump_cut, (void *)fake_flush, (void *)fake_intel_init, (void *)fake_task_new,
                             (void *)fake_facial, (void *)fake_stand_still, (void *)fake_set_secondary, (void *)fake_set_task,
                             (void *)fake_player_destroy };
            uint8_t csaved[sizeof cfakes / sizeof cfakes[0]][5], keep_ped[0x7C4], keep_players[2 * 0x190];
            void *keep_sprite = ((void **)0xA94B68)[2], *keep_fx = *(void **)(0xA44110 + 5 * 8 + 4);
            uint8_t keep_separate = *(uint8_t *)0x96A8B3;
            for (k = 0; k < sizeof cfakes / sizeof cfakes[0]; k++) {
                memcpy(csaved[k], (void *)(uintptr_t)cfakes[k], 5);
                jump_to(cfakes[k], cfns[k]);
            }
            memcpy(keep_ped, PED, sizeof keep_ped);
            memcpy(keep_players, (void *)0xB7CD98, sizeof keep_players);
            ped_flags[1] = 0x01;

            ((void **)0xA94B68)[2] = (void *)0x51234;
            in[0] = 3;
            op(0x0E3C, "i", 1);
            check(out[0] == 0x51234, "0E3C: sprite slot 3's texture");
            in[0] = 129;
            op(0x0E3C, "i", 1);
            check(out[0] == 0, "0E3C: past the 128 slots, 0");

            *(void **)(0xA44110 + 5 * 8 + 4) = (void *)0x61000;
            in[0] = 0x10005;
            op(0x0EBF, "i", 1);
            check(cond && out[0] == 0x61000, "0EBF: the script effect system's FxSystem_c");
            in[0] = 0x20005;
            op(0x0EBF, "i", 1);
            check(!cond && out[0] == 0, "0EBF: a stale handle, false");
            in[0] = 0x10005;
            in[1] = fi(1), in[2] = fi(2), in[3] = fi(3), in[4] = fi(0.5f), in[5] = fi(0), in[6] = fi(-1);
            in[7] = fi(0.25f), in[8] = fi(0.75f), in[9] = fi(1), in[10] = fi(0.5f), in[11] = fi(0), in[12] = fi(0.9f), in[13] = fi(2);
            op(0x0EC0, "ifffffffffffff", 0);
            check(fx_adds == 1 && fx_self == (void *)0x61000 && fx_pos[2] == 3 && fx_vel[2] == -1 && fx_light == 0.75f,
                  "0EC0: a particle at the position with the velocity and brightness");
            check(fx_mult[0] == 1 && fx_mult[1] == 0.5f && fx_mult[3] == 0.9f && fx_mult[4] == 0.25f && fx_mult[5] == 0 && fx_mult[6] == 2,
                  "0EC0: FxPrtMult_c is rgba, size, rotation 0, life");
            in[0] = 0x20005;
            op(0x0EC0, "ifffffffffffff", 0);
            check(fx_adds == 1, "0EC0: a stale handle adds nothing");
            in[0] = ptr("explosion_large");
            op(0x0EC1, "s", 0);
            check(cond, "0EC1: a blueprint that exists");
            in[0] = ptr("nope");
            op(0x0EC1, "s", 0);
            check(!cond, "0EC1: one that does not");

            memset((void *)0xB7CD98, 0, 2 * 0x190);
            *(uint32_t *)PED = 0x86C0A8;
            *(int32_t *)(PED + 0x598) = 4;
            *(void **)(PED + 0x47C) = coop_intel;
            *(uint32_t *)(PED + 0x478) = 0x200001;
            in[0] = PED_H, in[1] = 1, in[2] = 1;
            op(0x0EA0, "iii", 0);
            check(*(uint32_t *)PED == 0x86D168 && *(void **)0xB7CF28 == PED && *(void **)(PED + 0x480) == (void *)0xB7CF2C,
                  "0EA0: the ped is a CPlayerPed in Players[1], with its player data");
            check(coop_alloc == (void *)0xB7CF2C && coop_initial == PED && *(int32_t *)0xC0BC10 == 42,
                  "0EA0: player data allocated, initial state set, playidles block noted");
            check(*(int32_t *)(PED + 0x598) == 1 && *(uint8_t *)(PED + 0x71A) == 100 && *(float *)(coop_intel + 0xC8) == 30.0f &&
                  *(uint32_t *)(coop_intel + 0xC4) == 2 && *(uint32_t *)(PED + 0x478) == 1,
                  "0EA0: player 2's ped type, accuracy 100, decision-maker range, the flag CPlayerPed clears");
            check(coop_cams == 1 && *(uint8_t *)0x96A8B3 == 1, "0EA0: the cooperative camera and separate cars");
            in[0] = PED_H, in[1] = 0, in[2] = 0;
            coop_alloc = NULL;
            op(0x0EA0, "iii", 0);
            check(coop_alloc == NULL, "0EA0 while Players[1] has a ped: nothing");

            if (tick) {
                static uint8_t p0[0x7C4];
                *(void **)0xB7CD98 = p0;
                *(float *)(p0 + 4) = 3, *(float *)(PED + 4) = 0;
                *(void **)(PED + 0x14) = NULL;
                *(void **)(p0 + 0x58C) = NULL, *(void **)(PED + 0x58C) = NULL;
                *(uint8_t *)0x96A8B3 = 0;
                tick();
                check(*(uint8_t *)0x96A8B3 == 1, "near and on foot: separate cars allowed");
                *(void **)(p0 + 0x58C) = CAR, *(void **)(PED + 0x58C) = CAR;
                tick();
                check(*(uint8_t *)0x96A8B3 == 0, "in the same car: not separate");
                *(void **)(PED + 0x58C) = NULL;
                *(uint8_t *)(CAR + 0x484) = 0, *(uint8_t *)(CAR + 0x488) = 3;
                tick();
                check(*(uint8_t *)0x96A8B3 == 0, "one in a car with room: not separate");
                *(uint8_t *)(CAR + 0x484) = 2;
                tick();
                check(*(uint8_t *)0x96A8B3 == 1, "one in a full car: separate");
                *(float *)(p0 + 4) = 10;
                *(void **)(p0 + 0x58C) = NULL;
                *(uint8_t *)0x96A8B3 = 0;
                tick();
                check(*(uint8_t *)0x96A8B3 == 1, "apart: separate");
                *(void **)0xB7CD98 = NULL;
            }

            in[0] = 0;
            op(0x0EA2, "i", 0);
            in[0] = 1;
            op(0x0EA1, "i", 0);
            check(*(uint32_t *)PED == 0x86C0A8 && *(int32_t *)(PED + 0x598) == 4 && *(void **)0xB7CF28 == NULL &&
                  *(void **)(PED + 0x480) == NULL, "0EA1: the ped's own vtable and type back, Players[1] empty");
            check(coop_flushed && coop_reinit && coop_destroyed && coop_secondary == coop_tasks[0] && coop_task0 == coop_tasks[1],
                  "0EA1: intelligence flushed and rebuilt with facial and stand-still tasks, the player info cleared");
            check(coop_restores == 1 && *(uint8_t *)0x96A8B3 == 0, "0EA1: the camera restored, separate cars off");
            *(void **)0xB7CF28 = CAR;
            coop_restores = 0;
            op(0x0EA1, "i", 0);
            check(coop_restores == 0 && *(void **)0xB7CF28 == CAR, "0EA1 leaves a Players[1] ped it didn't make");

            for (k = 0; k < sizeof cfakes / sizeof cfakes[0]; k++)
                write_code(cfakes[k], csaved[k], 5);
            memcpy(PED, keep_ped, sizeof keep_ped);
            memcpy((void *)0xB7CD98, keep_players, sizeof keep_players);
            ((void **)0xA94B68)[2] = keep_sprite;
            *(void **)(0xA44110 + 5 * 8 + 4) = keep_fx;
            *(uint8_t *)0x96A8B3 = keep_separate;
        }

        for (k = 0; k < sizeof fakes / sizeof fakes[0]; k++)
            write_code(fakes[k], saved[k], 5);
        infos[1337] = keep_infos[0], infos[1338] = keep_infos[1], infos[1339] = keep_infos[2];
        ped_flags[1] = keep_ped_flag, obj_flags[1] = keep_obj_flag;
    }
    printf("\n%d passed, %d failed\n", passed, failed);
    return failed != 0;
}
