# Render the actual Windows launcher views with mock input. Run against a staged lab kit.
param([string]$Kit='dist-ui')
$ErrorActionPreference='Stop'
$kitPath=(Resolve-Path -LiteralPath $Kit).Path
$exe=Join-Path $kitPath 'Polygon.com'
$preview=Join-Path $kitPath 'preview.png'
$gallery=Join-Path $PSScriptRoot '../docs/screenshots'
foreach($file in 'firmware/review.json','tools/windows/blueeye/BlueEye-Toolbox-WPF.exe',
                 'tools/windows/modbus/Polygon Device Configurator.exe','tools/windows/putty/putty.exe'){
    if(!(Test-Path -LiteralPath (Join-Path $kitPath $file))){throw "Use a full lab kit. Missing $file"}
}
New-Item -ItemType Directory -Force -Path $gallery | Out-Null
foreach($view in 'library','devices','synetica','models','review','job','terminal','package'){
    $p=Start-Process -FilePath $exe -ArgumentList '--snapshot',$view,'1280x800' -WindowStyle Hidden -PassThru
    if(!$p.WaitForExit(20000) -or $p.ExitCode){throw "Snapshot failed for $view"}
    Copy-Item -LiteralPath $preview -Destination (Join-Path $gallery "$view.png") -Force
    Write-Output "Rendered $view"
}
