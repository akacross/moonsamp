/* CLEO+'s special models (0F00, 0F01, 0F05): a DFF and TXD read from files,
 * outside the model list, for render objects (0F02, 0F04). And its special
 * characters (0E9A, 0E9B): a ped DFF from the special models folder loaded
 * into a model id. Special model handles are a slot and a count, not
 * pointers. */
#include "moonsamp.h"

#define MAX_SPECIAL   256
#define MAX_CHARS     64

#define MODEL_INFOS   (*(uint8_t ***)0x403DA7)    /* SA-MP R5 moves the array */
#define MODEL_COUNT   (*(int32_t *)0x407106 < 10000 ? 20000 : *(int32_t *)0x407106)
#define TXD_POOL      (*(uint8_t **)0xC8800C)
#define TXD_SIZE      0x0C                        /* TxdDef: dictionary, refs (int16), parent, hash */
#define RESOURCE_MANAGER ((void *)0xA485A8)
#define PED_COL_MODEL ((void *)0x968DF0)          /* CTempColModels::ms_colModelPed1 */
#define MI_VT_MODEL_TYPE 4
#define MODEL_TYPE_PED   7
#define PED_TEMPLATE     290                     /* CLEO+ copies the anims and voices of model 290 */

typedef int (__cdecl *NameFn)(const char *);
typedef int (__cdecl *LoadTxdFn)(int, const char *);
typedef void (__cdecl *IndexFn)(int);
typedef void (__cdecl *VoidFn)(void);
typedef void *(__cdecl *StreamOpenFn)(int, int, const void *);
typedef int (__cdecl *StreamCloseFn)(void *, void *);
typedef int (__cdecl *FindChunkFn)(void *, uint32_t, uint32_t *, uint32_t *);
typedef void *(__cdecl *ObjFn)(void *);
typedef void *(__cdecl *AddPedFn)(int);
typedef void (THISCALL *SetColFn)(void *, void *, int);
typedef uint8_t (THISCALL *ModelTypeFn)(void *);   /* a byte in al */
typedef void (__cdecl *SpecialFn)(int, const char *, int);
typedef void (THISCALL *AddResourceFn)(void *, int, int, void *);
typedef int (THISCALL *RemoveResourceFn)(void *, int, int, void *);
typedef void *(THISCALL *FindItemFn)(void *, const char *, uint32_t *, uint32_t *);

#define FindTxdSlot              ((NameFn)0x731850)
#define AddTxdSlot               ((NameFn)0x731C80)
#define LoadTxd                  ((LoadTxdFn)0x7320B0)
#define TxdAddRef                ((IndexFn)0x731A00)
#define TxdRemoveRefWithoutDelete ((IndexFn)0x731A70)
#define RemoveTxd                ((IndexFn)0x731E90)
#define PushCurrentTxd           ((VoidFn)0x7316A0)
#define PopCurrentTxd            ((VoidFn)0x7316B0)
#define SetCurrentTxd            ((IndexFn)0x7319C0)
#define RwStreamOpen             ((StreamOpenFn)0x7ECEF0)
#define RwStreamClose            ((StreamCloseFn)0x7ECE20)
#define RwStreamFindChunk        ((FindChunkFn)0x7ED2D0)
#define RpClumpStreamRead        ((ObjFn)0x74B420)
#define RpClumpDestroy           ((ObjFn)0x74A310)
#define GetFirstAtomic           ((ObjFn)0x734820)
#define SetColModel              ((SetColFn)0x4C4BC0)
#define RequestSpecialModel      ((SpecialFn)0x409D10)
#define SetMissionDoesntRequireModel ((IndexFn)0x409C90)
#define RemoveModel              ((IndexFn)0x4089A0)
#define AddToResources           ((AddResourceFn)0x4704B0)
#define RemoveFromResources      ((RemoveResourceFn)0x470510)
#define DirFindItem              ((FindItemFn)0x5324A0)
#define EXTRA_OBJECTS_DIR        (*(void **)0x8E48D0)     /* the special models in the IMG files */
#define RW_STREAM_FILENAME 2
#define RW_STREAM_READ     1
#define RW_ID_CLUMP        0x10
#define KEEP_IN_MEMORY     8
#define MISSION_REQUIRED   4

typedef struct {
    int used, refs, txd;
    uint16_t gen;
    void *clump, *atomic;
} Special;

static Special specials[MAX_SPECIAL];
static int chars_used[MAX_CHARS], num_chars;

#define PED_STORE_COUNT (*(int32_t *)0xB478F8)
#define PED_STORE_STOCK 0xB478FC
#define PED_INFO_SIZE   0x44

/* How many ped models the store at base holds: 278 for the stock one. SA-MP
 * points AddPedModel at a bigger store of its own (319 in R1), filled by a
 * loop ending in cmp edx, end just before it writes the new base in. 0 when
 * that code isn't found. */
