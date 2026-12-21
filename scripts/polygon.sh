#!/bin/sh
set -eu
cd "$(dirname "$0")"
if [ -n "${HOME:-}" ]; then export XDG_DATA_HOME="${XDG_DATA_HOME:-$HOME/.local/share}"; fi
exec ./runtime/linux/ape ./Polygon.com "$@"
