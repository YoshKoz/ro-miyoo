/* NPC script interpreter: loads a map's .rnpc (tools/ro_npc.py) and runs its bytecode. See npcvm.h. */
#include "npcvm.h"
#include "core.h"
#include "ro_jobs.h"

#include <ctype.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VM_STACK 256
#define VM_FRAMES 32
#define VM_VARS 1024
#define VM_NAME 40
#define VM_LOCAL_CHAR_ID 150000
#define VM_LOCAL_ACCOUNT_ID 2000000
#define NONE32 0xFFFFFFFFu

typedef struct { int s; int i; char str[RO_VM_STR]; } Val;

typedef struct {
    uint8_t scope;
    int owner;                     /* call serial (.@), NPC index (.x), 0 otherwise */
    int idx;
    char name[VM_NAME];
    Val v;
} Var;

typedef struct { uint32_t ret; int bp, argc, serial; } Frame;

/* Commands the VM implements; tools/ro_npc.py VM_COMMANDS must list exactly these (tools/test_ro_npc.py). */
enum {
    C_MES, C_NEXT, C_CLOSE, C_CLOSE2, C_SELECT, C_PROMPT, C_MENU, C_WARP, C_STRCHARINFO, C_COUNTITEM, C_DELITEM,
    C_GETITEM, C_RAND, C_CHECKWEIGHT, C_GETEXP, C_PERCENTHEAL, C_HEAL, C_SAVEPOINT, C_OPENSTORAGE,
    C_ENABLENPC, C_DISABLENPC, C_HIDEONNPC, C_HIDEOFFNPC, C_JOBCHANGE, C_GETSKILLLV, C_CHECKQUEST, C_SETQUEST,
    C_CHANGEQUEST, C_COMPLETEQUEST, C_ERASEQUEST, C_ISEQUIPPED, C_GETEQUIPISEQUIPED, C_GETEQUIPID, C_GETEQUIPNAME,
    C_GETEQUIPREFINERYCNT, C_GETEQUIPISENABLEREF, C_GETEQUIPWEAPONLV, C_GETEQUIPPERCENTREFINERY,
    C_SUCCESSREFITEM, C_FAILEDREFITEM, C_GETBROKENID, C_GETITEMINFO, C_CHECKRIDING, C_CHECKFALCON, C_CHECKCART,
    C_GETTIMETICK, C_GETCHARID, C_PLAYERATTACHED, C_STRNPCINFO, C_CHECKRE, C_EMOTION,
    C_SPECIALEFFECT, C_SPECIALEFFECT2, C_CUTIN, C_SOUNDEFFECT, C_MISCEFFECT, C_MAPANNOUNCE, C_ANNOUNCE, C_MESSAGE,
    C_DISPBOTTOM, C_VIEWPOINT, C_GETITEMNAME, C_COMPARE,
    C_SC_START, C_SC_END, C_GETITEM2, C_DELITEM2, C_COUNTITEM2, C_ITEMSKILL,
    C_MONSTER, C_KILLMONSTER, C_MOBCOUNT, C_GETLOOK, C_SETLOOK, C_NPCTALK, C_SLEEP2,
    C_DELETEARRAY, C_INPUT, C_GETEQUIPREFINECOST, C_GETEQUIPARMORLV, C_DOWNREFITEM,
    C_ISMOUNTING, C_SOUNDEFFECTALL, C_BASICSKILLCHECK, C_GETBATTLEFLAG, C_IMPLODE,
    C_CLOSE3, C_DISABLE_ITEMS, C_ENABLE_ITEMS,
    C_GETEQUIPCARDID, C_GETEQUIPCARDCNT, C_GETITEMSLOTS,
    C_COPYARRAY,
    C_ATTACHRID, C_CHARAT, C_COUNTSTR, C_DELCHAR, C_DETACHRID, C_DONPCEVENT, C_EACLASS,
    C_EXPLODE, C_GETD, C_GETGMLEVEL, C_GETGUILDNAME, C_GETMAPXY, C_GETNPCID, C_GETPARTNERID,
    C_GETPARTYMEMBER, C_GETSTRLEN, C_GETTIME, C_GUILDOPENSTORAGE, C_INITNPCTIMER,
    C_ISBEGIN_QUEST, C_ISLOGGEDIN, C_LOGMES, C_MARRIAGE, C_MERCENARY_GET_FAITH,
    C_MERCENARY_SET_FAITH, C_NPCSKILL, C_OPENMAIL, C_PROGRESSBAR, C_REFINEUI, C_REPAIR,
    C_RESETSKILL, C_SETCART, C_SETRIDING, C_SKILL, C_SPRINTF, C_STOPNPCTIMER,
    C_STRTOUPPER, C_SUBSTR, C_VIP_STATUS, C_WEDDING, C_COUNT
};
static const char *const CMD_NAMES[C_COUNT] = {
    "mes", "next", "close", "close2", "select", "prompt", "menu", "warp", "strcharinfo", "countitem", "delitem",
    "getitem", "rand", "checkweight", "getexp", "percentheal", "heal", "savepoint", "openstorage",
    "enablenpc", "disablenpc", "hideonnpc", "hideoffnpc", "jobchange", "getskilllv", "checkquest", "setquest",
    "changequest", "completequest", "erasequest", "isequipped", "getequipisequiped", "getequipid", "getequipname",
    "getequiprefinerycnt", "getequipisenableref", "getequipweaponlv", "getequippercentrefinery",
    "successrefitem", "failedrefitem", "getbrokenid", "getiteminfo", "checkriding", "checkfalcon", "checkcart",
    "gettimetick", "getcharid", "playerattached", "strnpcinfo", "checkre", "emotion",
    "specialeffect", "specialeffect2", "cutin", "soundeffect", "misceffect", "mapannounce", "announce", "message",
    "dispbottom", "viewpoint", "getitemname", "compare",
    "sc_start", "sc_end", "getitem2", "delitem2", "countitem2", "itemskill",
    "monster", "killmonster", "mobcount", "getlook", "setlook", "npctalk", "sleep2",
    "deletearray", "input", "getequiprefinecost", "getequiparmorlv", "downrefitem",
    "ismounting", "soundeffectall", "basicskillcheck", "getbattleflag", "implode",
    "close3", "disable_items", "enable_items",
    "getequipcardid", "getequipcardcnt", "getitemslots",
    "copyarray",
    "attachrid", "charat", "countstr", "delchar", "detachrid", "donpcevent", "eaclass",
    "explode", "getd", "getgmlevel", "getguildname", "getmapxy", "getnpcid", "getpartnerid",
    "getpartymember", "getstrlen", "gettime", "guildopenstorage", "initnpctimer",
    "isbegin_quest", "isloggedin", "logmes", "marriage", "mercenary_get_faith",
    "mercenary_set_faith", "npcskill", "openmail", "progressbar", "refineui", "repair",
    "resetskill", "setcart", "setriding", "skill", "sprintf", "stopnpctimer",
    "strtoupper", "substr", "vip_status", "wedding",
};

struct RoNpcVm {
    /* program */
    uint8_t *blob;                 /* the whole file; strings point into a copy with terminators */
    char *strbuf;
    const char **str;
    int n_str;
    int16_t *cmd;                  /* string index -> C_* or -1 */
    const uint8_t *code;
    uint32_t code_len;
    RoScriptNpc *npc;
    int n_npc;
    /* run state */
    int state, talker, event;
    uint32_t pc;
    int running;
    Val stack[VM_STACK];
    int sp;
    Frame frames[VM_FRAMES];
    int fp, serial;
    int wait_kind;                 /* the waiting command (C_*) */
    char lines[RO_VM_LINES][RO_VM_STR];
    int n_lines;
    char choices[RO_VM_CHOICES][RO_VM_STR];
    int choice_num[RO_VM_CHOICES]; /* overall 1-based option number of each shown choice */
    int choice_arg[RO_VM_CHOICES]; /* menu: the argument each shown choice came from */
    int n_choices;
    int end_after_close;           /* close: the script ends once the button is pressed */
    char warp_map[RO_NAME_LEN];
    int warp_x, warp_y, warp_pending;
    int storage_pending;           /* openstorage requested; UI opens RO_UI_STORAGE once dialog closes */
    /* pending input() target while waiting on RO_VM_MENU */
    int input_scope, input_idx, input_has_min, input_min;
    char input_name[VM_NAME];
    int input_vals[RO_VM_CHOICES];
    /* variables */
    Var vars[VM_VARS];
    int n_vars;
};

/* ---------------------------------------------------------------- program */

RoNpcVm *ro_vm_new(void) {
    RoNpcVm *vm = (RoNpcVm *)calloc(1, sizeof *vm);
    if (vm) vm->talker = -1;
    return vm;
}

static void drop_vars(RoNpcVm *vm, int scope, int owner, int any_owner) {
    int k = 0;
    for (int i = 0; i < vm->n_vars; i++) {
        Var *v = &vm->vars[i];
        if (v->scope == scope && (any_owner || v->owner == owner)) continue;
        if (k != i) vm->vars[k] = *v;
        k++;
    }
    vm->n_vars = k;
}

void ro_vm_abort(RoNpcVm *vm) {
    if (!vm) return;
    vm->state = RO_VM_IDLE;
    vm->running = 0;
    vm->talker = -1;
    vm->n_lines = vm->n_choices = 0;
    vm->sp = vm->fp = 0;
    vm->end_after_close = 0;
    vm->warp_pending = 0;
    vm->storage_pending = 0;
    drop_vars(vm, RO_VS_LOCAL, 0, 1);
}

int ro_vm_take_storage(RoNpcVm *vm) {
    if (!vm || !vm->storage_pending) return 0;
    vm->storage_pending = 0;
    return 1;
}

void ro_vm_unload(RoNpcVm *vm) {
    if (!vm) return;
    ro_vm_abort(vm);
    free(vm->blob); free(vm->strbuf); free(vm->str); free(vm->cmd); free(vm->npc);
    vm->blob = NULL; vm->strbuf = NULL; vm->str = NULL; vm->cmd = NULL; vm->npc = NULL;
    vm->code = NULL; vm->code_len = 0; vm->n_str = vm->n_npc = 0;
    drop_vars(vm, RO_VS_NPC, 0, 1);
}

void ro_vm_free(RoNpcVm *vm) {
    if (!vm) return;
    ro_vm_unload(vm);
    free(vm);
}

static uint32_t rd16(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8; }
static uint32_t rd32(const uint8_t *b) { return rd16(b) | rd16(b + 2) << 16; }

/* Every jump/call target and string operand is checked once here, so the run loop can trust the code. */
static int verify_code(const RoNpcVm *vm) {
    uint32_t pc = 0;
    while (pc < vm->code_len) {
        int op = vm->code[pc++];
        uint32_t need = 0;
        switch (op) {
        case RO_OP_PUSH_INT: case RO_OP_JMP: case RO_OP_JZ: case RO_OP_JNZ: need = 4; break;
        case RO_OP_PUSH_STR: need = 2; break;
        case RO_OP_LOAD: case RO_OP_STORE: case RO_OP_ARRSIZE: case RO_OP_CMD: case RO_OP_UNSUP: need = 3; break;
        case RO_OP_CALL: need = 5; break;
        case RO_OP_PARAM: case RO_OP_SETPARAM: need = 1; break;
        default: if (op >= RO_OP_COUNT) return 0;
        }
        if (pc + need > vm->code_len) return 0;
        if (op == RO_OP_PUSH_STR || op == RO_OP_LOAD || op == RO_OP_STORE || op == RO_OP_ARRSIZE ||
            op == RO_OP_CMD || op == RO_OP_UNSUP)
            if ((int)rd16(vm->code + pc) >= vm->n_str) return 0;
        if ((op == RO_OP_LOAD || op == RO_OP_STORE || op == RO_OP_ARRSIZE) && (vm->code[pc + 2] & 0x7F) >= RO_VS_COUNT)
            return 0;
        if ((op == RO_OP_JMP || op == RO_OP_JZ || op == RO_OP_JNZ || op == RO_OP_CALL) && rd32(vm->code + pc) >= vm->code_len)
            return 0;
        pc += need;
    }
    return 1;
}

