param([ValidateRange(16,1024)][int]$Cases=96)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$devShell='C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\Launch-VsDevShell.ps1'
if(-not (Get-Command cl.exe -ErrorAction SilentlyContinue)){ & $devShell -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null }
$src=Join-Path $root 'src'
$scratch=(New-Item -ItemType Directory -Path (Join-Path $root ('build/interrupt-'+[Guid]::NewGuid().ToString('N').Substring(0,12)))).FullName
Push-Location -LiteralPath $scratch
try{
 & cl.exe /nologo /utf-8 /std:c++17 /EHsc /permissive- /D_CRT_SECURE_NO_WARNINGS /W3 /wd4244 /wd4267 /wd4305 "/I$src" /O2 /MT "$src\base.cpp" "$src\store.cpp" "$root\tests\interrupt.cpp" /Fe:probe.exe /link kernel32.lib winmm.lib
 if($LASTEXITCODE){throw 'Building interruption probe failed'}
 $busy=0
 for($i=0;$i -lt $Cases;++$i){
  & .\probe.exe --cut $i
  if($LASTEXITCODE -eq 73){++$busy}
  elseif($LASTEXITCODE -ne 74){throw "Writer $i failed before the interruption ($LASTEXITCODE)"}
 }
 Write-Host "Child processes=$Cases busy_at_exit=$busy"
 if(-not $busy){throw 'No interruption reached an active queue'}
 & .\probe.exe --verify $Cases
 if($LASTEXITCODE){throw "Checking recovered checkpoints failed ($LASTEXITCODE)"}
}finally{Pop-Location}
