#!/bin/sh
# Everything a fresh copy of Drift needs, once per computer: sh setup.sh
# Fetches fm1-base (the FM-1 kit) at the version Drift was last built with, and its toolchain. About 400 MB.
# Needs git, node, clang, uv, and Emscripten (emcc) for the browser version; podman for the FM-1 version (on a Mac: brew install uv emscripten podman).
set -e; cd "$(dirname "$0")"; KIT=f5a9d4f89765a285c2d32b9acdf99bae33dc76ec
for t in git node cc clang uv emcc podman; do command -v $t >/dev/null || { echo "missing: $t"; miss=1; }; done; [ -z "$miss" ] || exit 1
[ ! -f .gitmodules ] || git submodule update -q --init --recursive; [ -e vendor/fm1-base/.git ] || git clone -q --recursive https://github.com/charlesvestal/fm1-base vendor/fm1-base
cd vendor/fm1-base; [ "$(git rev-parse HEAD)" = $KIT ] || { git fetch -q; git checkout -q $KIT; git submodule update -q --init --recursive; }
tools/setup_toolchain.sh --only jieli,ac79-sdk,python
if [ "$(uname -s)" = Darwin ] && ! podman machine inspect >/dev/null 2>&1; then podman machine init; fi
echo "ready. Tests: sh test/all.sh   browser: python3 build.py   synth: sh port/install.sh"