int ro_vm_load_mem(RoNpcVm *vm, const uint8_t *b, long len) {
    if (!vm) return 0;
    ro_vm_unload(vm);
    if (len < 12 || memcmp(b, "RNPC", 4) != 0 || rd16(b + 4) != 1) return 0;
    vm->blob = (uint8_t *)malloc((size_t)len);
    if (!vm->blob) return 0;
    memcpy(vm->blob, b, (size_t)len);
    b = vm->blob;
    long p = 6;
    int ns = (int)rd16(b + p);
    p += 2;
    long strbytes = 0, q = p;
    for (int i = 0; i < ns; i++) {
        if (q + 2 > len) goto bad;
        long l = (long)rd16(b + q);
        if (q + 2 + l > len) goto bad;
        strbytes += l + 1;
        q += 2 + l;
    }
    vm->strbuf = (char *)malloc((size_t)strbytes + 1);
    vm->str = (const char **)calloc((size_t)ns + 1, sizeof *vm->str);
    vm->cmd = (int16_t *)malloc(((size_t)ns + 1) * sizeof *vm->cmd);
    if (!vm->strbuf || !vm->str || !vm->cmd) goto bad;
    char *o = vm->strbuf;
    for (int i = 0; i < ns; i++) {
        int l = (int)rd16(b + p);
        memcpy(o, b + p + 2, (size_t)l);
        o[l] = 0;
        vm->str[i] = o;
        vm->cmd[i] = -1;
        for (int c = 0; c < C_COUNT; c++) if (strcmp(o, CMD_NAMES[c]) == 0) vm->cmd[i] = (int16_t)c;
        o += l + 1;
        p += 2 + l;
    }
    vm->n_str = ns;
    if (p + 4 > len) goto bad;
    vm->code_len = rd32(b + p);
    p += 4;
    if (p + (long)vm->code_len + 2 > len) goto bad;
    vm->code = b + p;
    p += vm->code_len;
    if (!verify_code(vm)) goto bad;
    int nn = (int)rd16(b + p);
    p += 2;
    if (p + 25L * nn != len) goto bad;
    vm->npc = (RoScriptNpc *)calloc((size_t)nn + 1, sizeof *vm->npc);
    if (!vm->npc) goto bad;
    for (int i = 0; i < nn; i++, p += 25) {
        RoScriptNpc *n = &vm->npc[i];
        n->x = (int)rd16(b + p); n->y = (int)rd16(b + p + 2); n->dir = b[p + 4] & 7;
        uint32_t name = rd16(b + p + 5), spr = rd16(b + p + 7);
        n->xs = (int)rd16(b + p + 9); n->ys = (int)rd16(b + p + 11);
        n->click = rd32(b + p + 13); n->on_init = rd32(b + p + 17); n->on_touch = rd32(b + p + 21);
        if ((int)name >= ns || (spr != 0xFFFF && (int)spr >= ns)) goto bad;
        if (n->click >= vm->code_len || (n->on_init != NONE32 && n->on_init >= vm->code_len) ||
            (n->on_touch != NONE32 && n->on_touch >= vm->code_len)) goto bad;
        n->name = vm->str[name];
        n->sprite = spr == 0xFFFF ? NULL : vm->str[spr];
    }
    vm->n_npc = nn;
    return 1;
bad:
    ro_vm_unload(vm);
    return 0;
}

int ro_vm_load(RoNpcVm *vm, const char *path) {
    if (!vm) return 0;
    ro_vm_unload(vm);
    FILE *f = fopen(path, "rb");
    if (!f) return 1;   /* no scripts converted for this map */
    long len = -1;
    if (fseek(f, 0, SEEK_END) == 0) len = ftell(f);
    uint8_t *b = len > 0 && fseek(f, 0, SEEK_SET) == 0 ? (uint8_t *)malloc((size_t)len) : NULL;
    int ok = b && fread(b, 1, (size_t)len, f) == (size_t)len;
    fclose(f);
    ok = ok && ro_vm_load_mem(vm, b, len);
    free(b);
    if (!ok) fprintf(stderr, "npc scripts: %s is not a readable .rnpc, no script NPCs on this map\n", path);
    return ok;
}

int ro_vm_npc_count(const RoNpcVm *vm) { return vm ? vm->n_npc : 0; }
RoScriptNpc *ro_vm_npc(RoNpcVm *vm, int i) { return vm && i >= 0 && i < vm->n_npc ? &vm->npc[i] : NULL; }

/* rAthena names: "Display#tag::Unique". A script names an NPC by its full name or its unique part. */
static int name_matches(const char *full, const char *want) {
    if (strcmp(full, want) == 0) return 1;
    const char *u = strstr(full, "::");
    return u && strcmp(u + 2, want) == 0;
}

int ro_vm_npc_find(const RoNpcVm *vm, const char *name) {
    if (!vm || !name) return -1;
    for (int i = 0; i < vm->n_npc; i++) if (name_matches(vm->npc[i].name, name)) return i;
    return -1;
}

int ro_vm_state(const RoNpcVm *vm) { return vm ? vm->state : RO_VM_IDLE; }
int ro_vm_talker(const RoNpcVm *vm) { return vm ? vm->talker : -1; }
int ro_vm_lines(const RoNpcVm *vm) { return vm ? vm->n_lines : 0; }
const char *ro_vm_line(const RoNpcVm *vm, int i) { return vm && i >= 0 && i < vm->n_lines ? vm->lines[i] : ""; }
int ro_vm_choices(const RoNpcVm *vm) { return vm && vm->state == RO_VM_MENU ? vm->n_choices : 0; }
const char *ro_vm_choice(const RoNpcVm *vm, int i) { return vm && i >= 0 && i < vm->n_choices ? vm->choices[i] : ""; }

/* ---------------------------------------------------------------- values and variables */

static void set_int(Val *v, int i) { v->s = 0; v->i = i; v->str[0] = 0; }
static void set_str(Val *v, const char *s) { v->s = 1; v->i = 0; snprintf(v->str, sizeof v->str, "%s", s); }
static int as_int(const Val *v) { return v->s ? atoi(v->str) : v->i; }
static const char *as_str(const Val *v, char *tmp, size_t n) {
    if (v->s) return v->str;
    snprintf(tmp, n, "%d", v->i);
    return tmp;
}

static Var *find_var(RoNpcVm *vm, int scope, int owner, const char *name, int idx) {
    for (int i = 0; i < vm->n_vars; i++) {
        Var *v = &vm->vars[i];
        if (v->scope == scope && v->owner == owner && v->idx == idx && strcmp(v->name, name) == 0) return v;
    }
    return NULL;
}

static int owner_of(const RoNpcVm *vm, int scope) {
    if (scope == RO_VS_LOCAL) return vm->fp > 0 ? vm->frames[vm->fp - 1].serial : 0;
    if (scope == RO_VS_NPC) return vm->talker;
    return 0;
}

static void var_read(RoNpcVm *vm, int scope, const char *name, int idx, Val *out) {
    Var *v = find_var(vm, scope, owner_of(vm, scope), name, idx);
    size_t n = strlen(name);
    if (v) *out = v->v;
    else if (n && name[n - 1] == '$') set_str(out, "");
    else if (scope == RO_VS_CHAR && idx == 0 && strcmp(name, "true") == 0) set_int(out, 1);
    else set_int(out, 0);
}

/* Writing 0 or "" removes the variable, as in rAthena: only set variables take room. */
static int var_write(RoNpcVm *vm, int scope, const char *name, int idx, const Val *val) {
    int owner = owner_of(vm, scope);
    Var *v = find_var(vm, scope, owner, name, idx);
    int empty = val->s ? val->str[0] == 0 : val->i == 0;
    if (empty) {
        if (v) *v = vm->vars[--vm->n_vars];
        return 1;
    }
    if (!v) {
        if (vm->n_vars >= VM_VARS || strlen(name) >= VM_NAME) return 0;
        v = &vm->vars[vm->n_vars++];
        v->scope = (uint8_t)scope;
        v->owner = owner;
        v->idx = idx;
        snprintf(v->name, sizeof v->name, "%s", name);
    }
    size_t n = strlen(name);
    if (n && name[n - 1] == '$') {
        char tmp[16];
        set_str(&v->v, as_str(val, tmp, sizeof tmp));
        /* Permanent string variables are serialized with a u8 length in save versions 9 and 10 (max 255 bytes). */
        if ((scope == RO_VS_CHAR || scope == RO_VS_ACCOUNT || scope == RO_VS_GLOBAL) && strlen(v->v.str) > 255)
            v->v.str[255] = 0;
    } else {
        set_int(&v->v, as_int(val));
    }
    return 1;
}

typedef struct {
    const char *name;
    int scope, owner, start;
} ArrayRef;

static int array_range_contains(const Var *v, ArrayRef ref, int count) {
    return v->idx >= ref.start && v->idx - ref.start < count &&
           v->scope == ref.scope && v->owner == ref.owner && strcmp(v->name, ref.name) == 0;
}

/* rAthena copyarray dst[start], src[start], count: copy live elements, zero-fill a short source,
 * and handle overlapping ranges by snapshotting the source before clearing the destination. */
static int copy_array_elems(RoNpcVm *vm, ArrayRef dst, ArrayRef src, int count) {
    if (count <= 0 || src.start < 0 || dst.start < 0 ||
        src.start == INT_MAX || dst.start == INT_MAX) return 1;
    if (dst.scope == src.scope && dst.owner == src.owner && dst.start == src.start &&
        strcmp(dst.name, src.name) == 0) return 1;

    /* Keep highest index + 1 representable for getarraysize. */
    if (count > INT_MAX - dst.start) count = INT_MAX - dst.start;
    int src_count = count < INT_MAX - src.start ? count : INT_MAX - src.start;
    int n_copy = 0, n_replace = 0;
    for (int i = 0; i < vm->n_vars; i++) {
        n_copy += array_range_contains(&vm->vars[i], src, src_count);
        n_replace += array_range_contains(&vm->vars[i], dst, count);
    }
    if (vm->n_vars - n_replace + n_copy > VM_VARS) return 0;

    /* Snapshot live source elements before removing the destination range. This handles
     * overlap, clears missing entries, and bounds work by VM_VARS even for a huge sparse range. */
    struct CopyElem { int offset; Val value; };
    struct CopyElem *copy = n_copy ? malloc((size_t)n_copy * sizeof *copy) : NULL;
    if (n_copy && !copy) return 0;
    int copied = 0, kept = 0;
    for (int i = 0; i < vm->n_vars; i++) {
        const Var *v = &vm->vars[i];
        if (array_range_contains(v, src, src_count))
            copy[copied++] = (struct CopyElem){ v->idx - src.start, v->v };
        if (!array_range_contains(v, dst, count)) vm->vars[kept++] = *v;
    }
    vm->n_vars = kept;
    for (int i = 0; i < copied; i++) {
        /* The capacity check above accounts for every element that can be written. */
        var_write(vm, dst.scope, dst.name, dst.start + copy[i].offset, &copy[i].value);
    }
    free(copy);
    return 1;
}

int ro_vm_get_int(const RoNpcVm *vm, int scope, const char *name, int idx) {
    if (!vm) return 0;
    for (int i = 0; i < vm->n_vars; i++) {
        const Var *v = &vm->vars[i];
        if (v->scope == scope && v->idx == idx && strcmp(v->name, name) == 0) return as_int(&v->v);
    }
    return 0;
}

static int is_perm(int scope) { return scope == RO_VS_CHAR || scope == RO_VS_ACCOUNT || scope == RO_VS_GLOBAL; }

int ro_vm_perm_count(const RoNpcVm *vm) {
    int n = 0;
    for (int i = 0; vm && i < vm->n_vars; i++) n += is_perm(vm->vars[i].scope);
    return n;
}

int ro_vm_perm_get(const RoNpcVm *vm, int i, int *scope, const char **name, int *idx, int *ival, const char **str) {
    for (int k = 0; vm && k < vm->n_vars; k++) {
        const Var *v = &vm->vars[k];
        if (!is_perm(v->scope) || i-- > 0) continue;
        *scope = v->scope; *name = v->name; *idx = v->idx;
        *ival = v->v.s ? 0 : v->v.i;
        *str = v->v.s ? v->v.str : NULL;
        return 1;
    }
    return 0;
}

/* Count active or completed script quests, optionally copying a window of IDs. */
int ro_vm_quests(const RoNpcVm *vm, int first, int *ids, int max) {
    int count = 0;
    for (int i = 0; vm && i < vm->n_vars; i++) {
        const Var *v = &vm->vars[i];
        if (v->scope != RO_VS_CHAR || v->v.s || v->v.i <= 0 || strcmp(v->name, "__quest") != 0) continue;
        if (ids && count >= first && count - first < max) ids[count - first] = v->idx;
        count++;
    }
    return count;
}

int ro_vm_perm_set(RoNpcVm *vm, int scope, const char *name, int idx, int ival, const char *str) {
    size_t n = name ? strlen(name) : 0;
    if (!vm || !is_perm(scope) || n == 0 || n >= VM_NAME || idx < 0) return 0;
    for (size_t k = 0; k < n; k++)
        if (name[k] <= ' ' || name[k] > '~') return 0;
    if ((name[n - 1] == '$') != (str != NULL) || (str && strlen(str) >= 256)) return 0;
    Val v;
    if (str) set_str(&v, str); else set_int(&v, ival);
    int saved_fp = vm->fp, saved_talker = vm->talker;   /* permanent scopes have owner 0 whatever the run state */
    int ok = var_write(vm, scope, name, idx, &v);
    vm->fp = saved_fp; vm->talker = saved_talker;
    return ok;
}

