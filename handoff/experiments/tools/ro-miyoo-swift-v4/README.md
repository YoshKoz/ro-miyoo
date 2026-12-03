# RO Miyoo — Swift Agent v4 (focus → evidence → implementation → verification)

**Doel:** laat de bestaande Swift 1.5 27B MTP-run gericht handelen in plaats van eindeloos `engine/core.c` door te lezen. Dit is een update van de *bestaande* `~/ro-miyoo-agent-v2/` en verandert geen RO Miyoo Git-branch, Ollama-model, configuratie, goal of bestaande state.

## Installatie

Download `ro-miyoo-swift-v4.zip` naar Windows Downloads. Open WSL:

```bash
cd ~
unzip -o /mnt/c/Users/g14/Downloads/ro-miyoo-swift-v4.zip
python3 ~/ro-miyoo-swift-v4/install.py
```

De installer draait eerst tests en maakt back-ups van de oude `agent.py` en `supervisor.py`. Als een test faalt, installeert hij niets. Bij handmatig installeren moeten `agent.py` en `supervisor.py` **samen** worden vervangen.

## Hervat dezelfde Swift-pilot

```bash
python3 ~/ro-miyoo-agent-v2/supervisor.py \
  --repo ~/projects/ro-miyoo-autonomous-v2 \
  --config ~/ro-miyoo-agent-v2/config.json \
  --goal-file ~/ro-miyoo-agent-v2/goal-swift-pilot.md \
  --resume --steps 20 --retries 2 --diagnose
```

## Wat v4 afdwingt

- **Verkenningsbudget:** acht `list`/`search`/`read`-acties in een nieuwe run. Voor de bestaande pilot tellen de recente eerdere verkenningsacties mee; daar zal Swift waarschijnlijk meteen moeten focussen.
- **`focus`-actie:** vóór een patch moeten een specifiek target, hypothese, concrete aanwijzingen en verificatieplan zijn vastgelegd.
- **Nulmeting:** vóór een patch moet ten minste één vooraf geconfigureerde test uitgevoerd zijn. Dit hoeft geen geslaagde test te zijn: een falende test kan juist het defect aantonen.
- **Gerichte vervolgverkenning:** na `focus` nog maximaal vijf read/search/list-acties; daarna moet Swift een test uitvoeren, een patch voorstellen of een onderbouwde blokkade melden. Hoogstens twee focusselecties per run.
- **Verificatie:** een succesvolle afronding vereist een getrackte patch, minstens één geslaagde test **na de laatste patch**, en de geconfigureerde `build`-test na de patch. Als de reviewer is geconfigureerd, moet die ook PASS retourneren.
- **Geen geforceerde bug:** als er geen aantoonbaar probleem gevonden is, kan Swift `blocked` met onderbouwing vastleggen.
- **Hervatbare state:** maakt oude v3-states compatibel zonder bestaande history, modelinstellingen of werkboom te resetten.

## Grenzen

Het budget is bewust een eerste ontwerpkeuze, geen garantie dat Swift een defect vindt. Lokale tests gebruikten een nep-Ollama-server; **v4 is nog niet op de G14 met echte Swift-output getest**. Een Git-worktree is geen OS-sandbox. Start daarom onder toezicht, en laat geen onbeperkte of onbetrouwbare buildcommando's draaien. De oude v3-onderhoudsagent mag alleen een controllerpatch klaarzetten, nooit automatisch installeren.

Voor een uitgebreide auditorun met Claude/GPT op de integratiebranch gebruiken we later een andere taak; deze pilot werkt op de zelfstandige `ai/autonomous-v2`-worktree.
