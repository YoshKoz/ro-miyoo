# IJzerbeek — lokaal CNT-011-kaartprototype

Drie originele collisionkaarten van 24 × 15 tiles met vier gerichte
warps: dorp ↔ dal ↔ mijn. De bestanden onder `maps/` zijn gegenereerd
door `generate.py` en bevatten alleen het eigen raster en de verbindingen.
Er is geen verbinding met bestaande kaarten aangebracht.

Getest tegen RO Miyoo main `0634a05413d79e7f2c83c50fc5e7be3aad8df490`,
tree `ea1229e2f13f400940e2a02d458e279c4f57477f`.

- GCC en Clang met ASan/UBSan: elk 80 warps via het enginepad, 20 saves
  en cross-map reloads met positie en zeny behouden, en geen automatische
  retourwarp bij aankomst. Lekdetectie was uitgeschakeld.
- Alle vertrek- en aankomstcellen liggen op het verbonden collisionraster.
  Dit is een rastercontrole; de engineproef positioneert de speler op de
  trigger en loopt de tussenliggende route niet met D-pad-invoer.
- De eerste proef verwachtte dat de engine een muurcel altijd afwijst.
  De engine zoekt maximaal acht cellen naar een beloopbaar alternatief.
  De gecorrigeerde proef gebruikt een bestemming buiten dat bereik en
  controleert dat de huidige kaart intact blijft.

Herhaal de proef vanuit de broncheckout. Zet PROTOTYPE op het absolute pad
naar deze map en gebruik een nieuwe tijdelijke uitvoermap.

```bash
run_dir=$(mktemp -d)
python3 "$PROTOTYPE/generate.py" "$run_dir/maps"
gcc -std=c99 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
    -Iengine engine/core.c engine/ro_jobs.c "$PROTOTYPE/check.c" -lm \
    -o "$run_dir/check"
(cd "$run_dir" && ASAN_OPTIONS=detect_leaks=0 ./check)
```

NPC's, gevechten, quests, pakketbinding, geheugenmetingen en uitvoering
op de Miyoo zijn nog niet uitgevoerd. Deze prototypebestanden zijn
lokaal en veranderen het GitHub-bord of de repository niet.
