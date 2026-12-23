#!/bin/sh
# A benchmark build of Drift for the synth, in port/probe/bench: sh port/bench.sh [extra defines]. Installs nothing.
set -e; cd "$(dirname "$0")"; mkdir -p probe/bench; rsync -a --delete --exclude build app/ probe/bench/
{ echo '#define DRIFT_BENCH'; for d in "$@"; do echo "#define $d"; done; cat app/dsp/drift.h; } > probe/bench/dsp/drift.h
grep -q ram_layout probe/bench/fm1.toml || printf '\nram_layout = "packed"\n' >> probe/bench/fm1.toml
cd ../vendor/fm1-base; .venv/bin/python tools/build.py ../../port/probe/bench 2>&1 | grep -i "overflow\|error\|failed\|RAM code\|warning: unused" | cut -c1-200
