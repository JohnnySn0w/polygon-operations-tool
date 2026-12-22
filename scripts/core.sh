#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
cc="$(cat .cache/ccdir)/bin/cosmocc"
out=${POLYGON_DIST:-dist}
mkdir -p "$out"
if [[ ! -e .cache/paint.o || src/paint.c -nt .cache/paint.o || src/wire.h -nt .cache/paint.o ]]; then
    "$cc" -O2 -std=gnu11 -I.cache -c src/paint.c -o .cache/paint.o
fi
if [[ ${1:-} == paint ]]; then exit 0; fi
revision=$(git rev-parse --short=12 HEAD 2>/dev/null || echo local)
tag=$(git tag --points-at HEAD --list 'v*-beta.*' 2>/dev/null | grep -E '^v[0-9]+\.[0-9]+\.[0-9]+-beta\.[0-9]+$' | head -1)
version=$(python3 -c 'import sys;sys.path.insert(0,"scripts");import modbus;print(modbus.VERSION)')
python3 scripts/firmware.py --header > .cache/firmware_catalog.h
"$cc" -O2 -std=gnu11 -isystem .cache "-DPOLYGON_BUILD=\"${tag:-dev}+$revision\"" "-DMODBUS_BUILD=\"$version\"" -Wall -Wextra -Wno-unused-parameter -Wl,-u,GetMessage src/launcher.c .cache/paint.o -o .cache/Polygon.com
cp .cache/Polygon.com "$out/Polygon.com"
cp "$(dirname "$cc")/ape-x86_64.elf" "$out/runtime/linux/ape"
cp scripts/polygon.sh "$out/polygon.sh"
chmod +x "$out/Polygon.com" "$out/polygon.sh" "$out"/runtime/linux/{ape,desktop}
