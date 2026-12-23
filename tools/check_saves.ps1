param([string[]]$Previous=@('work/compare/v091','work/compare/v092','work/compare/v093','work/compare/v094','work/compare/v095','work/compare/v096','work/compare/v097','work/compare/v098','work/compare/v099','work/compare/v0910','work/compare/v0911','work/compare/v0912','work/compare/v0913','work/compare/v0914','work/compare/v0915'))
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
$devShell='C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\Launch-VsDevShell.ps1'
if(-not (Get-Command cl.exe -ErrorAction SilentlyContinue)){ & $devShell -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null }
$root=(Get-Location).Path
$scratch=(New-Item -ItemType Directory -Path (Join-Path $root ('build/upgrade-'+[Guid]::NewGuid().ToString('N').Substring(0,12)))).FullName
function Build-SnapshotReader([string]$Tree,[string]$Name){
 $src=(Resolve-Path -LiteralPath (Join-Path $Tree 'src')).Path
 $dir=(New-Item -ItemType Directory -Path (Join-Path $scratch $Name)).FullName
 Push-Location -LiteralPath $dir
 try{
  & cl.exe /nologo /utf-8 /std:c++17 /EHsc /permissive- /D_CRT_SECURE_NO_WARNINGS /W3 /wd4244 /wd4267 /wd4305 "/I$src" /O2 /MT "$src\base.cpp" "$src\store.cpp" "$root\tests\upgrades.cpp" /Fe:probe.exe /link kernel32.lib winmm.lib
  if($LASTEXITCODE){throw 'Building save probe failed'}
 }finally{Pop-Location}
}
Build-SnapshotReader $root 'current'
$index=0
foreach($version in $Previous){
 $tree=(Resolve-Path -LiteralPath $version).Path
 $id="old"+$index
 $index++
 Build-SnapshotReader $tree $id
 $folder=Join-Path $scratch $id
 $fixtures=(New-Item -ItemType Directory -Path (Join-Path $folder 'fixtures')).FullName
 Write-Host "Previous writer $([System.IO.Path]::GetFileName($tree))"
 Push-Location -LiteralPath $fixtures
 try{
  & "$folder\probe.exe" --make
  if($LASTEXITCODE){throw 'Previous version did not create its own fixtures'}
  & "$scratch\current\probe.exe" --check
  if($LASTEXITCODE){throw 'New reader did not preserve the previous snapshots'}
 }finally{Pop-Location}
}
Write-Host "Verified $index previous writers. No player saves used."
