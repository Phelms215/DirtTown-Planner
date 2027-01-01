#!/bin/bash
# usage: run.sh [files of other mods]. Draws the build mode and its menu to pictures without the game: build-test/screen/*.png. To look at, before somebody looks at it in the game
set -e; cd "$(dirname "$0")/../.."; B=build-test/screen; mkdir -p $B/o; rm -f $B/*.ppm $B/*.png $B/o/*others*
F="-std=c++20 -O2 -g -w -Itest/screen -Ithird_party/imgui -Ithird_party/modloader -DIMGUI_USER_CONFIG=\"imconfig_game.h\""
pids=(); for f in third_party/imgui/*.cpp src/plan/*.cpp src/own/*.cpp src/board.cpp src/build3d.cpp src/things.cpp src/menu.cpp src/bars.cpp src/controls.cpp test/screen/screen.cpp "$@"; do o=$B/o/$(echo "${f%.cpp}" | tr / _).o; if [ "$f" -nt "$o" ] || [[ $f != third_party/* ]]; then g++ $F -include test/screen/windows.h -c "$f" -o "$o" & pids+=($!); fi; done
for p in "${pids[@]}"; do wait "$p"; done; g++ $B/o/*.o -o $B/screen; bad=0; $B/screen || bad=1
python3 - $B <<'P'
import sys, glob, zlib, struct
for f in glob.glob(sys.argv[1] + '/*.ppm'):
    d = open(f, 'rb').read(); head, rest = d.split(b'\n', 1); w, h = map(int, head.split()[1:3])
    raw = b''.join(b'\0' + rest[y * w * 3:(y + 1) * w * 3] for y in range(h)); c = lambda t, b: struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b))
    open(f[:-3] + 'png', 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(raw, 6)) + c(b'IEND', b''))
P
rm -f $B/*.ppm; ls $B/*.png; exit $bad