void ro_vm_set_int(RoNpcVm *vm, int scope, const char *name, int idx, int value) {
    if (!vm) return;
    Val v;
    set_int(&v, value);
    var_write(vm, scope, name, idx, &v);
}

/* ---------------------------------------------------------------- dialog */

static void add_line(RoNpcVm *vm, const char *s) {
    if (vm->n_lines == RO_VM_LINES) {
        memmove(vm->lines[0], vm->lines[1], sizeof vm->lines[0] * (RO_VM_LINES - 1));
        vm->n_lines--;
    }
    snprintf(vm->lines[vm->n_lines++], RO_VM_STR, "%s", s);
}

/* Stop the script with a dialog naming what is missing, so a gap is visible instead of a silent skip. */
static int stop_unsupported(RoWorld *w, const char *fmt, ...) {
    RoNpcVm *vm = w->vm;
    char what[96], line[RO_VM_STR];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(what, sizeof what, fmt, ap);
    va_end(ap);
    snprintf(line, sizeof line, "[not implemented yet: %s]", what);
    fprintf(stderr, "npc script %s: %s\n", vm->talker >= 0 ? vm->npc[vm->talker].name : "?", line);
    if (vm->event != RO_EV_CLICK) return 0;   /* nobody is talking: just stop */
    add_line(vm, line);
    vm->state = RO_VM_CLOSE;
    vm->end_after_close = 1;
    return 1;
}

/* ---------------------------------------------------------------- game state the scripts read */

/* engine RoJobId -> rAthena Job_* id (src/map/map.hpp enum e_job) across all 39 pre-renewal classes */
static const int RA_JOB[RO_JOB_COUNT] = {
    0, 1, 2, 3, 4, 5, 6, 7, 9, 11, 8, 10, 12, 14, 15, 16, 17, 18, 19, 20, 23,
    4008, 4010, 4012, 4009, 4011, 4013, 4015, 4016, 4017, 4018, 4019, 4020, 4021,
    4046, 4047, 4049, 25, 24
};

static int job_from_ra(int ra) {
    for (int j = 0; j < RO_JOB_COUNT; j++) if (RA_JOB[j] == ra) return j;
    return -1;
}

static int eaclass_from_job(int job) {
    /* EAJ_* values from the pinned rAthena ea_job_system; non-supported jobs return -1. */
    static const int EA_JOB[RO_JOB_COUNT] = {
        0x0000, 0x0001, 0x0002, 0x0003, 0x0004, 0x0005, 0x0006,
        0x0101, 0x0102, 0x0103, 0x0104, 0x0105, 0x0106,
        0x0201, 0x0204, 0x0202, 0x0206, 0x0205, 0x0203, 0x0203,
        0x0100,
        0x1101, 0x1102, 0x1103, 0x1104, 0x1105, 0x1106,
        0x1201, 0x1204, 0x1202, 0x1206, 0x1205, 0x1203, 0x1203,
        0x0007, 0x0107, 0x0207, 0x000A, 0x0009
    };
    return job >= 0 && job < RO_JOB_COUNT ? EA_JOB[job] : -1;
}

/* tools/ro_npc.py PARAMS order */
enum { P_ZENY, P_BASELEVEL, P_JOBLEVEL, P_CLASS, P_BASEJOB, P_SEX, P_HP, P_MAXHP, P_SP, P_MAXSP, P_WEIGHT,
       P_MAXWEIGHT, P_STATUSPOINT, P_SKILLPOINT, P_BASEEXP, P_JOBEXP, P_UPPER, P_BASECLASS, P_COUNT };

static int read_param(RoWorld *w, int id, int *out) {
    RoPlayer *p = RO_PL(w);
    int job = p->job_id >= 0 && p->job_id < RO_JOB_COUNT ? p->job_id : 0;
    switch (id) {
    case P_ZENY: *out = p->gold; return 1;
    case P_BASELEVEL: *out = p->level; return 1;
    case P_JOBLEVEL: *out = p->job_level; return 1;
    case P_CLASS: case P_BASEJOB: *out = RA_JOB[job]; return 1;
    case P_BASECLASS: {
        int cur = job;
        const RoJobSpec *s = ro_job_spec((RoJobId)cur);
        while (s && s->base_job != RO_JOB_NOVICE && (int)s->base_job != cur) {
            cur = (int)s->base_job;
            s = ro_job_spec((RoJobId)cur);
        }
        *out = RA_JOB[cur];
        return 1;
    }
    case P_SEX: *out = 1; return 1;          /* the player sprite is the male novice */
    case P_HP: *out = p->hp; return 1;
    case P_MAXHP: *out = p->max_hp; return 1;
    case P_SP: *out = p->sp; return 1;
    case P_MAXSP: *out = p->max_sp; return 1;
    case P_WEIGHT: *out = ro_player_weight(p); return 1;
    case P_MAXWEIGHT: *out = ro_player_max_weight(p); return 1;
    case P_STATUSPOINT: *out = p->status_points; return 1;
    case P_SKILLPOINT: *out = 0; return 1;   /* skills auto-scale with job level; 0 unspent points for job-change checks */
    case P_BASEEXP: *out = p->exp; return 1;
    case P_JOBEXP: *out = p->job_exp; return 1;
    case P_UPPER: *out = ro_job_spec((RoJobId)job)->tier == RO_TIER_TRANS ? 1 : 0; return 1;
    default: return 0;
    }
}

static const char *const PARAM_NAMES[P_COUNT] = {
    "Zeny", "BaseLevel", "JobLevel", "Class", "BaseJob", "Sex", "Hp", "MaxHp", "Sp", "MaxSp", "Weight",
    "MaxWeight", "StatusPoint", "SkillPoint", "BaseExp", "JobExp", "Upper", "BaseClass",
};

static int write_param(RoWorld *w, int id, int v) {
    RoPlayer *p = RO_PL(w);
    if (v < 0) v = 0;
    if (id == P_ZENY) { p->gold = v; return 1; }
    if (id == P_STATUSPOINT) { p->status_points = v; return 1; }
    if (id == P_SKILLPOINT) return 1;
    return 0;
}

/* Map rAthena EQI_* script equipment indices (src/map/script_constants.hpp) to RO_EQUIP_* slots. */
static int ra_eqi_to_slot(int eqi) {
    switch (eqi) {
    case 0: case 1: return RO_EQUIP_ACC;  /* EQI_ACC_L / EQI_ACC_R */
    case 2: return RO_EQUIP_FOOT;         /* EQI_SHOES */
    case 3: return RO_EQUIP_GARMENT;      /* EQI_GARMENT */
    case 6: return RO_EQUIP_HEAD;         /* EQI_HEAD_TOP (4/5 = MID/LOW) */
    case 7: return RO_EQUIP_ARMOR;        /* EQI_ARMOR */
    case 8: return RO_EQUIP_SHIELD;       /* EQI_HAND_L */
    case 9: return RO_EQUIP_WEAPON;       /* EQI_HAND_R */
    default: return -1;
    }
}

static void show_npc(RoWorld *w, const char *name, int hidden) {
    RoNpcVm *vm = w->vm;
    for (int i = 0; i < vm->n_npc; i++) {
        if (!name_matches(vm->npc[i].name, name)) continue;
        vm->npc[i].hidden = hidden;
        for (int k = 0; k < w->map.n_npcs; k++) if (w->map.npcs[k].script == i) w->map.npcs[k].hidden = hidden;
    }
}

/* quest log: a permanent character variable per quest id. 0 none, 1 active, 2 complete (checkquest returns -1, 1, 2) */
static int quest_get(RoNpcVm *vm, int id) { return ro_vm_get_int(vm, RO_VS_CHAR, "__quest", id); }
static void quest_set(RoNpcVm *vm, int id, int st) { ro_vm_set_int(vm, RO_VS_CHAR, "__quest", id, st); }

/* remove count entries at start, or every entry from start when count is negative */
static void delete_array_elems(RoNpcVm *vm, int scope, const char *name, int start, int count) {
    if (start < 0 || count == 0) return;
    int owner = owner_of(vm, scope);
    int k = 0;
    for (int i = 0; i < vm->n_vars; i++) {
        Var v = vm->vars[i];
        if (v.scope == scope && v.owner == owner && strcmp(v.name, name) == 0 && v.idx >= start) {
            if (count < 0 || v.idx < start + count) continue;
            v.idx -= count;
        }
        vm->vars[k++] = v;
    }
    vm->n_vars = k;
}

static void implode_array(RoNpcVm *vm, int scope, const char *name, const char *sep, Val *res) {
    int owner = owner_of(vm, scope);
    int max_idx = -1;
    for (int i = 0; i < vm->n_vars; i++) {
        const Var *v = &vm->vars[i];
        if (v->scope == scope && v->owner == owner && strcmp(v->name, name) == 0 && v->idx > max_idx)
            max_idx = v->idx;
    }
    char out[RO_VM_STR];
    size_t pos = 0;
    size_t slen = strlen(sep);
    out[0] = 0;
    for (int ix = 0; ix <= max_idx; ix++) {
        if (ix > 0 && slen > 0 && pos + slen < sizeof out) {
            memcpy(out + pos, sep, slen);
            pos += slen;
        }
        Val elem;
        var_read(vm, scope, name, ix, &elem);
        char tmp[16];
        const char *es = as_str(&elem, tmp, sizeof tmp);
        size_t el = strlen(es);
        if (pos + el >= sizeof out) el = sizeof out - 1 - pos;
        if (el > 0) {
            memcpy(out + pos, es, el);
            pos += el;
        }
    }
    out[pos] = 0;
    set_str(res, out);
}

static int dynamic_var_ref(const char *text, int *scope, char *name, size_t name_sz, int *idx) {
    const char *p = text;
    *idx = 0;
    if (strncmp(p, "$@", 2) == 0) *scope = RO_VS_GTEMP;
    else if (strncmp(p, "##", 2) == 0) *scope = RO_VS_ACCOUNT;
    else if (strncmp(p, ".@", 2) == 0) *scope = RO_VS_LOCAL;
    else if (*p == '.') *scope = RO_VS_NPC;
    else if (*p == '@') *scope = RO_VS_TEMP;
    else if (*p == '$') *scope = RO_VS_GLOBAL;
    else if (*p == '#') *scope = RO_VS_ACCOUNT;
    else if (*p == '\'') return 0;
    else { *scope = RO_VS_CHAR; }
    const char *bracket = strchr(text, '[');
    size_t n = bracket ? (size_t)(bracket - text) : strlen(text);
    if (n == 0 || n >= name_sz) return 0;
    if (bracket) {
        char *end = NULL;
        long value = strtol(bracket + 1, &end, 10);
        if (!end || *end != ']' || end[1] != 0 || value < 0 || value > INT_MAX) return 0;
        *idx = (int)value;
    }
    for (size_t i = 0; i < n; i++) name[i] = (char)tolower((unsigned char)text[i]);
    name[n] = 0;
    return 1;
}

static int valid_sprintf_spec(const char *fmt, size_t begin, size_t end, char conv) {
    int left = 0, plus = 0, space = 0, alternate = 0, zero = 0;
    size_t i = begin + 1;
    for (; i < end && strchr("-+ #0", fmt[i]); i++) {
        int *flag = fmt[i] == '-' ? &left : fmt[i] == '+' ? &plus : fmt[i] == ' ' ? &space :
                    fmt[i] == '#' ? &alternate : &zero;
        if (*flag) return 0;
        *flag = 1;
    }
    int width = 0;
    while (i < end && fmt[i] >= '0' && fmt[i] <= '9') {
        int digit = fmt[i++] - '0';
        if (width > (RO_VM_STR - digit) / 10) return 0;
        width = width * 10 + digit;
    }
    int precision = 0, precision_value = 0;
    if (i < end && fmt[i] == '.') {
        precision = 1;
        i++;
        while (i < end && fmt[i] >= '0' && fmt[i] <= '9') {
            int digit = fmt[i++] - '0';
            if (precision_value > (RO_VM_STR - digit) / 10) return 0;
            precision_value = precision_value * 10 + digit;
        }
    }
    if (i != end || fmt[i] != conv) return 0;
    if (conv == 's') return !plus && !space && !alternate && !zero;
    if (conv == 'c') return !plus && !space && !alternate && !zero && !precision;
    if (conv == 'd' || conv == 'i') return !alternate;
    if (conv == 'u') return !plus && !space && !alternate;
    if (conv == 'o') return !plus && !space;
    if (conv == 'x' || conv == 'X') return !plus && !space;
    if (strchr("fFeEgGaA", conv)) return 1;
    return 0;
}

