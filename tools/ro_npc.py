#!/usr/bin/env python3
"""Compile rAthena pre-renewal NPC scripts into the engine's NPC bytecode (plan phase 3, NPC interpreter).

    python3 tools/ro_npc.py --rathena <dir> --conv data/conv MAP [MAP ...] [--report OUT.json]

The device never parses rAthena script text. This tool walks the scripts the pre-renewal map-server loads
(npc/pre-re/scripts_main.conf and its imports, the same chain as tools/ro_script_census.py), keeps the script
NPCs placed on the given maps (also `duplicate(...)` copies), and compiles each body plus every global
function it calls into a small stack bytecode that engine/npcvm.c runs.

Each MAP must already be converted (data/conv/maps/MAP.rmap gives the height for the row flip).

Writes, all little-endian:
  data/conv/maps/MAP.rnpc  "RNPC" u16 version (1)
      u16 n_str, n_str x (u16 len, len bytes)          string pool: literals, variable and command names
      u32 code_len, code_len bytes                     bytecode, opcodes in engine/npcvm.h
      u16 n_npc, n_npc x NPC
      NPC = u16 x, y, u8 dir, u16 name_str (rAthena's full name, "Display#tag::Unique"),
            u16 sprite_str (0xFFFF: no sprite), u16 xs, ys (touch area),
            u32 click, u32 on_init, u32 on_touch    (code offsets, 0xFFFFFFFF = none)
  data/conv/db/npc_sprites.txt gets the sprite names of the script NPCs added (ro_db.py writes the shop ones).

A command the engine does not implement compiles to UNSUP <name>: talking to the NPC runs until that point,
then the dialog says which command is missing and the script ends. A script that does not parse (or uses a
construct this compiler does not know) is left out and named in the report. Nothing is dropped silently:
the summary line and --report list every left-out script and every command that compiled to UNSUP.
"""
import argparse
import json
import re
import struct
import sys
from collections import Counter
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from ro_script_census import script_files  # noqa: E402
from ro_world import RENEWAL_LAYOUT, load_chain  # noqa: E402

VERSION = 1
NONE32 = 0xFFFFFFFF
NONE16 = 0xFFFF

# Opcodes; engine/npcvm.h has the same table (tools/test_ro_npc.py checks both agree).
OPS = [
    "END", "PUSH_INT", "PUSH_STR", "LOAD", "STORE", "POP", "DUP",
    "ADD", "SUB", "MUL", "DIV", "MOD", "NEG", "LNOT", "BNOT",
    "EQ", "NE", "LT", "LE", "GT", "GE", "BAND", "BOR", "BXOR", "SHL", "SHR",
    "JMP", "JZ", "JNZ", "CMD", "CALL", "RET", "GETARG", "ARGC", "PARAM", "SETPARAM",
    "ARRSIZE", "UNSUP",
]
OP = {n: i for i, n in enumerate(OPS)}

# Variable scopes (engine/npcvm.h RO_VS_*). The sigil decides the scope, as in rAthena.
VS_LOCAL, VS_NPC, VS_TEMP, VS_CHAR, VS_ACCOUNT, VS_GLOBAL, VS_GTEMP = range(7)

# Commands engine/npcvm.c implements (its command table must list exactly these).
VM_COMMANDS = {
    "mes", "next", "close", "close2", "select", "prompt", "menu",
    "warp", "strcharinfo", "countitem", "delitem", "getitem", "rand", "checkweight",
    "getexp", "percentheal", "heal", "savepoint", "openstorage",
    "enablenpc", "disablenpc", "hideonnpc", "hideoffnpc",
    "jobchange", "getskilllv", "checkquest", "setquest", "changequest", "completequest", "erasequest",
    "isequipped", "getequipisequiped", "getequipid", "getequipname", "getequiprefinerycnt",
    "getequipisenableref", "getequipweaponlv", "getequippercentrefinery",
    "successrefitem", "failedrefitem", "getbrokenid", "getiteminfo",
    "checkriding", "checkfalcon", "checkcart", "gettimetick",
    "getcharid", "playerattached", "strnpcinfo", "checkre",
    "emotion", "specialeffect", "specialeffect2", "cutin", "soundeffect", "misceffect",
    "mapannounce", "announce", "message", "dispbottom", "viewpoint", "getitemname", "compare",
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
}
# Handled here, they never reach the VM as a command.
COMPILER_COMMANDS = {"set", "setarray", "cleararray", "getarraysize", "callfunc", "callsub", "getarg",
                     "getargcount", "return", "goto", "end", "jump_zero"}

# rAthena parameters (export_parameter in src/map/script_constants.hpp) the engine reads; SETTABLE may be assigned.
PARAMS = ["Zeny", "BaseLevel", "JobLevel", "Class", "BaseJob", "Sex", "Hp", "MaxHp", "Sp", "MaxSp", "Weight",
          "MaxWeight", "StatusPoint", "SkillPoint", "BaseExp", "JobExp", "Upper", "BaseClass"]
PARAM = {n.lower(): i for i, n in enumerate(PARAMS)}
SETTABLE = {"zeny", "statuspoint", "skillpoint"}


