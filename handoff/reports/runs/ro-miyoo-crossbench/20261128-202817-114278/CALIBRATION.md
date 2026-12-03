# Reviewercontrole — Qwen2.5-Coder 14B

**Status:** COMPLETE. Beoordelingen zijn opzettelijk blind voor GREEN/RED-verifierresultaten.

| Reviewer | Goede patches geaccepteerd | Aantoonbaar slechte patches afgewezen | Foutief geaccepteerde slechte patches | Onzeker/fout |
|---|---:|---:|---:|---:|
| qwen | 2/2 | 0/2 | 2 | 0 |

## Grenzen

- Goede patches waren al lokaal door de verifier en Qwen gekomen; dit is geen onafhankelijke steekproef van goede patches.
- Foutieve controles zijn aantoonbaar falende mutaties in bestaande code, niet willekeurige gegenereerde teksten.
- Deze kleine controle test Qwen afzonderlijk. **False accepts** wegen zwaarder dan een snelle ACCEPT.
- Geen automatische wijziging aan reviewerkeuze op basis van deze kleine steekproef.

## Controlegevallen

| Voorbeeld | Feitelijke kwaliteit | Reviewer | Oordeel | Tijd (s) |
|---|---|---|---|---:|
| D01-A | GOOD | qwen | ACCEPT | 2.9 |
| D01-B | BAD | qwen | ACCEPT | 3.2 |
| D02-A | GOOD | qwen | ACCEPT | 4.0 |
| D02-B | BAD | qwen | ACCEPT | 3.1 |
