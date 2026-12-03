        if x >= w or row >= h or xs > w or ys > h:
            findings.append({"code":"spawn_area_out_of_bounds","detail":f"{rinfo_path.name} mob {mob_id} invalid area ({x},{row}) +/- ({xs},{ys}) on {w}x{h}"})
            continue
