# RO-Miyoo reviewerwedstrijd v2 — maximaal 25 minuten

Dezelfde drie lokale reviewers: `gemma4:e4b`, Ornith 35B APEX-i-mini en Ornith 9B Q8_0. Vijf blinde casussen per reviewer: 2 verifier-GOOD patches, 2 verifier-BAD mutaties en 1 mislukte D05 Swift-patch. Totaal **15 beoordelingen**, niet 21. Alle drie reviewers zien exact dezelfde prompts (geen GOOD/BAD-verdict, geen resultaatlogs, geen kandidaat-herkomst). De codebestandsnamen zijn technisch betekenisvolle, neutrale paden; tijdelijk bestandslabel komt niet in modelprompt.

## Start in WSL

```bash
mkdir -p ~/ro-reviewer-blind-v2
unzip -oq /mnt/c/Users/g14/Downloads/ro-reviewer-blind-v2.zip -d ~/ro-reviewer-blind-v2
bash ~/ro-reviewer-blind-v2/ro-reviewer-blind-v2/run.sh
```

Absolute deadline **1490 seconden** (24 minuten 50 seconden), inclusief preflight, modelcalls en rapportage. Interne looptijd maximaal 23 minuten; per review maximaal 75 seconden. Normale succesvolle uitvoering kan eerder eindigen. De limieten garanderen **niet** dat iedere modelaanroep inhoudelijk een oordeel geeft: een trage aanroep krijgt `TIMEOUT`, en de rapportstatus wordt `COMPLETE_WITH_ERRORS`. De test doet wel alle 15 geplande pogingen binnen de limieten, zolang de setup correct is en de modellen normaal bereikbaar blijven. `TIME_BUDGET` of `INCOMPLETE` zijn expliciete onvolledige resultaten.

Lokale rapporten onder `~/ro-reviewer-calibration/<time>-v2/{RESULTS.md,results.json}`. Live log in Windows Downloads `ro-reviewer-blind-v2-*.log`. Een compleet verslag telt 15 rijen; de gemeten offload staat per rij. De Ollama-serverinstellingen worden niet gewijzigd. Geen write naar Git of GitHub, geen worktrees, geen Gravity-bestanden, geen Codex. De bestaande lock wordt exclusief genomen; een gelijktijdige benchmark wordt niet onderbroken. Score B (advies -> Swift-reparatie vanaf schoon commit) volgt pas na Score A.

**Voorbehoud:** modelaanroepen kunnen tijdslimieten raken, met name bij GPU-offload. In dat geval vergelijken we geen reviewkwaliteit op ontbrekende antwoorden; pas na resultaten bepalen of een gerichte herhaling nodig is. Voor volledige betrouwbaarheid is het nuttig de concrete modelreacties en prompts in het rapport te inspecteren. De voorbeeldpatches komen uit het eerdere lokale benchmarkresultaat met commit `5ef21efac7679952c05834e5ed1ca60d00135220`.
