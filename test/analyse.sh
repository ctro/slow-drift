#!/bin/sh
cd "$(dirname "$0")/.." && mkdir -p build/analysis && node -e "require('./test/lib.js')" && uv run -q --with numpy --with matplotlib --with pyloudnorm python test/analyse.py build/test/engine build/analysis "$@"