static void string_command(int c, Val *args, int argc, Val *res) {
    char tmp[16], tmp2[16], out[RO_VM_STR];
    const char *s = argc > 0 ? as_str(&args[0], tmp, sizeof tmp) : "";
    int start = argc > 1 ? as_int(&args[1]) : 0;
    size_t len = strlen(s);
    switch (c) {
    case C_CHARAT:
        if (start >= 0 && (size_t)start < len) {
            char one[2] = { s[start], 0 };
            set_str(res, one);
        } else set_str(res, "");
        break;
    case C_DELCHAR:
        if (start < 0 || (size_t)start >= len) { set_str(res, s); break; }
        {
            char out[RO_VM_STR];
            size_t n = (size_t)start;
            if (n >= sizeof out) n = sizeof out - 1;
            memcpy(out, s, n);
            size_t tail = len - n - 1;
            if (tail > sizeof out - 1 - n) tail = sizeof out - 1 - n;
            memcpy(out + n, s + n + 1, tail);
            out[n + tail] = 0;
            set_str(res, out);
        }
        break;
    case C_GETSTRLEN:
        set_int(res, len > INT_MAX ? INT_MAX : (int)len);
        break;
    case C_SUBSTR: {
        int end = argc > 2 ? as_int(&args[2]) : (int)len - 1;
        if (start < 0 || end < start || (size_t)start >= len) { set_str(res, ""); break; }
        size_t n = (size_t)(end - start) + 1;
        if (n >= sizeof out) n = sizeof out - 1;
        memcpy(out, s + start, n);
        out[n] = 0;
        set_str(res, out);
        break;
    }
    case C_STRTOUPPER:
        snprintf(out, sizeof out, "%s", s);
        for (char *p = out; *p; p++) *p = (char)toupper((unsigned char)*p);
        set_str(res, out);
        break;
    case C_COUNTSTR: {
        const char *needle = argc > 1 ? as_str(&args[1], tmp2, sizeof tmp2) : "";
        int usecase = argc > 2 ? as_int(&args[2]) : 1;
        if (!*needle) { set_int(res, 0); break; }
        size_t nlen = strlen(needle);
        int count = 0;
        for (const char *p = s; *p;) {
            int match = 1;
            for (size_t i = 0; i < nlen; i++) {
                unsigned char a = (unsigned char)p[i], b = (unsigned char)needle[i];
                if (!a || (usecase ? a != b : tolower(a) != tolower(b))) { match = 0; break; }
            }
            if (match) { count++; p += nlen; }
            else p++;
        }
        set_int(res, count);
        break;
    }
    case C_SPRINTF: {
        size_t pos = 0;
        int ai = 1;
        out[0] = 0;
        for (size_t i = 0; s[i] && pos + 1 < sizeof out; i++) {
            if (s[i] != '%' || !s[i + 1]) { out[pos++] = s[i]; continue; }
            if (s[i + 1] == '%') { out[pos++] = '%'; i++; continue; }
            size_t j = i + 1;
            while (s[j] && strchr("-+ #0.123456789", s[j])) j++;
            char conv = s[j];
            if (!conv || !strchr("sdiuoxXcfeEgGaA", conv) || ai >= argc || j - i > 12 ||
                !valid_sprintf_spec(s, i, j, conv)) {
                out[pos++] = '%';
                continue;
            }
            char format[16], value[RO_VM_STR];
            size_t spec_len = j - i + 1;
            memcpy(format, s + i, spec_len);
            format[spec_len] = 0;
            int written;
            if (conv == 's') {
                const char *v = as_str(&args[ai], tmp2, sizeof tmp2);
                written = snprintf(value, sizeof value, format, v);
            } else if (conv == 'u' || conv == 'o' || conv == 'x' || conv == 'X') {
                written = snprintf(value, sizeof value, format, (unsigned int)as_int(&args[ai]));
            } else if (strchr("fFeEgGaA", conv)) {
                written = snprintf(value, sizeof value, format, (double)as_int(&args[ai]));
            } else {
                written = snprintf(value, sizeof value, format, as_int(&args[ai]));
            }
            ai++;
            if (written > 0) {
                size_t n = (size_t)written;
                if (n >= sizeof value) n = sizeof value - 1;
                if (n > sizeof out - 1 - pos) n = sizeof out - 1 - pos;
                memcpy(out + pos, value, n);
                pos += n;
            }
            i = j;
        }
        out[pos] = 0;
        set_str(res, out);
        break;
    }
    default:
        break;
    }
}

/* input() as a controller-friendly pick list: common values plus Cancel, no keyboard required. */
static void open_input_menu(RoNpcVm *vm, int scope, const char *name, int idx, int has_min, int minv, int has_max, int maxv) {
    int cand[6], nc = 0;
    if (has_min && has_max && maxv >= minv) {
        if (minv <= 1 && maxv >= 10) {
            cand[nc++] = 1; cand[nc++] = 5; cand[nc++] = 10; cand[nc++] = maxv;
        } else {
            cand[nc++] = minv;
            if (maxv - minv >= 2) cand[nc++] = minv + (maxv - minv) / 2;
            cand[nc++] = maxv;
        }
    } else if (has_min) {
        cand[nc++] = minv;
        cand[nc++] = minv + 1;
        cand[nc++] = minv + 5;
    } else if (has_max && maxv >= 1) {
        cand[nc++] = 1;
        if (maxv >= 5) cand[nc++] = 5;
        if (maxv >= 10) cand[nc++] = 10;
        cand[nc++] = maxv;
    } else {
        cand[nc++] = 1; cand[nc++] = 5; cand[nc++] = 10;
    }
    vm->n_choices = 0;
    for (int i = 0; i < nc && vm->n_choices < RO_VM_CHOICES - 1; i++) {
        int dup = 0;
        for (int j = 0; j < vm->n_choices; j++) if (vm->input_vals[j] == cand[i]) dup = 1;
        if (dup) continue;
        snprintf(vm->choices[vm->n_choices], RO_VM_STR, "%d", cand[i]);
        vm->input_vals[vm->n_choices] = cand[i];
        vm->choice_num[vm->n_choices] = vm->n_choices + 1;
        vm->choice_arg[vm->n_choices] = vm->n_choices + 1;
        vm->n_choices++;
    }
    int has_zero = 0;
    for (int j = 0; j < vm->n_choices; j++) if (vm->input_vals[j] == 0) has_zero = 1;
    if (!has_zero && vm->n_choices < RO_VM_CHOICES) {
        snprintf(vm->choices[vm->n_choices], RO_VM_STR, "0 (Cancel)");
        vm->input_vals[vm->n_choices] = 0;
        vm->choice_num[vm->n_choices] = vm->n_choices + 1;
        vm->choice_arg[vm->n_choices] = vm->n_choices + 1;
        vm->n_choices++;
    }
    vm->input_scope = scope;
    vm->input_idx = idx;
    vm->input_has_min = has_min;
    vm->input_min = minv;
    snprintf(vm->input_name, sizeof vm->input_name, "%.*s", (int)(sizeof vm->input_name - 1), name);
    vm->state = RO_VM_MENU;
    vm->wait_kind = C_INPUT;
}

static void open_menu(RoNpcVm *vm, Val *args, int argc, int kind) {
    vm->n_choices = 0;
    int num = 0;
    for (int a = 0; a < argc; a++) {
        char tmp[16];
        const char *s = as_str(&args[a], tmp, sizeof tmp);
        /* each argument holds one or more options separated by ':'; an empty option keeps its number, unshown */
        for (;;) {
            const char *e = strchr(s, ':');
            int l = e ? (int)(e - s) : (int)strlen(s);
            num++;
            if (l > 0 && vm->n_choices < RO_VM_CHOICES) {
                snprintf(vm->choices[vm->n_choices], RO_VM_STR, "%.*s", l, s);
                vm->choice_num[vm->n_choices] = num;
                vm->choice_arg[vm->n_choices] = a + 1;
                vm->n_choices++;
            }
            if (!e) break;
            s = e + 1;
        }
    }
    vm->state = RO_VM_MENU;
    vm->wait_kind = kind;
}

/* One command; args are the argc values the compiler pushed. Returns 1 to go on, 0 when the script must stop
 * (a wait leaves vm->state set; an error ends the script). The result goes to *res. */
