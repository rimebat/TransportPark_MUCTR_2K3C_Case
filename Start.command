#!/bin/bash
set -e
cd "$(dirname "$0")"
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
cmake -S . -B build-show -DCMAKE_BUILD_TYPE=Release
cmake --build build-show --parallel
exec python3 -B scripts/dispatch.py --open
