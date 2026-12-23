param([switch]$EncodeOnly)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
$frames='work/emulator/portable/fs/ux0/data/PGST00001/preview'
$cfg='work/emulator/portable/config.yml'
$report='work/emu-preview.log'
if(-not $EncodeOnly){
 & python tools/vita.py preview *> work/preview-build.log
 if($LASTEXITCODE){throw 'Preview build failed.'}
 $saved=[System.IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $cfg))
 try{
  (Get-Content -LiteralPath $cfg) -replace 'disable-surface-sync: true','disable-surface-sync: false' -replace 'discord-rich-presence: true','discord-rich-presence: false' | Set-Content -LiteralPath $cfg -Encoding utf8
  & .\tools\emulate.ps1 -Mode preview -MaxSeconds 7200 *> $report
 }finally{
  [System.IO.File]::WriteAllBytes((Resolve-Path -LiteralPath $cfg),$saved)
 }
}
if(-not $EncodeOnly){Copy-Item -LiteralPath (Join-Path $frames '../run.log') -Destination 'work/record-run.log' -Force}
$log=Get-Content -LiteralPath 'work/record-run.log' -Raw
if($log -notmatch 'Preview: (\d+) frames'){throw 'Missing preview count.'}
$count=[int]$Matches[1]
if($log -notmatch 'errors=0' -or $log -notmatch 'pages, 0 gaps' -or $log -notmatch 'Exit 0'){throw 'Preview incomplete.'}
if((Get-Item -LiteralPath "$frames/audio.pcm").Length -ne $count*6400){throw 'Audio size mismatch.'}
foreach($index in 0..($count-1)){
 $file=Join-Path $frames ('frame{0:00000}.ppm' -f $index)
 if((Get-Item -LiteralPath $file).Length -lt 960*544*3){throw "Missing frame $index."}
}
function Get-PgstChapter([string]$name) {
 if($log -notmatch ($name+' (\d+)')){throw "Chapter marker missing $name."}
 return [int]$Matches[1]
}
$entry=Get-PgstChapter 'Start entrance walk frame'
$first=Get-PgstChapter 'First dialogue frame'
$victory=Get-PgstChapter 'Start victory walk frame'
$afterSoul=Get-PgstChapter 'Soul result closed frame'
$notebook=Get-PgstChapter 'Notebook walk starts at frame'
$stairs=Get-PgstChapter 'Stair chapter starts at frame'
function Export-PgstCapture([string]$name,[int[]]$cuts) {
 $out="dist/PukeyGoddess-PSV-0.9.16-$name.mp4"
 $new="build/capture-$name.mp4"
 $params=@('-hide_banner','-loglevel','error','-nostdin','-y')
 $filters=@()
 $pads=''
 $n=0
 for($segment=0;$segment -lt $cuts.Count/2;$segment++){
  $start=$cuts[$segment*2]
  $end=$cuts[$segment*2+1]
  if($start -lt 0 -or $end -gt $count -or $end -le $start){throw "Invalid capture range $start..$end."}
  $length=$end-$start
  $n+=$length
  $sec=([double]($length/30.0+0.1)).ToString('F6',[cultureinfo]::InvariantCulture)
  $params+=@('-f','image2','-framerate','30','-start_number',$start,'-t',$sec,'-i',"$frames/frame%05d.ppm")
  $params+=@('-f','s16le','-ar','48000','-ac','2','-skip_initial_bytes',($start*6400),'-t',$sec,'-i',"$frames/audio.pcm")
  $filters+="[$($segment*2):v]trim=end_frame=$length,setpts=PTS-STARTPTS[v$segment]"
  $filters+="[$($segment*2+1):a]atrim=end_sample=$($length*1600),asetpts=PTS-STARTPTS[a$segment]"
  $pads+="[v$segment][a$segment]"
 }
 $filters+="$($pads)concat=n=$($segment):v=1:a=1[vi][ao]"
 $filters+='[vi]scale=out_color_matrix=bt709,format=yuv420p[vo]'
 & ffmpeg.exe @params -filter_complex ($filters -join ';') -map '[vo]' -map '[ao]' -threads 4 -c:v libx264 -preset fast -crf 17 -colorspace bt709 -color_trc bt709 -color_primaries bt709 -c:a aac -b:a 160k -movflags +faststart -metadata "title=酒鬼女神的酒诡 / PS Vita / $name" $new
 if($LASTEXITCODE){throw 'ffmpeg encode failed.'}
 $info=(& ffprobe.exe -v error -show_streams -show_format -of json $new | Out-String | ConvertFrom-Json)
 if($info.streams[0].nb_frames -ne $n -or $info.streams[0].width -ne 960 -or $info.streams[0].height -ne 544 -or $info.streams[1].channels -ne 2){throw 'Preview streams mismatch.'}
 if([Math]::Abs(([double]$info.streams[1].duration)-$n/30.0) -gt .045){throw 'Preview audio duration mismatch.'}
 Copy-Item -LiteralPath $new -Destination $out -Force
 Write-Host "$name $n frames, $($info.format.duration) seconds, $($info.format.size) bytes."
}
# The first file follows one continuous save. The exploration reel also
# includes the separate bathroom fixture. Both use unmodified GXM frames.
Export-PgstCapture 'Explore' @($entry,$first,$victory,$afterSoul,$notebook,$count)
Export-PgstCapture 'Vita3K' @(0,$stairs)