static int command(RoWorld *w, int c, Val *args, int argc, Val *res) {
    RoNpcVm *vm = w->vm;
    RoPlayer *p = RO_PL(w);
    char tmp[16];
#define ARGI(k) ((k) < argc ? as_int(&args[k]) : 0)
#define ARGS(k) ((k) < argc ? as_str(&args[k], tmp, sizeof tmp) : "")
    set_int(res, 0);
    if (c == C_CHARAT || c == C_COUNTSTR || c == C_DELCHAR || c == C_GETSTRLEN ||
        c == C_SPRINTF || c == C_STRTOUPPER || c == C_SUBSTR) {
        string_command(c, args, argc, res);
        return 1;
    }
    switch (c) {
    case C_MES:
        for (int k = 0; k < argc; k++) add_line(vm, ARGS(k));
        return 1;
    case C_NEXT:
        vm->state = RO_VM_NEXT;
        vm->wait_kind = c;
        return 0;
    case C_CLOSE: case C_CLOSE2: case C_CLOSE3:
        vm->state = RO_VM_CLOSE;
        vm->wait_kind = c;
        return 0;
    case C_SELECT: case C_PROMPT: case C_MENU:
        open_menu(vm, args, argc, c);
        return 0;
    case C_WARP: {
        const char *m = ARGS(0);
        if (vm->event == RO_EV_INIT) return 1;   /* OnInit runs while a map loads: nobody to move, no nested load */
        if (strcmp(m, "SavePoint") == 0) {
            snprintf(vm->warp_map, sizeof vm->warp_map, "%s", w->save_map);
            vm->warp_x = w->save_x;
            vm->warp_y = -1 - w->save_y;      /* negative: already an engine row */
        } else {
            if (strlen(m) >= sizeof vm->warp_map) return stop_unsupported(w, "warp to %s", m) && 0;
            snprintf(vm->warp_map, sizeof vm->warp_map, "%s", m);
            vm->warp_x = ARGI(1);
            vm->warp_y = ARGI(2);
        }
        vm->warp_pending = 1;    /* done when the script stops: the map change replaces this program */
        return 1;
    }
    case C_STRCHARINFO:
        if (ARGI(0) == 0) set_str(res, "Adventurer");   /* the game has no character names */
        else if (ARGI(0) == 3) set_str(res, w->map.name); /* current map name */
        else set_str(res, "");                          /* party / guild: none offline */
        return 1;
    case C_GETD: {
        int scope, idx;
        char name[VM_NAME];
        Val value;
        if (dynamic_var_ref(ARGS(0), &scope, name, sizeof name, &idx)) {
            var_read(vm, scope, name, idx, &value);
            *res = value;
        }
        return 1;
    }
    case C_EXPLODE: {
        if (argc < 4 || args[0].s || !args[1].s || args[2].s) return 1;
        int scope = ARGI(0), first = ARGI(2);
        char src_tmp[16], delim_tmp[16];
        const char *name = args[1].str;
        const char *src = as_str(&args[3], src_tmp, sizeof src_tmp);
        const char *delimiter = argc > 4 ? as_str(&args[4], delim_tmp, sizeof delim_tmp) : " ";
        if (scope < 0 || scope >= RO_VS_COUNT || strlen(name) >= VM_NAME || first < 0) return 1;
        delete_array_elems(vm, scope, name, first, -1);
        if (!*delimiter) {
            Val part;
            set_str(&part, src);
            return var_write(vm, scope, name, first, &part) ? 1 : stop_unsupported(w, "explode exceeds VM variable storage");
        }
        char partbuf[RO_VM_STR];
        const char *p = src;
        int index = first;
        for (;;) {
            const char *end = strchr(p, delimiter[0]);
            size_t n = end ? (size_t)(end - p) : strlen(p);
            if (n >= sizeof partbuf) n = sizeof partbuf - 1;
            memcpy(partbuf, p, n);
            partbuf[n] = 0;
            Val part;
            set_str(&part, partbuf);
            if (!var_write(vm, scope, name, index, &part)) {
                return stop_unsupported(w, "explode exceeds VM variable storage");
            }
            if (!end) break;
            if (index == INT_MAX) return stop_unsupported(w, "explode index exceeds supported range");
            index++;
            p = end + 1;
        }
        return 1;
    }
    case C_ISBEGIN_QUEST: {
        int state = quest_get(vm, ARGI(0));
        set_int(res, state > 0 ? state : 0);
        return 1;
    }
    case C_GETMAPXY: {
        if (argc < 9 || args[0].s || !args[1].s || args[2].s ||
            args[3].s || !args[4].s || args[5].s ||
            args[6].s || !args[7].s || args[8].s) {
            set_int(res, -1);
            return 1;
        }
        int scope[3] = { args[0].i, args[3].i, args[6].i };
        int index[3] = { args[2].i, args[5].i, args[8].i };
        const char *names[3] = { args[1].str, args[4].str, args[7].str };
        for (int i = 0; i < 3; i++)
            if (scope[i] < 0 || scope[i] >= RO_VS_COUNT || strlen(names[i]) >= VM_NAME || index[i] < 0) {
                set_int(res, -1);
                return 1;
            }
        int type = argc > 9 ? ARGI(9) : 0; /* BL_PC by default; only the attached player exists offline. */
        const char *search = argc > 10 ? ARGS(10) : "";
        char mapname[RO_NAME_LEN];
        int x = 0, y = 0, found = 0;
        if (type == 0 && (!*search || strcmp(search, "Adventurer") == 0 || ARGI(10) == VM_LOCAL_CHAR_ID)) {
            snprintf(mapname, sizeof mapname, "%s", w->map.name);
            /* Match core.c feet-to-cell coordinates, then flip engine rows to rAthena Y. */
            x = (int)((p->pos.x + 24) / RO_TILE);
            y = w->map.h - 1 - (int)((p->pos.y + 40) / RO_TILE);
            found = 1;
        } else if (type == 1) {
            char *end = NULL;
            long handle = *search ? strtol(search, &end, 10) : 0;
            int numeric = *search && end && *end == 0;
            for (int i = 0; i < w->map.n_npcs; i++) {
                const RoNpc *npc = &w->map.npcs[i];
                if (!*search && npc->script != vm->talker + 1) continue;
                if (*search && numeric) {
                    if (handle <= 0 || handle > INT_MAX || npc->script != (int)handle) continue;
                } else if (*search && strcmp(search, npc->name) != 0 && !name_matches(npc->name, search)) continue;
                snprintf(mapname, sizeof mapname, "%s", w->map.name);
                x = npc->x;
                y = w->map.h - 1 - npc->y;
                found = 1;
                break;
            }
        }
        if (!found) { set_int(res, -1); return 1; }
        Val value;
        set_str(&value, mapname);
        if (!var_write(vm, scope[0], names[0], index[0], &value)) { set_int(res, -1); return 1; }
        set_int(&value, x);
        if (!var_write(vm, scope[1], names[1], index[1], &value)) { set_int(res, -1); return 1; }
        set_int(&value, y);
        if (!var_write(vm, scope[2], names[2], index[2], &value)) { set_int(res, -1); return 1; }
        set_int(res, 0);
        return 1;
    }
    case C_GETNPCID:
        if (ARGI(0) != 0) { set_int(res, 0); return 1; }
        /* Script index + 1 is the stable local handle; this engine has no server GIDs. */
        if (argc < 2 || !*ARGS(1)) set_int(res, vm->talker >= 0 ? vm->talker + 1 : 0);
        else {
            int npc = ro_vm_npc_find(vm, ARGS(1));
            set_int(res, npc >= 0 ? npc + 1 : 0);
        }
        return 1;
    case C_EACLASS: {
        int job = argc > 0 ? job_from_ra(ARGI(0)) : p->job_id;
        set_int(res, eaclass_from_job(job));
        return 1;
    }
    case C_GETGMLEVEL: case C_GETPARTNERID: case C_MERCENARY_GET_FAITH:
        set_int(res, 0); /* no GM groups, spouse or mercenary data in the offline character model */
        return 1;
    case C_VIP_STATUS:
        set_int(res, 0); /* VIP is an account-service feature */
        return 1;
    case C_GETGUILDNAME:
        set_str(res, ""); /* no guild system */
        return 1;
    case C_MARRIAGE:
        set_int(res, 0); /* no other characters to marry */
        return 1;
    case C_ATTACHRID:
        set_int(res, ARGI(0) == VM_LOCAL_ACCOUNT_ID);
        return 1; /* attachrid takes an account ID; the offline account has its own ID */
    case C_DETACHRID:
        return stop_unsupported(w, "detachrid unavailable in single-player");
    case C_ISLOGGEDIN:
        set_int(res, ARGI(0) == VM_LOCAL_ACCOUNT_ID &&
                     (argc < 2 || ARGI(1) == VM_LOCAL_CHAR_ID));
        return 1;
    case C_GETTIME: {
        int64_t seconds = w->tick / RO_TICKS_PER_SEC;
        switch (ARGI(0)) {
        case 1: set_int(res, (int)(seconds % 60)); break;             /* DT_SECOND */
        case 2: set_int(res, (int)((seconds / 60) % 60)); break;      /* DT_MINUTE */
        case 3: set_int(res, (int)((seconds / 3600) % 24)); break;    /* DT_HOUR */
        case 4: case 5: case 6: case 7:
            return stop_unsupported(w, "gettime calendar fields require a wall clock");
        default: set_int(res, 0); break;
        }
        return 1; /* simulated clock components remain deterministic across co-op peers */
    }
    case C_GETPARTYMEMBER:
        delete_array_elems(vm, RO_VS_GTEMP, "$@partymembername$", 0, -1);
        delete_array_elems(vm, RO_VS_GTEMP, "$@partymembercid", 0, -1);
        delete_array_elems(vm, RO_VS_GTEMP, "$@partymemberaid", 0, -1);
        ro_vm_set_int(vm, RO_VS_GTEMP, "$@partymembercount", 0, 0);
        return 1; /* there is no party system */
    case C_SETCART:
        ro_vm_set_int(vm, RO_VS_CHAR, "__has_cart", 0, ARGI(0) != 0);
        return 1;
    case C_SETRIDING:
        ro_vm_set_int(vm, RO_VS_CHAR, "__has_riding", 0, ARGI(0) != 0);
        return 1;
    case C_SKILL: {
        const char *skill = ARGS(0);
        if (ARGI(0) == 5 || strcmp(skill, "SM_BASH") == 0) {
            int level = ARGI(1);
            if (level < 0) level = 0;
            if (level > 10) level = 10;
            p->bash_lv = level;
        }
        return 1; /* only Bash has a learned-level field in the current save model */
    }
    case C_RESETSKILL:
        p->bash_lv = 0;
        return 1; /* other skill allocation state is not represented yet */
    case C_MERCENARY_SET_FAITH:
        return 1; /* no mercenary state */
    case C_LOGMES:
        for (int i = 0; i < argc; i++) fprintf(stderr, "%s%s", i ? " " : "", ARGS(i));
        fputc('\n', stderr);
        return 1;
    case C_DONPCEVENT:
        return stop_unsupported(w, "donpcevent event dispatch unavailable offline");
    case C_INITNPCTIMER: case C_STOPNPCTIMER:
        return stop_unsupported(w, "NPC timer system unavailable offline");
    case C_GUILDOPENSTORAGE: case C_NPCSKILL: case C_OPENMAIL: case C_PROGRESSBAR:
    case C_REFINEUI: case C_REPAIR: case C_WEDDING:
        return 1; /* guild/mail/repair/visual systems do not exist in this offline slice */
    case C_COUNTITEM:
        set_int(res, ro_inv_count(p, ARGI(0)));
        return 1;
    case C_DELITEM: {
        int id = ARGI(0), n = ARGI(1);
        if (n <= 0) return 1;
        if (ro_inv_count(p, id) < n) {
            /* rAthena: "failed to delete" ends the script */
            fprintf(stderr, "npc script: delitem %d x%d but only %d carried\n", id, n, ro_inv_count(p, id));
            return 0;
        }
        for (int k = 0; k < n; k++) ro_inv_take(p, id);
        ro_recalc_stats(p);
        return 1;
    }
    case C_GETITEM: {
        int id = ARGI(0), n = ARGI(1);
        if (n <= 0) return 1;
        if (!ro_item_known(id)) {
            ro_msg(w, "Item %d is not in this build's item database.", id);
            return 1;
        }
        if (!ro_inv_add(p, id, n)) ro_msg(w, "Inventory full: %d x %s not received.", n, ro_item_def(id)->name);
        else ro_msg(w, "Received %d x %s.", n, ro_item_def(id)->name);
        return 1;
    }
    case C_RAND: {
        int lo = 0, hi = ARGI(0) - 1;
        if (argc >= 2) { lo = ARGI(0); hi = ARGI(1); }
        if (hi < lo) { int t = lo; lo = hi; hi = t; }
        set_int(res, ro_rand_range(w, lo, hi));
        return 1;
    }
    case C_CHECKWEIGHT: {
        long add = 0;
        for (int k = 0; k + 1 < argc; k += 2) add += (long)ro_item_def(ARGI(k))->weight * ARGI(k + 1);
        set_int(res, ro_player_weight(p) + add <= ro_player_max_weight(p));
        return 1;
    }
    case C_GETEXP:
        ro_gain_exp(w, ARGI(0), ARGI(1));
        return 1;
    case C_PERCENTHEAL: {
        int hp = p->hp + (int)((long)p->max_hp * ARGI(0) / 100), sp = p->sp + (int)((long)p->max_sp * ARGI(1) / 100);
        p->hp = hp < 1 ? 1 : hp > p->max_hp ? p->max_hp : hp;
        p->sp = sp < 0 ? 0 : sp > p->max_sp ? p->max_sp : sp;
        return 1;
    }
    case C_HEAL: {
        int dh = ARGI(0), ds = ARGI(1);
        if (dh == 0 && ds == 0) {
            p->hp = p->max_hp;
            p->sp = p->max_sp;
        } else {
            int hp = p->hp + dh, sp = p->sp + ds;
            p->hp = hp < 1 ? 1 : hp > p->max_hp ? p->max_hp : hp;
            p->sp = sp < 0 ? 0 : sp > p->max_sp ? p->max_sp : sp;
        }
        return 1;
    }
    case C_SAVEPOINT: {
        const char *m = ARGS(0);
        int h = ro_map_height(w, m);
        if (h <= 0 || strlen(m) >= sizeof w->save_map) return stop_unsupported(w, "savepoint on %s (map not converted)", m);
        snprintf(w->save_map, sizeof w->save_map, "%s", m);
        w->save_x = ARGI(1);
        w->save_y = h - 1 - ARGI(2);
        return 1;
    }
    case C_OPENSTORAGE:
        if (vm->event != RO_EV_INIT) vm->storage_pending = 1;
        return 1;
    case C_ENABLENPC: case C_HIDEOFFNPC: show_npc(w, ARGS(0), 0); return 1;
    case C_DISABLENPC: case C_HIDEONNPC: show_npc(w, ARGS(0), 1); return 1;
    case C_JOBCHANGE: {
        int j = job_from_ra(ARGI(0));
        if (j < 0) return stop_unsupported(w, "jobchange to job %d", ARGI(0));
        if (!ro_job_change(w, j)) return stop_unsupported(w, "jobchange to %s refused by the engine", ro_job_name((RoJobId)j));
        return 1;
    }
    case C_GETSKILLLV: {
        /* Basic Skill is always complete (Lv 9); Bash tracks p->bash_lv; other unlearned skills report 0. */
        const char *s = ARGS(0);
        int id = argc && !args[0].s ? ARGI(0) : -1;
        if (id == 1 || strcmp(s, "NV_BASIC") == 0) set_int(res, 9);
        else if (id == 5 || strcmp(s, "SM_BASH") == 0) set_int(res, p->bash_lv);
        else set_int(res, 0);
        return 1;
    }
    case C_CHECKQUEST: {
        int qid = ARGI(0);
        int st = quest_get(vm, qid);
        if (st == 0) { set_int(res, -1); return 1; }
        if (argc <= 1) { set_int(res, st); return 1; }
        if (st == 2) { set_int(res, 2); return 1; }
        /* PLAYTIME (1) is treated as elapsed offline so timed cooldowns never stall single-player;
         * HUNTING (2) completes once the player records at least one real monster kill after setquest. */
        int mode = ARGI(1);
        const char *ms = ARGS(1);
        if (mode == 1 || strcmp(ms, "PLAYTIME") == 0) {
            set_int(res, 2);
        } else {
            int need_kills = ro_vm_get_int(vm, RO_VS_CHAR, "__qkill", qid);
            set_int(res, (need_kills > 0 && w->kills >= need_kills) ? 2 : 0);
        }
        return 1;
    }
    case C_SETQUEST: {
        int qid = ARGI(0);
        quest_set(vm, qid, 1);
        ro_vm_set_int(vm, RO_VS_CHAR, "__qkill", qid, w->kills + 1);
        return 1;
    }
    case C_CHANGEQUEST: {
        int old_id = ARGI(0), new_id = ARGI(1);
        quest_set(vm, old_id, 0);
        ro_vm_set_int(vm, RO_VS_CHAR, "__qkill", old_id, 0);
        quest_set(vm, new_id, 1);
        ro_vm_set_int(vm, RO_VS_CHAR, "__qkill", new_id, w->kills + 1);
        return 1;
    }
    case C_COMPLETEQUEST:
        quest_set(vm, ARGI(0), 2);
        ro_vm_set_int(vm, RO_VS_CHAR, "__qkill", ARGI(0), 0);
        return 1;
    case C_ERASEQUEST:
        quest_set(vm, ARGI(0), 0);
        ro_vm_set_int(vm, RO_VS_CHAR, "__qkill", ARGI(0), 0);
        return 1;
    case C_ISEQUIPPED: {
        int all = argc > 0;
        for (int k = 0; k < argc && all; k++) {
            int id = ARGI(k), on = 0;
            for (int s = RO_EQUIP_WEAPON; s <= RO_EQUIP_ACC && !on; s++) on = ro_equip_id(p, s) == id;
            all = on;
        }
        set_int(res, all);
        return 1;
    }
    case C_GETEQUIPISEQUIPED: {
        int slot = ra_eqi_to_slot(ARGI(0));
        set_int(res, slot >= 0 && ro_equip_id(p, slot) > 0 ? 1 : 0);
        return 1;
    }
    case C_GETEQUIPID: {
        int slot = ra_eqi_to_slot(ARGI(0));
        int id = slot >= 0 ? ro_equip_id(p, slot) : 0;
        set_int(res, id > 0 ? id : -1);
        return 1;
    }
    case C_GETEQUIPNAME: {
        int slot = ra_eqi_to_slot(ARGI(0));
        int id = slot >= 0 ? ro_equip_id(p, slot) : 0;
        set_str(res, id > 0 ? ro_item_def(id)->name : "");
        return 1;
    }
    case C_GETEQUIPREFINERYCNT: {
        int slot = ra_eqi_to_slot(ARGI(0));
        if (slot == RO_EQUIP_WEAPON && p->equip_weapon > 0) set_int(res, p->refine_weapon);
        else if (slot == RO_EQUIP_ARMOR && p->equip_armor > 0) set_int(res, p->refine_armor);
        else set_int(res, 0);
        return 1;
    }
    case C_GETEQUIPISENABLEREF: {
        int slot = ra_eqi_to_slot(ARGI(0));
        set_int(res, (slot == RO_EQUIP_WEAPON && p->equip_weapon > 0) ||
                     (slot == RO_EQUIP_ARMOR && p->equip_armor > 0) ? 1 : 0);
        return 1;
    }
    case C_GETEQUIPWEAPONLV: {
        int slot = ra_eqi_to_slot(ARGI(0));
        set_int(res, (slot == RO_EQUIP_WEAPON && p->equip_weapon > 0) ? ro_item_weapon_lv(p->equip_weapon) : 0);
        return 1;
    }
    case C_GETEQUIPPERCENTREFINERY: {
        int slot = ra_eqi_to_slot(ARGI(0));
        if (slot == RO_EQUIP_WEAPON && p->equip_weapon > 0)
            set_int(res, ro_refine_success_rate(ro_item_weapon_lv(p->equip_weapon), p->refine_weapon + 1));
        else if (slot == RO_EQUIP_ARMOR && p->equip_armor > 0)
            set_int(res, ro_refine_success_rate(0, p->refine_armor + 1));
        else
            set_int(res, 0);
        return 1;
    }
    case C_SUCCESSREFITEM: {
        int slot = ra_eqi_to_slot(ARGI(0));
        if (slot == RO_EQUIP_WEAPON && p->equip_weapon > 0 && p->refine_weapon < RO_MAX_REFINE) {
            p->refine_weapon++;
            ro_recalc_stats(p);
            ro_msg(w, "Refined %s to +%d!", ro_item_def(p->equip_weapon)->name, p->refine_weapon);
        } else if (slot == RO_EQUIP_ARMOR && p->equip_armor > 0 && p->refine_armor < RO_MAX_REFINE) {
            p->refine_armor++;
            ro_recalc_stats(p);
            ro_msg(w, "Refined %s to +%d!", ro_item_def(p->equip_armor)->name, p->refine_armor);
        }
        return 1;
    }
    case C_FAILEDREFITEM: {
        int slot = ra_eqi_to_slot(ARGI(0));
        if (slot == RO_EQUIP_WEAPON && p->equip_weapon > 0) {
            p->equip_weapon = 0;
            p->weapon_atk = RO_WEAPON_ATK;
            p->refine_weapon = 0;
            p->card_weapon = 0;
            p->quicken_t = 0;
            ro_recalc_stats(p);
            ro_msg(w, "Refinement failed! Weapon broke.");
        } else if (slot == RO_EQUIP_ARMOR && p->equip_armor > 0) {
            p->equip_armor = 0;
            p->refine_armor = 0;
            p->card_armor = 0;
            p->armor_def = ro_item_armor_def(p->equip_shield) + ro_item_armor_def(p->equip_head) +
                           ro_item_armor_def(p->equip_garment) + ro_item_armor_def(p->equip_foot) +
                           ro_item_armor_def(p->equip_acc);
            ro_recalc_stats(p);
            ro_msg(w, "Refinement failed! Armor broke.");
        }
        return 1;
    }
    case C_GETBROKENID: set_int(res, 0); return 1;
    case C_GETEQUIPARMORLV: {
        int slot = ra_eqi_to_slot(ARGI(0));
        set_int(res, (slot >= RO_EQUIP_ARMOR && slot <= RO_EQUIP_ACC && ro_equip_id(p, slot) > 0) ? 1 : 0);
        return 1;
    }
    case C_GETEQUIPREFINECOST: {
        /* getequiprefinecost(part, cost_type, info_type): pre-renewal db/pre-re/refine.yml */
        int slot = ra_eqi_to_slot(ARGI(0));
        int cost_type = argc >= 2 ? ARGI(1) : 0; /* 0 = REFINE_COST_NORMAL, 1 = ENRICHED */
        int info = argc >= 3 ? ARGI(2) : 0;      /* 0 = REFINE_MATERIAL_ID, 1 = REFINE_ZENY_COST */
        int mat = 0, zeny = 0;
        if (slot == RO_EQUIP_WEAPON && p->equip_weapon > 0) {
            int wlv = ro_item_weapon_lv(p->equip_weapon);
            if (wlv <= 1)      { mat = cost_type == 1 ? 7620 : 1010; zeny = cost_type == 1 ? 2000 : 50; }
            else if (wlv == 2) { mat = cost_type == 1 ? 7620 : 1011; zeny = cost_type == 1 ? 2000 : 200; }
            else if (wlv == 3) { mat = cost_type == 1 ? 7620 : 984;  zeny = 5000; }
            else               { mat = cost_type == 1 ? 7620 : 984;  zeny = 20000; }
        } else if (slot >= RO_EQUIP_ARMOR && slot <= RO_EQUIP_ACC && ro_equip_id(p, slot) > 0) {
            mat = cost_type == 1 ? 7619 : 985;
            zeny = 2000;
        }
        set_int(res, info == 1 ? zeny : mat);
        return 1;
    }
    case C_DOWNREFITEM: {
        int slot = ra_eqi_to_slot(ARGI(0));
        int down = argc >= 2 ? ARGI(1) : 1;
        if (down < 1) down = 1;
        if (slot == RO_EQUIP_WEAPON && p->equip_weapon > 0) {
            p->refine_weapon -= down;
            if (p->refine_weapon < 0) p->refine_weapon = 0;
            ro_recalc_stats(p);
        } else if (slot == RO_EQUIP_ARMOR && p->equip_armor > 0) {
            p->refine_armor -= down;
            if (p->refine_armor < 0) p->refine_armor = 0;
            ro_recalc_stats(p);
        }
        return 1;
    }
    case C_GETITEMINFO: {
        int id = ARGI(0), info = ARGI(1);
        if (!ro_item_known(id)) { set_int(res, -1); return 1; }
        const RoItemDef *d = ro_item_def(id);
        switch (info) {
        case 0: set_int(res, d->price); break;            /* ITEMINFO_BUY */
        case 1: set_int(res, ro_sell_price(id)); break;   /* ITEMINFO_SELL */
        case 2: {                                         /* ITEMINFO_TYPE -> rAthena IT_* constant */
            int it = 3;                                   /* IT_ETC */
            if (d->type == RO_ITEM_HEALING)     it = 0;   /* IT_HEALING */
            else if (d->type == RO_ITEM_USABLE) it = 2;   /* IT_USABLE */
            else if (d->type == RO_ITEM_ARMOR)  it = 4;   /* IT_ARMOR */
            else if (d->type == RO_ITEM_WEAPON) it = 5;   /* IT_WEAPON */
            else if (d->type == RO_ITEM_CARD)   it = 6;   /* IT_CARD */
            set_int(res, it);
            break;
        }
        case 6: set_int(res, d->weight); break;           /* ITEMINFO_WEIGHT */
        default: set_int(res, 0); break;
        }
        return 1;
    }
    case C_ISMOUNTING:  set_int(res, 0); return 1;
    case C_CHECKRIDING: set_int(res, ro_vm_get_int(vm, RO_VS_CHAR, "__has_riding", 0)); return 1;
    case C_CHECKFALCON: set_int(res, ro_vm_get_int(vm, RO_VS_CHAR, "__has_falcon", 0)); return 1;
    case C_CHECKCART:   set_int(res, ro_vm_get_int(vm, RO_VS_CHAR, "__has_cart", 0)); return 1;
    case C_GETTIMETICK:
        set_int(res, ARGI(0) == 0 ? (int)(w->tick * RO_TICK_MS) : (int)(w->tick / RO_TICKS_PER_SEC));
        return 1;
    case C_GETCHARID:
        if (ARGI(0) == 0) set_int(res, VM_LOCAL_CHAR_ID);
        else if (ARGI(0) == 3) set_int(res, VM_LOCAL_ACCOUNT_ID);
        else set_int(res, 0); /* no party/guild/battleground/clan identifiers offline */
        return 1;
    case C_PLAYERATTACHED: set_int(res, 1); return 1;
    case C_STRNPCINFO: {
        const char *full = vm->talker >= 0 ? vm->npc[vm->talker].name : "";
        const char *hash = strchr(full, '#'), *uniq = strstr(full, "::");
        int vis = (int)(hash ? hash - full : uniq ? uniq - full : (long)strlen(full));
        char out[RO_VM_STR];
        switch (ARGI(0)) {
        case 0: snprintf(out, sizeof out, "%.*s", uniq ? (int)(uniq - full) : (int)strlen(full), full); break;
        case 1: snprintf(out, sizeof out, "%.*s", vis, full); break;
        case 2: snprintf(out, sizeof out, "%.*s", hash ? (int)((uniq ? uniq : full + strlen(full)) - hash - 1) : 0,
                         hash ? hash + 1 : ""); break;
        case 3: snprintf(out, sizeof out, "%s", uniq ? uniq + 2 : full); break;
        case 4: snprintf(out, sizeof out, "%s", w->map.name); break;
        default: out[0] = 0;
        }
        set_str(res, out);
        return 1;
    }
    case C_CHECKRE: set_int(res, 0); return 1;     /* pre-renewal everywhere */
    case C_EMOTION: case C_SPECIALEFFECT: case C_SPECIALEFFECT2: case C_CUTIN: case C_SOUNDEFFECT: case C_SOUNDEFFECTALL: case C_MISCEFFECT:
        return 1;                                   /* effects the engine does not draw yet; no game state */
    case C_MAPANNOUNCE: ro_msg(w, "%s", ARGS(1)); return 1;
    case C_ANNOUNCE: case C_DISPBOTTOM: ro_msg(w, "%s", ARGS(0)); return 1;
    case C_MESSAGE: ro_msg(w, "%s", ARGS(1)); return 1;
    case C_VIEWPOINT: return 1;                     /* a minimap mark; the game has no minimap yet */
    case C_GETITEMNAME: set_str(res, ro_item_def(ARGI(0))->name); return 1;   /* "Unknown Item" outside the db */
    case C_COMPARE: {                               /* case-insensitive "contains", as rAthena's stristr */
        char hay[RO_VM_STR], needle[RO_VM_STR];
        snprintf(hay, sizeof hay, "%s", ARGS(0));
        snprintf(needle, sizeof needle, "%s", ARGS(1));
        for (char *c = hay; *c; c++) if (*c >= 'A' && *c <= 'Z') *c = (char)(*c - 'A' + 'a');
        for (char *c = needle; *c; c++) if (*c >= 'A' && *c <= 'Z') *c = (char)(*c - 'A' + 'a');
        set_int(res, strstr(hay, needle) != NULL);
        return 1;
    }
    case C_SC_START: {
        int sc = ARGI(0), ms = ARGI(1), lv = argc >= 3 ? ARGI(2) : 1;
        int ticks = ms > 0 ? ms / RO_TICK_MS : 120 * RO_TICKS_PER_SEC;
        if (ticks < 40) ticks = 40;
        if (lv < 1) lv = 1;
        if (lv > 10) lv = 10;
        switch (sc) {
        case 1:   p->endure_t = ticks; p->endure_hits = 7; break;                     /* SC_ENDURE */
        case 2:   p->status_poison_t = ticks; break;                                  /* SC_POISON */
        case 4:   p->status_blind_t = ticks; break;                                   /* SC_BLIND */
        case 5:   p->status_stun_t = ticks; break;                                    /* SC_STUN */
        case 6:   p->status_curse_t = ticks; break;                                   /* SC_CURSE */
        case 10:  p->blessing_t = ticks; p->blessing_lv = lv; break;                  /* SC_BLESSING */
        case 12:  p->inc_agi_t = ticks; p->inc_agi_lv = lv; break;                    /* SC_INCREASEAGI */
        case 110: p->assumptio_t = ticks; break;                                      /* SC_ASSUMPTIO */
        default:  break;
        }
        ro_recalc_stats(p);
        return 1;
    }
    case C_SC_END: {
        int sc = ARGI(0);
        if (sc < 0) { /* SC_ALL: clear negative ailments */
            p->status_poison_t = p->status_blind_t = p->status_curse_t = p->status_stun_t = 0;
        } else {
            switch (sc) {
            case 1:   p->endure_t = 0; p->endure_hits = 0; break;
            case 2:   p->status_poison_t = 0; break;
            case 4:   p->status_blind_t = 0; break;
            case 5:   p->status_stun_t = 0; break;
            case 6:   p->status_curse_t = 0; break;
            case 10:  p->blessing_t = 0; p->blessing_lv = 0; break;
            case 12:  p->inc_agi_t = 0; p->inc_agi_lv = 0; break;
            case 110: p->assumptio_t = 0; break;
            default:  break;
            }
        }
        ro_recalc_stats(p);
        return 1;
    }
    case C_GETITEM2: {
        int id = ARGI(0), n = ARGI(1);
        if (n <= 0) return 1;
        if (!ro_item_known(id)) { ro_msg(w, "Item %d is not in this build's item database.", id); return 1; }
        if (!ro_inv_add(p, id, n)) ro_msg(w, "Inventory full: %d x %s not received.", n, ro_item_def(id)->name);
        else ro_msg(w, "Received %d x %s.", n, ro_item_def(id)->name);
        return 1;
    }
    case C_DELITEM2: {
        int id = ARGI(0), n = ARGI(1);
        if (n <= 0) return 1;
        if (ro_inv_count(p, id) < n) {
            fprintf(stderr, "npc script: delitem2 %d x%d but only %d carried\n", id, n, ro_inv_count(p, id));
            return 0;
        }
        for (int k = 0; k < n; k++) ro_inv_take(p, id);
        ro_recalc_stats(p);
        return 1;
    }
    case C_COUNTITEM2:
        set_int(res, ro_inv_count(p, ARGI(0)));
        return 1;
    case C_ITEMSKILL: {
        const char *sk = ARGS(0);
        int id = argc && !args[0].s ? ARGI(0) : -1;
        int lv = argc >= 2 ? ARGI(1) : 1;
        if (lv < 1) lv = 1;
        if (lv > 10) lv = 10;
        if (id == 28 || strcmp(sk, "AL_HEAL") == 0) {
            p->hp = p->max_hp;
        } else if (id == 34 || strcmp(sk, "AL_BLESSING") == 0) {
            p->blessing_lv = lv; p->blessing_t = (40 + 20 * lv) * RO_TICKS_PER_SEC;
            p->status_curse_t = 0; ro_recalc_stats(p);
        } else if (id == 29 || strcmp(sk, "AL_INCAGI") == 0) {
            p->inc_agi_lv = lv; p->inc_agi_t = (40 + 20 * lv) * RO_TICKS_PER_SEC;
            ro_recalc_stats(p);
        } else if (id == 73 || strcmp(sk, "PR_KYRIE") == 0) {
            p->kyrie_t = 120 * RO_TICKS_PER_SEC; p->kyrie_hits = 5 + lv / 2;
            p->kyrie_hp = (p->max_hp * (12 + 2 * lv)) / 100;
        } else if (id == 361 || strcmp(sk, "HP_ASSUMPTIO") == 0) {
            p->assumptio_t = (20 + 20 * lv) * RO_TICKS_PER_SEC;
        }
        return 1;
    }
    case C_MONSTER: {
        /* monster map$, x, y, name$, mob_id, amount */
        const char *m = ARGS(0);
        if (strcmp(m, "this") == 0 || strcmp(m, w->map.name) == 0 || m[0] == 0) {
            int x = ARGI(1), y = ARGI(2), mob_id = ARGI(4), amt = ARGI(5);
            int ey = (y > 0 && w->map.h > 0) ? ro_row_from_ra(w, y) : 0;
            ro_spawn_quest_mob(w, mob_id, x, ey, amt > 0 ? amt : 1);
        }
        return 1;
    }
    case C_KILLMONSTER:
        ro_clear_quest_mobs(w);
        return 1;
    case C_MOBCOUNT:
        set_int(res, ro_count_quest_mobs(w));
        return 1;
    case C_GETLOOK: {
        int lk = ARGI(0);
        if (lk == 6) set_int(res, p->head_pal);       /* LOOK_HAIR_COLOR */
        else if (lk == 7) set_int(res, p->body_pal);  /* LOOK_CLOTHES_COLOR */
        else set_int(res, 0);
        return 1;
    }
    case C_SETLOOK: {
        int lk = ARGI(0), v = ARGI(1);
        if (v < 0) v = 0;
        if (v >= RO_MAX_PAL) v = RO_MAX_PAL - 1;
        if (lk == 6) p->head_pal = v;
        else if (lk == 7) p->body_pal = v;
        return 1;
    }
    case C_NPCTALK:
        ro_msg(w, "%s", ARGS(0));
        return 1;
    case C_SLEEP2:
        return 1;
    case C_DISABLE_ITEMS: case C_ENABLE_ITEMS:
        return 1;
    case C_GETEQUIPCARDID: {
        int slot = ra_eqi_to_slot(ARGI(0)), cslot = ARGI(1);
        if (cslot == 0 && slot == RO_EQUIP_WEAPON && p->equip_weapon > 0) set_int(res, p->card_weapon);
        else if (cslot == 0 && slot == RO_EQUIP_ARMOR && p->equip_armor > 0) set_int(res, p->card_armor);
        else set_int(res, 0);
        return 1;
    }
    case C_GETEQUIPCARDCNT: {
        int slot = ra_eqi_to_slot(ARGI(0));
        if (slot == RO_EQUIP_WEAPON && p->equip_weapon > 0) set_int(res, p->card_weapon > 0 ? 1 : 0);
        else if (slot == RO_EQUIP_ARMOR && p->equip_armor > 0) set_int(res, p->card_armor > 0 ? 1 : 0);
        else set_int(res, 0);
        return 1;
    }
    case C_GETITEMSLOTS: {
        int id = ARGI(0);
        if (!ro_item_known(id)) { set_int(res, 0); return 1; }
        int tp = ro_item_def(id)->type;
        set_int(res, (tp == RO_ITEM_WEAPON || tp == RO_ITEM_ARMOR) ? 1 : 0);
        return 1;
    }
    case C_BASICSKILLCHECK:
        set_int(res, 1); /* pre-renewal basic_skill_check enabled (NV_BASIC reports Lv 9) */
        return 1;
    case C_GETBATTLEFLAG: {
        const char *f = ARGS(0);
        if (strcmp(f, "feature.refineui") == 0) set_int(res, 0);
        else if (strcmp(f, "basic_skill_check") == 0) set_int(res, 1);
        else if (strcmp(f, "max_lv") == 0) set_int(res, RO_MAX_LEVEL);
        else if (strcmp(f, "base_exp_rate") == 0 || strcmp(f, "job_exp_rate") == 0 ||
                 strcmp(f, "item_rate_common") == 0 || strcmp(f, "item_rate_heal") == 0 ||
                 strcmp(f, "item_rate_use") == 0 || strcmp(f, "item_rate_equip") == 0 ||
                 strcmp(f, "item_rate_card") == 0) set_int(res, 100);
        else set_int(res, 0);
        return 1;
    }
    case C_IMPLODE: {
        if (argc == 3 && !args[0].s && args[1].s) {
            int sc = ARGI(0);
            const char *sep = ARGS(2);
            if (sc >= 0 && sc < RO_VS_COUNT)
                implode_array(vm, sc, ARGS(1), sep, res);
            else
                set_str(res, "");
            return 1;
        }
        /* Legacy pre-compiled .rnpc fallback: args[0] is arr[0] value and args[1] is sep$. */
        const char *first = ARGS(0);
        const char *sep = argc >= 2 ? ARGS(1) : "";
        if (first[0]) {
            for (int i = 0; i < vm->n_vars; i++) {
                const Var *v = &vm->vars[i];
                if (v->idx == 0 && v->v.s && strcmp(v->v.str, first) == 0 && v->owner == owner_of(vm, v->scope)) {
                    implode_array(vm, v->scope, v->name, sep, res);
                    return 1;
                }
            }
        }
        set_str(res, first);
        return 1;
    }
    case C_DELETEARRAY:
        if (argc == 4 && args[1].s) {
            int sc = ARGI(0);
            if (sc >= 0 && sc < RO_VS_COUNT)
                delete_array_elems(vm, sc, ARGS(1), ARGI(2), ARGI(3));
        }
        return 1;
    case C_INPUT:
        if (argc == 8 && args[1].s) {
            int sc = ARGI(0), ix = ARGI(2), is_str = ARGI(3);
            if (is_str) {
                Val empty;
                set_str(&empty, "");
                if (sc >= 0 && sc < RO_VS_COUNT) var_write(vm, sc, ARGS(1), ix, &empty);
                set_int(res, 0);
                return 1;
            }
            open_input_menu(vm, sc, ARGS(1), ix, ARGI(4), ARGI(5), ARGI(6), ARGI(7));
            return 0;
        }
        /* pre-compiled .rnpc recovery: `input var;` compiled as LOAD then UNSUP */
        if (argc >= 1 && vm->pc >= 8 && vm->code[vm->pc - 8] == RO_OP_LOAD) {
            int vsi = (int)rd16(vm->code + vm->pc - 7);
            int vsc = vm->code[vm->pc - 5];
            if (vsi >= 0 && vsi < vm->n_str && (vsc & 0x80) == 0) {
                const char *vn = vm->str[vsi];
                size_t vl = strlen(vn);
                if (vl > 0 && vn[vl - 1] != '$') {
                    int has_min = argc >= 2 ? 1 : 0, minv = argc >= 2 ? ARGI(1) : 0;
                    int has_max = argc >= 3 ? 1 : 0, maxv = argc >= 3 ? ARGI(2) : 0;
                    open_input_menu(vm, vsc & 0x7F, vn, 0, has_min, minv, has_max, maxv);
                    return 0;
                }
            }
        }
        set_int(res, 0);
        return 1;
    case C_COPYARRAY: {
        /* Older RNPC files passed three argument values, losing both references. */
        if (argc != 7 || args[0].s || !args[1].s || args[3].s || !args[4].s)
            return stop_unsupported(w, "copyarray requires compiled array references");
        int dst_scope = args[0].i, src_scope = args[3].i;
        const char *dst_name = args[1].str, *src_name = args[4].str;
        size_t dst_len = strlen(dst_name), src_len = strlen(src_name);
        if (dst_scope < 0 || dst_scope >= RO_VS_COUNT || src_scope < 0 || src_scope >= RO_VS_COUNT ||
            dst_len == 0 || dst_len >= VM_NAME || src_len == 0 || src_len >= VM_NAME ||
            (dst_name[dst_len - 1] == '$') != (src_name[src_len - 1] == '$'))
            return stop_unsupported(w, "copyarray has invalid array references");
        if (args[2].s || args[5].s || args[6].s) return 1;
        ArrayRef dst = { dst_name, dst_scope, owner_of(vm, dst_scope), args[2].i };
        ArrayRef src = { src_name, src_scope, owner_of(vm, src_scope), args[5].i };
        if (!copy_array_elems(vm, dst, src, args[6].i))
            return stop_unsupported(w, "copyarray exceeds available VM variable storage");
        return 1;
    }
    }
#undef ARGI
#undef ARGS
    return stop_unsupported(w, "%s", c >= 0 && c < C_COUNT ? CMD_NAMES[c] : "?") && 0;
}

