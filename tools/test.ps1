param([switch]$Asan,[switch]$Fresh,[switch]$SkipRoutes)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$kind=if($Asan){'asan'}else{'native'}
$logdir=Join-Path $root "build/qa/$kind"
$bin=if($Asan){'build/asan'}else{'build'}
function Invoke-PgstTest {
 param([string]$Name,[string]$Program,[string[]]$Parameters=@())
 $report=Join-Path $logdir "$Name.log"
 & $Program @Parameters *> $report
 if($LASTEXITCODE -ne 0){
  Get-Content -LiteralPath $report -Tail 30
  throw "Failed $Name with exit status $LASTEXITCODE."
 }
 Write-Host "Passed $Name"
}
Push-Location -LiteralPath $root
try {
 if(-not (Test-Path -LiteralPath 'assets/sound.bin')){throw 'Restore the matching asset banks before testing.'}
 New-Item -ItemType Directory -Force -Path $logdir | Out-Null
 & .\tools\host.ps1 -Mode unit -Fresh:$Fresh -Asan:$Asan
 Invoke-PgstTest 'unit' "$bin/unit.exe"
 & .\tools\host.ps1 -Mode visibility -Fresh:$Fresh -Asan:$Asan
 Invoke-PgstTest 'visibility' "$bin/visibility.exe"
 & .\tools\host.ps1 -Mode game -Fresh:$Fresh -Asan:$Asan
 foreach($mode in 'suite','port-notice','recovery','achievements','portraits','locales','workload','pickup','cabinet','films','focus','cardlight','reuse','portals','walk','walkTest','roam','motion','flow','longcheck','transitions','lipcheck','recorded','lighting'){
  Invoke-PgstTest $mode "$bin/game.exe" @("--$mode")
 }
 Invoke-PgstTest 'pairs' "$bin/game.exe" @('--pairs','dry')
 Invoke-PgstTest 'preview' "$bin/game.exe" @('--preview','dry')
 if(-not $SkipRoutes){
  Invoke-PgstTest 'journals' "$bin/game.exe" @('--journals')
  foreach($id in 0..10){Invoke-PgstTest "ending-$id" "$bin/game.exe" @('--ending',[string]$id)}
 }
 Write-Host "Reports in $logdir"
}finally{Pop-Location}
