param([string]$Kit='dist')
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$env:ZIG_GLOBAL_CACHE_DIR=Join-Path $PWD '.cache/zig-global'
$env:ZIG_LOCAL_CACHE_DIR=Join-Path $PWD '.cache/zig-local'
$zig='.cache/ziglang/zig.exe'
$sdl='.cache/SDL3-3.4.22'
$out='.cache/Fake Cube'
New-Item -ItemType Directory -Force $out | Out-Null
Copy-Item "$Kit/runtime/windows/SDL3.dll","$Kit/runtime/linux/libSDL3.so.0","$Kit/runtime/linux/libiconv.so.2" $out
$test="$out/STM32_Programmer_CLI"
& $zig cc -target x86_64-windows-gnu -std=c11 -O1 -Wall -Isrc "-I$sdl/include" tests/cube.c "$sdl/lib/x64/SDL3.lib" -o "$test.exe"
if($LASTEXITCODE){throw 'Windows fixture compile failed'}
& "$test.exe"
if($LASTEXITCODE){throw 'Windows fixture failed'}
& $zig cc -target x86_64-linux-gnu.2.35 -std=c11 -O1 -Wall -Isrc "-I$sdl/include" tests/cube.c "$out/libSDL3.so.0" "$out/libiconv.so.2" '-Wl,-rpath,$ORIGIN' -o $test
if($LASTEXITCODE){throw 'Linux fixture compile failed'}
wsl.exe -d Ubuntu --exec sh -c 'chmod +x "$1" && timeout 30 "$1"' sh $test
if($LASTEXITCODE){throw 'Linux fixture failed'}
