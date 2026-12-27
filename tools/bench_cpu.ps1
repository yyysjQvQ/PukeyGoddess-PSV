# Run only against the throwaway copy of Vita3K started by the benchmark.
# Neither the PowerShell session nor a pre-existing process joins this job.
if (-not ('PgstLocalBenchJob' -as [type])) {
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
using System.ComponentModel;
public static class PgstLocalBenchJob {
    [StructLayout(LayoutKind.Sequential)] struct CpuRate { public uint flags, value; }
    [DllImport("kernel32.dll", SetLastError=true, CharSet=CharSet.Unicode)] static extern IntPtr CreateJobObject(IntPtr a,string b);
    [DllImport("kernel32.dll", SetLastError=true)] static extern bool SetInformationJobObject(IntPtr h,int cls,ref CpuRate data,uint bytes);
    [DllImport("kernel32.dll", SetLastError=true)] static extern bool AssignProcessToJobObject(IntPtr h,IntPtr p);
    [DllImport("kernel32.dll", SetLastError=true)] static extern bool CloseHandle(IntPtr h);
    static IntPtr local;
    public static void Set(IntPtr handle,uint rate) {
        if(rate<50||rate>10000||local!=IntPtr.Zero) throw new ArgumentOutOfRangeException();
        local=CreateJobObject(IntPtr.Zero,null);
        if(local==IntPtr.Zero)throw new Win32Exception(Marshal.GetLastWin32Error());
        CpuRate info=new CpuRate{ flags=5, value=rate };
        if(!SetInformationJobObject(local,15,ref info,8)||!AssignProcessToJobObject(local,handle)){
           int error=Marshal.GetLastWin32Error();Close();throw new Win32Exception(error);
        }
    }
    public static void Close(){ if(local!=IntPtr.Zero) CloseHandle(local);local=IntPtr.Zero; }
}
"@
}

# A just-launched Windows process may not have a readable MainModule yet.
# Recheck the same object only. Never look up or change a different PID.
function Get-PgstBenchImagePath($Child) {
 for($attempt=0;$attempt -lt 100;$attempt++){
  if($Child.HasExited){return}
  $image=$null
  try{$image=$Child.Path}catch [System.ComponentModel.Win32Exception]{}
  if($image){return $image}
  Start-Sleep -Milliseconds 20
  $Child.Refresh()
 }
}

function Wait-PgstBenchProcess {
 param(
  [Parameter(Mandatory)][System.Diagnostics.Process]$Process,
  [Parameter(Mandatory)][string]$Executable,
  [Parameter(Mandatory)][string]$GameLog,
  [Parameter(Mandatory)][int]$Rate,
  [Parameter(Mandatory)][int]$Seconds
 )
 if((Get-PgstBenchImagePath $Process) -ne $Executable){throw 'Expected the new test process.'}
 try{
  [PgstLocalBenchJob]::Set($Process.Handle,$Rate)
  $allowed=$Process.ProcessorAffinity.ToInt64()
  $mask=if($allowed -band 4){4}else{$allowed -band (-$allowed)}
  $Process.ProcessorAffinity=[IntPtr]$mask
  Write-Host "LAB Job CPU rate $Rate/10000, mask $mask"
  $watch=[Diagnostics.Stopwatch]::StartNew()
  $from=$Process.StartTime.ToUniversalTime().AddSeconds(-1)
  while(-not $Process.WaitForExit(3000)){
   if($watch.Elapsed.TotalSeconds -ge $Seconds){throw 'Timed out before benchmark exit.'}
   if((Test-Path -LiteralPath $GameLog) -and (Get-Item -LiteralPath $GameLog).LastWriteTimeUtc -ge $from -and
      (Get-Content -LiteralPath $GameLog -Tail 1) -match 'Exit 0\s*$'){
    # Give the emulator its original core mask back only after the guest is done.
    if(-not $Process.HasExited){
     try{$Process.ProcessorAffinity=[IntPtr]$allowed}catch{if(-not $Process.HasExited){throw}}
    }
    if(-not $Process.WaitForExit(45000)){throw 'Vita3K did not close after guest exit.'}
    break
   }
  }
  Write-Host "Processor seconds" $Process.TotalProcessorTime.TotalSeconds
 }finally{
  [PgstLocalBenchJob]::Close()
  if(-not $Process.HasExited -and $Process.Path -eq $Executable){$Process.Kill();$Process.WaitForExit()}
 }
}
