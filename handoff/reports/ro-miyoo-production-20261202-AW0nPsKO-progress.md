# RO-Miyoo lokale productieronde

Gecontroleerde eindbasis `f8ff0683816aad88989a2d86dc54d6844a8c3b6d`.

Alle acht aan de G14 toegewezen werkpakketten waren al afgerond. De bezorgcommits zijn voorouders van de eindbasis. Per taak zijn een bestaand checkpoint, testlogs en een Gemma4-goedkeuring gecontroleerd.

| Werkpakket | Status | Geïntegreerde commit | Gearchiveerde tests | Review |
|---|---|---|---|---|
| LOC-01 | DONE | `ed6dec1e498e` | host PASS, hostcheck PASS, python PASS, baseline FAIL, qemu NOT_RUN, miyoo NOT_RUN | Gemma4 APPROVE |
| LOC-02 | DONE | `17aed617020d` | host PASS, hostcheck PASS, arm PASS, targeted PASS, original-with-hook FAIL, miyoo NOT_RUN | Gemma4 APPROVE |
| LOC-03 | DONE | `14a85006614c` | host PASS, hostcheck PASS, python PASS, generated-populated-write PASS, generated-populated-read PASS, baseline FAIL, qemu NOT_RUN, miyoo NOT_RUN | Gemma4 APPROVE |
| LOC-04 | DONE | `f180947ce4af` | host PASS, hostcheck PASS, audit PASS, contract PASS, verify-extraction PASS, qemu NOT_RUN, miyoo NOT_RUN | Gemma4 APPROVE |
| LOC-05 | DONE | `aa01f5f833bc` | host PASS, hostcheck PASS, targeted PASS, arm-compile PASS, arm PASS, baseline FAIL, miyoo NOT_RUN | Gemma4 APPROVE |
| LOC-06 | DONE | `ef132e755a7d` | host PASS, hostcheck PASS, python PASS, qemu NOT_RUN, miyoo NOT_RUN | Gemma4 APPROVE |
| LOC-07 | DONE | `e8353e59d30e` | host PASS, hostcheck PASS, arm PASS, miyoo NOT_RUN | Gemma4 APPROVE |
| LOC-08 | DONE | `43917d534cc7` | host PASS, hostcheck PASS, python PASS, fixture PASS, targeted PASS, arm PASS, qemu-compile PASS, qemu-npcvm PASS, baseline-compiler FAIL, baseline-runtime FAIL, miyoo NOT_RUN | Gemma4 APPROVE |

De productiecontroller vond nul uitvoerbare taken en nul open hervatbare checkpoints. Exitcode 2 staat bij deze controller voor een lege selectie.

Nieuwe taken afgerond 0. Lokale blokkades 0. Nieuwe Swift-, Qwen- en Gemma4-aanroepen 0. Nieuwe input- en outputtokens 0. Codex-escalaties 0. Nieuwe commits 0.

AG-NH-05 beschrijft dat simpele commando’s als aparte LOC-kaarten kunnen worden afgesplitst. Het bord bevat momenteel alleen LOC-01 tot en met LOC-08. De onbehandelde wereldbevindingen staan in het eerdere contentrapport.

De ruwe wachtrijselectie, runnerlog, het dashboard en de lokale voortgangsstate blijven bij de oorspronkelijke run. Zie de [gepubliceerde focusreceipts](controller-receipts.json) voor de aansluitende proeven.
