#!/bin/sh
# Installs the benchmark build, reads its numbers into $1. The synth plays Drift meanwhile; put the real one back after.
cd "$(dirname "$0")/../vendor/fm1-base"; f=$(ls ../../port/probe/bench/build/*.fwsc | head -1)
.venv/bin/python tools/fm1_install.py "$f" --yes 2>&1 | tr '\r' '\n' | tail -1; sleep 5; : > "$1"
for i in 1 2 3 4 5 6 7 8; do timeout 15 .venv/bin/python tools/fm1_remote.py wait 700 screen 2>&1 | grep -o "[A-Za-z0-9]* [0-9]*;" >> "$1"; done; sort -u "$1" -o "$1"; wc -l < "$1"
