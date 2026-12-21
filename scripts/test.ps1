param([string]$Kit='dist')
$ErrorActionPreference='Stop'
$kitPath=(Resolve-Path -LiteralPath $Kit).Path
$exe=Join-Path $kitPath 'Polygon.com'
$before=(Get-FileHash -LiteralPath $exe).Hash
foreach($arg in '--test','--smoke','--snapshot'){
    $log=Join-Path $PSScriptRoot "../.cache/$arg"
    $p=Start-Process -FilePath $exe -ArgumentList $arg -WindowStyle Hidden -RedirectStandardOutput "$log.out" -RedirectStandardError "$log.err" -PassThru
    if(!$p.WaitForExit(20000)){throw "Timed out in $arg"}
    Get-Content "$log.out","$log.err"
    if($p.ExitCode){throw "Windows $arg failed with $($p.ExitCode)"}
}
# Pass the relative kit directory through argv so that spaces survive PowerShell, WSL and sh.
wsl.exe -d Ubuntu --exec sh -c 'set -e; sh "$1/polygon.sh" --test; timeout 20 sh "$1/polygon.sh" --smoke' sh $Kit
if($LASTEXITCODE){throw "Ubuntu tests failed with $LASTEXITCODE"}
if((Get-FileHash -LiteralPath $exe).Hash -ne $before){throw 'Portable executable changed'}
Write-Output "Verified shared launcher SHA256 $before"
