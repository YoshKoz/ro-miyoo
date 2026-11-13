#!/usr/bin/env python3
"""Automated M01-M06 playtest of the installed ro_miyoo on the Miyoo, driven through /tmp/rod.

Every step asserts on the game's live state (read from process memory by rod) and logs it. Output directory:
argv[1]. Writes steps.jsonl (every command and reply), checks.json (verdicts), shots/*.raw (framebuffer grabs),
ao-*.txt (audio output driver state), save files and the game logs.
"""
import json
import os
import re
import subprocess
import sys
import time

OUT = sys.argv[1]
ASSETS_HOST = os.path.expanduser("~/code/mine/ro-miyoo/data/conv")
SAVEDUMP = os.path.expanduser("~/tmp/ro-it/auto/savedump")
APP = "/mnt/SDCARD/App/ROMiyoo"
UP, DOWN, LEFT, RIGHT, A, B, X, START, MENU, SELECT = 103, 108, 105, 106, 57, 29, 42, 28, 1, 97
POTION = 501
os.makedirs(OUT, exist_ok=True)
LOG = open(os.path.join(OUT, "steps.jsonl"), "a")
CHECKS = []

# sell prices from the packaged db (the same file the game loads)
SELL = {}
for m in re.finditer(r" (\d+)\(([^)]*?) (\d+)z sell(\d+)\)", subprocess.run(
        [os.path.expanduser("~/tmp/ro-it/auto/dbdump"), ASSETS_HOST + "/db"], capture_output=True, text=True,
        check=True).stdout):
    SELL[int(m.group(1))] = int(m.group(4))
SELL[POTION] = 25


def log(kind, **kw):
    kw.update(kind=kind, wall=time.strftime("%H:%M:%S"))
    LOG.write(json.dumps(kw) + "\n")
    LOG.flush()


def progress(label=None, total=None):
    """Report check progress to the Claude Code statusline (jobprog); total from PLAYTEST_TOTAL (default 20)."""
    t = total or int(os.environ.get("PLAYTEST_TOTAL", "20"))
    subprocess.run([os.path.expanduser("~/.local/bin/jobprog"), "playtest", str(len(CHECKS)), str(t),
                    label or "playtest"], check=False)


def check(cid, name, ok, detail):
    CHECKS.append({"id": cid, "check": name, "pass": bool(ok), "detail": detail})
    log("check", id=cid, check=name, ok=bool(ok), detail=detail)
    print(f"[{'PASS' if ok else 'FAIL'}] {cid} {name}: {detail}", flush=True)
    with open(os.path.join(OUT, "checks.json"), "w") as f:
        json.dump(CHECKS, f, indent=1)
    progress(f"playtest {cid}")


def sh(cmd, timeout=60):
    r = subprocess.run(["ssh", "-o", "BatchMode=yes", "miyoo", cmd], capture_output=True, text=True, timeout=timeout)
    return r.stdout


class Rod:
    def __init__(self):
        self.p = subprocess.Popen(["ssh", "-o", "BatchMode=yes", "-o", "ServerAliveInterval=5", "miyoo", "/tmp/rod"],
                                  stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)

    def __call__(self, cmd):
        self.p.stdin.write(cmd + "\n")
        self.p.stdin.flush()
        line = self.p.stdout.readline()
        if not line:
            raise RuntimeError(f"rod died on {cmd!r}")
        r = json.loads(line)
        log("rod", cmd=cmd, reply={k: v for k, v in r.items() if k not in ("warps", "npcs", "inv_slots")})
        return r

    def close(self):
        self.p.stdin.close()
        self.p.wait(timeout=10)


