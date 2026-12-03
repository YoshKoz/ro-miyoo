# PR94 — definitieve hostacceptatie op 20 november 2026

Geteste code-head: 96b9e937a86812e4ba1ea3a92c721f7c06b2ebf2. Basis-main: 050f0e300601b3c28dfa300f95f3d82cb95a436c; verschilt sinds de PR-basis uitsluitend in twee overdrachtsdocumenten. Alle productie-/testcode in deze verificatie is bytegelijk aan de gepubliceerde kandidaat. Deze aanvullende commit voegt alleen bewijs toe.

35 gerichte uitvoeringen PASS: private runtime-inputs 19/19 read-only gekoppeld; assets met de bestaande volledige Malgun-font; GCC/Clang standaard -Werror, content 199/199, echte shops, directe hostcheck en echte UI (32/32); normale/-O tooling/harness/bord/inputtests; screenshotregressies onder -O, ShellCheck en gegenereerd bord.

De echte UI-run heet in executions.json ui-goldens-<compiler>, maar zegt zelf terecht `golden frames: SKIP (real converted maps staged)`. Daarom zijn de acht synthetische goldenbeelden per compiler **afzonderlijk** uitgevoerd, allemaal PASS zonder baselinewijzigingen. De ruwe synthetische UI-exit is 2 (34/36: uitsluitend shop-NPC en echte kaartreis ontbreken bewust in de synthetische dataset). De golden-only-classificatie vereist acht PASS-goldens en weigert elke andere fout. Die afzonderlijke controle is geen volledige UI-PASS; de echte UI-PASS is de aparte 32/32-run met de echte content.

De eerder nog ontbrekende eindronde na UI-031 is hiermee uitgevoerd. De suites overlappen; optellen levert geen uniek speltestaantal. ASan/UBSan/float-cast-overflow waar het buildscript die ondersteunt; LeakSanitizer-detectie staat uit in deze testnamespace, dus geen leak-PASS. Host/dummy-SDL/geheugentijden bewijzen geen Miyoo-performance of fysieke acceptatie. Geen Windows-, ARM-, device- of GitHub-Actions-PASS geclaimd. Geen nieuwe dependencies, client-/beeldbytes, gamecode of baselines toegevoegd door deze bewijscommit.

Eigenaar heeft hervatting/review/merge expliciet toegestaan. Review controleerde scope, behoud bestaande tests, bronhashes, bewijschecksums, geen clientassettoevoegingen en actuele main. Fysieke/Windows/CI-restpunten blijven afzonderlijk open.
