[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Zip,
    [Parameter(Mandatory=$true)][string]$ExpectedZipSha256,
    [Parameter(Mandatory=$true)][string]$Bundle,
    [Parameter(Mandatory=$true)][string]$BuildSha,
    [Parameter(Mandatory=$true)][long]$NativeRun,
    [ValidateSet(1,8)][int]$Instances=1,
    [ValidateSet('Dummy','Hardware')][string]$DeviceMode='Dummy',
    [string]$HardwareAudioConfig,
    [string]$OutputDevice,
    [int]$SampleRate=48000,
    [int]$BlockSize=512,
    [string]$ReaperExe='C:\Program Files\REAPER (x64)\reaper.exe',
    [string]$ProgramCheck,
    [datetimeoffset]$LastPhaseStart=[datetimeoffset]::MaxValue,
    [datetimeoffset]$FinishBy=[datetimeoffset]::MaxValue
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version 2
if($BuildSha -cnotmatch '^[0-9a-f]{40}$' -or $NativeRun -le 0){throw 'Provide exact build SHA and run ID.'}
if($DeviceMode -eq 'Hardware'){
    if(!$OutputDevice -or !$HardwareAudioConfig){throw 'Supply an isolated audio config containing only [audioconfig], and the intended output device.'}
    $other=@(Get-Process -Name reaper,ProTools,StudioOne,ableton*,FL64,Cubase*,Nuendo* -ErrorAction SilentlyContinue)
    if($other.Count){throw ('An audio host is active: '+($other.ProcessName -join ', '))}
}
if($DeviceMode -eq 'Dummy'){
    $audioConfig="[audioconfig]`r`nmode=4`r`ndummy_srate=$SampleRate`r`ndummy_blocksize=$BlockSize"
} else {
    $audioConfig=Get-Content -LiteralPath $HardwareAudioConfig -Raw
    if($audioConfig -notmatch '(?im)^\[audioconfig\]\s*$' -or [regex]::Matches($audioConfig,'(?m)^\s*\[').Count -ne 1){throw 'Expected one [audioconfig] section.'}
}
$zipInfo=Get-Item -LiteralPath $Zip
$bundlePath=(Get-Item -LiteralPath $Bundle).FullName
$module=(Get-Item -LiteralPath (Join-Path $bundlePath 'Contents\x86_64-win\Shambika.vst3')).FullName
$zipDigest=(Get-FileHash -LiteralPath $zipInfo.FullName).Hash
if($zipDigest -ne $ExpectedZipSha256){throw 'Distributable ZIP hash mismatch.'}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive=[IO.Compression.ZipFile]::OpenRead($zipInfo.FullName)
try{
    $entry=@($archive.Entries | Where-Object {$_.FullName.Replace('\','/') -match '(?i)(^|/)Shambika\.vst3/Contents/x86_64-win/Shambika\.vst3$'})
    if($entry.Count -ne 1){throw 'Expected precisely one x64 module in distributable.'}
    $stream=$entry[0].Open()
    $algo=[Security.Cryptography.SHA256]::Create()
    try{ $archiveModuleHash=[BitConverter]::ToString($algo.ComputeHash($stream)).Replace('-','') }
    finally{$stream.Dispose();$algo.Dispose()}
} finally {$archive.Dispose()}
if((Get-FileHash -LiteralPath $module).Hash -ne $archiveModuleHash){throw 'Extracted DLL differs from ZIP entry.'}
$run=Join-Path $PSScriptRoot ('run-'+$BuildSha.Substring(0,8)+'-'+$DeviceMode+'-'+$Instances+'-'+[DateTime]::UtcNow.ToString('yyyyMMdd-HHmmssfff'))
$hostDir=Join-Path $run 'host'
New-Item -ItemType Directory -Path $hostDir | Out-Null
$ini=Join-Path $hostDir 'reaper.ini'
$log=Join-Path $run 'reaper-session.log'
$osLog=Join-Path $run 'loaded-modules.tsv'
$receipt=Join-Path $run 'result.json'
$manifest=Join-Path $run 'absolute-paths.txt'
$identity=[ordered]@{zip=$zipInfo.FullName;zip_sha256=$zipDigest;bundle=$bundlePath;module=$module;module_sha256=$archiveModuleHash;git_sha=$BuildSha;native_run=$NativeRun;instances=$Instances;mode=$DeviceMode;sample_rate=$SampleRate;block_size=$BlockSize;started_utc=[DateTime]::UtcNow.ToString('o');reaper_source=(Get-Item $ReaperExe).FullName;script_sha256=(Get-FileHash (Join-Path $PSScriptRoot 'release-session.lua')).Hash;status='running'}
function Save-Receipt {
    $identity | ConvertTo-Json | Set-Content -LiteralPath $receipt -Encoding UTF8
    @(Get-ChildItem -LiteralPath $run -Recurse -File -Force | ForEach-Object FullName; $PSCommandPath; (Join-Path $PSScriptRoot 'release-session.lua'); $manifest) | Sort-Object -Unique | Set-Content -LiteralPath $manifest -Encoding UTF8
}
function Check-Slot {
    if([datetimeoffset]::UtcNow -ge $LastPhaseStart){throw 'Reserved host time window has ended for new phases.'}
}
function Run-Phase([string]$phase,[string]$marker){
    Check-Slot
    $wrapper=Join-Path $run ($phase+'.lua')
    @("SESSION_PHASE='$phase'","dofile(assert(os.getenv('QA_SESSION_LUA')))") | Set-Content $wrapper -Encoding ASCII
    $argsList=@('-newinst','-nosplash','-ignoreerrors','-cfgfile',('"{0}"' -f $ini))
    if($phase -eq 'reopen'){$argsList+=('"{0}"' -f (Join-Path $run 'reaper-session.rpp'))} else {$argsList+='-new'}
    $argsList+=('"{0}"' -f $wrapper)
    $p=Start-Process -FilePath $exe -ArgumentList $argsList -WorkingDirectory $hostDir -PassThru
    $loaded=$false
    try{
        $clock=[Diagnostics.Stopwatch]::StartNew()
        while($clock.Elapsed.TotalSeconds -lt 145 -and [datetimeoffset]::UtcNow -lt $FinishBy){
            $p.Refresh()
            if($p.HasExited){throw "REAPER exited in $phase with $($p.ExitCode)"}
            $session=Get-Process -Id $p.Id -ErrorAction Stop
            $matches=@($session.Modules | Where-Object {$_.ModuleName -ieq 'Shambika.vst3'})
            foreach($m in $matches){
                if($m.FileName -ine $module){throw "Unexpected loaded Shambika: $($m.FileName)"}
                if(!$loaded){
                    $hash=(Get-FileHash -LiteralPath $m.FileName).Hash
                    if($hash -ne $archiveModuleHash){throw 'Loaded module file changed.'}
                    "$phase`t$($p.Id)`t$($m.FileName)`t$hash" | Add-Content $osLog
                    $loaded=$true
                }
            }
            if(Test-Path $log){
                $body=Get-Content -LiteralPath $log -Raw
                if($body -match '(?m)^\S+\s+FAIL '){throw "QA assertion failed in $phase. $log"}
                if($body.Contains($marker)){
                    if(!$loaded){throw "OS loader identity not established in $phase."}
                    return
                }
            }
            Start-Sleep -Milliseconds 500
        }
        throw "REAPER timeout in $phase (window $($p.MainWindowTitle))."
    } finally {
        $p.Refresh()
        if(!$p.HasExited){$p.Kill();$p.WaitForExit()}
        $p.Dispose()
    }
}
try{
    # A local reaper.ini beside the copied executable makes this installation portable.
    $src=Get-Item -LiteralPath $ReaperExe
    Get-ChildItem -LiteralPath $src.DirectoryName -Force | Where-Object {$_.Name -notmatch '^reaper.*\.ini$|^license|\.rk$'} | Copy-Item -Destination $hostDir -Recurse -Force
    $exe=(Get-Item (Join-Path $hostDir $src.Name)).FullName
    $identity.reaper_version=(Get-Item $exe).VersionInfo.FileVersion
    $identity.reaper_sha256=(Get-FileHash $exe).Hash
    $env:REAPER_TEST_ROOT=$run
    $env:QA_SESSION_LUA=Join-Path $PSScriptRoot 'release-session.lua'
    $env:QA_HOST_DIR=$hostDir
    $env:QA_INSTANCES=$Instances
    $env:QA_DEVICE_MODE=$DeviceMode
    $env:QA_OUTPUT_DEVICE=$OutputDevice
    $env:QA_SAMPLE_RATE=$SampleRate
    $env:QA_BLOCK_SIZE=$BlockSize
    $vstPath=(Get-Item $bundlePath).Parent.FullName
    $cfg=@('[REAPER]',"vstpath64=$vstPath","vstpath=$vstPath",'audiocfgopen=0','audiocloseinactive=0','audioclosestop=0','numrecent=0','newprojdo=0','verchk=0',$audioConfig)
    $cfg | Set-Content -LiteralPath $ini -Encoding ASCII
    if($ProgramCheck){
        Check-Slot
        $h=Get-Item -LiteralPath $ProgramCheck
        $identity.program_check_exe=$h.FullName
        $identity.program_check_sha256=(Get-FileHash $h.FullName).Hash
        $out=Join-Path $run 'program-check.stdout.txt'
        $err=Join-Path $run 'program-check.stderr.txt'
        $proc=Start-Process -FilePath $h.FullName -ArgumentList @(('"{0}"' -f $bundlePath),'--program-check') -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
        try{
            if(!$proc.WaitForExit(90000)){ $proc.Kill(); throw 'Program host timed out.' }
            $programText=Get-Content -LiteralPath $out -Raw
            foreach($proof in @('PASS: VST3 host selector loads exact factory identity and cutoff','PASS: VST3 raw program change preserves channel routing','PASS: VST3 same-block bank and program messages use the new bank','OK (0 failures)')){
                if(!$programText.Contains($proof)){throw "Missing host factory assertion ($proof): $out"}
            }
            if($proc.ExitCode -ne 0){throw "Exact-package --program-check failed: $out"}
        } finally { $proc.Dispose() }
    }
    Write-Output "QA run directory: $run"
    Save-Receipt
    if($Instances -eq 1){Run-Phase 'factory' 'PASS FACTORY'}
    Run-Phase 'create' 'PASS PHASE1'
    if(!(Test-Path -LiteralPath (Join-Path $run 'reaper-session.rpp'))){throw 'Project did not persist.'}
    Run-Phase 'reopen' 'PASS COMPLETE'
    $identity.status='passed'
} catch {
    $identity.status='failed'
    $identity.error=$_.Exception.Message
    throw
} finally {
    $identity.finished_utc=[DateTime]::UtcNow.ToString('o')
    Save-Receipt
    Write-Output "Receipt: $receipt"
    Write-Output "Absolute output manifest: $manifest"
}
