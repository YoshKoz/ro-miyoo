#!/usr/bin/env python3
"""Second half of the automated playtest, from the point run-3 reached: the player stands in prontera at level 3
with 6 free status points and field loot. Covers town -> Tool Dealer -> shop, STR, SELECT/relaunch compare, and a
short second session. Reuses the helpers of run.py (argv[1] = output dir)."""
import json
import os
import subprocess
import time

import run
from run import (A, APP, ASSETS_HOST, B, DOWN, LEFT, POTION, RIGHT, SAVEDUMP, SELL, START, Rod, ao, check,
                 log, onion_back, potions, sh, shop_rows_sell, ui_tap, warp_to)

OUT = run.OUT
KEYS = ("map", "level", "exp", "gold", "str", "agi", "vit", "int", "dex", "luk", "status_points", "kills")


def pull_save(name):
    data = subprocess.run(["ssh", "-o", "BatchMode=yes", "miyoo", f"cat {APP}/save.dat"], capture_output=True).stdout
    path = os.path.join(OUT, name)
    open(path, "wb").write(data)
    return json.loads(subprocess.run([SAVEDUMP, ASSETS_HOST, path], capture_output=True, text=True).stdout)


def main():
    if not sh("pidof ro_miyoo").strip():
        print(sh("/tmp/launch_onion.sh"))
    rod = Rod()
    s = rod("attach")
    check("M00b", "game attached at resume", s.get("ok") and s["map"] in ("prontera", "prt_in"),
          f"pid {s.get('pid')} map {s.get('map')} feet {s.get('feet')} level {s.get('level')} points {s.get('status_points')}")
    check("M02", "field -> town (reached in run-3, resumed here)", s["map"] in ("prontera", "prt_in"),
          f"resume state: {s['map']} feet {s['feet']} bgm {s['bgm']}")
    sh("mkdir -p /tmp/shots")
    if s["map"] == "prt_in":      # a previous attempt left the player in the wrong interior
        s, _ = warp_to(rod, s, "prontera")
    rod("shot m02_town_return")

    if os.environ.get("SKIP_SHOP"):
        log("note", shop="BLOCKED: key-driven walk to the Tool Dealer door is unreliable (door/route fixes did not hold)")
        return tail(rod)

    # ---- town -> Tool Dealer ----
    s, w = warp_to(rod, s, "prt_in", prefer=(131, 128))
    rod("shot m02_tool_dealer")
    npc = next((i for i, n in enumerate(s["npcs"]) if POTION in n["shop"]), None)
    check("M02", "town -> Tool Dealer interior", s["map"] == "prt_in" and npc is not None,
          f"warp {w[:4]} -> {s['map']} arrival feet {s['feet']} (db arrival {w[5]},{w[6]}), shop NPC "
          f"{s['npcs'][npc]['name'] if npc is not None else None}, bgm {s['bgm']}")
    n = s["npcs"][npc]
    r = rod(f"near {n['x']} {n['y']} 1")
    s = ui_tap(rod, B)
    rod("shot m04_shop_open")
    check("M04", "B next to the Tool Dealer opens the shop", s["paused"] == 1,
          f"walk {r.get('walk')} feet {r['feet']} NPC {n['x']},{n['y']}; paused {s['paused']} msg {s['msg']!r}")
    if s["paused"] != 1:
        raise SystemExit("shop did not open; stopping before blind button presses")

    # ---- sell loot ----
    inv0, gold0 = dict(s["inv"]), s["gold"]
    s = ui_tap(rod, RIGHT)
    sold, sell_ok, detail = [], True, []
    while shop_rows_sell(s):
        item = shop_rows_sell(s)[0]
        g, c = s["gold"], s["inv"].get(str(item), 0)
        s = ui_tap(rod, A)
        sold.append(item)
        ok = s["gold"] - g == SELL[item] and s["inv"].get(str(item), 0) == c - 1
        detail.append(f"{item}: {g}->{s['gold']} ({SELL[item]} z), count {c}->{s['inv'].get(str(item), 0)}")
        sell_ok &= ok
        if len(sold) > 40:
            break
    rod("shot m04_sold")
    check("M04", "selling loot pays the db sell price, one item per A", sell_ok and len(sold) > 0,
          f"{len(sold)} sales, zeny {gold0} -> {s['gold']}; " + "; ".join(detail))
    run.STATE = {"inv0": inv0, "gold_after_sell": s["gold"]}

    # ---- buy ----
    s = ui_tap(rod, LEFT)
    idx = n["shop"].index(POTION)
    s = ui_tap(rod, DOWN, idx)
    g0, p0 = s["gold"], potions(s)
    want = min(2, g0 // 50)
    s = ui_tap(rod, A, want)
    rod("shot m04_bought")
    check("M04", f"buy Red Potions at 50 z each (afford {want} of the 2 asked)",
          want > 0 and s["gold"] == g0 - 50 * want and potions(s) == p0 + want,
          f"zeny {g0} -> {s['gold']}, potions {p0} -> {potions(s)}; the field trip only paid {g0} z, so "
          f"{'both' if want == 2 else 'only one'} potion(s) bought")
    pre = s
    s = ui_tap(rod, B)
    check("M04", "closing the shop with B changes nothing", s["paused"] == 0 and s["gold"] == pre["gold"] and
          s["inv"] == pre["inv"], f"paused {s['paused']} zeny {s['gold']} potions {potions(s)}")

    # ---- menu: STR (potion is NOT drunk: HP is full, a drink at full HP proves nothing) ----
    hp_full = s["hp"] == s["max_hp"]
    s = ui_tap(rod, START)
    rod("shot m04_menu_items")
    s = ui_tap(rod, RIGHT)
    str0, sp0 = s["str"], s["status_points"]
    s = ui_tap(rod, A)
    rod("shot m04_str")
    cost = 1 + (str0 + 9) // 10
    check("M04", "allocate one STR point at the db cost", s["str"] == str0 + 1 and s["status_points"] == sp0 - cost,
          f"STR {str0} -> {s['str']}, status points {sp0} -> {s['status_points']} (cost formula {cost})")
    pre = s
    s = ui_tap(rod, START)
    check("M04", "closing the menu changes nothing", s["paused"] == 0 and s["inv"] == pre["inv"] and
          s["gold"] == pre["gold"] and s["str"] == pre["str"], f"paused {s['paused']}")
    log("note", potion_drink="NOT RUN: HP full (%s); damage needs a field trip of about 25 min with the key-driven walker"
        % hp_full)

    # ---- shop: sell the potion back ----
    n = s["npcs"][npc]
    s = ui_tap(rod, B)
    s = ui_tap(rod, RIGHT)
    g, p = s["gold"], potions(s)
    if p:
        s = ui_tap(rod, DOWN, shop_rows_sell(s).index(POTION))
        s = ui_tap(rod, A)
        check("M04", "sell one Red Potion at 25 z", s["gold"] == g + 25 and potions(s) == p - 1,
              f"zeny {g} -> {s['gold']}, potions {p} -> {potions(s)}")
    s = ui_tap(rod, B)
    s, _ = warp_to(rod, s, "prontera")
    check("M02", "Tool Dealer -> town", s["map"] == "prontera", f"feet {s['feet']}")
    return tail(rod)


def tail(rod):
    """M05 (SELECT, compare, relaunch, compare) and M06 (second session)."""
    rod("hold 400 108")
    pre = rod("st")
    ao("ingame-before-select")
    rod.close()
    out = sh("/tmp/quit.sh", timeout=90)
    log("quit", out=out)
    time.sleep(2)
    a_after = ao("mainui-after-select")
    check("M05", "SELECT saves, quits and Onion processes return", onion_back(a_after), a_after["procs"])
    d = pull_save("save-after-select.dat")
    diff = {k: (pre[k], d[k]) for k in KEYS if pre[k] != d[k]}
    pos_same = abs(pre["x"] - d["x"]) < 0.01 and abs(pre["y"] - d["y"]) < 0.01
    check("M05", "save file equals the live state at SELECT", not diff and pre["inv"] == d["inv"] and pos_same,
          f"diff {diff}; inventory same {pre['inv'] == d['inv']}; pos live ({pre['x']},{pre['y']}) saved "
          f"({d['x']},{d['y']}); hp live {pre['hp']} saved {d['hp']}, sp live {pre['sp']} saved {d['sp']}")
    print(sh("/tmp/launch_onion.sh"))
    rod = Rod()
    rod("attach")
    rod("wait 1500")
    s = rod("st")
    diff = {k: (pre[k], s[k]) for k in KEYS if pre[k] != s[k]}
    check("M05", "relaunch restores map, position, progression and inventory before any movement",
          not diff and s["inv"] == pre["inv"] and abs(s["x"] - pre["x"]) < 0.01 and abs(s["y"] - pre["y"]) < 0.01,
          f"diff {diff}; feet {pre['feet']} -> {s['feet']}; hp {pre['hp']} -> {s['hp']}, sp {pre['sp']} -> {s['sp']}")
    rod("shot m05_relaunched")
    ao("ingame-relaunched")

    # ---- M06: second session ----
    a = rod("st")
    rod("hold 500 108")
    b = rod("st")
    check("M06", "walk after relaunch", b["y"] > a["y"], f"y {a['y']} -> {b['y']}")
    s = ui_tap(rod, START)
    o = s["paused"]
    s = ui_tap(rod, START)
    check("M06", "menu after relaunch", o == 1 and s["paused"] == 0, f"open {o}, closed {s['paused'] == 0}")
    pre = rod("st")
    rod.close()
    sh("/tmp/quit.sh", timeout=90)
    time.sleep(2)
    a_end = ao("mainui-end")
    d = pull_save("save-end.dat")
    diff = {k: (pre[k], d[k]) for k in KEYS if pre[k] != d[k]}
    check("M06", "second SELECT saves and Onion processes return", not diff and pre["inv"] == d["inv"] and
          onion_back(a_end), f"{a_end['procs']}; save diff {diff}")
    subprocess.run([os.path.expanduser("~/.local/bin/jobprog"), "playtest", "finish", "playtest done"], check=False)
    print(json.dumps({"pass": sum(c["pass"] for c in run.CHECKS), "total": len(run.CHECKS)}))


if __name__ == "__main__":
    main()
