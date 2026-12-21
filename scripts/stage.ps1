param(
    [string]$Projects=(Split-Path (Split-Path $PSScriptRoot -Parent) -Parent),
    [switch]$BuildModbus,
    [switch]$WithBlueEye
)
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$rust=Join-Path $Projects 'modbus-work/native/modbus-configurator'
$assets="$rust/assets"
$out=if($env:POLYGON_DIST){$env:POLYGON_DIST}else{'dist'}
New-Item -ItemType Directory -Force "$out/assets","$out/notices" | Out-Null
Copy-Item "$assets/branding/polygon-icon.png" "$out/assets/polygon.png"
foreach($file in 'bridge','iaq_plus'){Copy-Item "$assets/devices/$file.png" "$out/assets"}
foreach($weight in 'reg','bld'){Copy-Item "$assets/fonts/Brandon_txt_$weight.otf" "$out/assets"}
Copy-Item .cache/SDL3-3.4.22/LICENSE.txt "$out/notices/SDL3.txt"
Copy-Item .cache/clay-LICENSE "$out/notices/Clay.txt"
Copy-Item .cache/info/licenses/COPYING.LIB "$out/notices/libiconv.txt"
Get-Content .cache/stb_truetype.h -Tail 40 | Set-Content "$out/notices/stb.txt"
if($WithBlueEye){
    $blue=Join-Path $Projects 'BlueEye-Toolbox/release/BlueEye-Toolbox'
    $dest="$out/tools/windows/blueeye"
    New-Item -ItemType Directory -Force $dest | Out-Null
    foreach($item in 'BlueEye-Toolbox-WPF.exe','BlueEyeOFA_V2_QR.lbx','firmware','tools'){
        Copy-Item -LiteralPath "$blue/$item" -Destination $dest -Recurse -Force
    }
}
if($BuildModbus){
    $dest="$out/tools/windows/modbus"
    $env:Path="$HOME\.cargo\bin;$env:Path"
    $env:CARGO_TARGET_X86_64_PC_WINDOWS_MSVC_RUSTFLAGS='-C target-feature=+crt-static'
    $env:POLYGON_BUILD_ID="Operations PoC " + (git -C $rust rev-parse --short HEAD)
    cargo build --release --locked --offline --target x86_64-pc-windows-msvc --manifest-path "$rust/Cargo.toml" --target-dir .cache/modbus-target -j 5
    if($LASTEXITCODE){throw 'Modbus build failed'}
    New-Item -ItemType Directory -Force $dest | Out-Null
    Copy-Item '.cache/modbus-target/x86_64-pc-windows-msvc/release/modbus-configurator.exe' "$dest/Polygon Device Configurator.exe"
    Copy-Item "$Projects/modbus-work/docs/PORTABLE-README.txt" "$dest/README.txt"
}
