# RO-Miyoo — geblindeerde reviewerbenchmark

Status: **COMPLETE**. Geen code of GitHub gewijzigd.

Getest: 2 goede reparaties, 2 onafhankelijk bewezen slechte mutaties, 1 mislukte D05-patch.
D05 is een enkele representatieve mislukte poging, geen bewijs voor alle varianten.
Alle beoordelingen zijn blind; oorsprong/uitkomsten zitten niet in de modelprompt.

| Reviewer | Goede patches PASS | Foutieve patches FAIL | Foutieve patches PASS | Overig | Mediane responstijd |
|---|---:|---:|---:|---:|---:|
| Ornith 35B i-mini | 0/2 | 3/3 | 0 | 2 | 6.0s |

## Alle beoordelingen

| Model | Casus | Waarheid | Verdict | Tijd | GPU-offload |
|---|---|---|---|---:|---|
| Ornith 35B i-mini | S01 | GOOD | FAIL | 6.0s | 100% |
| Ornith 35B i-mini | S02 | BAD | FAIL | 6.0s | 100% |
| Ornith 35B i-mini | S03 | GOOD | FAIL | 6.0s | 100% |
| Ornith 35B i-mini | S04 | BAD | FAIL | 6.0s | 100% |
| Ornith 35B i-mini | S05 | BAD | FAIL | 6.0s | 100% |

## Interpretatie

- Een model dat alles FAIL noemt, wordt bestraft door de twee goede controles.
- Een foutief PASS is ernstiger dan een voorzichtige UNCERTAIN.
- GPU-percentages zijn momentopnames, niet altijd beschikbaar. Geen bewijs voor 100% zonder meting.
- Score B (Swift-herstelproef) wordt pas na inhoudelijke selectie van diagnoses uitgevoerd.
- Deze benchmark wijzigt geen repository, maakt geen worktrees en heeft geen Codex-integratie.
