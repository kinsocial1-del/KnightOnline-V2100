#!/usr/bin/env bash
# Fetch real, loose Knight Online UI and cursor assets into the client folder.
#
# Source: yfz912/KnightOnline-Resurrected (Data/UI, Data/ChrSelect).
# .uif files are flattened into bin/Client/UI with lower-case names, because the
# client resolves every table reference as ui\<name>.uif and Windows paths are
# case-insensitive. Cursors go to bin/Client/Cursor.
set -u

REPO=yfz912/KnightOnline-Resurrected
BRANCH=main
TREE=/tmp/resurrected_tree.json
UI_DIR="bin/Client/UI"
CUR_DIR="bin/Client/Cursor"

mkdir -p "$UI_DIR" "$CUR_DIR"

fetch() {
  local remote="$1" dest="$2"
  if curl -s -f -o "$dest" "https://raw.githubusercontent.com/$REPO/$BRANCH/$remote"; then
    return 0
  fi
  rm -f "$dest"
  echo "FAILED $remote"
  return 1
}
export -f fetch
export REPO BRANCH

grep -o '"path":"[^"]*\.uif"' "$TREE" | sed 's/"path":"//;s/"$//' > /tmp/uif_paths.txt
grep -o '"path":"[^"]*\.cur"' "$TREE" | sed 's/"path":"//;s/"$//' > /tmp/cur_paths.txt

echo "uif paths: $(wc -l < /tmp/uif_paths.txt)   cur paths: $(wc -l < /tmp/cur_paths.txt)"

fetch_one() {
  local remote="$1" dir="$2"
  local base
  base=$(basename "$remote" | tr '[:upper:]' '[:lower:]')
  curl -s -f -o "$dir/$base" "https://raw.githubusercontent.com/$REPO/$BRANCH/$remote" \
    || echo "FAILED $remote"
}
export -f fetch_one

tr -d '\r' < /tmp/uif_paths.txt | while read -r p; do printf '%s\0%s\0' "$p" "$UI_DIR"; done \
  | xargs -0 -n 2 -P 8 bash -c 'fetch_one "$0" "$1"'

tr -d '\r' < /tmp/cur_paths.txt | while read -r p; do printf '%s\0%s\0' "$p" "$CUR_DIR"; done \
  | xargs -0 -n 2 -P 4 bash -c 'fetch_one "$0" "$1"'

echo "ui files now: $(ls "$UI_DIR" | wc -l)"
echo "cursor files: $(ls "$CUR_DIR" 2>/dev/null | wc -l)"
