param([string]$Mode="game",[switch]$Fresh,[switch]$Asan)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
$devShell='C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\Launch-VsDevShell.ps1'
if(-not (Get-Command cl.exe -ErrorAction SilentlyContinue)){ & $devShell -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null }
$obj=if($Asan){'build/asan'}else{'build/win'}
New-Item $obj,'build/save','build/screens','build/pairs' -ItemType Directory -Force | Out-Null
if($Mode -eq 'visibility'){$src=@('base','render','movie','win_gpu') | ForEach-Object {"src/$_.cpp"};$src += 'tests/visibility.cpp'}
elseif($Mode -eq 'render'){$src=@('base','render','movie','win_gpu') | ForEach-Object {"src/$_.cpp"};$src += 'tests/render_test.cpp'}
elseif($Mode -eq 'meter_preview'){$src=@('base','render','movie','win_gpu') | ForEach-Object {"src/$_.cpp"};$src += 'tests/meter_preview.cpp'}
elseif($Mode -eq 'bake'){$src=@('base','render','movie','win_gpu') | ForEach-Object {"src/$_.cpp"};$src += 'tests/bake.cpp'}
elseif($Mode -eq 'unit'){$src=@('base','rules','audio','store','win_gpu') | ForEach-Object {"src/$_.cpp"};$src += 'tests/unit.cpp'}
else{$src=Get-ChildItem 'src' -Filter '*.cpp' | Where-Object Name -NotMatch '^vita_' | ForEach-Object FullName}
$testHeaders=(Get-ChildItem -Path 'tests/*.hpp' | Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1).LastWriteTimeUtc
$headers=(Get-ChildItem -Path 'src/*.hpp','src/*.inc' | Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1).LastWriteTimeUtc
$objs=@();$todo=@()
foreach($path in $src){
 $s=Get-Item -LiteralPath $path
 $o="$obj/$($s.BaseName).obj"
 $objs+=$o
 if($Fresh -or -not(Test-Path -LiteralPath $o) -or ($s.BaseName -in 'main','unit','meter_preview' -and (Get-Item -LiteralPath $o).LastWriteTimeUtc -lt $testHeaders) -or (Get-Item -LiteralPath $o).LastWriteTimeUtc -lt $s.LastWriteTimeUtc -or (Get-Item -LiteralPath $o).LastWriteTimeUtc -lt $headers){$todo+=$s.FullName}
}
$extra=if($Asan){@('/fsanitize=address','/Zi','/Od','/MD')}else{@('/O2','/MT')}
if($todo.Count -gt 0){
 & cl.exe /nologo /c /utf-8 /std:c++17 /EHsc /permissive- /D_CRT_SECURE_NO_WARNINGS /W3 /wd4244 /wd4267 /wd4305 /MP4 /Isrc /Iwork "/Fo$obj/" @extra @todo
 if($LASTEXITCODE){throw 'Host compile failed.'}
}
$linkflags=if($Asan){@('/DEBUG','/INCREMENTAL:NO','/INFERASANLIBS')}else{@()}
$output=if($Asan){"build/asan/$Mode.exe"}else{"build/$Mode.exe"}
& link.exe /nologo @linkflags @objs kernel32.lib user32.lib gdi32.lib opengl32.lib winmm.lib "/out:$output" /subsystem:console
if($LASTEXITCODE){throw 'Host link failed.'}
