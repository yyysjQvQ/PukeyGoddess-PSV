param([ValidateRange(1,100)][int]$Cases=3)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
$devShell='C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\Launch-VsDevShell.ps1'
if(-not (Get-Command cl.exe -ErrorAction SilentlyContinue)){ & $devShell -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null }
$root=(Get-Location).Path
$scratch=(New-Item -ItemType Directory -Path (Join-Path $root ('build/storage-'+[Guid]::NewGuid().ToString('N').Substring(0,12)))).FullName
Push-Location -LiteralPath $scratch
try{
 $src=Join-Path $root 'src'
 $flags=@('/nologo','/utf-8','/std:c++17','/EHsc','/permissive-','/D_CRT_SECURE_NO_WARNINGS','/W3','/wd4244','/wd4267','/wd4305',"/I$src",'/O2','/MT','/UNDEBUG')
 & cl.exe @flags "$root\tests\save_limits.cpp" /Fe:limits.exe
 if($LASTEXITCODE){throw 'Building virtual storage test failed'}
 & cl.exe @flags "$src\base.cpp" "$src\store.cpp" "$root\tests\save_media.cpp" /Fe:media.exe /link kernel32.lib winmm.lib
 if($LASTEXITCODE){throw 'Building file access test failed'}
 & cl.exe @flags "$root\tests\autosave.cpp" base.obj store.obj /Fe:autosave.exe /link kernel32.lib winmm.lib
 if($LASTEXITCODE){throw 'Building automatic checkpoint test failed'}
 # Wrap the writer in the test executable only. Use the same store.obj and
 # the same base.cpp I/O routines as the non-injected file access test.
 & cl.exe @flags /c /DwriteJournal=writeRealJournal "$src\base.cpp" /Foreal.obj
 if($LASTEXITCODE){throw 'Building reference writer failed'}
 & cl.exe @flags "$root\tests\save_faults.cpp" real.obj store.obj /Fe:faults.exe /link kernel32.lib winmm.lib
 if($LASTEXITCODE){throw 'Building journal test failed'}
 & .\limits.exe
 if($LASTEXITCODE){throw "Virtual storage test failed ($LASTEXITCODE)"}
 & .\autosave.exe 30 300 -300 900 -900 1250 2100 -2100
 if($LASTEXITCODE){throw "Automatic checkpoint test failed ($LASTEXITCODE)"}
 & .\faults.exe
 if($LASTEXITCODE){throw "Journal test failed ($LASTEXITCODE)"}
 for($i=0;$i -lt $Cases;++$i){
  & .\media.exe
  if($LASTEXITCODE){throw "File access test failed ($LASTEXITCODE)"}
 }
 Write-Host "Verified virtual storage, injected journal failures and $Cases real file access passes. No player saves used."
}finally{Pop-Location}
