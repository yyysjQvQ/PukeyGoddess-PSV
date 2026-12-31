param([string]$Vpk="dist\PukeyGoddess-PSV-0.9.38.vpk",[switch]$Meter)
$appid=if($Meter){'PGST90001'}else{'PGST00001'}
$buildMode=if($Meter){'meter'}else{'release'}
if($Meter -and -not $PSBoundParameters.ContainsKey('Vpk')){$Vpk="diagnostic\PGST-FPS-Test-0.9.38.vpk"}
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
$base=(Resolve-Path work/emulator).Path
$package=(Resolve-Path -LiteralPath $Vpk).Path
$hash=(Get-FileHash -LiteralPath $package -Algorithm SHA256).Hash
$scratch=[System.IO.Path]::Combine((Resolve-Path work).Path,"vpk-"+$hash.Substring(0,12))
$port=Join-Path $scratch 'portable'
if(Test-Path -LiteralPath (Join-Path $port "fs\ux0\app\$appid")){
 $scratch+='-'+[Guid]::NewGuid().ToString('N').Substring(0,8)
 $port=Join-Path $scratch 'portable'
}
$fs=Join-Path $port 'fs'
$runlog=Join-Path $fs "ux0\data\$appid\run.log"
New-Item $scratch,$port,$fs -ItemType Directory -Force | Out-Null
if((Get-Process -Name Vita3K -ErrorAction SilentlyContinue | Where-Object Path -eq "$scratch\Vita3K.exe")){throw 'The installer test is still running.'}
foreach($entry in Get-ChildItem -LiteralPath $base){
 if($entry.Name -eq 'portable' -or $entry.Extension -eq '.txt'){continue}
 if(-not(Test-Path -LiteralPath (Join-Path $scratch $entry.Name))){Copy-Item -LiteralPath $entry.FullName -Destination $scratch -Recurse}
}
# Use the handheld pixel grid in this new sandbox only. Upscaled
# Vulkan surfaces can be resampled even on a 960x544 readback.
$settings=Get-Content -LiteralPath "$base\portable\config.yml" | ForEach-Object {
 if($_ -match '^pref-path:'){"pref-path: $fs"}
 elseif($_ -match '^discord-rich-presence:'){'discord-rich-presence: false'}
 elseif($_ -match '^disable-surface-sync:'){'disable-surface-sync: true'}
 elseif($_ -match '^resolution-multiplier:'){'resolution-multiplier: 1'}
 else{$_}
}
if($settings -notcontains 'resolution-multiplier: 1'){$settings+=@('resolution-multiplier: 1')}
$settings | Set-Content -LiteralPath "$port\config.yml" -Encoding utf8
Write-Host 'Vita3K internal resolution multiplier 1'
$env:SDL_AUDIO_DRIVER='dummy'
$env:SDL_AUDIODRIVER='dummy'
$exe=Join-Path $scratch 'Vita3K.exe'
$installed=Test-Path -LiteralPath "$fs\ux0\app\$appid\eboot.bin"
$arguments=if($installed){@('--frontend','sdl','-r',$appid,'-B','Vulkan')}else{@('--frontend','sdl','-B','Vulkan',"""$package""")}
$proc=Start-Process -WindowStyle Hidden -FilePath $exe -WorkingDirectory $scratch -ArgumentList $arguments -PassThru -RedirectStandardOutput "$scratch\console.txt" -RedirectStandardError "$scratch\error.txt"
$watch=[System.Diagnostics.Stopwatch]::StartNew()
$loaded=$false
while(-not $proc.HasExited -and $watch.Elapsed.TotalSeconds -lt 55){
 if((Test-Path -LiteralPath $runlog) -and (Get-Item -LiteralPath $runlog).LastWriteTimeUtc -ge $proc.StartTime.ToUniversalTime().AddSeconds(-1) -and (Get-Content -LiteralPath $runlog -Raw) -match 'Content ready'){
  $loaded=$true
  if($Meter){
   $null=$proc.WaitForExit(540000)
  }else{
   $null=$proc.WaitForExit(13500)
  }
  break
 }
 $null=$proc.WaitForExit(250)
}
$alive=-not $proc.HasExited
if($alive -and $proc.Path -eq $exe){$proc.Kill();$proc.WaitForExit()}
Write-Host "VPK $hash"
Write-Host "Installation path $fs"
Write-Host "Content loaded $loaded, still running after test $alive"
if(Test-Path -LiteralPath $runlog){Get-Content -LiteralPath $runlog -Tail 10}
if(Test-Path -LiteralPath "$port\vita3k.log"){Get-Content -LiteralPath "$port\vita3k.log" -Tail 12}
Get-Content -LiteralPath "$scratch\error.txt" -Tail 8
if($Meter){
 if(-not $loaded -or $alive){throw 'Diagnostic did not complete.'}
 $log=Get-Content -LiteralPath $runlog -Raw
 if($log -notmatch 'REPORT scenes=9 frames=7104 .*audio_gaps=0 missing=0 errors=0 saved=1' -or
    $log -notmatch 'UI missing glyphs=0' -or $log -notmatch 'Exit 0\s*$'){throw 'Diagnostic failed.'}
 $summary=Join-Path $fs "ux0\data\$appid\summary.txt"
 if(-not(Test-Path -LiteralPath $summary) -or (Get-Item -LiteralPath $summary).Length -lt 400){throw 'Missing on-device report.'}
 $second=Join-Path $fs "ux0\data\$appid\summary-960.txt"
 if($log -notmatch 'Mode report summary-960\.txt saved=1' -or
    (Get-Content -LiteralPath $summary -Raw -Encoding UTF8) -notmatch '960 x 544' -or
    (Test-Path -LiteralPath (Join-Path $fs "ux0\data\$appid\summary-fast.txt")) -or
    (Test-Path -LiteralPath (Join-Path $fs "ux0\data\$appid\summary-balanced.txt")) -or
    (Test-Path -LiteralPath (Join-Path $fs "ux0\data\$appid\summary-native.txt")) -or
    -not(Test-Path -LiteralPath $second) -or
    (Get-FileHash -LiteralPath $summary).Hash -ne (Get-FileHash -LiteralPath $second).Hash){throw 'Missing or inconsistent preset report.'}
 if(Test-Path -LiteralPath "$fs\ux0\data\PGST00001"){throw 'The diagnostic created a game directory.'}
 Write-Host "Diagnostic completed without creating a game save directory."
 Copy-Item -LiteralPath $runlog -Destination 'work/meter-run.log' -Force
 Copy-Item -LiteralPath $summary -Destination 'work/meter-summary.txt' -Force
}elseif(-not $loaded -or -not $alive){throw "Installed game did not reach gameplay loop."}
$root=Join-Path $fs "ux0\app\$appid"
foreach($file in Get-ChildItem -Path 'assets/*.bin'){
 $dest=Join-Path "$root\assets" $file.Name
 if((Get-FileHash -LiteralPath $dest).Hash -ne (Get-FileHash -LiteralPath $file.FullName).Hash){throw "Installed asset mismatch"}
}
if((Get-FileHash "$root\eboot.bin").Hash -ne (Get-FileHash "build/$buildMode/app/eboot.bin").Hash){throw 'Executable mismatch'}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive=[System.IO.Compression.ZipFile]::OpenRead($package)
try {
 $files=0
 foreach($entry in $archive.Entries){
  $file=[System.IO.Path]::GetFullPath([System.IO.Path]::Combine($root,$entry.FullName))
  if(-not $file.StartsWith($root+'\',[System.StringComparison]::OrdinalIgnoreCase)){throw 'Invalid entry path.'}
  if(-not(Test-Path -LiteralPath $file -PathType Leaf)){throw "Not installed: $($entry.FullName)"}
  $stream=$entry.Open()
  try{$digest=(Get-FileHash -InputStream $stream -Algorithm SHA256).Hash}finally{$stream.Dispose()}
  if($digest -ne (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash){throw "Installed member differs: $($entry.FullName)"}
  $files++
 }
 Write-Host "Verified all $files installed VPK members."
}finally{$archive.Dispose()}
Write-Host "Installed data and executable verified."
