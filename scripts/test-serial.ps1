$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$env:ZIG_GLOBAL_CACHE_DIR=Join-Path $PWD '.cache/zig-global'
$env:ZIG_LOCAL_CACHE_DIR=Join-Path $PWD '.cache/zig-local'
$zig='.cache/ziglang/zig.exe'
& $zig cc -target x86_64-windows-gnu -std=c11 -O1 -Wall -Isrc tests/virtual_serial.c -o .cache/virtual-serial.exe
if($LASTEXITCODE){throw 'Windows transport test compile failed'}
& .cache/virtual-serial.exe
if($LASTEXITCODE){throw 'Windows pipe transport failed'}
& $zig cc -target x86_64-linux-gnu.2.35 -std=c11 -O1 -Wall -Isrc tests/virtual_serial.c -o .cache/virtual-serial
if($LASTEXITCODE){throw 'Linux transport test compile failed'}
wsl.exe -d Ubuntu --exec sh -c 'chmod +x .cache/virtual-serial && timeout 10 .cache/virtual-serial'
if($LASTEXITCODE){throw 'Ubuntu PTY transport failed'}
