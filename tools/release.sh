#!/bin/bash
# Cut a release: verify the host checks, build the SD-card zip, tag, and publish on GitHub.
#
#   tools/release.sh v0.1-m2            # full run (needs the Miyoo toolchain: MIYOO_CROSS / MIYOO_SYSROOT)
#   tools/release.sh v0.1-m2 --dry-run  # verify + show the notes and the commands, change nothing
#
# The package needs the cross toolchain and the Miyoo SDL port, so it is built here rather than in CI:
# see BUILD.md and toolchain/build-wsl.sh. The release ZIP never carries client data: `build.sh
# package-release` stages only the engine, the synthetic playtest map and a free font, and
# tools/release_guard.py refuses the ZIP before anything is tagged if a converted or raw client file got in.
# Users independently provide their own legally obtained data.grf for local conversion;
# no copyrighted game data is included in the repository or release package.
set -euo pipefail
cd "$(dirname "$0")/.."

tag=${1:-}
dry=0
[ "${2:-}" = "--dry-run" ] && dry=1
if [ -z "$tag" ] || [ "${tag#v}" = "$tag" ]; then
    echo "usage: $0 v<version> [--dry-run]   (tag must start with v)" >&2
    exit 2
fi
for c in git gh python3; do
    command -v "$c" >/dev/null 2>&1 || { echo "missing $c" >&2; exit 2; }
done

# 1. The tree must be the thing that gets tagged.
[ -z "$(git status --porcelain)" ] || { echo "working tree is not clean" >&2; exit 1; }
branch=$(git rev-parse --abbrev-ref HEAD)
[ "$branch" = main ] || { echo "on $branch, not main" >&2; exit 1; }
if git rev-parse -q --verify "refs/tags/$tag" >/dev/null; then
    echo "tag $tag already exists" >&2
    exit 1
fi
git fetch -q origin main
[ "$(git rev-parse HEAD)" = "$(git rev-parse origin/main)" ] || { echo "main is not pushed" >&2; exit 1; }

# 2. Host checks, including the golden frames. 77 = the two real-content checks are NOT RUN, not a failure.
echo "== host checks"
./build.sh test
./build.sh assets
rc=0
./build.sh ui || rc=$?
[ "$rc" -eq 0 ] || [ "$rc" -eq 77 ] || { echo "ui checks failed (rc=$rc)" >&2; exit 1; }

zip=build/ROMiyoo-release.zip

# 3. Release notes: the newest CHANGELOG section, which is dated like the rest of the evidence.
notes=$(mktemp)
trap 'rm -f "$notes"' EXIT
awk '/^## /{n++} n==1' CHANGELOG.md > "$notes"
[ -s "$notes" ] || { echo "no CHANGELOG section to use as notes" >&2; exit 1; }

if [ "$dry" -eq 1 ]; then
    echo "== dry run: nothing built, tagged or published"
    echo "== notes from CHANGELOG.md:"; sed 's/^/   /' "$notes"
    if [ -f "$zip" ]; then
        echo "== release guard on the existing $zip"
        python3 tools/release_guard.py "$zip"
    fi
    echo "== would run: ./build.sh arm && ./build.sh package-release"
    echo "== would run: python3 tools/release_guard.py $zip"
    echo "== would run: git tag -a $tag -m $tag && git push origin $tag"
    echo "== would run: gh release create $tag $zip --title $tag --notes-file <notes>"
    exit 0
fi

# 4. Device package (cross toolchain + Miyoo SDL port required), then the guard on exactly what ships.
echo "== package"
rm -f "$zip"
./build.sh arm
./build.sh package-release
[ -f "$zip" ] || { echo "no $zip" >&2; exit 1; }
echo "== release guard"
python3 tools/release_guard.py "$zip"

# 5. Tag and publish.
git tag -a "$tag" -m "$tag"
git push origin "$tag"
gh release create "$tag" "$zip" \
    --title "$tag" --notes-file "$notes" --verify-tag
echo "released $tag"
