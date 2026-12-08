[CmdletBinding()]
param([Parameter(Mandatory)][string]$Package,[Parameter(Mandatory)][string]$ReaperExe,[Parameter(Mandatory)][string]$Evidence)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'ExactScannerPolicy.ps1')
if($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_OS -ne 'Windows'){throw 'Scanner preflight requires disposable Windows CI'}
$package=(Get-Item -LiteralPath $Package).FullName
$reaper=(Get-Item -LiteralPath $ReaperExe).FullName
$bundle=(Get-Item -LiteralPath (Join-Path $package 'Shambika.vst3')).FullName
$dll=(Get-Item -LiteralPath (Join-Path $bundle 'Contents\x86_64-win\Shambika.vst3')).FullName
$digest=(Get-FileHash -LiteralPath $dll).Hash.ToLowerInvariant()
if($digest -cne $env:MODULE_SHA){throw 'Wrong packaged VST3 module'}
$dir=(New-Item -ItemType Directory -Force -Path (Join-Path $Evidence 'scanner-only')).FullName
$hostDir=(New-Item -ItemType Directory -Force -Path (Join-Path $dir 'private-config')).FullName
$cache=Join-Path $hostDir 'reaper-vstplugins64.ini'
$ini=Join-Path $hostDir 'reaper.ini'
# The pre-existing REAPER cache identifies the stable Shambika class. This is
# a single-entry transplant, not a copy of the user's 4,901 unrelated plug-ins.
$row='Shambika.vst3=0022093D3182DD01,35863164{ABCDEF019182FAEB416B767353686231,Shambika (Phaos)!!!VSTi'
[IO.File]::WriteAllText($cache,("[vstcache]"+[Environment]::NewLine+$row+[Environment]::NewLine),[Text.Encoding]::GetEncoding(28591))
$only=(Get-Item -LiteralPath $bundle).Parent.FullName
$exactPathRows=@(Get-ExactScannerVstRows -VstDirectory $only)
(@('[REAPER]') + $exactPathRows + @('vst_scan=0','vstpath_root=0','audiocfgopen=0','audiocloseinactive=0','audioclosestop=0','numrecent=0','newprojdo=0','verchk=0','[audioconfig]','mode=4','dummy_srate=48000','dummy_blocksize=512'))|Set-Content -LiteralPath $ini -Encoding ASCII
$policyBefore=Assert-ExactScannerReaperIni -IniPath $ini -VstDirectory $only
# Regression: deliberately corrupt the ACTUAL emitted config. Preflight MUST reject it.
$originalText=[IO.File]::ReadAllText($ini)
$negative=@(
    @{name='system_root'; line="vstpath64=%COMMONPROGRAMFILES%\VST3;$only"},
    @{name='user_root'; line="vstpath64=%LOCALAPPDATA%\Programs\Common\VST3;$only"},
    @{name='extra_path'; line="vstpath64=$only;C:\SomeOtherVST3"}
)
$negativeResults=[ordered]@{}
foreach($n in $negative) {
    $bad=Join-Path $dir ("reject-"+$n.name+".ini")
    $changed=$originalText.Replace("vstpath64=$only",[string]$n.line)
    [IO.File]::WriteAllText($bad,$changed,[Text.Encoding]::ASCII)
    $rejected=$false
    try{Assert-ExactScannerReaperIni -IniPath $bad -VstDirectory $only | Out-Null}catch{$rejected=$true}
    if(!$rejected){throw "Scanner static policy false-negative: $($n.name)"}
    $negativeResults[$n.name]='rejected'
}
# Negative-control decoy: if REAPER scans the system VST3 folder despite
# isolated startup scanning being disabled, its name will pollute the index.
$systemVst=Join-Path $env:CommonProgramFiles 'VST3'
[void](New-Item -ItemType Directory -Force -Path $systemVst)
$decoy=Join-Path $systemVst 'ShambikaScannerDecoy.vst3'
if(Test-Path $decoy){throw 'Unexpected decoy already present'}
Copy-Item -LiteralPath $bundle -Destination $decoy -Recurse
$localVst=Join-Path $env:LOCALAPPDATA 'Programs\Common\VST3'
[void](New-Item -ItemType Directory -Force -Path $localVst)
$localDecoy=Join-Path $localVst 'ShambikaLocalScannerDecoy.vst3'
if(Test-Path -LiteralPath $localDecoy){throw 'Unexpected local decoy already present'}
Copy-Item -LiteralPath $bundle -Destination $localDecoy -Recurse
$script=Join-Path $dir 'scan-probe.lua'
@'
local r=reaper
local root=assert(os.getenv("QA_SCANNER_ROOT"))
local f=assert(io.open(root.."/fixture-status.txt","w"))
local t=r.InsertTrackAtIndex(0,true)
local track=r.GetTrack(0,0)
local fx=r.TrackFX_AddByName(track,"VST3i: Shambika",false,-1)
if fx<0 then fx=r.TrackFX_AddByName(track,"Shambika",false,-1) end
if fx<0 then f:write("FAIL: cannot instantiate cached Shambika")
else
  local ok,name=r.TrackFX_GetFXName(track,fx,"")
  f:write("PASS: index="..fx.." plugin="..tostring(name).." ok="..tostring(ok))
