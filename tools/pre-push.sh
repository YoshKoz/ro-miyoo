#!/bin/sh
set -eu

revisions=
while read -r _ local_oid remote_ref _; do
    case "$remote_ref" in refs/heads/*) ;; *) continue ;; esac
    case "$local_oid" in *[!0]*) ;; *) continue ;; esac
    case " $revisions " in
        *" $local_oid "*) ;;
        *) revisions="${revisions:+$revisions }$local_oid" ;;
    esac
done

if [ -z "$revisions" ]; then
    echo "Local CI: no branch refs to validate; skipping."
    exit 0
fi

dispatcher=${RO_MIYOO_CI_RUNNER:-C:/Development/ro-miyoo/automation/ci/run.py}
python_command=${RO_MIYOO_CI_PYTHON:-python}
count=$(printf '%s\n' "$revisions" | wc -w | tr -d ' ')
echo "Local CI: validating $count unique commit(s)."
# Values are Git object IDs only; intentional splitting passes one argument per ID.
# shellcheck disable=SC2086
"$python_command" "$dispatcher" $revisions </dev/null