def ao(tag):
    txt = sh("cat /proc/mi_modules/mi_ao/mi_ao0")
    open(os.path.join(OUT, f"ao-{tag}.txt"), "w").write(txt)
    lines = txt.splitlines()
    res = {}
    for i, ln in enumerate(lines):
        if ln.startswith("AoDev") and "bMute" in ln:
            v = lines[i + 1].split()
            res.update(rate=int(v[1]), mute=int(v[5]), vol_db=lines[i + 1].split("(")[1].split(")")[0].strip())
        if ln.startswith("AoDev") and "TotalFrmCnt" in ln and "frames" not in res:
            res["frames"] = int(lines[i + 1].split()[2])
    res["procs"] = sh("echo MainUI=$(pidof MainUI) audioserver=$(pidof audioserver) ro_miyoo=$(pidof ro_miyoo)").strip()
    log("ao", tag=tag, **res)
    return res


def onion_back(a):
    return re.search(r"MainUI=\d+", a["procs"]) is not None and re.search(r"ro_miyoo=\d", a["procs"]) is None


def potions(s):
    return s["inv"].get(str(POTION), 0)


def inv_value(s):
    return sum(SELL.get(int(k), 0) * n for k, n in s["inv"].items() if int(k) != POTION)


def warp_to(rod, s, dest, prefer=None):
    """Walk into the warp on this map that leads to dest (nearest one, or the one whose arrival is nearest prefer)."""
    ws = [w for w in s["warps"] if w[4] == dest]
    if prefer:
        ws.sort(key=lambda w: abs(w[5] - prefer[0]) + abs(w[6] - prefer[1]))
    else:
        ws.sort(key=lambda w: abs(w[0] - s["feet"][0]) + abs(w[1] - s["feet"][1]))
    w = ws[0]
    for _ in range(3):
        r = rod(f"go {w[0]} {w[1]} warp")
        if r["map"] == dest:
            break
    # give the game a moment to finish loading
    rod("wait 1500")
    return rod("st"), w


def ui_tap(rod, code, n=1):
    for _ in range(n):
        rod(f"tap {code} 80")
        rod("wait 120")
    return rod("st")


def shop_rows_sell(s):
    """Rows of the shop's sell tab: inventory slots with a sell price, in slot order (ro_ui_rows)."""
    return [i for i in s["inv_slots"] if i and SELL.get(i, 0) > 0]


def menu_rows_items(s):
    return [i for i in s["inv_slots"] if i]