static int ped_store_size(uint32_t base)
{
    static uint32_t known_base;
    static int known_size;
    MEMORY_BASIC_INFORMATION mbi;
    uint8_t *img, *p, *q, *r, *lo, *stop;
    uint32_t size, end;
    if (base == PED_STORE_STOCK)
        return 278;
    if (base == known_base)
        return known_size;
    known_base = base, known_size = 0;
    if (!VirtualQuery((void *)base, &mbi, sizeof mbi) || mbi.Type != MEM_IMAGE)
        return 0;
    img = mbi.AllocationBase;
    if (AT(img, 0, uint16_t) != 0x5A4D)
        return 0;
    size = AT(img + AT(img, 0x3C, int32_t), 0x50, uint32_t);    /* SizeOfImage */
    for (p = img; p < img + size && VirtualQuery(p, &mbi, sizeof mbi); p = stop) {
        stop = (uint8_t *)mbi.BaseAddress + mbi.RegionSize;
        if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) ||
            !(mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ |
                                PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
            continue;
        if (stop > img + size)
            stop = img + size;
        for (q = p; q + 10 <= stop; q++) {
            /* mov dword [4C67ADh], base */
            if (q[0] != 0xC7 || q[1] != 0x05 || *(uint32_t *)(q + 2) != 0x4C67AD || *(uint32_t *)(q + 6) != base)
                continue;
            for (lo = q - p > 0x60 ? q - 0x60 : p, r = q - 6; r >= lo; r--)
                if (r[0] == 0x81 && r[1] == 0xFA) {
                    end = *(uint32_t *)(r + 2);
                    known_size = end > base + 4 ? (int)((end - base - 4) / PED_INFO_SIZE) : 0;
                    return known_size;
                }
        }
    }
    return 0;
}

/* The AddPedModel the IDE loader calls, so a limit adjuster's is followed;
 * NULL when it is the stock code and its store is full (it doesn't check). */
static AddPedFn add_ped_model(void)
{
    uint8_t *call = (uint8_t *)0x5B74A7, *fn;
    fn = call[0] == 0xE8 ? call + 5 + *(int32_t *)(call + 1) : (uint8_t *)0x4C67A0;
    if (fn[0] == 0xA1 && *(uint32_t *)(fn + 1) == 0xB478F8 &&
        (fn[0xB] != 0x81 || fn[0xC] != 0xC6 || PED_STORE_COUNT >= ped_store_size(*(uint32_t *)(fn + 0xD))))
        return NULL;
    return (AddPedFn)(void *)fn;
}

static uint8_t *txd_def(int index)
{
    uint8_t *pool = TXD_POOL;
    if (!pool || index < 0 || index >= AT(pool, 8, int32_t) || (AT(pool, 4, uint8_t *)[index] & 0x80))
        return NULL;
    return AT(pool, 0, uint8_t *) + index * TXD_SIZE;
}

static void txd_release(int index)
{
    uint8_t *def;
    TxdRemoveRefWithoutDelete(index);
    if ((def = txd_def(index)) && AT(def, 4, int16_t) <= 0 && AT(def, 0, void *))
        RemoveTxd(index);
}

static Special *special_of(int32_t handle)
{
    int i = (handle & 0xFFFF) - 1;
    if (i < 0 || i >= MAX_SPECIAL || !specials[i].used || specials[i].gen != (uint16_t)((uint32_t)handle >> 16))
        return NULL;
    return &specials[i];
}

void *cleospecial_clump(int32_t handle)
{
    Special *m = special_of(handle);
    return m ? m->clump : NULL;
}

int cleospecial_hold(int32_t handle)
{
    Special *m = special_of(handle);
    if (m)
        m->refs++;
    return m != NULL;
}

void cleospecial_release(int32_t handle)
{
    Special *m = special_of(handle);
    if (!m || --m->refs > 0)
        return;
    RpClumpDestroy(m->clump);       /* its atomics with it: CLEO+ destroys the atomic first, then again in the clump */
    txd_release(m->txd);
    memset(m, 0, sizeof *m);
}

int cleospecial_char_used(int id)
{
    int i;
    for (i = 0; i < num_chars; i++)
        if (chars_used[i] == id)
            return 1;
    return 0;
}

/* A game restart lets go of the special characters, as CLEO+ does; their
 * ids stay known to 0E9E, which offers them again. */
void cleospecial_restart(void)
{
    int i;
    for (i = 0; i < num_chars; i++) {
        SetMissionDoesntRequireModel(chars_used[i]);
        RemoveModel(chars_used[i]);
    }
}

static int from_lua(Script *s) { return memcmp(s->name, "moonsamp", 8) == 0; }

