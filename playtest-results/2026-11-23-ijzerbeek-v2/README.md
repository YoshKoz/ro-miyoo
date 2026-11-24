# IJzerbeek — route, handelaar, mijn en duurproef

Getest op GitHub-main `10189f3306fc104415a844bc284818ca292f3268`,
tree `d2c391cdd050ccc270614bc461fa07c5c8caa3d5`. De originele
kaartindeling blijft dorp ↔ dal ↔ mijn. Alle wijzigingen staan in deze
lokale prototypeomgeving.

1. **Route met bewegingsinvoer.** De proef stuurt de speler met
   `RoInput` en controleert alle vier warps en aankomst zonder retourwarp.
2. **Handelaar.** Voorman Mare is een originele NPC met een
   testvoorraad. Interactie selecteert de NPC. De bestaande koopfunctie
   verlaagt zeny en voegt het voorwerp toe aan de inventaris.
3. **Mijnscenario.** De test gebruikt een ingebouwde tegenstander als
   placeholder. De speler verslaat hem met bewegings- en aanvalsinvoer.
   Een save in de mijn wordt vanaf de dorpsingang herladen en behoudt
   kaart, kills, zeny en inventaris. De volledige quest met opdrachtstatus,
   dialoog en eenmalige beloning is nog niet geïmplementeerd.
4. **Herhaalde kaartwissels.** Elk van beide hostbinaries voert na de
   eerste route 400 extra warps uit. De resident set size bleef tussen
   meetpunt 160 en 400 op 2204 KiB voor GCC en 2640 KiB voor Clang. Dit
   is een Linux/WSL-meting van de headless engine.

De eerste proef viel uit doordat de speler stil bleef staan terwijl het
monster bewoog. De tweede proef volgde het monster, maar liep daarna
naast de terugwarp. De uiteindelijke invoer brengt de speler terug naar
het juiste pad. De oorspronkelijke logs zijn bewaard.

Herhaal vanuit de genoemde broncheckout. Zet PROTOTYPE op het absolute
pad van dit dossier.

```bash
run_dir=$(mktemp -d)
python3 "$PROTOTYPE/generate.py" "$run_dir/maps"
for compiler in gcc clang; do
    "$compiler" -std=c99 -O2 -g -Wall -Wextra -Werror -Iengine \
        engine/core.c engine/ro_jobs.c "$PROTOTYPE/check.c" -lm \
        -o "$run_dir/check-$compiler" || exit 1
    (cd "$run_dir" && "./check-$compiler") || exit 1
done
```

Fysieke Miyoo, renderergeheugen, pakketbinding en aansluiting op de
bestaande wereld zijn NOT RUN. CNT-011 is nog niet vrijgegeven voor
productie-integratie.
