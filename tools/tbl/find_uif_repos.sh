#!/usr/bin/env bash
# Find GitHub repositories whose tree actually contains Knight Online .uif files.
set -u

REPOS=$(mktemp)
for q in "knight online client" "knightonline" "usko client" "knight online assets" "ko client files"; do
  gh search repos "$q" --limit 40 --json fullName --jq '.[].fullName' 2>/dev/null >> "$REPOS"
done
sort -u "$REPOS" -o "$REPOS"
echo "candidate repos: $(wc -l < "$REPOS")"

while read -r repo; do
  [ -z "$repo" ] && continue
  tree=$(gh api "repos/$repo/git/trees/HEAD?recursive=1" 2>/dev/null)
  [ -z "$tree" ] && continue
  n=$(printf '%s' "$tree" | grep -o '"path":"[^"]*\.uif"' | wc -l)
  if [ "$n" -gt 0 ]; then
    echo "=== $repo  ($n uif)"
    printf '%s' "$tree" | grep -o '"path":"[^"]*\.uif"' | head -3
  fi
done < "$REPOS"
