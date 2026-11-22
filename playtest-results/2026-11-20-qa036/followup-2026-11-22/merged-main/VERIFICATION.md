# RO Miyoo — verificatie na merge van PR #106

Geteste broncommit `0634a05413d79e7f2c83c50fc5e7be3aad8df490`.
Tree `ea1229e2f13f400940e2a02d458e279c4f57477f`.
Deze main combineert de HUD (#106), Windows-savefix (#105) en eerder
gemergede camera-/decorwijzigingen (#107). De geïsoleerde broncheckout
is `/tmp/ro-0634a05-tests`. Dit is een nieuwe testbasis ten opzichte van
de eerdere geautomatiseerde run op `4b20f6b` en de fysieke sessie op `b48be28`.

De host draait WSL met GCC 15.2.0, Clang 21.1.8 en QEMU 10.2.1.
De cross-build gebruikt de bestaande gepinde GCC 8.2.1/Mini-SDL-SDK.
Hosttests gebruiken `ASAN_OPTIONS=detect_leaks=0` vanwege LeakSanitizer onder
ptrace in deze omgeving. Lekdetectie bleef NOT RUN.

Alle onderstaande regels gelden voor `0634a05`; de precieze opdracht,
werkmap, tijdstippen, uitvoer en exitcode staan in de gekoppelde logs.

| Controle | Uitkomst | Log |
| --- | --- | --- |
| Asset-staging | PASS, exit 0. Hostfontfallback en standaard Onion-icoon. | [assets](logs/assets.log) |
| Strikte standaardtests, GCC en Clang | PASS, beide exit 0. Eén Python-test overgeslagen. De standaardinterpreter sloeg decorcache over; zie de afzonderlijke run. | [GCC](logs/gcc.log), [Clang](logs/clang.log) |
| SDL-hostintegratie, inclusief negatieve gevallen | PASS, exit 0. | [host](logs/host.log) |
| UI op staged kaartinhoud | PASS, 32/32, exit 0. Inclusief herstart met behoud van positie en behandeling van een onleesbare save. | [UI](logs/ui.log) |
| Acht synthetische referentiebeelden | PASS, 8/8, nul blokken boven tolerantie 8. De gehele directe UI-run eindigde op 34/36, exit 2: winkel-NPC en echte reisroute ontbraken in de synthetische fixture. Die scenario's zijn gedekt door de afzonderlijke 32/32-run. | [golden](logs/golden.log) |
| Winkelroute | PASS, exit 0. | [shops](logs/shops.log) |
| Content met de standaard checkout | FAIL, 191/199, exit 8. Vier ontbrekende BGM-bestanden veroorzaken acht falende controles. | [content](logs/content.log) |
| Content met bestaande lokale BGM 05, 09, 10 en 26 | PASS, 199/199, exit 0. Dezelfde binary; uitsluitend vier lokale symlinks toegevoegd in de testomgeving. | [content met BGM](logs/content-local-bgm.log) |
| Bord | PASS, 40 kaarten geldig, exit 0. | [board](logs/board.log) |
| Decorcache met bestaande Pillow-omgeving | PASS, 784 controles zonder fouten en vier Python-tests, exit 0. | [decor](logs/decor.log) |
| ARM-engine onder Cortex-A7/QEMU | PASS, 545 controles over vijf suites, exit 0. SDL-backenduitvoering NOT RUN. | [ARM/QEMU](logs/armcore.log) |
| Strikte ARM/SDL-build en ELF-inspectie | PASS, beide exit 0. ARMv7 hard-float. Binary-SHA256 in het ELF-log. | [bouw](logs/arm.log), [ELF en SHA-256](logs/binary.log) |
| Pakketcontrole met synthetische kaart | PASS, exit 0. Library closure, ZIP-integriteit en bytevergelijking van de verpakte binary geslaagd. | [pakket](logs/package-synthetic.log) |
| Native Windows, volledige speelbare ZIP/kitbinding en fysieke Miyoo-controles | NOT RUN voor deze build. De bestaande fysieke waarnemingen blijven uitsluitend aan `b48be28` gebonden. | — |
