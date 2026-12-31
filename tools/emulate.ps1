param([ValidateSet("probe","logcheck","i18n","samples","gxmcheck","check","prefetch","recorded","pairs","stress","transitions","video","campaign","endurance","opening","preview","release")][string]$Mode="check",[int]$MaxSeconds=150,[string]$Backend="Vulkan",[ValidateRange(0,10000)][int]$CpuRate=0)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
$dir=(Resolve-Path 'work\emulator').Path
if($CpuRate){
 if($Mode -notin 'stress','endurance' -or $CpuRate -lt 50){throw 'Use -Mode stress or endurance and -CpuRate 50..10000, or 0 to disable.'}
 if(-not $PSBoundParameters.ContainsKey('MaxSeconds')){$MaxSeconds=if($Mode -eq 'endurance'){5100}else{820}}
 $prefs=Get-Content -LiteralPath "$dir\portable\config.yml"
 if($prefs -notcontains "pref-path: $dir\portable\fs"){throw 'Use a separate local Vita3K portable config for this benchmark.'}
 . .\tools\bench_cpu.ps1
}
$ap="$dir\portable\fs\ux0\app\PGST00001"
$dat="$dir\portable\fs\ux0\data\PGST00001"
New-Item -ItemType Directory -Force -Path "$ap\assets","$ap\sce_sys",$dat | Out-Null
if((Get-Process -Name Vita3K -ErrorAction SilentlyContinue | Where-Object Path -eq "$dir\Vita3K.exe")){throw 'The project emulator is still running.'}
Copy-Item -LiteralPath "build\$Mode\app\eboot.bin" -Destination "$ap\eboot.bin" -Force
Copy-Item -LiteralPath "build\$Mode\app\sce_sys\param.sfo" -Destination "$ap\sce_sys\param.sfo" -Force
foreach($file in Get-ChildItem -LiteralPath 'assets' -File -Filter '*.bin'){
 $dest=Join-Path "$ap\assets" $file.Name
 if(-not(Test-Path -LiteralPath $dest) -or (Get-Item -LiteralPath $dest).Length -ne $file.Length -or (Get-Item -LiteralPath $dest).LastWriteTimeUtc -ne $file.LastWriteTimeUtc){
  Copy-Item -LiteralPath $file.FullName -Destination $dest -Force
 }
}
$env:SDL_AUDIO_DRIVER='dummy'
$env:SDL_AUDIODRIVER='dummy'
$captureRun=$Mode -in 'check','i18n','recorded','samples','probe'
$config=Join-Path $dir 'portable\config.yml'
if(Test-Path -LiteralPath $config){
 $value=Get-Content -LiteralPath $config | Where-Object {$_ -match '^resolution-multiplier:'} | Select-Object -First 1
 if($value){
  $scale=($value -split ':',2)[1].Trim()
  Write-Host "Vita3K internal resolution multiplier $scale"
  if($scale -notmatch '^1(\.0+)?$'){
   Write-Warning 'Use resolution-multiplier: 1 in the isolated test profile for 960x544 pixel comparisons. This run may resample even native-size captures.'
  }
 }
}
if($captureRun){
 if((Test-Path -LiteralPath $config) -and (Select-String -LiteralPath $config -Quiet -Pattern '^disable-surface-sync:\s*true\s*$')){
  Write-Warning 'Surface sync is disabled. GPU readback may return all black images. Enable surface sync for captures.'
 }
 $captureStart=[DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()
}
$process=Start-Process -WindowStyle Hidden -FilePath "$dir\Vita3K.exe" -WorkingDirectory $dir -ArgumentList @('--frontend','sdl','-r','PGST00001','-B',$Backend) -PassThru -RedirectStandardOutput "$dir\console.txt" -RedirectStandardError "$dir\error.txt"
if($CpuRate){
 Wait-PgstBenchProcess -Process $process -Executable "$dir\Vita3K.exe" -GameLog "$dat\run.log" -Rate $CpuRate -Seconds $MaxSeconds
}elseif(-not $process.WaitForExit($MaxSeconds*1000)){
 if($Mode -ne 'release' -and -not $process.HasExited -and $process.Path -eq "$dir\Vita3K.exe"){$process.Kill();$process.WaitForExit()}
 Write-Host "Timed out on $Mode."
}
Write-Host "Vita3K exit code" $process.ExitCode
if(Test-Path "$dat\run.log"){Get-Content "$dat\run.log" -Tail 22}
if(Test-Path "$dir\portable\vita3k.log"){Get-Content "$dir\portable\vita3k.log" -Tail 12}
Get-Content "$dir\error.txt" -Tail 6
if($Mode -in 'check','i18n','samples','gxmcheck','prefetch','recorded','pairs','campaign','endurance','opening','stress','transitions','video','preview','logcheck'){
 if(-not(Test-Path -LiteralPath "$dat\run.log")){throw 'The game did not write a log.'}
 $log=Get-Content -LiteralPath "$dat\run.log" -Raw
 if($Mode -eq 'gxmcheck' -and $log -notmatch 'GPU bounds and lifetime: PASS'){throw 'Memory checks did not complete.'}
 if($process.ExitCode -ne 0 -or $log -notmatch 'Exit 0\s*$' -or ($Mode -ne 'logcheck' -and $log -notmatch 'misses art=0 text=0 audio=0') -or (Get-Item -LiteralPath "$dat\run.log").LastWriteTimeUtc -lt $process.StartTime.ToUniversalTime().AddSeconds(-1)){throw "Emulator validation failed for $Mode"}
 if($Mode -eq 'logcheck'){
  & python -S tools/check_log_lines.py "$dat\run.log"
  if($LASTEXITCODE){throw 'Concurrent log verification failed.'}
 }
}
if($captureRun){
 & python -S tools/check_readback.py $dat $captureStart
 if($LASTEXITCODE){throw "Frame capture verification failed for $Mode"}
}
