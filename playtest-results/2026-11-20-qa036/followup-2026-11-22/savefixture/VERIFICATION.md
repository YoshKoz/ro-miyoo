# QA-036 — drie falende savechecks gereproduceerd en verklaard

GitHub main op 22 november 2026: `0634a05413d79e7f2c83c50fc5e7be3aad8df490`,
tree `ea1229e2f13f400940e2a02d458e279c4f57477f`. De diagnose gebruikte
een schone, afzonderlijke checkout en twee kopieën van de bestaande lokale
QA-036-integratietest.

| Controle op dezelfde bronbuild | GCC | Clang |
| --- | --- | --- |
| Oorspronkelijke fixture, `candidate-map.txt` | FAIL, 11/14, exit 1 | FAIL, 11/14, exit 1 |
| Gecorrigeerde fixture, `candidate_map.txt` | PASS, 14/14, exit 0 | PASS, 14/14, exit 0 |

De drie oorspronkelijke fouten betroffen laden nadat de vervangingsactie
mislukte, laden na een tweede geslaagde vervanging en het lezen van de bijgewerkte
zeny. De ingeladen save bewaart de kaartnaam. De kaartnaamvalidatie in
`engine/core.c` accepteert kleine ASCII-letters, cijfers en underscores. De
testkaartnaam bevatte een koppelteken en werd bij laden geweigerd. Alleen die
fixturenaam is in de diagnostische kopie aangepast.

De aangepaste proef bevestigt dat de via `--wrap=rename` geforceerde Linux-fout
wordt gerapporteerd, de oude save leesbaar en intact blijft, de tijdelijke save
wordt opgeruimd en de daaropvolgende vervanging slaagt. De HUD-fallbackchecks
liepen in dezelfde proef mee. ASan en UBSan stonden aan; lekdetectie, native
Windows en fysieke Miyoo-controles waren NOT RUN.

De vier logs in `logs/` bewaren de bronidentiteit, compiler, fixturehash,
commando's en exitstatus. De [lokale testpatch](fixture-name.patch) is alleen
bedoeld voor de bewaarde WIP-testfile. Er is geen wijziging aan main, de
bestaande WIP-checkout of de kaartstatus aangebracht.
