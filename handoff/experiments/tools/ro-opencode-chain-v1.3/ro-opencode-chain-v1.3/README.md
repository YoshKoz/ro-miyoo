# RO-Miyoo OpenCode Chain v1.3 — Qwen3.5 9B native tools

Dit pakket vervangt alleen de lokale **T01-pilot** van v1.2. Directe Ollama-toolcalling met `qwen3.5:9b` is op de G14 bevestigd; de echte OpenCode-edit/validator nog niet.

- Bestaande `~/ro-ai-work` is alleen leesbron voor een snapshot; geen `git`/GitHub-acties.
- Hergebruikt de reeds gebouwde rootless Podman-images, de Unix-socket-gateway en de verifier.
- Gateway staat alleen `qwen3.5:9b` toe. OpenCode krijgt alleen de nieuwe wegwerkkopie.
- Nieuwe state `~/ro-opencode-chain-state-v13`; v1, v1.1 en v1.2 blijven intact.
- Uitsluitend T01, maximaal 180s model en 240s pilot, offline containers, strikte één-bestand-validator.
- Een gecontroleerde PASS vereist een daadwerkelijke edit, nieuwe testmethode en Python-verificatie (normaal en `-O`).
- De `--full`-modus is geblokkeerd totdat T01 een geverifieerde PASS heeft. Niet automatisch GitHub pushen.

## Start

Plaats `ro-opencode-chain-v1.3.zip` in Windows Downloads. Plak in Ubuntu WSL:

```bash
mkdir -p ~/ro-opencode-chain-v1.3 && unzip -oq /mnt/c/Users/g14/Downloads/ro-opencode-chain-v1.3.zip -d ~/ro-opencode-chain-v1.3 && bash ~/ro-opencode-chain-v1.3/ro-opencode-chain-v1.3/one-task.sh
```

De Windows-log komt in `/mnt/c/Users/g14/Downloads/ro-opencode-chain-*.log`. Lokale per-taakdetails staan in `~/ro-opencode-chain-state-v13/attempts/T01/`.

Als v1.3 de modeltool echt gebruikt maar de code niet goed is, blijft T01 FAIL en wordt de kandidaat bewaard voor analyse. Niet blind herhalen.
