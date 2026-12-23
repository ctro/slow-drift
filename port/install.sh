#!/bin/sh
# Builds Drift for the FM-1, installs it on the one plugged in, and reads how it is doing. sh port/install.sh [--build] (build only)
# Load: percent of the time it has. late: dropouts. rests: blocks skipped by the guard. cap: notes allowed at once.
cd "$(dirname "$0")/.."; node port/gen_tables.js >/dev/null || exit 1; cd vendor/fm1-base; mine=
if [ "$(uname -s)" = Darwin ] && [ "$(podman machine inspect --format '{{.State}}' 2>/dev/null)" != running ]; then podman machine start >/dev/null 2>&1 && mine=1; fi
log=../../build/install.log; mkdir -p ../../build; .venv/bin/python tools/build.py ../../port/app >"$log" 2>&1; ok=$?
[ -z "$mine" ] || podman machine stop >/dev/null 2>&1
[ $ok = 0 ] || { tail -20 "$log"; exit 1; }; grep "RAM code" "$log" | cut -c1-160; [ "$1" = --build ] && exit
.venv/bin/python tools/fm1_install.py "../../port/app/build/$(sed -n 's/^name = "\([^"]*\)".*/\1/p' ../../port/app/fm1.toml | tr A-Z a-z).fwsc" --yes 2>&1 | tr '\r' '\n' | tail -1
for i in 1 2 3; do sleep 1; .venv/bin/python tools/fm1_remote.py turn SELECT 3 wait 6000 screen 2>&1 | grep -i "load\|error" | tail -1 | cut -c1-170; done
