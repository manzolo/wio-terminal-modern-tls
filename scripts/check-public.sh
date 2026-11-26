#!/usr/bin/env bash
# Refuse to publish private words (names, places, callsigns, network names...). The list lives in
# .check-public.local, one word per line, and is git-ignored. Checks tracked and staged files plus the git log.
set -euo pipefail
cd "$(dirname "$0")/.."
list=.check-public.local
[ -s "$list" ] || { echo "no $list: nothing to check (create it to protect private words)"; exit 0; }
words=$(grep -v -E '^\s*(#|$)' "$list")
found=0
while IFS= read -r w; do
  hits=$(git ls-files -co --exclude-standard -z | xargs -0 grep -I -i -n -F -- "$w" 2>/dev/null | grep -v '^\.check-public\.local:' || true)
  if [ -n "$hits" ]; then echo "PRIVATE WORD in files:"; echo "$hits" | sed 's/^/  /'; found=1; fi
  if git log --all --format='%an %ae %s %b' 2>/dev/null | grep -q -i -F -- "$w"; then echo "PRIVATE WORD in git log (one of the listed words)"; found=1; fi
done <<<"$words"
[ "$found" = 0 ] && echo "check-public: ok ($(echo "$words" | wc -l) words)" || { echo "check-public: FAILED"; exit 1; }
