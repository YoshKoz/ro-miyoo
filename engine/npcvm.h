/* NPC script interpreter (plan phase 3). tools/ro_npc.py compiles rAthena's pre-renewal NPC scripts into a small
 * stack bytecode per map (<map>.rnpc, format in its header); this file loads that program and runs it.
 *
 * A script runs until it needs the player: a `next` or `close` button, or a `select`/`menu` choice. The VM then
 * waits (ro_vm_state) and the UI shows the dialog; ro_vm_resume continues it. Nothing here draws or reads keys.
 *
 * Variables follow rAthena's sigils: .@x (per call), .x (per NPC, reset with the map), @x (per character, not
 * saved), x / #x / ##x / $x (permanent: kept in the save file, engine/core.c v9), $@x (global temp).
 * A command the VM lacks compiled to UNSUP: the dialog names it and the script ends there. */
#ifndef RO_NPCVM_H
#define RO_NPCVM_H
#include <stdint.h>

#include "core.h"

/* Opcodes; tools/ro_npc.py OPS lists the same names in the same order (tools/test_ro_npc.py checks). */
enum {
    RO_OP_END, RO_OP_PUSH_INT, RO_OP_PUSH_STR, RO_OP_LOAD, RO_OP_STORE, RO_OP_POP, RO_OP_DUP,
    RO_OP_ADD, RO_OP_SUB, RO_OP_MUL, RO_OP_DIV, RO_OP_MOD, RO_OP_NEG, RO_OP_LNOT, RO_OP_BNOT,
    RO_OP_EQ, RO_OP_NE, RO_OP_LT, RO_OP_LE, RO_OP_GT, RO_OP_GE, RO_OP_BAND, RO_OP_BOR, RO_OP_BXOR, RO_OP_SHL, RO_OP_SHR,
    RO_OP_JMP, RO_OP_JZ, RO_OP_JNZ, RO_OP_CMD, RO_OP_CALL, RO_OP_RET, RO_OP_GETARG, RO_OP_ARGC, RO_OP_PARAM,
    RO_OP_SETPARAM, RO_OP_ARRSIZE, RO_OP_UNSUP,
    RO_OP_COUNT
};

/* Variable scopes (tools/ro_npc.py VS_*); bit 7 of the scope byte = indexed (array element, index on the stack). */
enum { RO_VS_LOCAL, RO_VS_NPC, RO_VS_TEMP, RO_VS_CHAR, RO_VS_ACCOUNT, RO_VS_GLOBAL, RO_VS_GTEMP, RO_VS_COUNT };

/* What the running script waits for. */
enum { RO_VM_IDLE = 0, RO_VM_NEXT, RO_VM_CLOSE, RO_VM_MENU };
/* Which entry point to start. */
enum { RO_EV_CLICK = 0, RO_EV_INIT, RO_EV_TOUCH };

#define RO_VM_STR 384          /* longest string value, including the terminator (rAthena select() menus exceed 128 B) */
#define RO_VM_LINES 12         /* dialog lines kept; older ones scroll out */
#define RO_VM_CHOICES 24
#define RO_VM_STEPS 200000     /* instructions one run may take before it is stopped as a runaway loop */

typedef struct {
    int x, y, dir;             /* engine cells, rAthena direction */
    int xs, ys;                /* touch area half-size; 0 0 = no OnTouch area */
    uint32_t click, on_init, on_touch;
    const char *name, *sprite; /* sprite NULL: invisible (touch areas, floating helpers) */
    int hidden;                /* disablenpc / hideonnpc */
} RoScriptNpc;

typedef struct RoNpcVm RoNpcVm;

RoNpcVm *ro_vm_new(void);
void ro_vm_free(RoNpcVm *vm);
/* Load <path> (an .rnpc). A missing file is an empty program (1); a malformed one is rejected (0, empty program). */
int  ro_vm_load(RoNpcVm *vm, const char *path);
int  ro_vm_load_mem(RoNpcVm *vm, const uint8_t *b, long len);
void ro_vm_unload(RoNpcVm *vm);   /* empty program; per-NPC variables go, permanent and @ ones stay */
int  ro_vm_npc_count(const RoNpcVm *vm);
RoScriptNpc *ro_vm_npc(RoNpcVm *vm, int i);
int  ro_vm_npc_find(const RoNpcVm *vm, const char *name);   /* by rAthena name (display or #unique), -1 none */

/* Start npc's entry point; runs until the script ends or waits. Returns the new state (RO_VM_*).
 * A script already waiting is not replaced (returns its state). */
int  ro_vm_start(RoWorld *w, int npc, int event);
/* Answer the wait: NEXT/CLOSE ignore choice; MENU takes the 1-based option, or 0 to cancel (the script ends). */
int  ro_vm_resume(RoWorld *w, int choice);
void ro_vm_abort(RoNpcVm *vm);   /* drop the running script (map change, death) */
/* Returns 1 once if the finished script requested Kafra storage via openstorage; clears the pending flag. */
int  ro_vm_take_storage(RoNpcVm *vm);

int  ro_vm_state(const RoNpcVm *vm);
int  ro_vm_talker(const RoNpcVm *vm);              /* script NPC the dialog belongs to, -1 none */
int  ro_vm_lines(const RoNpcVm *vm);
const char *ro_vm_line(const RoNpcVm *vm, int i);  /* rAthena colour codes (^RRGGBB) still in */
int  ro_vm_choices(const RoNpcVm *vm);
const char *ro_vm_choice(const RoNpcVm *vm, int i);

/* Variables from outside (tests, save): scope RO_VS_*, name lowercase, idx 0 for a plain variable. */
int  ro_vm_get_int(const RoNpcVm *vm, int scope, const char *name, int idx);
void ro_vm_set_int(RoNpcVm *vm, int scope, const char *name, int idx, int v);

/* Permanent variables (scopes CHAR, ACCOUNT, GLOBAL) for the save file. Names ending in '$' hold strings.
 * ro_vm_perm_get returns 0 past the end; ro_vm_perm_set returns 0 for an invalid or unstorable variable. */
int  ro_vm_perm_count(const RoNpcVm *vm);
int  ro_vm_perm_get(const RoNpcVm *vm, int i, int *scope, const char **name, int *idx, int *ival, const char **str);
int  ro_vm_quests(const RoNpcVm *vm, int first, int *ids, int max);
int  ro_vm_perm_set(RoNpcVm *vm, int scope, const char *name, int idx, int ival, const char *str);

#endif
