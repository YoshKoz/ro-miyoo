# Project Miyoo — Swift geoptimaliseerde 16 GB Lead AI-proef

Vaste taken: identieke `tasks.json`, oracles, onafhankelijke Podman-verificatie en commit `5ef21efac7679952c05834e5ed1ca60d00135220` als bij Inkling 3/3. Geen Reviewer, Codex, push of commit. De **modelconfiguratie** mag beter zijn dan Inkling, want dit is een selectie van de beste praktische Lead AI, geen identieke parametervergelijking.

## Profiel

- **Swift-1.5 Qwen3.8 27B IQ3_S-mtp GGUF** van `ukisai`, met de ingebouwde MTP-head.
- llama.cpp b12845 (bestaande installatie), full CUDA offload (`-ngl 99`), 16K context, 1 parallel slot, Flash Attention.
- `--spec-type draft-mtp --spec-draft-n-max 3` om speculative decoding te activeren; optionele snelheid, niet automatisch betere codekwaliteit. Bij model/runtime-problemen niet stilzwijgend uitschakelen.
- `--cache-type-k q8_0 --cache-type-v q8_0` om VRAM te besparen; vereist CUDA GGML-support.
- `--reasoning-effort medium` zowel in de server als in Aider. Aider houdt zijn outputbudget 4096 en stuurt dezelfde prompts.

## 1. Download de MTP-variant (als nog niet geïnstalleerd)

De geïnstalleerde tag `:IQ3_S` is **niet** de MTP-variant. In WSL:

```bash
ollama pull 'hf.co/ukisai/Swift-1.5-Qwen3.8-27B-GSQ-RCO-GGUF:IQ3_S-mtp'
```

Als Ollama deze GGUF of tag niet kan importeren, gebruik het officiële bestand via Hugging Face (de modelcard noemt `Swift-1.5-Qwen3.8-27B-GSQ-RCO-IQ3_S-mtp.gguf`). Bij bestaande `hf`-CLI:

```bash
mkdir -p "$HOME/models/swift-mtp"
hf download ukisai/Swift-1.5-Qwen3.8-27B-GSQ-RCO-GGUF \
  Swift-1.5-Qwen3.8-27B-GSQ-RCO-IQ3_S-mtp.gguf \
  --local-dir "$HOME/models/swift-mtp"
```

Bij handmatig GGUF downloaden kun je het pad als argument meegeven aan de launcher.

## 2. Start Swift in terminal A

Stop de Inkling-llama-server eerst met Ctrl+C. Controleer dat er geen eerdere 3-task-run meer draait. Vanuit de uitgepakte map:

```bash
bash ~/miyoo-real3-swift-optimized-v1/start-swift-server.sh
```

Of voor direct GGUF-bestand:

```bash
bash ~/miyoo-real3-swift-optimized-v1/start-swift-server.sh \
  "$HOME/models/swift-mtp/Swift-1.5-Qwen3.8-27B-GSQ-RCO-IQ3_S-mtp.gguf"
```

De launcher controleert dat CUDA0 herkend wordt, de CUDA 12-bibliotheken vindbaar zijn en de noodzakelijke MTP-flags worden ondersteund. Foutmeldingen of OOM? Geen conclusies over modelkwaliteit trekken.

## 3. Controleer server in terminal B

```bash
bash ~/miyoo-real3-swift-optimized-v1/check-server.sh
```

**Controleer de serverconsole**: verwacht GPU-layer offload en een actieve MTP speculative decoder; geen CPU-offload van weights. VRAM-gebruik moet significant zijn. `nvidia-smi` kan 0% tonen in idle, dat is normaal.

## 4. Start de drie taken

```bash
bash ~/miyoo-real3-swift-optimized-v1/start.sh
```

Met `RUN_LOG` volg je de voortgang. De resultaten staan in `~/miyoo-real3-runs/<run-id>/RESULTS.md`. De score PASS vereist: echte wijziging van uitsluitend het targetbestand, oracle PASS, originele projecttests PASS en regressietests PASS. ASan-nonPIE/UBSan-fallback blijft expliciet. De baseline commit en oracles worden niet aangepast.

## Beperkingen

De AI/Aider draait nog onder de normale WSL-gebruiker, niet in een volledig gesandboxde agent. De tests en Aider-logs zijn lokaal, nooit publiceren zonder controle op privé-inhoud. 3/3 testgevallen zijn een smoke benchmark, nog geen doorslaggevend bewijs dat een model beter is. Voor echte modelselectie volgen nieuwe, niet eerder geziene projecttaken.
