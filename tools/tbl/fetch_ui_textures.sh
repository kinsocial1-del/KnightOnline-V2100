#!/usr/bin/env bash
# Download the UI textures (Data/UI/*.dxt) referenced by the .uif windows.
# Names are lower-cased because the client looks them up as ui\<name>.dxt and
# Windows paths are case-insensitive.
set -u

REPO=yfz912/KnightOnline-Resurrected
BRANCH=main
TREE=/tmp/resurrected_tree.json
UI_DIR="bin/Client/UI"

mkdir -p "$UI_DIR"

if [ ! -s "$TREE" ]; then
  echo "ERROR: $TREE is missing or empty; fetch the repository tree first." >&2
  exit 1
fi

grep -o '"path":"Data/UI/[^"]*\.[dD][xX][tT]"' "$TREE" \
  | sed 's/"path":"//;s/"$//' > /tmp/dxt_paths.txt
if [ ! -s /tmp/dxt_paths.txt ]; then
  echo "ERROR: no Data/UI textures found in $TREE" >&2
  exit 1
fi
echo "texture paths: $(wc -l < /tmp/dxt_paths.txt)"

fetch_one() {
  local remote="$1" dir="$2"
  local base
  base=$(basename "$remote" | tr '[:upper:]' '[:lower:]')
  [ -f "$dir/$base" ] && return 0
  # Percent-encode the path so names containing spaces or non-ASCII work.
  local url
  url=$(printf '%s' "$remote" | python -c 'import sys,urllib.parse;print(urllib.parse.quote(sys.stdin.read()))')
  curl -s -f -o "$dir/$base" "https://raw.githubusercontent.com/$REPO/$BRANCH/$url" \
    || echo "FAILED $remote"
}
export -f fetch_one
export REPO BRANCH

tr -d '\r' < /tmp/dxt_paths.txt | while read -r p; do printf '%s\0%s\0' "$p" "$UI_DIR"; done \
  | xargs -0 -n 2 -P 8 bash -c 'fetch_one "$0" "$1"'

echo "files in UI: $(ls "$UI_DIR" | wc -l)"
