#!/usr/bin/env bash
# Run from a Linux build host with the pinned Cargo dependencies cached.
set -eu
cd "$(dirname "$0")/.."
project=${MODBUS_ROOT:-../modbus-work}
manifest="$project/native/modbus-configurator/Cargo.toml"
export CARGO_TARGET_DIR=${CARGO_TARGET_DIR:-"$PWD/.cache/modbus-linux"}
out=${POLYGON_DIST:-dist}/tools/linux/modbus
cargo build --manifest-path "$manifest" --release --locked --offline -j 4
mkdir -p "$out"
strip --strip-debug -o "$out/modbus-configurator" "$CARGO_TARGET_DIR/release/modbus-configurator"
chmod +x "$out/modbus-configurator"
git -C "$project" rev-parse HEAD > "$out/source-commit.txt"
