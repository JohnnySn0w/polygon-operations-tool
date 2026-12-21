$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$env:ZIG_GLOBAL_CACHE_DIR=Join-Path $PWD '.cache/zig-global'
$env:ZIG_LOCAL_CACHE_DIR=Join-Path $PWD '.cache/zig-local'
$zig='.cache/ziglang/zig.exe'
$sdl='.cache/SDL3-3.4.22'
$out=if($env:POLYGON_DIST){$env:POLYGON_DIST}else{'dist'}
$win="$out/runtime/windows"
$linux="$out/runtime/linux"
New-Item -ItemType Directory -Force $win,$linux | Out-Null
Copy-Item "$sdl/lib/x64/SDL3.dll" $win
Copy-Item '.cache/lib/libSDL3.so.0.4.22' "$linux/libSDL3.so.0"
Copy-Item '.cache/lib/libiconv.so.2.7.0' "$linux/libiconv.so.2"
& $zig cc -target x86_64-linux-gnu.2.35 -std=c11 -O2 -Wall "-I$sdl/include" src/desktop.c "$linux/libSDL3.so.0" "$linux/libiconv.so.2" '-Wl,-rpath,$ORIGIN' -o "$linux/desktop"
if($LASTEXITCODE){throw 'Linux host failed'}
& $zig cc -target x86_64-windows-gnu -std=c11 -O2 -g0 '-Wl,--subsystem,windows' -Wall "-I$sdl/include" src/desktop.c "$sdl/lib/x64/SDL3.lib" -lsetupapi -o "$win/desktop.exe"
if($LASTEXITCODE){throw 'Windows host failed'}