/* ---------------------------------------------------------------- run loop */

static int binop(int op, const Val *a, const Val *b, Val *out) {
    char ta[16], tb[16];
    if ((a->s || b->s) && (op == RO_OP_ADD || op == RO_OP_EQ || op == RO_OP_NE || op == RO_OP_LT || op == RO_OP_LE ||
                           op == RO_OP_GT || op == RO_OP_GE)) {
        const char *x = as_str(a, ta, sizeof ta), *y = as_str(b, tb, sizeof tb);
        if (op == RO_OP_ADD) {
            /* concatenation, cut at RO_VM_STR - 1 bytes like every string value */
            char s[RO_VM_STR];
            size_t lx = strlen(x), ly = strlen(y);
            if (lx > RO_VM_STR - 1) lx = RO_VM_STR - 1;
            if (ly > RO_VM_STR - 1 - lx) ly = RO_VM_STR - 1 - lx;
            memcpy(s, x, lx);
            memcpy(s + lx, y, ly);
            s[lx + ly] = 0;
            set_str(out, s);
            return 1;
        }
        int c = strcmp(x, y);
        set_int(out, op == RO_OP_EQ ? c == 0 : op == RO_OP_NE ? c != 0 : op == RO_OP_LT ? c < 0 :
                     op == RO_OP_LE ? c <= 0 : op == RO_OP_GT ? c > 0 : c >= 0);
        return 1;
    }
    long x = as_int(a), y = as_int(b), r = 0;
    switch (op) {
    case RO_OP_ADD: r = x + y; break;
    case RO_OP_SUB: r = x - y; break;
    case RO_OP_MUL: r = x * y; break;
    case RO_OP_DIV: if (!y) return 0; r = x / y; break;
    case RO_OP_MOD: if (!y) return 0; r = x % y; break;
    case RO_OP_EQ: r = x == y; break;
    case RO_OP_NE: r = x != y; break;
    case RO_OP_LT: r = x < y; break;
    case RO_OP_LE: r = x <= y; break;
    case RO_OP_GT: r = x > y; break;
    case RO_OP_GE: r = x >= y; break;
    case RO_OP_BAND: r = x & y; break;
    case RO_OP_BOR: r = x | y; break;
    case RO_OP_BXOR: r = x ^ y; break;
    case RO_OP_SHL: r = (long)((unsigned long)x << (y & 31)); break;
    case RO_OP_SHR: r = x >> (y & 31); break;
    }
    set_int(out, (int)r);
    return 1;
}