/* 0F00 load_special_model dff txd -> handle, without the extensions */
int8_t __stdcall cleospecial_0F00(Script *s)
{
    static uint16_t gen;
    char dff[136], txd[136], buf[128];
    void *stream, *clump = NULL, *atomic = NULL;
    uint8_t *def;
    int i, index, loaded;
    lstrcpynA(dff, script_string(s, buf, sizeof buf), 128);
    lstrcpynA(txd, script_string(s, buf, sizeof buf), 128);
    lstrcatA(dff, ".dff");
    lstrcatA(txd, ".txd");
    for (i = 0; i < MAX_SPECIAL && specials[i].used; i++)
        ;
    /* the slot is named with the extension, as in CLEO+, so no game TXD is
     * replaced; one already loaded is shared, not loaded again */
    index = -1;
    if (i < MAX_SPECIAL && (index = FindTxdSlot(txd)) == -1)
        index = AddTxdSlot(txd);
    def = txd_def(index);
    loaded = def && (AT(def, 0, void *) || LoadTxd(index, txd));
    if (loaded) {
        TxdAddRef(index);
        PushCurrentTxd();
        SetCurrentTxd(index);
        if ((stream = RwStreamOpen(RW_STREAM_FILENAME, RW_STREAM_READ, dff))) {
            if (RwStreamFindChunk(stream, RW_ID_CLUMP, NULL, NULL) && (clump = RpClumpStreamRead(stream))
                && !(atomic = GetFirstAtomic(clump))) {
                RpClumpDestroy(clump);
                clump = NULL;
            }
            RwStreamClose(stream, NULL);
        }
        PopCurrentTxd();
        if (!clump)
            txd_release(index);
    }
    if (clump) {
        Special *m = &specials[i];
        gen = gen == 0x7FFF ? 1 : gen + 1;
        m->used = 1, m->refs = 1, m->gen = gen, m->txd = index;
        m->clump = clump, m->atomic = atomic;
        ScriptParams[0].i = (int32_t)gen << 16 | (i + 1);
    } else {
        ScriptParams[0].i = 0;
    }
    script_store(s, 1);
    script_cond(s, clump != NULL);
    return 0;
}

/* 0F01 remove_special_model handle */
int8_t __stdcall cleospecial_0F01(Script *s)
{
    cleospecial_release(script_int(s));
    return 0;
}

/* 0F05 get_special_model_data handle -> clump atomic txdIndex */
int8_t __stdcall cleospecial_0F05(Script *s)
{
    Special *m = special_of(script_int(s));
    ScriptParams[0].p = m ? m->clump : NULL;
    ScriptParams[1].p = m ? m->atomic : NULL;
    ScriptParams[2].i = m ? m->txd : -1;
    script_store(s, 3);
    return 0;
}

/* 0E9A load_special_character_for_id id name: a ped model id that has no
 * model gets one, set up like model 290. A name the special models don't
 * have does nothing: the game would point the id at whatever its stack held,
 * and modloader reads a null entry. SA-MP gives most story characters skins
 * of their own, so they aren't special models there. */
int8_t __stdcall cleospecial_0E9A(Script *s)
{
    char buf[128];
    uint8_t *mi, *base;
    int id = script_int(s);
    const char *name = script_string(s, buf, sizeof buf);
    uint32_t off, size;
    if (id < 0 || id >= MODEL_COUNT || id >= 20000 || !EXTRA_OBJECTS_DIR
        || !DirFindItem(EXTRA_OBJECTS_DIR, name, &off, &size))
        return 0;
    if ((mi = MODEL_INFOS[id])) {
        if (((ModelTypeFn)(*(void ***)mi)[MI_VT_MODEL_TYPE])(mi) != MODEL_TYPE_PED)
            return 0;   /* CLEO+ would load a ped into it */
    } else {
        AddPedFn add = add_ped_model();
        if (!add || !(mi = add(id)))
            return 0;
        SetColModel(mi, PED_COL_MODEL, 0);
        AT(mi, 0x28, uint32_t) = 4;     /* CIVMALE */
        AT(mi, 0x2C, uint32_t) = 41;    /* stat */
        if ((base = MODEL_INFOS[PED_TEMPLATE])) {
            AT(mi, 0x24, int32_t) = AT(base, 0x24, int32_t);    /* anim group */
            memcpy(mi + 0x30, base + 0x30, 4);                   /* cars it can drive, ped flags */
            memcpy(mi + 0x38, base + 0x38, 12);                  /* radios, race, audio type, voices */
        }
    }
    if (!cleospecial_char_used(id) && num_chars < MAX_CHARS)
        chars_used[num_chars++] = id;
    RequestSpecialModel(id, name, KEEP_IN_MEMORY | MISSION_REQUIRED);
    if (!from_lua(s))
        AddToResources(RESOURCE_MANAGER, id, 2, s);
    return 0;
}

/* 0E9B unload_special_character_from_id id */
int8_t __stdcall cleospecial_0E9B(Script *s)
{
    uint8_t *mi;
    int id = script_int(s);
    if (id < 0 || id >= MODEL_COUNT || !cleospecial_char_used(id))
        return 0;
    if (from_lua(s) || RemoveFromResources(RESOURCE_MANAGER, id, 2, s))
        SetMissionDoesntRequireModel(id);
    if ((mi = MODEL_INFOS[id]) && AT(mi, 8, uint16_t) == 0)
        RemoveModel(id);
    return 0;
}
