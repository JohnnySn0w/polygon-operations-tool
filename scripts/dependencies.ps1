# Build-only downloads. The finished USB kit never invokes this script.
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
New-Item -ItemType Directory -Force .cache | Out-Null
function Get-PinnedFile([string]$Name,[string]$Sha,[string]$Uri){
    $path=Join-Path '.cache' $Name
    if(!(Test-Path -LiteralPath $path)){
        curl.exe --fail --location --retry 2 --silent --show-error $Uri --output "$path.download"
        if($LASTEXITCODE){throw "Download failed for $Name"}
        if((Get-FileHash "$path.download").Hash -ne $Sha){throw "Unexpected hash for $Name"}
        Move-Item -LiteralPath "$path.download" -Destination $path
    }
    if((Get-FileHash $path).Hash -ne $Sha){throw "Unexpected hash for $Name"}
}
function Expand-Dependency([string]$File,[string]$Member){
    $parameters=@('-xf',".cache/$File",'-C','.cache')
    if($Member){$parameters+=$Member}
    tar.exe @parameters
    if($LASTEXITCODE){throw "Extraction failed for $File"}
}
$clay='https://raw.githubusercontent.com/nicbarker/clay/e6cc36941ab2af5d81107617039d6f527a1c660b'
$stb='https://raw.githubusercontent.com/nothings/stb/21866938dc8288aec83f31bb02e655a0d3847cd7'
$linuxRepo='https://conda.anaconda.org/conda-forge/linux-64'
$putty='https://the.earth.li/~sgtatham/putty/0.85'
Get-PinnedFile putty85-putty.exe D01FDB5AAE8F112526040A39B0BFB9E27D813003178645E65F8D1CFDB2A26C87 "$putty/w64/putty.exe"
Get-PinnedFile putty85-putty-0.85.tar.gz 13FD4DB2936D03B73812A7BCC2A658E4DD29CC776A56C3670A7FC6F1A0EE8AF8 "$putty/putty-0.85.tar.gz"
Get-PinnedFile clay.h 54AEF6D5F96B14E296BEBB6DB4A755543E98FD7E6C188411AFB2F22A4B4F7728 "$clay/clay.h"
Get-PinnedFile clay-LICENSE 5DD30F9F52093076B7574458F5EFB8242FE6CBBD4669D4A2914E7616810D0DF8 "$clay/LICENSE.md"
Get-PinnedFile stb_image.h DFC2AADDA6295F67F677587773F25E5BF8C8AD427ED0DB7C518525C91E72E020 "$stb/stb_image.h"
Get-PinnedFile stb_image_write.h 5D89EDC8BFFD848F3E138B2A1DBEC67AADBED591894BDE16ADE7C83DC233AF9B "$stb/stb_image_write.h"
Get-PinnedFile stb_truetype.h 428CFE93520F2AED5E413A220B0DB5BBA5B17E2EBE5A64E4A8EFA9EEEB67EC5F "$stb/stb_truetype.h"
Get-PinnedFile cosmocc.zip 5B315854A1700760DBB9BD4B0278E924B55CBC368D233CCE429C7E6D0EA2CA69 'https://cosmo.zip/pub/cosmocc/cosmocc-5.1.0.zip'
Get-PinnedFile SDL3.zip 8E2ABF2C6A0D91593B1CC9AF6DA5368F916DA7FC8DEFAE1BB1921247BA30954B 'https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-VC.zip'
Get-PinnedFile zig.zip e4f7e089a44d5ce34181853a90cdb8456e63c6640f5d44b844a117055326c375 'https://files.pythonhosted.org/packages/9d/53/b15661c6f4442c0e1ec1223c17f7a47e5cc108cb171bbdadbc675479582d/ziglang-0.14.1-py3-none-win_amd64.whl'
Get-PinnedFile sdl3.conda 5470e866348ed792dd2e1e4b7f3c3c938005c67fbf423a6af54c34c53c5b62f7 "$linuxRepo/sdl3-3.4.22-h8e1bbd5_0.conda"
Get-PinnedFile iconv.conda f943117edb9cd4d9c61cc972eee5a34291dc55ea7a6e9e38da104995841cbcb6 "$linuxRepo/libiconv-1.18-h0cb94f2_3.conda"
Expand-Dependency SDL3.zip
Expand-Dependency zig.zip
Expand-Dependency sdl3.conda
Expand-Dependency iconv.conda
Expand-Dependency pkg-sdl3-3.4.22-h8e1bbd5_0.tar.zst lib/libSDL3.so.0.4.22
Expand-Dependency pkg-libiconv-1.18-h0cb94f2_3.tar.zst lib/libiconv.so.2.7.0
Expand-Dependency info-libiconv-1.18-h0cb94f2_3.tar.zst info/licenses/COPYING.LIB
