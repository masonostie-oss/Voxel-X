#!/bin/sh
# Refreshes Voxel-X's pinned copy of ow-core from a Studio-X checkout:  tools/sync-ow-core.sh ../Studio-X
# Then run `make test`: the check numbers (F6CF6C72, sim D6C3168A) must not change.
set -eu
src="${1:?usage: tools/sync-ow-core.sh /path/to/checkout}/ow-core"
[ -f "$src/ow.h" ] || { echo "no ow-core in $src" >&2; exit 1; }
here="$(cd "$(dirname "$0")/.." && pwd)"
rm -rf "$here/ow-core.new"
mkdir "$here/ow-core.new"
(cd "$src" && tar cf - --exclude=build --exclude=PINNED .) | (cd "$here/ow-core.new" && tar xf -)
rm -rf "$here/ow-core"
mv "$here/ow-core.new" "$here/ow-core"
name="$(basename "$(cd "$src/.." && pwd)")"
commit="$(git -C "$src/.." rev-parse --short HEAD 2>/dev/null || echo unknown)"
printf 'Copied from %s %s on %s\n' "$name" "$commit" "$(date -u +%Y-%m-%d)" > "$here/ow-core/PINNED"
echo "ow-core now matches $name $commit"
