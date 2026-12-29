#!/bin/bash
# Closes the game politely, installs what is in build/ (EXAMPLE=1: the SDK example too), and starts the game again.
set -e; cd "$(dirname "$0")/.."; : "${DIRT_TOWN:?set DIRT_TOWN to the folder of the game}"; L="$DIRT_TOWN/mods/modloader.log"
up() { /mnt/c/Windows/System32/tasklist.exe /FI "IMAGENAME eq dirttown.exe" | grep -q dirttown.exe; }
if up; then (cd /mnt/c && powershell.exe -NoProfile -Command '$null = (Get-Process dirttown).CloseMainWindow()'); for i in $(seq 75); do up || break; sleep .4; done; fi
if up; then echo "the game did not close: not forced"; exit 1; fi
mkdir -p "$DIRT_TOWN/mods/planner"; rm -rf "$DIRT_TOWN/mods/planner/models" "$DIRT_TOWN/mods/planner/blueprints"; cp -r build/planner/* "$DIRT_TOWN/mods/planner/"
rm -rf "$DIRT_TOWN/mods/planner_example"; if [ -n "$EXAMPLE" ]; then cp -r build/planner_example "$DIRT_TOWN/mods/"; fi
cp "$L" "$L.before" 2>/dev/null || true; : > "$L"
(cd /mnt/c && cmd.exe /c start "" "steam://rungameid/5275590")
for i in $(seq 240); do sleep .5; if grep -q 'planner: .* things to plan\|planner: off' "$L"; then grep 'planner' "$L"; exit 0; fi; done
echo "nothing from Planner in 2 minutes"; tail -5 "$L"; exit 1
