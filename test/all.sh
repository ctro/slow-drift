#!/bin/sh
# Every check, side by side. Needs clang (the simulator's build takes its flags). sh test/all.sh   (node test/worlds.js 2 scores worlds of all 42 kinds: under a minute.)
#  Prints a line for each, and the output of any that fail.
cd "$(dirname "$0")/.."; T=$(mktemp -d); PY=.venv/bin/python; [ -x vendor/fm1-base/$PY ] || PY=python3; [ -n "$CC" ] || ! command -v clang >/dev/null || export CC=clang; export PY HOST=build/host/$(sed -n 's/^name = "\([^"]*\)".*/\1/p' port/app/fm1.toml | tr A-Z a-z)_host; node port/gen_tables.js >/dev/null || exit 1; python3 port/voice/voice.py >/dev/null || exit 1
go() { n=$1; shift; ( "$@" >"$T/$n" 2>&1; echo $? >"$T/$n.rc" ) & }
node -e "require('./test/lib.js')" || exit 1
go notes node test/notes.js
go sound node test/sound.js
go strings node test/strings.js
go wrong-notes build/test/engine mutes
go saves build/test/engine sane
go intro node test/intro.js
go tape node test/tape.js
go mono node test/mono.js
go evolve node test/evolve.js .45 1
go controls sh -c 'cd vendor/fm1-base && $PY tools/build.py ../../port/app --host >/dev/null 2>&1 && cd ../../port/app && mkdir -p build/shots build/shots2 && $HOST tests/basic.txt build/shots && $HOST tests/saves.txt build/shots2 && mkdir -p build/shots3 && $HOST tests/dice.txt build/shots3 && mkdir -p build/shots4 && $HOST tests/voice.txt build/shots4'
wait; bad=0
for f in "$T"/*.rc; do n=$(basename "$f" .rc); if [ "$(cat "$f")" = 0 ] && ! grep -q "FAIL\|^OFF" "$T/$n"; then echo "ok    $n"; else echo "FAIL  $n"; grep "FAIL\|OFF\|rror" "$T/$n" | head -5 || tail -5 "$T/$n"; bad=1; fi; done; exit $bad
