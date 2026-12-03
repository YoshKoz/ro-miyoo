# Ornith 35B-only exact replay of reviewer v2

This retains the exact 5 cases, prompt creation, model API payload, 8192 context, 650 prediction tokens, `think: false`, 75s case timeouts, output parsing, and scoring from reviewer-blind v2. It changes only model selection, output path, and overall shorter deadline. This is deliberately not a modified or optimized prompt: results are directly comparable to the prior v2 review attempts for Gemma and Ornith 9B. The same 35B model, which previously gave HTTP 500, may fail again. A separate diagnostic with `think` enabled would be a different experiment.

Read-only Git and source state; no asset/network download or Codex/GitHub operation. Runs five calls to Ollama API sequentially. Results are saved in a unique directory, not overwriting v2 reports.

Start: `bash ~/ro-reviewer-35b-retest/ro-reviewer-35b-retest/run.sh`
