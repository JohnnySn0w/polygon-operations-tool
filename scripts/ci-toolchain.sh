#!/usr/bin/env bash
# Linux x64 runner. Never execute a compiler until the downloaded bytes match.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .cache
fetch() {
    local path=".cache/$1"
    if [[ ! -e "$path" ]]; then
        curl -fsSL --proto '=https' --proto-redir '=https' --retry 4 --max-time 300 "$3" -o "$path.download"
        printf '%s  %s\n' "$2" "$path.download" | sha256sum -c -
        mv "$path.download" "$path"
    fi
    printf '%s  %s\n' "$2" "$path" | sha256sum -c -
}
stb=https://raw.githubusercontent.com/nothings/stb/21866938dc8288aec83f31bb02e655a0d3847cd7
fetch clay.h 54aef6d5f96b14e296bebb6db4a755543e98fd7e6c188411afb2f22a4b4f7728 https://raw.githubusercontent.com/nicbarker/clay/e6cc36941ab2af5d81107617039d6f527a1c660b/clay.h
fetch stb_image.h dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020 "$stb/stb_image.h"
fetch stb_image_write.h 5d89edc8bffd848f3e138b2a1dbec67aadbed591894bde16ade7c83dc233af9b "$stb/stb_image_write.h"
fetch stb_truetype.h 428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f "$stb/stb_truetype.h"
fetch cosmocc.zip 5b315854a1700760dbb9bd4b0278e924b55cbc368d233cce429c7e6d0ea2ca69 https://cosmo.zip/pub/cosmocc/cosmocc-5.1.0.zip
fetch SDL3.zip 8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-VC.zip
fetch zig-linux.zip 6eb9d4d759b292c83810dbee2e9e8e3fbfbf01d864e6e9811bae711fd74e1c2f https://files.pythonhosted.org/packages/9d/ef/494f128ea7ec3345850bbd75d2cb7b987006fb5601c37543e8fa83e5e3d4/ziglang-0.14.1-py3-none-manylinux_2_12_x86_64.manylinux2010_x86_64.musllinux_1_1_x86_64.whl
python3 -m zipfile -e .cache/SDL3.zip .cache
python3 -m zipfile -e .cache/zig-linux.zip .cache/linux
chmod +x .cache/linux/ziglang/zig
python3 scripts/unpack.py
python3 scripts/localize.py
