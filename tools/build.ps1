param(
 [string]$Vpk,
 [string]$Sdk=$env:VITASDK,
 [switch]$Fresh,
 [switch]$Split
)
# Rebuild from source and the packaged game data. Does not launch Steam or install anything.
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if($Vpk){$Vpk=(Resolve-Path -LiteralPath $Vpk).Path}
if(-not $Sdk){$Sdk=Join-Path (Split-Path -Parent $root) '.tools\vitasdk'}
$Sdk=(Resolve-Path -LiteralPath $Sdk).Path
foreach($tool in 'arm-vita-eabi-g++.exe','vita-elf-create.exe','vita-make-fself.exe','vita-mksfoex.exe'){
 if(-not(Test-Path -LiteralPath (Join-Path $Sdk "bin\$tool"))){throw "Missing $tool. Set VITASDK or use -Sdk."}
}
$original=$env:VITASDK
Push-Location -LiteralPath $root
try {
 $env:VITASDK=$Sdk
 & python -c "import sys; assert sys.version_info >= (3,11), 'Python 3.11+ is required'"
 if($LASTEXITCODE){throw 'Python 3.11+ is required.'}
 if($Vpk){
  & python tools/restore.py $Vpk
  if($LASTEXITCODE){throw 'Restoring asset banks failed.'}
 }
 if(-not(Test-Path -LiteralPath 'assets/sound.bin')){throw 'Missing asset banks. Use -Vpk to restore them.'}
 $opts=@('release')
 if($Fresh){$opts+='--fresh'}
 & python tools/vita.py @opts
 if($LASTEXITCODE){throw 'Compiling the Vita executable failed.'}
 & python tools/package.py
 if($LASTEXITCODE){throw 'Building or verifying the VPK failed.'}
 if($Split){
  $opts[0]='split'
  & python tools/vita.py @opts
  if($LASTEXITCODE){throw 'Compiling the external-data executable failed.'}
  & python tools/split_package.py
  if($LASTEXITCODE){throw 'Packaging the VPK + Data edition failed.'}
 }
}finally{
 $env:VITASDK=$original
 Pop-Location
}