static void finish(RoWorld *w) {
    RoNpcVm *vm = w->vm;
    int warp = vm->warp_pending;
    int open_stor = vm->storage_pending;
    char map[RO_NAME_LEN];
    int x = vm->warp_x, y = vm->warp_y;
    snprintf(map, sizeof map, "%s", vm->warp_map);
    ro_vm_abort(vm);
    if (open_stor && !warp) vm->storage_pending = 1;
    if (!warp) return;
    int ok = y < 0 ? ro_world_goto(w, map, x, -1 - y) : ro_world_goto_ra(w, map, x, y);
    if (!ok) ro_msg(w, ro_map_height(w, map) > 0 ? "Cannot enter %s." : "%s is not converted yet.", map);
}

/* Run until the script ends or waits. */
static int run(RoWorld *w) {
    RoNpcVm *vm = w->vm;
    const uint8_t *code = vm->code;
    for (long steps = 0; steps < RO_VM_STEPS; steps++) {
        if (vm->pc >= vm->code_len) break;
        int op = code[vm->pc++];
        Val *top = vm->sp > 0 ? &vm->stack[vm->sp - 1] : NULL;
#define NEED(n) do { if (vm->sp < (n)) goto broken; } while (0)
#define ROOM(n) do { if (vm->sp + (n) > VM_STACK) goto broken; } while (0)
        switch (op) {
        case RO_OP_END:
            goto done;
        case RO_OP_PUSH_INT:
            ROOM(1);
            set_int(&vm->stack[vm->sp++], (int)rd32(code + vm->pc));
            vm->pc += 4;
            break;
        case RO_OP_PUSH_STR:
            ROOM(1);
            set_str(&vm->stack[vm->sp++], vm->str[rd16(code + vm->pc)]);
            vm->pc += 2;
            break;
        case RO_OP_LOAD: case RO_OP_STORE: case RO_OP_ARRSIZE: {
            const char *name = vm->str[rd16(code + vm->pc)];
            int sc = code[vm->pc + 2], scope = sc & 0x7F, idx = 0;
            vm->pc += 3;
            if (op == RO_OP_ARRSIZE) {
                ROOM(1);
                int n = 0, owner = owner_of(vm, scope);
                for (int i = 0; i < vm->n_vars; i++) {
                    const Var *v = &vm->vars[i];
                    if (v->scope == scope && v->owner == owner && strcmp(v->name, name) == 0 && v->idx + 1 > n) n = v->idx + 1;
                }
                set_int(&vm->stack[vm->sp++], n);
                break;
            }
            if (sc & 0x80) { NEED(1); idx = as_int(&vm->stack[--vm->sp]); }
            if (idx < 0) goto broken;
            if (op == RO_OP_LOAD) {
                ROOM(1);
                var_read(vm, scope, name, idx, &vm->stack[vm->sp++]);
            } else {
                NEED(1);
                if (!var_write(vm, scope, name, idx, &vm->stack[--vm->sp])) {
                    stop_unsupported(w, "more than %d script variables", VM_VARS);
                    goto stopped;
                }
            }
            break;
        }
        case RO_OP_POP: NEED(1); vm->sp--; break;
        case RO_OP_DUP: NEED(1); ROOM(1); vm->stack[vm->sp] = *top; vm->sp++; break;
        case RO_OP_NEG: NEED(1); set_int(top, -as_int(top)); break;
        case RO_OP_LNOT: NEED(1); set_int(top, top->s ? top->str[0] == 0 : !top->i); break;
        case RO_OP_BNOT: NEED(1); set_int(top, ~as_int(top)); break;
        case RO_OP_JMP: vm->pc = rd32(code + vm->pc); break;
        case RO_OP_JZ: case RO_OP_JNZ: {
            NEED(1);
            Val *v = &vm->stack[--vm->sp];
            int t = v->s ? v->str[0] != 0 : v->i != 0;
            vm->pc = (t == (op == RO_OP_JNZ)) ? rd32(code + vm->pc) : vm->pc + 4;
            break;
        }
        case RO_OP_CMD: case RO_OP_UNSUP: {
            int si = (int)rd16(code + vm->pc), argc = code[vm->pc + 2];
            vm->pc += 3;
            NEED(argc);
            vm->sp -= argc;
            Val *args = &vm->stack[vm->sp];
            /* Allow commands newly added to CMD_NAMES to execute on pre-compiled .rnpc files too. */
            if (vm->cmd[si] < 0) {
                if (!stop_unsupported(w, "%s", vm->str[si])) goto done;
                goto stopped;
            }
            Val res;
            int go = command(w, vm->cmd[si], args, argc, &res);
            if (vm->state != RO_VM_IDLE) goto stopped;   /* waits for the player; resume pushes the answer */
            if (!go) goto done;
            vm->stack[vm->sp++] = res;
            break;
        }
        case RO_OP_CALL: {
            uint32_t to = rd32(code + vm->pc);
            int argc = code[vm->pc + 4];
            vm->pc += 5;
            NEED(argc);
            if (vm->fp >= VM_FRAMES) { stop_unsupported(w, "calls nested deeper than %d", VM_FRAMES); goto stopped; }
            vm->frames[vm->fp++] = (Frame){ vm->pc, vm->sp - argc, argc, ++vm->serial };
            vm->pc = to;
            break;
        }
        case RO_OP_RET: {
            NEED(1);
            if (vm->fp == 0) goto done;   /* return from the NPC body itself ends it */
            Val r = vm->stack[vm->sp - 1];
            Frame f = vm->frames[--vm->fp];
            drop_vars(vm, RO_VS_LOCAL, f.serial, 0);
            vm->sp = f.bp;
            vm->stack[vm->sp++] = r;
            vm->pc = f.ret;
            break;
        }
        case RO_OP_GETARG: case RO_OP_ARGC: {
            if (vm->fp == 0) goto broken;
            const Frame *f = &vm->frames[vm->fp - 1];
            if (op == RO_OP_ARGC) { ROOM(1); set_int(&vm->stack[vm->sp++], f->argc); break; }
            NEED(2);
            Val def = vm->stack[--vm->sp];
            int n = as_int(&vm->stack[vm->sp - 1]);
            vm->stack[vm->sp - 1] = n >= 0 && n < f->argc ? vm->stack[f->bp + n] : def;
            break;
        }
        case RO_OP_PARAM: case RO_OP_SETPARAM: {
            int id = code[vm->pc++], v = 0;
            if (op == RO_OP_PARAM) {
                ROOM(1);
                if (!read_param(w, id, &v)) {
                    stop_unsupported(w, "parameter %s", id < P_COUNT ? PARAM_NAMES[id] : "?");
                    goto stopped;
                }
                set_int(&vm->stack[vm->sp++], v);
            } else {
                NEED(1);
                if (!write_param(w, id, as_int(&vm->stack[--vm->sp]))) {
                    stop_unsupported(w, "setting %s", id < P_COUNT ? PARAM_NAMES[id] : "?");
                    goto stopped;
                }
            }
            break;
        }
        default: {
            NEED(2);
            Val b = vm->stack[--vm->sp];
            if (!binop(op, &vm->stack[vm->sp - 1], &b, &vm->stack[vm->sp - 1])) goto broken;
            break;
        }
        }
#undef NEED
#undef ROOM
    }
    fprintf(stderr, "npc script %s: stopped after %d steps (runaway loop?)\n",
            vm->talker >= 0 ? vm->npc[vm->talker].name : "?", RO_VM_STEPS);
    goto done;
broken:
    fprintf(stderr, "npc script %s: bad bytecode or division by zero at %u\n",
            vm->talker >= 0 ? vm->npc[vm->talker].name : "?", vm->pc);
done:
    if (vm->event != RO_EV_INIT && vm->n_lines > 0 && !vm->warp_pending) {
        /* "mes ...; end;" without a close: keep the text up until the player closes it, as the client does */
        vm->state = RO_VM_CLOSE;
        vm->end_after_close = 1;
        return vm->state;
    }
    finish(w);
    return RO_VM_IDLE;
stopped:
    /* OnInit runs at map load with nobody to answer; a warp ends the dialog (the client changes map). */
    if (vm->event == RO_EV_INIT || vm->warp_pending) { finish(w); return RO_VM_IDLE; }
    return vm->state;
}