end
f:close()
'@ | Set-Content -LiteralPath $script -Encoding ASCII
$result=[ordered]@{status='started';build_sha=$env:BUILD_SHA;zip_sha256=$env:PACKAGE_SHA;module=$dll;module_sha256=$digest;reaper=$reaper;private_ini=$ini;private_cache=$cache;cache_seed=$row;decoy=$decoy;actual_profile_preflight=$policyBefore;negative_preflight_controls=$negativeResults;default_system_path=$systemVst;default_user_path=$localVst;system_decoy=$decoy;user_decoy=$localDecoy}
$p=$null
try{
  $env:QA_SCANNER_ROOT=$dir
  $argsList=@('-newinst','-nosplash','-ignoreerrors','-cfgfile',('"{0}"' -f $ini),'-new',('"{0}"' -f $script))
  # REAPER appends default VST3 macros at runtime even with explicit package-only
  # paths. Contain those expansions inside EMPTY disposable directories, for this
  # REAPER child and its scan subprocesses only. Preserve real OS defaults/decoys.
  $result.original_system_common=$env:CommonProgramFiles
  $result.original_system_local=$env:LOCALAPPDATA
  $privateCommon=(New-Item -ItemType Directory -Force -Path (Join-Path $hostDir 'private-common')).FullName
  $privateLocal=(New-Item -ItemType Directory -Force -Path (Join-Path $hostDir 'private-local')).FullName
  [void](New-Item -ItemType Directory -Force -Path (Join-Path $privateCommon 'VST3'))
  [void](New-Item -ItemType Directory -Force -Path (Join-Path $privateLocal 'Programs\Common\VST3'))
  $savedCommon=$env:CommonProgramFiles
  $savedLocal=$env:LOCALAPPDATA
  try{
    $env:CommonProgramFiles=$privateCommon
    $env:LOCALAPPDATA=$privateLocal
    $p=Start-Process -FilePath $reaper -ArgumentList $argsList -WorkingDirectory $hostDir -PassThru
  }finally{
    $env:CommonProgramFiles=$savedCommon
    $env:LOCALAPPDATA=$savedLocal
  }
  $result.child_private_common=$privateCommon
  $result.child_private_local=$privateLocal
  $result.pid=$p.Id
  $report=Join-Path $dir 'fixture-status.txt'
  $seenScan=@{}
  $t=[Diagnostics.Stopwatch]::StartNew()
  while($t.Elapsed.TotalSeconds -lt 65 -and !(Test-Path $report)){
    $runtimePaths=Assert-ContainedScannerRuntimeIni -IniPath $ini -VstDirectory $only -PrivateCommon $privateCommon -PrivateLocal $privateLocal
    foreach($c in @(Get-CimInstance Win32_Process -Filter "ParentProcessId=$($p.Id)" -ErrorAction SilentlyContinue)){
      if($c.CommandLine -and $c.CommandLine -match '-__vst_scan__'){
        $seenScan[[string]$c.CommandLine]=$true
        if(!$c.CommandLine.ToLowerInvariant().Contains($only.ToLowerInvariant())) {
          throw "REAPER reintroduced unwanted scanner child: $($c.CommandLine)"
        }
      }
    }
    $p.Refresh()
    if($p.HasExited){throw "REAPER exited $($p.ExitCode) before fixture"}
    Start-Sleep -Milliseconds 300
  }
  if(!(Test-Path $report)){throw "REAPER did not complete isolated scanner fixture; window=$($p.MainWindowTitle)"}
    $message=''
  for($retry=0;$retry -lt 40;$retry++){
    try {$message=[IO.File]::ReadAllText($report);if($message.EndsWith('true') -or $message.StartsWith('FAIL:')){break}}catch [System.IO.IOException] {}
    Start-Sleep -Milliseconds 125
  }
  if(!$message.StartsWith('PASS:')){throw "REAPER fixture: $message"}
  $result.fx=$message
  $result.observed_child_scan_commands=@($seenScan.Keys)
  $result.actual_profile_postflight=Assert-ContainedScannerRuntimeIni -IniPath $ini -VstDirectory $only -PrivateCommon $privateCommon -PrivateLocal $privateLocal
  $result.reaper_auto_default_macros_contained=$result.actual_profile_postflight.reaper_reintroduced_default_macros
  $loaded=@((Get-Process -Id $p.Id).Modules|Where-Object {$_.ModuleName -ieq 'Shambika.vst3'})
  if($loaded.Count -ne 1 -or $loaded[0].FileName -ine $dll){throw "Wrong mapped module: $($loaded|ForEach-Object FileName)"}
  if((Get-FileHash -LiteralPath $loaded[0].FileName).Hash -ine $env:MODULE_SHA){throw 'Mapped module checksum mismatch'}
  $result.loaded=$loaded[0].FileName
  $scanRows=@(Get-Content -LiteralPath $cache|Where-Object {$_ -match "\.vst3="})
  if($scanRows.Count -ne 1 -or $scanRows[0] -notmatch '^Shambika\.vst3=' -or $scanRows[0] -match 'Decoy'){throw "Non-isolated plug-in cache: $($scanRows.Count) rows"}
  $result.cache_rows_after=$scanRows.Count
  $result.cache_after_sha256=(Get-FileHash -LiteralPath $cache).Hash
  $result.vst_path_after=@(Get-Content $ini | Where-Object {$_ -match '^vstpath64=|^vst_scan='})
  $result.system_decoy_scanned=($scanRows|Select-String -Pattern 'ScannerDecoy' -Quiet)
  $result.user_decoy_scanned=($scanRows|Select-String -Pattern 'LocalScannerDecoy' -Quiet)
  if($result.system_decoy_scanned -or $result.user_decoy_scanned){throw 'Default VST3 paths reentered the disposable scan'}
  $result.status='passed'
}catch{
  $result.status='failed'
  $result.error=$_.Exception.Message
  throw
}finally{
  if($p){$p.Refresh();if(!$p.HasExited){$p.Kill();$p.WaitForExit()};$p.Dispose()}
  if(Test-Path -LiteralPath $cache){Copy-Item $cache (Join-Path $dir 'reaper-vstplugins64.ini') -Force}
  if(Test-Path -LiteralPath $ini){Copy-Item $ini (Join-Path $dir 'reaper.ini') -Force}
  $result|ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $dir 'result.json') -Encoding UTF8
}
$result | ConvertTo-Json -Depth 6