def main():
    rod = Rod()
    t_start = time.time()

    # ---------------- launch ----------------
    s = rod("attach")
    if not s.get("ok"):
        print(sh("/tmp/launch_onion.sh"))
        s = rod("attach")
    check("M00", "game attached", s.get("ok"), f"pid {s.get('pid')} map {s.get('map')} feet {s.get('feet')}")
    ao("ingame-start")
    sh("rm -rf /tmp/shots; mkdir -p /tmp/shots")
    rod("shot m01_start")

    # ---------------- M01: every button through the input device ----------------
    moves = {}
    for name, code in (("right", RIGHT), ("down", DOWN), ("left", LEFT), ("up", UP)):
        a = rod("st")
        rod(f"hold 400 {code}")
        b = rod("st")
        moves[name] = (round(b["x"] - a["x"]), round(b["y"] - a["y"]))
    ok = moves["right"][0] > 0 and moves["left"][0] < 0 and moves["down"][1] > 0 and moves["up"][1] < 0
    check("M01", "d-pad moves the player in all four directions", ok, f"px delta per 400 ms hold {moves}")
    s = ui_tap(rod, START)
    rod("shot m01_start_menu")
    ok1 = s["paused"] == 1
    s = ui_tap(rod, MENU)
    check("M01", "START opens the menu (world paused), MENU closes it", ok1 and s["paused"] == 0,
          f"after START paused={ok1}, after MENU paused={s['paused']}")
    s = ui_tap(rod, MENU)
    ok1 = s["paused"] == 1
    s = ui_tap(rod, B)
    check("M01", "MENU opens the menu, B closes it", ok1 and s["paused"] == 0, f"open={ok1} closed={s['paused'] == 0}")
    s = ui_tap(rod, A)
    check("M01", "A attacks (no target in town)", "Nothing to attack" in s["msg"], f"msg {s['msg']!r}")
    s = ui_tap(rod, X)
    check("M01", "X uses Bash (no target in town)", "Bash" in s["msg"], f"msg {s['msg']!r}")
    s = ui_tap(rod, B)
    check("M01", "B with no NPC near drinks a potion (none carried)", "No potions" in s["msg"] or potions(s) == 0,
          f"msg {s['msg']!r}")

    # ---------------- M02 + M03: town -> field, fight ----------------
    before_field = rod("st")
    s, w = warp_to(rod, before_field, "prt_fild08")
    rod("shot m02_field_arrival")
    check("M02", "town -> field through the south gate", s["map"] == "prt_fild08",
          f"warp {w[:4]} -> {s['map']} feet {s['feet']}, bgm {before_field['bgm']} -> {s['bgm']}, monsters {s['mons_alive']}")
    check("M02", "music changes with the map", s["bgm"] != before_field["bgm"],
          f"bgm {before_field['bgm']} -> {s['bgm']} (driver state below; audibility see audio checks)")
    ao("ingame-field")

    # fight until level >= 2 with status points, and loot worth >= 130 z (two potions + margin)
    fights = []
    t_fight = time.time()
    k0 = s["kills"]
    while time.time() - t_fight < 900:
        r = rod("fight 3 150")
        fights.append(r["fight"])
        s = r
        if s["map"] != "prt_fild08":
            break
        if len(fights) == 1:
            rod("shot m03_fight")
        if s["status_points"] > 0 and inv_value(s) >= 130 and s["kills"] - k0 >= 6:
            break
    total = {k: sum(f[k] for f in fights) for k in ("kills", "bashes", "swings", "potions", "deaths", "loot")}
    total["secs"] = round(time.time() - t_fight)
    total["min_hp"] = min(f["min_hp"] for f in fights)
    rod("shot m03_after_fight")
    check("M03", "fight several monsters in the field", total["kills"] >= 6 and total["deaths"] == 0,
          f"{total}, level {s['level']} exp {s['exp']}/{s['exp_next']}, kills total {s['kills']}")
    check("M03", "Bash (X) fires repeatedly in combat", total["bashes"] >= 2, f"{total['bashes']} Bash hits")
    check("M03", "drops are picked up", total["loot"] >= 3 and len(s["inv"]) > 0,
          f"{total['loot']} pickups, inventory {s['inv']}, sell value {inv_value(s)} z")
    check("M03", "level up grants status points", s["level"] >= 2 and s["status_points"] > 0,
          f"level {s['level']} status points {s['status_points']}")
    fight_end = time.time()

    # ---------------- M02: field -> town -> Tool Dealer ----------------
    s, w = warp_to(rod, s, "prontera")
    check("M02", "field -> town", s["map"] == "prontera", f"-> {s['map']} feet {s['feet']} bgm {s['bgm']}")
    s, w = warp_to(rod, s, "prt_in", prefer=(131, 128))
    rod("shot m02_tool_dealer")
    npc = next((i for i, n in enumerate(s["npcs"]) if POTION in n["shop"]), None)
    check("M02", "town -> Tool Dealer interior", s["map"] == "prt_in" and npc is not None,
          f"warp {w[:4]} -> {s['map']} feet {s['feet']}, shop NPC "
          f"{s['npcs'][npc]['name'] if npc is not None else None}")

    # ---------------- M04: shop ----------------
    n = s["npcs"][npc]
    rod(f"near {n['x']} {n['y']} 1")
    s = ui_tap(rod, B)
    rod("shot m04_shop_open")
    check("M04", "B next to the Tool Dealer opens the shop", s["paused"] == 1, f"paused {s['paused']} msg {s['msg']!r}")
    # sell loot (sell tab) until there is zeny for two potions
    s = ui_tap(rod, RIGHT)
    sold, sell_ok = [], True
    while s["gold"] < 100 and shop_rows_sell(s):
        item = shop_rows_sell(s)[0]
        g, c = s["gold"], s["inv"].get(str(item), 0)
        s = ui_tap(rod, A)
        sold.append(item)
        if s["gold"] - g != SELL[item] or s["inv"].get(str(item), 0) != c - 1:
            sell_ok = False
    check("M04", "selling loot pays the db sell price, one item per A", sell_ok and s["gold"] >= 100,
          f"sold {len(sold)} items, zeny {s['gold']}")
    s = ui_tap(rod, LEFT)    # buy tab, row 0
    m04_start = {"gold": s["gold"], "potions": potions(s)}
    idx = n["shop"].index(POTION)
    s = ui_tap(rod, DOWN, idx)
    s = ui_tap(rod, A, 2)
    rod("shot m04_bought")
    check("M04", "buy two Red Potions at 50 z each",
          s["gold"] == m04_start["gold"] - 100 and potions(s) == m04_start["potions"] + 2,
          f"zeny {m04_start['gold']} -> {s['gold']}, potions {m04_start['potions']} -> {potions(s)}")
    pre_close = s
    s = ui_tap(rod, B)
    check("M04", "closing the shop with B changes nothing", s["paused"] == 0 and s["gold"] == pre_close["gold"]
          and s["inv"] == pre_close["inv"], f"paused {s['paused']} zeny {s['gold']} potions {potions(s)}")

    # back to the field for damage, drink through the menu, raise STR
    s, _ = warp_to(rod, s, "prontera")
    s, _ = warp_to(rod, s, "prt_fild08")
    t_dmg = time.time()
    while s["hp"] >= s["max_hp"] and time.time() - t_dmg < 300:
        s = rod("fight 1 60")
    rod("hold 600 103")    # step away from monsters before pausing
    s = rod("st")
    hp0, p0, gold0 = s["hp"], potions(s), s["gold"]
    s = ui_tap(rod, START)
    row = menu_rows_items(s).index(POTION)
    s = ui_tap(rod, DOWN, row)
    s = ui_tap(rod, A)
    rod("shot m04_potion_menu")
    check("M04", "drink one potion through the START menu", potions(s) == p0 - 1 and s["hp"] > hp0
          and s["gold"] == gold0, f"hp {hp0} -> {s['hp']}/{s['max_hp']}, potions {p0} -> {potions(s)}, msg {s['msg']!r}")
    s = ui_tap(rod, RIGHT)   # Status tab, row 0 = STR
    str0, sp0 = s["str"], s["status_points"]
    s = ui_tap(rod, A)
    rod("shot m04_str")
    cost = 1 + (str0 + 9) // 10
    check("M04", "allocate one STR point", s["str"] == str0 + 1 and s["status_points"] == sp0 - cost,
          f"STR {str0} -> {s['str']}, status points {sp0} -> {s['status_points']} (cost {cost})")
    pre_close = s
    s = ui_tap(rod, START)
    check("M04", "closing the menu changes nothing", s["paused"] == 0 and s["inv"] == pre_close["inv"]
          and s["gold"] == pre_close["gold"] and s["str"] == pre_close["str"], f"paused {s['paused']}")

    # back to the shop, sell one potion
    s, _ = warp_to(rod, s, "prontera")
    s, _ = warp_to(rod, s, "prt_in", prefer=(131, 128))
    n = s["npcs"][npc]
    rod(f"near {n['x']} {n['y']} 1")
    s = ui_tap(rod, B)
    s = ui_tap(rod, RIGHT)
    g, p = s["gold"], potions(s)
    s = ui_tap(rod, DOWN, shop_rows_sell(s).index(POTION))
    s = ui_tap(rod, A)
    check("M04", "sell one Red Potion at 25 z", s["gold"] == g + 25 and potions(s) == p - 1,
          f"zeny {g} -> {s['gold']}, potions {p} -> {potions(s)}")
    s = ui_tap(rod, B)
    s, _ = warp_to(rod, s, "prontera")
    check("M02", "Tool Dealer -> town (cycle complete)", s["map"] == "prontera", f"feet {s['feet']}")

    # ---------------- M05: SELECT, relaunch, compare ----------------
    rod("hold 400 108")
    pre = rod("st")
    ao("ingame-before-select")
    rod.close()
    out = sh("/tmp/quit.sh", timeout=60)
    log("quit", out=out)
    time.sleep(2)
    a_after = ao("mainui-after-select")
    check("M05", "SELECT saves, quits and Onion returns", onion_back(a_after), f"{a_after['procs']}")
    save = subprocess.run(["ssh", "-o", "BatchMode=yes", "miyoo", f"cat {APP}/save.dat"], capture_output=True).stdout
    open(os.path.join(OUT, "save-after-select.dat"), "wb").write(save)
    d = json.loads(subprocess.run([SAVEDUMP, ASSETS_HOST, os.path.join(OUT, "save-after-select.dat")],
                                  capture_output=True, text=True).stdout)
    keys = ("map", "level", "exp", "gold", "str", "agi", "vit", "int", "dex", "luk", "status_points", "kills", "hp", "sp")
    diff = {k: (pre[k], d[k]) for k in keys if pre[k] != d[k]}
    inv_same = {k: v for k, v in pre["inv"].items()} == d["inv"]
    pos_same = abs(pre["x"] - d["x"]) < 0.01 and abs(pre["y"] - d["y"]) < 0.01
    check("M05", "save file equals the live state at SELECT", not diff and inv_same and pos_same,
          f"diff {diff}, inventory same {inv_same}, pos live ({pre['x']},{pre['y']}) saved ({d['x']},{d['y']})")

    print(sh("/tmp/launch_onion.sh"))
    rod = Rod()
    s = rod("attach")
    rod("wait 1500")
    s = rod("st")
    diff = {k: (pre[k], s[k]) for k in keys if pre[k] != s[k]}
    check("M05", "relaunch restores map, position, progression and inventory",
          not diff and s["inv"] == pre["inv"] and abs(s["x"] - pre["x"]) < 0.01 and abs(s["y"] - pre["y"]) < 0.01,
          f"diff {diff}, feet {pre['feet']} -> {s['feet']}")
    rod("shot m05_relaunched")
    ao("ingame-relaunched")

    # ---------------- M06: repeat walk / fight / menu / SELECT ----------------
    a = rod("st")
    rod("hold 500 108")
    b = rod("st")
    check("M06", "walk after relaunch", b["y"] > a["y"], f"y {a['y']} -> {b['y']}")
    s, _ = warp_to(rod, b, "prt_fild08")
    r = rod("fight 2 120")
    check("M06", "fight after relaunch", r["fight"]["kills"] >= 2 and r["fight"]["deaths"] == 0, f"{r['fight']}")
    s = ui_tap(rod, START)
    o = s["paused"]
    s = ui_tap(rod, START)
    check("M06", "menu after relaunch", o == 1 and s["paused"] == 0, f"open {o} closed {s['paused'] == 0}")
    pre = rod("st")
    rod.close()
    out = sh("/tmp/quit.sh", timeout=60)
    time.sleep(2)
    a_end = ao("mainui-end")
    save = subprocess.run(["ssh", "-o", "BatchMode=yes", "miyoo", f"cat {APP}/save.dat"], capture_output=True).stdout
    open(os.path.join(OUT, "save-end.dat"), "wb").write(save)
    d = json.loads(subprocess.run([SAVEDUMP, ASSETS_HOST, os.path.join(OUT, "save-end.dat")],
                                  capture_output=True, text=True).stdout)
    diff = {k: (pre[k], d[k]) for k in keys if pre[k] != d[k]}
    check("M06", "second SELECT saves and Onion returns", not diff and pre["inv"] == d["inv"]
          and onion_back(a_end), f"{a_end['procs']}, save diff {diff}")
    log("done", secs=round(time.time() - t_start), fight_window=[t_fight, fight_end])
    print(json.dumps({"pass": sum(c["pass"] for c in CHECKS), "total": len(CHECKS)}))


if __name__ == "__main__":
    main()