int ro_vm_start(RoWorld *w, int npc, int event) {
    RoNpcVm *vm = w ? w->vm : NULL;
    if (!vm || npc < 0 || npc >= vm->n_npc) return RO_VM_IDLE;
    if (vm->state != RO_VM_IDLE) return vm->state;
    const RoScriptNpc *n = &vm->npc[npc];
    uint32_t at = event == RO_EV_INIT ? n->on_init : event == RO_EV_TOUCH ? n->on_touch : n->click;
    if (at == NONE32) return RO_VM_IDLE;
    ro_vm_abort(vm);
    vm->talker = npc;
    vm->event = event;
    vm->pc = at;
    vm->running = 1;
    return run(w);
}

int ro_vm_resume(RoWorld *w, int choice) {
    RoNpcVm *vm = w ? w->vm : NULL;
    if (!vm || vm->state == RO_VM_IDLE) return RO_VM_IDLE;
    int st = vm->state, kind = vm->wait_kind;
    vm->state = RO_VM_IDLE;
    Val res;
    set_int(&res, 0);
    if (st == RO_VM_MENU) {
        if (choice < 1 || choice > vm->n_choices) {
            if (kind == C_PROMPT) set_int(&res, 255);
            else { finish(w); return RO_VM_IDLE; }   /* cancelling a menu ends the script, as in the client */
        } else if (kind == C_INPUT) {
            int v = vm->input_vals[choice - 1];
            Val dv;
            set_int(&dv, v);
            if (vm->input_scope >= 0 && vm->input_scope < RO_VS_COUNT)
                var_write(vm, vm->input_scope, vm->input_name, vm->input_idx, &dv);
            set_int(&res, (vm->input_has_min && v < vm->input_min) ? -1 : 0);
        } else {
            int num = vm->choice_num[choice - 1];
            set_int(&res, kind == C_MENU ? vm->choice_arg[choice - 1] : num);
            Val m;
            set_int(&m, num);
            var_write(vm, RO_VS_TEMP, "@menu", 0, &m);
        }
        vm->n_choices = 0;
    } else {
        vm->n_lines = 0;   /* next / close clear the window */
        if (st == RO_VM_CLOSE && (vm->end_after_close || kind == C_CLOSE || kind == C_CLOSE3)) { finish(w); return RO_VM_IDLE; }
    }
    if (vm->sp >= VM_STACK) { finish(w); return RO_VM_IDLE; }
    vm->stack[vm->sp++] = res;
    return run(w);
}
