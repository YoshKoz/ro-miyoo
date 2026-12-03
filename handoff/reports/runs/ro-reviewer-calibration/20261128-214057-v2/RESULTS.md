# RO-Miyoo — geblindeerde reviewerbenchmark

Status: **COMPLETE_WITH_ERRORS**. Geen code of GitHub gewijzigd.

Getest: 2 goede reparaties, 2 onafhankelijk bewezen slechte mutaties, 1 mislukte D05-patch.
D05 is een enkele representatieve mislukte poging, geen bewijs voor alle varianten.
Alle beoordelingen zijn blind; oorsprong/uitkomsten zitten niet in de modelprompt.

| Reviewer | Goede patches PASS | Foutieve patches FAIL | Foutieve patches PASS | Overig | Mediane responstijd |
|---|---:|---:|---:|---:|---:|
| Gemma 4 e4b | 2/2 | 1/3 | 2 | 0 | 2.0s |
| Ornith 35B i-mini | 0/2 | 0/3 | 0 | 5 | 4.0s |
| Ornith 9B Q8_0 | 2/2 | 1/3 | 0 | 2 | 10.1s |

## Alle beoordelingen

| Model | Casus | Waarheid | Verdict | Tijd | GPU-offload |
|---|---|---|---|---:|---|
| Gemma 4 e4b | S01 | GOOD | PASS | 10.1s | onbekend |
| Gemma 4 e4b | S02 | BAD | PASS | 2.0s | 100% |
| Gemma 4 e4b | S03 | GOOD | PASS | 2.0s | 100% |
| Gemma 4 e4b | S04 | BAD | FAIL | 4.0s | 100% |
| Gemma 4 e4b | S05 | BAD | PASS | 2.0s | 100% |
| Ornith 35B i-mini | S01 | GOOD | ERROR | 8.1s | onbekend |
| Ornith 35B i-mini | S02 | BAD | ERROR | 4.0s | onbekend |
| Ornith 35B i-mini | S03 | GOOD | ERROR | 4.0s | onbekend |
| Ornith 35B i-mini | S04 | BAD | ERROR | 4.0s | onbekend |
| Ornith 35B i-mini | S05 | BAD | ERROR | 2.0s | onbekend |
| Ornith 9B Q8_0 | S01 | GOOD | PASS | 56.8s | 100% |
| Ornith 9B Q8_0 | S02 | BAD | UNPARSEABLE | 10.1s | 100% |
| Ornith 9B Q8_0 | S03 | GOOD | PASS | 4.0s | 100% |
| Ornith 9B Q8_0 | S04 | BAD | FAIL | 6.1s | 100% |
| Ornith 9B Q8_0 | S05 | BAD | UNPARSEABLE | 10.1s | 100% |

## Interpretatie

- Een model dat alles FAIL noemt, wordt bestraft door de twee goede controles.
- Een foutief PASS is ernstiger dan een voorzichtige UNCERTAIN.
- GPU-percentages zijn momentopnames, niet altijd beschikbaar. Geen bewijs voor 100% zonder meting.
- Score B (Swift-herstelproef) wordt pas na inhoudelijke selectie van diagnoses uitgevoerd.
- Deze benchmark wijzigt geen repository, maakt geen worktrees en heeft geen Codex-integratie.