ASSIGN_OPS = {"=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "++", "--"}


class CompileError(Exception):
    pass


# ---------------------------------------------------------------- lexer

TWO = {"==", "!=", "<=", ">=", "&&", "||", "<<", ">>", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "++", "--"}
SIGILS = (".@", "$@", "##", ".", "$", "@", "#", "'")


def lex(src: str, line0: int = 1):
    toks, i, n, line = [], 0, len(src), line0
    while i < n:
        c = src[i]
        if c == "\n":
            line += 1
            i += 1
        elif c in " \t\r":
            i += 1
        elif src.startswith("//", i):
            j = src.find("\n", i)
            i = n if j < 0 else j
        elif src.startswith("/*", i):
            j = src.find("*/", i + 2)
            j = n if j < 0 else j + 2
            line += src.count("\n", i, j)
            i = j
        elif c == '"':
            out, i = [], i + 1
            while i < n and src[i] != '"':
                if src[i] == "\\" and i + 1 < n:
                    e = src[i + 1]
                    out.append({"n": "\n", "t": "\t", "r": ""}.get(e, e))
                    i += 2
                else:
                    if src[i] == "\n":
                        raise CompileError(f"line {line}: string runs past the end of the line")
                    out.append(src[i])
                    i += 1
            i += 1
            toks.append(("str", "".join(out), line))
        elif c.isdigit():
            m = re.compile(r"0[xX][0-9a-fA-F]+|\d+").match(src, i)
            v = m.group(0)
            # rAthena reads numbers with strtol(base 0): a leading 0 is octal
            toks.append(("num", int(v, 16) if v[:2] in ("0x", "0X") else int(v, 8) if len(v) > 1 and v[0] == "0"
                         else int(v), line))
            i = m.end()
        else:
            m = re.compile(r"(\.@|\$@|##|\.|\$|@|#|')(\w+)(\$)?|()([A-Za-z_]\w*)(\$)?").match(src, i)
            if m:
                toks.append(("id", m.group(0), line))
                i = m.end()
            elif src[i:i + 2] in TWO:
                toks.append(("op", src[i:i + 2], line))
                i += 2
            elif c in "+-*/%<>=!~&|^?:;,(){}[]":
                toks.append(("op", c, line))
                i += 1
            else:
                raise CompileError(f"line {line}: unexpected character {c!r}")
    toks.append(("eof", None, line))
    return toks


def var_scope(name: str):
    """(scope, bare name, is_string) for a variable token, or None for a bare word."""
    is_str = name.endswith("$")
    for s in SIGILS:
        if name.startswith(s):
            scope = {".@": VS_LOCAL, ".": VS_NPC, "@": VS_TEMP, "$@": VS_GTEMP, "$": VS_GLOBAL,
                     "#": VS_ACCOUNT, "##": VS_ACCOUNT, "'": None}[s]
            if scope is None:
                raise CompileError(f"instance variable {name} (instances are out of scope offline)")
            return scope, name.lower(), is_str
    return (VS_CHAR, name.lower(), True) if is_str else None


# ---------------------------------------------------------------- code buffer

class Code:
    """Shared bytecode and string pool for one map."""

    def __init__(self):
        self.b = bytearray()
        self.strs, self.str_ix = [], {}

    def s(self, text: str) -> int:
        if text not in self.str_ix:
            if len(self.strs) >= NONE16:
                raise CompileError("string pool full")
            self.str_ix[text] = len(self.strs)
            self.strs.append(text)
        return self.str_ix[text]

    def op(self, name, *fmt_args):
        self.b.append(OP[name])
        for fmt, v in fmt_args:
            self.b += struct.pack("<" + fmt, v)

    def here(self):
        return len(self.b)

    def jump(self, name):
        """Emit a jump with a blank target; returns the position to patch."""
        self.b.append(OP[name])
        self.b += b"\0\0\0\0"
        return len(self.b) - 4

    def patch(self, at, target):
        struct.pack_into("<I", self.b, at, target)


# ---------------------------------------------------------------- compiler

class Compiler:
    """One script body (or global function) into the shared Code. Labels and fixups are per body."""

    def __init__(self, code: Code, env, toks, name):
        self.c, self.env, self.t, self.p, self.name = code, env, toks, 0, name
        self.labels, self.fix = {}, []       # label -> addr; (patch pos, label, line)
        self.local_funcs = {}                # function Name { } inside the body -> addr fixups
        self.loops = []                      # (break fixups, continue fixups)
        self.sw = 0

    # token helpers
    def peek(self, k=0):
        return self.t[min(self.p + k, len(self.t) - 1)]

    def at(self, v, k=0):
        t = self.peek(k)
        return t[0] in ("op", "id") and t[1] == v

    def take(self):
        t = self.t[self.p]
        self.p += 1
        return t

    def expect(self, v):
        t = self.take()
        if t[1] != v or t[0] not in ("op", "id"):
            raise CompileError(f"line {t[2]}: expected {v!r}, got {t[1]!r}")
        return t

    def err(self, msg):
        raise CompileError(f"line {self.peek()[2]}: {msg}")

    # body
    def body(self):
        while self.peek()[0] != "eof":
            self.stmt()
        self.c.op("END")
        for pos, lab, line in self.fix:
            if lab not in self.labels:
                raise CompileError(f"line {line}: label {lab} not defined")
            self.c.patch(pos, self.labels[lab])

    def label_ref(self, pos, lab, line):
        self.fix.append((pos, lab, line))

    def jump_label(self, opname, lab, line):
        self.label_ref(self.c.jump(opname), lab, line)

    # statements
    def stmt(self):
        t = self.peek()
        if t[0] == "op":
            if t[1] == "{":
                self.take()
                while not self.at("}"):
                    if self.peek()[0] == "eof":
                        self.err("missing }")
                    self.stmt()
                self.take()
                return
            if t[1] == ";":
                self.take()
                return
            if t[1] in ("++", "--"):
                self.take()
                self.assign_op(self.lvalue(), "+=" if t[1] == "++" else "-=", one=True)
                self.expect(";")
                return
            self.err(f"unexpected {t[1]!r}")
        if t[0] != "id":
            self.err(f"unexpected {t[1]!r}")
        w = t[1]
        if self.at(":", 1) and not self.at(":", 2) and w not in ("default",):
            self.take()
            self.take()
            if w in self.labels:
                self.err(f"label {w} defined twice")
            self.labels[w] = self.c.here()
            return
        lw = w.lower()
        kw = getattr(self, "kw_" + lw, None)
        if kw and lw in ("if", "switch", "while", "for", "do", "goto", "break", "continue", "end", "return",
                        "function", "set", "setarray", "cleararray", "callfunc", "callsub", "menu", "close"):
            kw()
            return
        assigns = self.peek(1)[1] in ASSIGN_OPS or self.at("[", 1)
        if w.lower() in PARAM and var_scope(w) is None and assigns:
            pass  # handled below as a parameter assignment
        elif var_scope(w) is not None or assigns or not self.is_callable(w):
            lv = self.lvalue()
            op = self.take()
            if op[1] in ("++", "--"):
                self.assign_op(lv, "+=" if op[1] == "++" else "-=", one=True)
            elif op[1] == "=":
                self.store_expr(lv)
            elif op[1] in ("+=", "-=", "*=", "/=", "%=", "&=", "|=", "^="):
                self.assign_op(lv, op[1])
            else:
                raise CompileError(f"line {op[2]}: {w} is neither a command nor an assignment")
            self.expect(";")
            return
        if w.lower() in PARAM and self.peek(1)[1] in ("=", "+=", "-=", "++", "--"):
            lv = self.lvalue()
            op = self.take()
            if op[1] == "=":
                self.store_expr(lv)
            else:
                self.assign_op(lv, "+=" if op[1] in ("+=", "++") else "-=", one=op[1] in ("++", "--"))
            self.expect(";")
            return
        self.take()
        self.call(w, statement=True)
        self.c.op("POP")
        self.expect(";")

    # lvalues: ("var", scope, name, has_index) or ("param", id)
    def lvalue(self):
        t = self.take()
        if t[0] != "id":
            raise CompileError(f"line {t[2]}: expected a variable, got {t[1]!r}")
        if t[1].lower() in PARAM and var_scope(t[1]) is None:
            if t[1].lower() not in SETTABLE:
                raise CompileError(f"line {t[2]}: parameter {t[1]} cannot be set here")
            return ("param", PARAM[t[1].lower()])
        sc = var_scope(t[1])
        scope, name = (sc[0], sc[1]) if sc else (VS_CHAR, t[1].lower())
        idx = None
        if self.at("["):
            # only find the index span here; load()/store() compile it where the value is needed
            self.take()
            start, depth = self.p, 1
            while depth:
                tk = self.take()
                if tk[0] == "eof":
                    raise CompileError(f"line {t[2]}: missing ]")
                if tk[0] == "op" and tk[1] == "[":
                    depth += 1
                elif tk[0] == "op" and tk[1] == "]":
                    depth -= 1
            idx = (start, self.p - 1)
        return ("var", scope, name, idx)

    def emit_index(self, idx):
        """(Re)compile an index expression from its token span."""
        save = self.p
        self.p = idx[0]
        self.expr()
        self.p = save

    def load(self, lv):
        if lv[0] == "param":
            self.c.op("PARAM", ("B", lv[1]))
            return
        _, scope, name, idx = lv
        if idx:
            self.emit_index(idx)
        self.c.op("LOAD", ("H", self.c.s(name)), ("B", scope | (0x80 if idx else 0)))

    def store(self, lv):
        """Value on the stack -> lvalue."""
        if lv[0] == "param":
            self.c.op("SETPARAM", ("B", lv[1]))
            return
        _, scope, name, idx = lv
        if idx:
            self.emit_index(idx)
        self.c.op("STORE", ("H", self.c.s(name)), ("B", scope | (0x80 if idx else 0)))

    def store_expr(self, lv):
        if self.peek()[0] == "id" and self.at("=", 1):
            inner = self.lvalue()
            self.expect("=")
            self.store_expr(inner)
            self.load(inner)
        else:
            self.expr()
        self.store(lv)

    def assign_op(self, lv, op, one=False):
        self.load(lv)
        if one:
            self.c.op("PUSH_INT", ("i", 1))
        else:
            self.expr()
        self.c.op({"+=": "ADD", "-=": "SUB", "*=": "MUL", "/=": "DIV", "%=": "MOD", "&=": "BAND", "|=": "BOR",
                   "^=": "BXOR"}[op])
        self.store(lv)

    # keywords
    def kw_set(self):
        self.take()
        paren = self.at("(")
        if paren:
            self.take()
        lv = self.lvalue()
        self.expect(",")
        self.expr()
        self.store(lv)
        if paren:
            self.expect(")")
        self.expect(";")

    def kw_setarray(self):
        self.take()
        lv = self.lvalue()
        _, scope, name, idx = lv
        if lv[0] != "var":
            self.err("setarray needs a variable")
        i = 0
        while self.at(","):
            self.take()
            self.expr()
            if idx:
                self.emit_index(idx)
                self.c.op("PUSH_INT", ("i", i))
                self.c.op("ADD")
            else:
                self.c.op("PUSH_INT", ("i", i))
            self.c.op("STORE", ("H", self.c.s(name)), ("B", scope | 0x80))
            i += 1
        self.expect(";")

    def kw_cleararray(self):
        self.take()
        lv = self.lvalue()
        if lv[0] != "var":
            self.err("cleararray needs a variable")
        _, scope, name, idx = lv
        self.expect(",")
        self.expr()                      # value
        self.expect(",")
        cnt = self.p
        self.expr()                      # count -> loop in bytecode
        self.expect(";")
        # stack: value count. Loop: for k = count-1 .. 0: a[start + k] = value
        tmp_v, tmp_k = f"__cv{self.sw}", f"__ck{self.sw}"
        self.sw += 1
        self.c.op("STORE", ("H", self.c.s(tmp_k)), ("B", VS_LOCAL))
        self.c.op("STORE", ("H", self.c.s(tmp_v)), ("B", VS_LOCAL))
        top = self.c.here()
        self.c.op("LOAD", ("H", self.c.s(tmp_k)), ("B", VS_LOCAL))
        out = self.c.jump("JZ")
        self.c.op("LOAD", ("H", self.c.s(tmp_k)), ("B", VS_LOCAL))
        self.c.op("PUSH_INT", ("i", 1))
        self.c.op("SUB")
        self.c.op("STORE", ("H", self.c.s(tmp_k)), ("B", VS_LOCAL))
        self.c.op("LOAD", ("H", self.c.s(tmp_v)), ("B", VS_LOCAL))
        self.c.op("LOAD", ("H", self.c.s(tmp_k)), ("B", VS_LOCAL))
        if idx:
            self.emit_index(idx)
            self.c.op("ADD")
        self.c.op("STORE", ("H", self.c.s(name)), ("B", scope | 0x80))
        self.c.patch(self.c.jump("JMP"), top)
        self.c.patch(out, self.c.here())
        del cnt

    def kw_if(self):
        self.take()
        self.cond()
        j = self.c.jump("JZ")
        self.stmt()
        if self.at("else"):
            self.take()
            k = self.c.jump("JMP")
            self.c.patch(j, self.c.here())
            self.stmt()
            self.c.patch(k, self.c.here())
        else:
            self.c.patch(j, self.c.here())

    def cond(self):
        if not self.at("("):
            self.err("expected '('")
        self.expr()

    def loop_body(self, cont_target=None):
        self.loops.append(([], []))
        self.stmt()
        return self.loops.pop()

    def kw_while(self):
        self.take()
        top = self.c.here()
        self.cond()
        out = self.c.jump("JZ")
        brk, cont = self.loop_body()
        self.c.patch(self.c.jump("JMP"), top)
        end = self.c.here()
        self.c.patch(out, end)
        for f in brk:
            self.c.patch(f, end)
        for f in cont:
            self.c.patch(f, top)

    def kw_do(self):
        self.take()
        top = self.c.here()
        brk, cont = self.loop_body()
        cond = self.c.here()
        self.expect("while")
        self.expect("(")
        self.expr()
        self.expect(")")
        self.expect(";")
        self.c.patch(self.c.jump("JNZ"), top)
        end = self.c.here()
        for f in brk:
            self.c.patch(f, end)
        for f in cont:
            self.c.patch(f, cond)

    def simple_stmt(self, stop):
        """An assignment or call without its ';' (for-loop init/step)."""
        if self.at(stop):
            return
        t = self.peek()
        if t[0] == "op" and t[1] in ("++", "--"):
            self.take()
            self.assign_op(self.lvalue(), "+=" if t[1] == "++" else "-=", one=True)
            return
        if t[1] == "set":
            self.take()
            lv = self.lvalue()
            self.expect(",")
            self.expr()
            self.store(lv)
            return
        lv = self.lvalue()
        op = self.take()[1]
        if op == "=":
            self.expr()
            self.store(lv)
        elif op in ("++", "--"):
            self.assign_op(lv, "+=" if op == "++" else "-=", one=True)
        else:
            self.assign_op(lv, op)

    def kw_for(self):
        self.take()
        self.expect("(")
        self.simple_stmt(";")
        self.expect(";")
        top = self.c.here()
        if not self.at(";"):
            self.expr()
        else:
            self.c.op("PUSH_INT", ("i", 1))
        self.expect(";")
        out = self.c.jump("JZ")
        skip_step = self.c.jump("JMP")
        step = self.c.here()
        self.simple_stmt(")")
        self.expect(")")
        self.c.patch(self.c.jump("JMP"), top)
        self.c.patch(skip_step, self.c.here())
        brk, cont = self.loop_body()
        self.c.patch(self.c.jump("JMP"), step)
        end = self.c.here()
        self.c.patch(out, end)
        for f in brk:
            self.c.patch(f, end)
        for f in cont:
            self.c.patch(f, step)

    def kw_break(self):
        self.take()
        self.expect(";")
        if not self.loops:
            self.err("break outside a loop or switch")
        self.loops[-1][0].append(self.c.jump("JMP"))

    def kw_continue(self):
        self.take()
        self.expect(";")
        for brk, cont in reversed(self.loops):
            if cont is not None:
                cont.append(self.c.jump("JMP"))
                return
        self.err("continue outside a loop")

    def kw_switch(self):
        self.take()
        self.expect("(")
        self.expr()
        self.expect(")")
        tmp = f"__sw{self.sw}"
        self.sw += 1
        self.c.op("STORE", ("H", self.c.s(tmp)), ("B", VS_LOCAL))
        self.expect("{")
        to_dispatch = self.c.jump("JMP")
        cases, default = [], None
        self.loops.append(([], None))
        while not self.at("}"):
            if self.peek()[0] == "eof":
                self.err("missing } in switch")
            if self.at("case"):
                self.take()
                neg = 1
                if self.at("-"):
                    self.take()
                    neg = -1
                v = self.const_value()
                self.expect(":")
                cases.append((neg * v, self.c.here()))
            elif self.at("default") and self.at(":", 1):
                self.take()
                self.take()
                default = self.c.here()
            else:
                self.stmt()
        self.take()
        brk, _ = self.loops.pop()
        brk.append(self.c.jump("JMP"))
        self.c.patch(to_dispatch, self.c.here())
        for v, addr in cases:
            self.c.op("LOAD", ("H", self.c.s(tmp)), ("B", VS_LOCAL))
            self.c.op("PUSH_INT", ("i", v))
            self.c.op("EQ")
            self.c.patch(self.c.jump("JNZ"), addr)
        if default is not None:
            self.c.patch(self.c.jump("JMP"), default)
        end = self.c.here()
        for f in brk:
            self.c.patch(f, end)

    def const_value(self):
        t = self.take()
        if t[0] == "num":
            return t[1]
        if t[0] == "id":
            v = self.env.constant(t[1])
            if v is not None:
                return v
        raise CompileError(f"line {t[2]}: case needs a constant, got {t[1]!r}")

    def kw_goto(self):
        self.take()
        t = self.take()
        self.jump_label("JMP", t[1], t[2])
        self.expect(";")

    def kw_end(self):
        self.take()
        self.expect(";")
        self.c.op("END")

    def kw_close(self):
        # close shows the close button, then ends the script.
        self.take()
        self.expect(";")
        self.c.op("CMD", ("H", self.c.s("close")), ("B", 0))
        self.c.op("POP")
        self.c.op("END")

    def kw_return(self):
        self.take()
        if self.at(";"):
            self.c.op("PUSH_INT", ("i", 0))
        else:
            self.expr()
        self.expect(";")
        self.c.op("RET")

    def kw_function(self):
        self.take()
        t = self.take()
        if self.at(";"):
            self.take()
            self.local_funcs.setdefault(t[1], None)
            return
        # a local function body: skip over it in the flow, record its address as a label
        skip = self.c.jump("JMP")
        self.labels["__fn_" + t[1]] = self.c.here()
        self.local_funcs[t[1]] = True
        self.stmt()
        self.c.op("PUSH_INT", ("i", 0))
        self.c.op("RET")
        self.c.patch(skip, self.c.here())

    def args_until(self, end=";"):
        n = 0
        if self.at(end):
            return 0
        while True:
            self.expr()
            n += 1
            if not self.at(","):
                return n
            self.take()

    def kw_callfunc(self):
        self.take()
        self.call("callfunc", statement=True)
        self.c.op("POP")
        self.expect(";")

    def kw_callsub(self):
        self.take()
        self.call("callsub", statement=True)
        self.c.op("POP")
        self.expect(";")

    def kw_menu(self):
        """menu "a",L1,"b",L2,...; -> CMD menu with the option strings, then a jump per option index."""
        line = self.take()[2]
        labels = []
        while True:
            self.expr()
            self.expect(",")
            t = self.take()
            if t[0] == "op" and t[1] == "-":
                labels.append(None)
            elif t[0] == "id":
                labels.append(t[1])
            else:
                raise CompileError(f"line {t[2]}: menu needs a label after each option")
            if not self.at(","):
                break
            self.take()
        self.expect(";")
        self.c.op("CMD", ("H", self.c.s("menu")), ("B", len(labels)))
        for i, lab in enumerate(labels, 1):
            if lab is None:
                continue
            self.c.op("DUP")
            self.c.op("PUSH_INT", ("i", i))
            self.c.op("EQ")
            self.jump_label("JNZ", lab, line)
        self.c.op("POP")

    # calls: a command (statement or value), callfunc, callsub, local function, getarg
    def is_callable(self, w):
        return w in self.local_funcs or w.lower() in self.env.commands or self.env.function_name(w) is not None

    def call(self, w, statement):
        line = self.peek()[2]
        if w not in self.local_funcs and w.lower() not in self.env.commands:
            # a global function called by its name: Name(args) is callfunc "Name", args
            fn = self.env.function_name(w)
            self.expect("(")
            n = self.args_until(")")
            self.expect(")")
            self.env.need_function(fn, self.call_op(n), line)
            return
        if w not in self.local_funcs:
            w = w.lower()
        if w == "copyarray" and not statement:
            raise CompileError(f"line {line}: copyarray used as a value")
        paren = self.at("(")
        if statement and paren:
            # "cmd (a), b;" vs "cmd(a, b);": a parenthesised list only if the ')' ends the statement
            depth, k = 0, self.p
            while True:
                tk = self.t[k]
                if tk[0] == "eof":
                    break
                if tk[1] == "(" and tk[0] == "op":
                    depth += 1
                elif tk[1] == ")" and tk[0] == "op":
                    depth -= 1
                    if depth == 0:
                        break
                k += 1
            paren = self.t[k + 1][1] == ";"
        if paren:
            self.take()
        elif not statement:
            # a command used as a value without parentheses takes no arguments
            if w in VM_COMMANDS:
                self.c.op("CMD", ("H", self.c.s(w)), ("B", 0))
            elif w == "end":
                self.c.op("END")
            elif w in COMPILER_COMMANDS:
                raise CompileError(f"line {line}: {w} used as a value without arguments")
            else:
                self.env.unsup[w] += 1
                self.c.op("UNSUP", ("H", self.c.s(w)), ("B", 0))
            return
        end = ")" if paren else ";"
        if w in ("callfunc", "callsub"):
            t = self.take()
            if w == "callfunc":
                if t[0] != "str":
                    raise CompileError(f"line {t[2]}: callfunc needs a literal function name")
                n = 0
                while self.at(","):
                    self.take()
                    self.expr()
                    n += 1
                addr_pos = self.call_op(n)
                self.env.need_function(self.env.function_name(t[1]) or t[1], addr_pos, line)
            else:
                n = 0
                while self.at(","):
                    self.take()
                    self.expr()
                    n += 1
                self.label_ref(self.call_op(n), t[1], t[2])
        elif w in self.local_funcs:
            n = self.args_until(end)
            self.label_ref(self.call_op(n), "__fn_" + w, line)
        elif w == "getarg":
            n = self.args_until(end)
            if n == 1:
                self.c.op("PUSH_INT", ("i", 0))
            elif n != 2:
                raise CompileError(f"line {line}: getarg takes 1 or 2 arguments")
            self.c.op("GETARG")
        elif w == "getargcount":
            self.args_until(end)
            self.c.op("ARGC")
        elif w == "getarraysize":
            lv = self.lvalue()
            if lv[0] != "var":
                raise CompileError(f"line {line}: getarraysize needs a variable")
            self.c.op("ARRSIZE", ("H", self.c.s(lv[2])), ("B", lv[1]))
        elif w == "deletearray":
            lv = self.lvalue()
            if lv[0] != "var":
                raise CompileError(f"line {line}: deletearray needs a variable")
            _, scope, name, idx = lv
            self.c.op("PUSH_INT", ("i", scope))
            self.c.op("PUSH_STR", ("H", self.c.s(name)))
            if idx:
                self.emit_index(idx)
            else:
                self.c.op("PUSH_INT", ("i", 0))
            if self.at(","):
                self.take()
                self.expr()
            else:
                self.c.op("PUSH_INT", ("i", -1))
            self.c.op("CMD", ("H", self.c.s("deletearray")), ("B", 4))
        elif w == "input":
            lv = self.lvalue()
            if lv[0] != "var":
                raise CompileError(f"line {line}: input needs a variable")
            _, scope, name, idx = lv
            self.c.op("PUSH_INT", ("i", scope))
            self.c.op("PUSH_STR", ("H", self.c.s(name)))
            if idx:
                self.emit_index(idx)
            else:
                self.c.op("PUSH_INT", ("i", 0))
            self.c.op("PUSH_INT", ("i", 1 if name.endswith("$") else 0))
            if self.at(","):
                self.take()
                self.c.op("PUSH_INT", ("i", 1))
                self.expr()
            else:
                self.c.op("PUSH_INT", ("i", 0))
                self.c.op("PUSH_INT", ("i", 0))
            if self.at(","):
                self.take()
                self.c.op("PUSH_INT", ("i", 1))
                self.expr()
            else:
                self.c.op("PUSH_INT", ("i", 0))
                self.c.op("PUSH_INT", ("i", 0))
            self.c.op("CMD", ("H", self.c.s("input")), ("B", 8))
        elif w == "implode":
            lv = self.lvalue()
            if lv[0] != "var":
                raise CompileError(f"line {line}: implode needs an array variable")
            _, scope, name, _ = lv
            self.c.op("PUSH_INT", ("i", scope))
            self.c.op("PUSH_STR", ("H", self.c.s(name)))
            if self.at(","):
                self.take()
                self.expr()
            else:
                self.c.op("PUSH_STR", ("H", self.c.s("")))
            self.c.op("CMD", ("H", self.c.s("implode")), ("B", 3))
        elif w == "getmapxy":
            for index in range(3):
                lv = self.lvalue()
                if lv[0] != "var":
                    raise CompileError(f"line {line}: getmapxy needs three output variables")
                _, scope, name, idx = lv
                self.c.op("PUSH_INT", ("i", scope))
                self.c.op("PUSH_STR", ("H", self.c.s(name)))
                if idx:
                    self.emit_index(idx)
                else:
                    self.c.op("PUSH_INT", ("i", 0))
                if index < 2:
                    self.expect(",")
            argc = 9
            while self.at(","):
                self.take()
                self.expr()
                argc += 1
            self.c.op("CMD", ("H", self.c.s("getmapxy")), ("B", argc))
        elif w == "explode":
            lv = self.lvalue()
            if lv[0] != "var":
                raise CompileError(f"line {line}: explode needs an array variable")
            _, scope, name, idx = lv
            self.c.op("PUSH_INT", ("i", scope))
            self.c.op("PUSH_STR", ("H", self.c.s(name)))
            if idx:
                self.emit_index(idx)
            else:
                self.c.op("PUSH_INT", ("i", 0))
            self.expect(",")
            self.expr()
            if self.at(","):
                self.take()
                self.expr()
            else:
                self.c.op("PUSH_STR", ("H", self.c.s(" ")))
            self.c.op("CMD", ("H", self.c.s("explode")), ("B", 5))
        elif w == "copyarray":
            dst = self.lvalue()
            self.expect(",")
            src = self.lvalue()
            self.expect(",")
            if dst[0] != "var" or src[0] != "var":
                raise CompileError(f"line {line}: copyarray needs two variables")
            if dst[2].endswith("$") != src[2].endswith("$"):
                raise CompileError(f"line {line}: copyarray variable types must match")
            for _, scope, name, idx in (dst, src):
                if scope == VS_CHAR and self.env.constant(name) is not None:
                    raise CompileError(f"line {line}: copyarray needs variables, got constant {name}")
                self.c.op("PUSH_INT", ("i", scope))
                self.c.op("PUSH_STR", ("H", self.c.s(name)))
                if idx:
                    self.emit_index(idx)
                else:
                    self.c.op("PUSH_INT", ("i", 0))
            self.expr()
            self.c.op("CMD", ("H", self.c.s(w)), ("B", 7))
        elif w in ("set", "setarray", "cleararray", "goto", "end", "return", "jump_zero",
                   "input", "deletearray"):
            raise CompileError(f"line {line}: {w} used as a value")
        else:
            n = self.args_until(end)
            if n > 255:
                raise CompileError(f"line {line}: too many arguments")
            if w in VM_COMMANDS:
                self.c.op("CMD", ("H", self.c.s(w)), ("B", n))
            else:
                self.env.unsup[w] += 1
                self.c.op("UNSUP", ("H", self.c.s(w)), ("B", n))
        if paren:
            self.expect(")")

    def call_op(self, argc):
        self.c.b.append(OP["CALL"])
        self.c.b += b"\0\0\0\0"
        pos = len(self.c.b) - 4
        self.c.b.append(argc)
        return pos

    # expressions (C precedence, as rAthena's parse_subexpr)
    PREC = [["||"], ["&&"], ["|"], ["^"], ["&"], ["==", "!="], ["<", "<=", ">", ">="], ["<<", ">>"],
            ["+", "-"], ["*", "/", "%"]]
    BIN = {"||": None, "&&": None, "|": "BOR", "^": "BXOR", "&": "BAND", "==": "EQ", "!=": "NE", "<": "LT",
           "<=": "LE", ">": "GT", ">=": "GE", "<<": "SHL", ">>": "SHR", "+": "ADD", "-": "SUB", "*": "MUL",
           "/": "DIV", "%": "MOD"}

    def expr(self):
        self.binary(0)
        if self.at("?"):
            self.take()
            j = self.c.jump("JZ")
            self.expr()
            self.expect(":")
            k = self.c.jump("JMP")
            self.c.patch(j, self.c.here())
            self.expr()
            self.c.patch(k, self.c.here())

    def binary(self, lvl):
        if lvl == len(self.PREC):
            self.unary()
            return
        self.binary(lvl + 1)
        while self.peek()[0] == "op" and self.peek()[1] in self.PREC[lvl]:
            op = self.take()[1]
            if op in ("||", "&&"):
                # short circuit, result 0/1
                self.c.op("DUP")
                j = self.c.jump("JNZ" if op == "||" else "JZ")
                self.c.op("POP")
                self.binary(lvl + 1)
                self.c.patch(j, self.c.here())
                self.c.op("LNOT")
                self.c.op("LNOT")
            else:
                self.binary(lvl + 1)
                self.c.op(self.BIN[op])

    def unary(self):
        t = self.peek()
        if t[0] == "op" and t[1] in ("-", "!", "~", "+"):
            self.take()
            self.unary()
            if t[1] != "+":
                self.c.op({"-": "NEG", "!": "LNOT", "~": "BNOT"}[t[1]])
            return
        if t[0] == "op" and t[1] in ("++", "--"):
            self.take()
            lv = self.lvalue()
            self.assign_op(lv, "+=" if t[1] == "++" else "-=", one=True)
            self.load(lv)
            return
        self.primary()

    def primary(self):
        t = self.take()
        if t[0] == "num":
            self.c.op("PUSH_INT", ("i", t[1] if t[1] < 1 << 31 else t[1] - (1 << 32)))
            return
        if t[0] == "str":
            self.c.op("PUSH_STR", ("H", self.c.s(t[1])))
            return
        if t[0] == "op" and t[1] == "(":
            self.expr()
            while self.at(","):          # (a, b): rAthena allows a list in parens for some commands; keep the last
                self.take()
                self.c.op("POP")
                self.expr()
            self.expect(")")
            return
        if t[0] != "id":
            raise CompileError(f"line {t[2]}: unexpected {t[1]!r} in an expression")
        w = t[1]
        sc = var_scope(w)
        if sc is None:
            if w in self.local_funcs and self.at("("):
                self.take()
                n = self.args_until(")")
                self.expect(")")
                self.label_ref(self.call_op(n), "__fn_" + w, t[2])
                return
            if self.is_callable(w) and (w.lower() in self.env.commands or self.at("(")):
                self.call(w, statement=False)
                return
            if w.lower() in PARAM:
                self.c.op("PARAM", ("B", PARAM[w.lower()]))
                return
            v = self.env.constant(w)
            if v is not None:
                self.c.op("PUSH_INT", ("i", v))
                return
            sc = (VS_CHAR, w.lower(), False)      # a bare word is a permanent character variable in rAthena
        scope, name, _ = sc
        if self.at("["):
            self.take()
            self.expr()
            self.expect("]")
            self.c.op("LOAD", ("H", self.c.s(name)), ("B", scope | 0x80))
        else:
            self.c.op("LOAD", ("H", self.c.s(name)), ("B", scope))
        # postfix ++ / -- on a plain variable
        if self.at("++") or self.at("--"):
            op = self.take()[1]
            lv = ("var", scope, name, None)
            self.assign_op(lv, "+=" if op == "++" else "-=", one=True)


# ---------------------------------------------------------------- environment: constants, functions, NPCs

class Env:
    def __init__(self, rathena: Path):
        self.rathena = rathena
        self.commands = self._commands()
        self.consts = self._constants()
        self.items = self._items()
        self.jobs = _npc_job_names(rathena)
        self.functions = {}          # name -> (file, body text, line)
        self.unsup = Counter()
        self.code = None
        self.fn_addr = {}            # function name -> address in the current map's code
        self.fn_wait = []            # (patch pos, name, line)
        self._const_ci = self._fn_ci = None

    def _commands(self):
        txt = (self.rathena / "src/map/script.cpp").read_text(encoding="utf-8", errors="replace")
        names = set()
        for a, b in re.findall(r'^\s*BUILDIN_DEF\(\s*(\w+)\s*,|^\s*BUILDIN_DEF2\(\s*\w+\s*,\s*"(\w+)"', txt, re.M):
            names.add(a or b)
        if not names:
            raise SystemExit("src/map/script.cpp: no BUILDIN_DEF entries found")
        return names | COMPILER_COMMANDS | {"menu"}

    def _constants(self):
        out = {}
        f = self.rathena / "src/map/script_constants.hpp"
        txt = f.read_text(encoding="utf-8", errors="replace")
        for name, val in re.findall(r'export_constant2\(\s*"(\w+)"\s*,\s*(-?\w+)\s*\)', txt):
            out[name] = val
        for name in re.findall(r'export_constant\(\s*(\w+)\s*\)', txt):
            out.setdefault(name, name)
        # resolve C enum values from the headers export_constant names point at
        enums = {}
        for h in (self.rathena / "src").rglob("*.hpp"):
            body = h.read_text(encoding="utf-8", errors="replace")
            for block in re.findall(r"enum\s+\w*\s*(?::\s*\w+\s*)?\{(.*?)\}", body, re.S):
                val = -1
                for line in re.sub(r"//[^\n]*|/\*.*?\*/", "", block, flags=re.S).split(","):
                    m = re.match(r"\s*([A-Za-z_]\w*)\s*(?:=\s*(.+?))?\s*$", line)
                    if not m:
                        continue
                    if m.group(2) is not None:
                        v = _cint(m.group(2), enums)
                        if v is None:
                            val = None
                            continue
                        val = v
                    elif val is None:
                        continue
                    else:
                        val += 1
                    enums.setdefault(m.group(1), val)
        res = {}
        for name, val in out.items():
            v = _cint(val, enums)
            if v is not None:
                res[name] = v
        res.setdefault("true", 1)
        res.setdefault("false", 0)
        return res

    def _items(self):
        out = {}
        for f in sorted((self.rathena / "db").rglob("item_db*.yml")):
            if "re" in f.relative_to(self.rathena / "db").parts[:1]:
                continue
            for m in re.finditer(r"^\s*- Id:\s*(\d+)\s*\n\s*AegisName:\s*(\S+)", f.read_text(encoding="utf-8",
                                                                                         errors="replace"), re.M):
                out.setdefault(m.group(2), int(m.group(1)))
        return out

    def constant(self, name):
        if name in self.consts:
            return self.consts[name]
        if name in self.items:
            return self.items[name]
        if self._const_ci is None:
            self._const_ci = {k.lower(): v for k, v in self.consts.items()}
            for k, v in self.items.items():
                self._const_ci.setdefault(k.lower(), v)
        return self._const_ci.get(name.lower())

    def function_name(self, name):
        if self._fn_ci is None or len(self._fn_ci) != len(self.functions):
            self._fn_ci = {k.lower(): k for k in self.functions}
        return self._fn_ci.get(name.lower())

    # global functions are compiled into each map's code the first time a script there calls them
    def need_function(self, name, pos, line):
        self.fn_wait.append((pos, name, line))

    def resolve_functions(self, errors):
        while self.fn_wait:
            pos, name, line = self.fn_wait.pop()
            if name not in self.fn_addr:
                if name not in self.functions:
                    raise CompileError(f"line {line}: function {name} not found")
                f, body, l0 = self.functions[name]
                start = self.code.here()
                self.fn_addr[name] = start
                try:
                    comp = Compiler(self.code, self, lex(body, l0), name)
                    comp.body()
                    # a function's END returns 0 to its caller: rewrite the final END to PUSH 0; RET
                    self.code.b[-1:] = bytes([OP["PUSH_INT"]]) + struct.pack("<i", 0) + bytes([OP["RET"]])
                except CompileError as e:
                    del self.code.b[start:]
                    del self.fn_addr[name]
                    raise CompileError(f"function {name} ({f}): {e}")
            struct.pack_into("<I", self.code.b, pos, self.fn_addr[name])


def _cint(expr, enums):
    expr = expr.strip()
    try:
        return int(expr, 0)
    except ValueError:
        pass
    if expr in enums and enums[expr] is not None:
        return enums[expr]
    m = re.fullmatch(r"\(?\s*(\w+)\s*([+\-|]|<<)\s*(\w+)\s*\)?", expr)
    if m:
        a, b = _cint(m.group(1), enums), _cint(m.group(3), enums)
        if a is not None and b is not None:
            return {"+": a + b, "-": a - b, "|": a | b, "<<": a << b}[m.group(2)]
    return None


def _npc_job_names(root: Path) -> dict:
    """e_job_types in src/map/npc.hpp: value -> lowercase name without JT_ (as tools/ro_db.py)."""
    s = (root / "src/map/npc.hpp").read_text(encoding="utf-8", errors="replace")
    body = s[s.index("enum e_job_types"):]
    body = body[:body.index("};")]
    out, val = {}, -1
    for line in body.splitlines():
        m = re.match(r"\s*([A-Z][A-Z0-9_]+)\s*(?:=\s*(\d+))?\s*,", line)
        if m:
            val = int(m.group(2)) if m.group(2) else val + 1
            if m.group(1).startswith("JT_"):
                out.setdefault(val, m.group(1)[3:].lower())
    return out


INVISIBLE = {"fake_npc", "hidden_npc", "hidden_warp_npc", "warpnpc", "clear_npc", "-1"}


def sprite_name(env, tok: str):
    tok = tok.strip()
    if tok.lstrip("-").isdigit():
        v = int(tok)
        name = "-1" if v < 0 else env.jobs.get(v)
        if name is None:
            raise CompileError(f"sprite id {v} not in npc.hpp")
    else:
        name = tok.lower()
        if name.startswith("jt_"):
            name = name[3:]
    return None if name in INVISIBLE else name


HEADER = re.compile(r"^([^\t\n]+)\t(script|duplicate\(([^)]*)\))\t([^\t\n]+)\t([^\n]*)$", re.M)


def scripts_of(text: str):
    """Script definitions with their raw body: (where, kind, dup_src, name, rest, body, body_line)."""
    out = []
    for m in HEADER.finditer(text):
        where, kind, src, name, rest = m.group(1).strip(), m.group(2), m.group(3), m.group(4).strip(), m.group(5)
        line = text.count("\n", 0, m.start()) + 1
        if where.startswith("//"):
            continue
        if kind == "script":
            brace = text.find("{", m.start(5))
            if brace < 0 or text.count("\n", m.start(5), brace) > 0:
                continue
            end = _match_brace(text, brace)
            if end < 0:
                continue
            out.append((where, "script", None, name, rest[:rest.find("{")] if "{" in rest else rest,
                        text[brace + 1:end], line + text.count("\n", m.start(), brace)))
        else:
            out.append((where, "duplicate", src.strip(), name, rest, None, line))
    return out


def _match_brace(text, i):
    depth, n = 0, len(text)
    while i < n:
        c = text[i]
        if c == '"':
            i += 1
            while i < n and text[i] != '"':
                i += 2 if text[i] == "\\" else 1
        elif text.startswith("//", i):
            j = text.find("\n", i)
            i = n if j < 0 else j
            continue
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            i = n if j < 0 else j + 2
            continue
        elif c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                return i
        i += 1
    return -1


def unique_name(name):
    """'Display#hidden::Unique' -> unique name rAthena uses for duplicate()/enablenpc."""
    return name.split("::", 1)[1] if "::" in name else name


class _AllMaps:
    def __contains__(self, m):
        return m not in ("-", "function")


def renewal_layout_coords(rathena: Path):
    """Map lowercase unique NPC names to their rebuilt-map (map, x, y, dir) in npc/re/ for RENEWAL_LAYOUT maps.

    A current client data.grf ships the rebuilt Izlude map (RENEWAL_LAYOUT), so pre-renewal coordinates strand
    town NPCs inside walls and water. Keeping the pre-renewal script body while relocating matching NPCs to
    their rebuilt-map coordinates preserves pre-re gameplay on the actual client map."""
    conf = "npc/re/scripts_main.conf"
    if not RENEWAL_LAYOUT or not (rathena / conf).is_file():
        return {}
    target_maps = set(RENEWAL_LAYOUT) | {f"{m}_in" for m in RENEWAL_LAYOUT}
    re_files, _ = load_chain(rathena, conf)
    coords = {}
    for rel in re_files:
        if not rel.startswith("npc/re/"):
            continue
        text = (rathena / rel).read_text(encoding="utf-8", errors="replace")
        for where, kind, src, name, rest, body, line in scripts_of(text):
            loc = where.split(",")
            if len(loc) < 3:
                continue
            m = loc[0].strip().lower()
            if m not in target_maps:
                continue
            try:
                rx, ry = int(loc[1]), int(loc[2])
            except ValueError:
                continue
            d = int(loc[3]) if len(loc) > 3 and loc[3].strip().lstrip("-").isdigit() else 0
            key = unique_name(name).lower()
            coords.setdefault((m, key), (m, rx, ry, d))
            coords.setdefault(key, (m, rx, ry, d))
    return coords


def collect(env, maps):
    """Global functions into env.functions, and the placed script NPCs of the given maps."""
    sources = {}                        # unique name -> (body, line, file, rest)
    placed = []                         # (map, x, y, dir, name, rest, body or None, dup src, file, line)
    re_coords = renewal_layout_coords(env.rathena)
    for rel in script_files(env.rathena):
        text = (env.rathena / rel).read_text(encoding="utf-8", errors="replace")
        for where, kind, src, name, rest, body, line in scripts_of(text):
            if kind == "script":
                if where == "function":
                    env.functions[name] = (rel, body, line)
                    continue
                sources[unique_name(name)] = (body, line, rel, rest)
            loc = where.split(",")
            m = loc[0].strip().lower()
            if len(loc) < 3:
                continue
            try:
                x, y = int(loc[1]), int(loc[2])
            except ValueError:
                continue
            d = int(loc[3]) if len(loc) > 3 and loc[3].strip().lstrip("-").isdigit() else 0
            if m in RENEWAL_LAYOUT:
                key = unique_name(name).lower()
                reloc = re_coords.get((m, key))
                if reloc is None:
                    reloc = re_coords.get(key)
                if reloc is not None:
                    m, x, y, d = reloc
            if m in maps:
                placed.append((m, x, y, d, name, rest, body, src, rel, line))
    return sources, placed


def compile_map(env, m, height, placed, sources):
    code = Code()
    code.s("")                          # string 0 = ""
    env.code, env.fn_addr, env.fn_wait = code, {}, []
    npcs, skipped, sprites = [], [], set()
    for (pm, x, y, d, name, rest, body, src, rel, line) in placed:
        if pm != m:
            continue
        where = f"{rel}:{line} {name}"
        if body is None:
            if src not in sources:
                skipped.append((where, f"duplicate of {src}: source not found"))
                continue
            body, bline, _, srest = sources[src]
        else:
            bline = line
        fields = [f.strip() for f in rest.strip().rstrip(",").split(",") if f.strip()]
        try:
            spr = sprite_name(env, fields[0] if fields else "-1")
        except CompileError as e:
            skipped.append((where, str(e)))
            continue
        if spr == "guild_flag":
            # War of Emperium castle flags: they show a guild's emblem and owner, and there are no guilds offline
            skipped.append((where, "guild flag: no guilds in the offline game"))
            continue
        if src == "Mercenary_Switch":
            # GM-only server toggle placed in unreachable map voids (prontera,299,379 / izlude,245,250)
            skipped.append((where, "GM-only mercenary switch: no GM commands in the offline game"))
            continue
        xs = int(fields[1]) if len(fields) > 1 and fields[1].isdigit() else 0
        ys = int(fields[2]) if len(fields) > 2 and fields[2].isdigit() else 0
        mark, saved_unsup = code.here(), env.unsup.copy()
        saved_strs = len(code.strs)
        try:
            comp = Compiler(code, env, lex(body, bline), name)
            comp.body()
            env.resolve_functions(skipped)
        except CompileError as e:
            del code.b[mark:]
            env.unsup = saved_unsup
            for s in code.strs[saved_strs:]:
                del code.str_ix[s]
            del code.strs[saved_strs:]
            env.fn_addr = {k: v for k, v in env.fn_addr.items() if v < mark}
            env.fn_wait = []
            skipped.append((where, str(e)))
            continue
        on_init = comp.labels.get("OnInit", NONE32)
        on_touch = comp.labels.get("OnTouch", comp.labels.get("OnTouch_", NONE32))
        if spr:
            sprites.add(spr)
        if not 0 <= y < height:
            skipped.append((where, f"y {y} outside the map"))
            continue
        npcs.append((x, height - 1 - y, d & 7, code.s(name), code.s(spr) if spr else NONE16,
                     xs, ys, mark, on_init, on_touch))
    return code, npcs, skipped, sprites


def write_rnpc(path: Path, code: Code, npcs):
    out = bytearray(b"RNPC") + struct.pack("<H", VERSION)
    out += struct.pack("<H", len(code.strs))
    for s in code.strs:
        b = s.encode("ascii", "replace")
        out += struct.pack("<H", len(b)) + b
    out += struct.pack("<I", len(code.b)) + code.b
    out += struct.pack("<H", len(npcs))
    for x, y, d, ns, ss, xs, ys, click, init, touch in npcs:
        out += struct.pack("<HHBHHHHIII", x, y, d, ns, ss, xs, ys, click, init, touch)
    path.write_bytes(bytes(out))


def rmap_size(conv: Path, m: str):
    b = (conv / "maps" / f"{m}.rmap").read_bytes()
    if b[:4] != b"RMAP":
        raise SystemExit(f"{m}.rmap: not an RMAP file")
    return struct.unpack_from("<HH", b, 4)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--rathena", required=True, type=Path)
    ap.add_argument("--conv", type=Path, default=Path("data/conv"))
    ap.add_argument("--report", type=Path, help="write every left-out script and UNSUP command as JSON")
    ap.add_argument("--check", action="store_true",
                    help="compile every placed script NPC of the pre-renewal world, write nothing but --report")
    ap.add_argument("maps", nargs="*")
    a = ap.parse_args(argv)
    maps = [m.lower() for m in a.maps]
    if not maps and not a.check:
        ap.error("give MAP names, or --check")
    env = Env(a.rathena)
    if a.check:
        sources, placed = collect(env, _AllMaps())
        maps = sorted({p[0] for p in placed})
    else:
        sources, placed = collect(env, set(maps))
    report = {"maps": {}, "unsupported_commands": {}, "skipped": []}
    all_sprites = set()
    total_npc = total_skip = 0
    for m in maps:
        h = 0x7FFF if a.check else rmap_size(a.conv, m)[1]
        code, npcs, skipped, sprites = compile_map(env, m, h, placed, sources)
        if a.check:
            report["maps"][m] = {"npcs": len(npcs), "skipped": len(skipped), "code_bytes": len(code.b)}
            report["skipped"] += [{"map": m, "script": w, "why": why} for w, why in skipped]
            total_npc += len(npcs)
            total_skip += len(skipped)
            continue
        write_rnpc(a.conv / "maps" / f"{m}.rnpc", code, npcs)
        all_sprites |= sprites
        total_npc += len(npcs)
        total_skip += len(skipped)
        report["maps"][m] = {"npcs": len(npcs), "skipped": len(skipped), "code_bytes": len(code.b),
                             "strings": len(code.strs)}
        report["skipped"] += [{"map": m, "script": w, "why": why} for w, why in skipped]
        print(f"{m}: {len(npcs)} script NPCs, {len(skipped)} left out, {len(code.b)} bytes of code")
    report["unsupported_commands"] = dict(env.unsup.most_common())
    if a.check:
        if a.report:
            a.report.write_text(json.dumps(report, indent=1) + "\n", encoding="utf-8")
        top = ", ".join(f"{k} {v}" for k, v in env.unsup.most_common(12))
        print(f"world: {len(maps)} maps, {total_npc} script NPCs compiled, {total_skip} left out; "
              f"not implemented: {top or 'none'}")
        return 0
    lst = a.conv / "db" / "npc_sprites.txt"
    have = set(lst.read_text(encoding="ascii").split()) if lst.is_file() else set()
    lst.parent.mkdir(parents=True, exist_ok=True)
    lst.write_text("".join(s + "\n" for s in sorted(have | all_sprites)), encoding="ascii", newline="\n")
    if a.report:
        a.report.write_text(json.dumps(report, indent=1) + "\n", encoding="utf-8")
    top = ", ".join(f"{k} {v}" for k, v in env.unsup.most_common(8))
    print(f"npc scripts: {total_npc} compiled, {total_skip} left out; not implemented: {top or 'none'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
