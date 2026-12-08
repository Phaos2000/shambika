[CmdletBinding()]
param([Parameter(Mandatory)][string]$Package,[Parameter(Mandatory)][string]$ReaperExe,[Parameter(Mandatory)][string]$Evidence)
$ErrorActionPreference='Stop'
Set-StrictMode -Version 2
if($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_OS -ne 'Windows'){throw 'Only disposable Windows CI may plant system plug-in decoys'}
$package=(Get-Item -LiteralPath $Package).FullName
$reaper=(Get-Item -LiteralPath $ReaperExe).FullName
$bundle=(Get-Item -LiteralPath (Join-Path $package 'Shambika.vst3')).FullName
$dll=(Get-Item -LiteralPath (Join-Path $bundle 'Contents\x86_64-win\Shambika.vst3')).FullName
if((Get-FileHash -LiteralPath $dll).Hash -ine $env:MODULE_SHA){throw 'Wrong frozen module'}
$dir=(New-Item -ItemType Directory -Force -Path (Join-Path $Evidence 'scan-flags')).FullName
$probe=Join-Path $dir 'probe.lua'
@'
local r=reaper
local root=assert(os.getenv("QA_SCANNER_ROOT"))
local f=assert(io.open(root.."/plugin-status.txt","w"))
r.InsertTrackAtIndex(0,true)
local t=r.GetTrack(0,0)
local i=r.TrackFX_AddByName(t,"VST3i: Shambika",false,-1)
if i<0 then i=r.TrackFX_AddByName(t,"Shambika",false,-1) end
if i<0 then f:write("FAIL: not instantiated")
else local ok,name=r.TrackFX_GetFXName(t,i,"");f:write("PASS: "..tostring(name).." ok="..tostring(ok)) end
f:close()
'@ | Set-Content -LiteralPath $probe -Encoding ASCII
$summary=[ordered]@{status='started';source=$env:BUILD_SHA;module=$dll;module_sha256=$env:MODULE_SHA;reaper=$reaper;tests=@();decoys=@();baseline=$null}
function Invoke-Case([string]$name,[int]$flag,[string]$seed){
  $folder=(New-Item -ItemType Directory -Force -Path (Join-Path $dir $name)).FullName
  $cache=Join-Path $folder 'reaper-vstplugins64.ini'
  $ini=Join-Path $folder 'reaper.ini'
  if($seed){Copy-Item -LiteralPath $seed -Destination $cache -ErrorAction Stop}
  else{[IO.File]::WriteAllText($cache,("[vstcache]"+[Environment]::NewLine),[Text.Encoding]::GetEncoding(28591))}
  @('[REAPER]',"vstpath64=$package","vstpath=$package","vst_scan=$flag",'vstpath_root=0','audiocfgopen=0','numrecent=0','newprojdo=0','verchk=0','[audioconfig]','mode=4','dummy_srate=48000','dummy_blocksize=512')|Set-Content -LiteralPath $ini -Encoding ASCII
  $out=[ordered]@{name=$name;flag=$flag;seeded=[bool]$seed;ini=$ini;cache=$cache;status='started';scanner_children=@()}
  $p=$null
  try{
    $env:QA_SCANNER_ROOT=$folder
    $args=@('-newinst','-nosplash','-ignoreerrors','-cfgfile',('"{0}"' -f $ini),'-new',('"{0}"' -f $probe))
    $p=Start-Process -FilePath $reaper -ArgumentList $args -WorkingDirectory $folder -PassThru
    $out.host_pid=$p.Id
    $timer=[Diagnostics.Stopwatch]::StartNew()
    $report=Join-Path $folder 'plugin-status.txt'
    $scans=@{}
    while($timer.Elapsed.TotalSeconds -lt 55 -and !(Test-Path -LiteralPath $report)){
      foreach($c in @(Get-CimInstance Win32_Process -Filter "ParentProcessId=$($p.Id)" -ErrorAction SilentlyContinue)){
        if($c.CommandLine -match '-__vst_scan__'){$scans[[string]$c.CommandLine]=$true}
      }
      $p.Refresh()
      if($p.HasExited){break}
      Start-Sleep -Milliseconds 200
    }
    $out.scanner_children=@($scans.Keys)
    $out.lua_result='NO_RECEIPT'
    if(Test-Path -LiteralPath $report){
      for($retry=0;$retry -lt 45;$retry++){
        try{
          $t=[IO.File]::ReadAllText($report)
          if($t.EndsWith('true') -or $t.StartsWith('FAIL:')){$out.lua_result=$t;break}
        }catch [System.IO.IOException] {}
        Start-Sleep -Milliseconds 125
      }
    }
    if($out.lua_result.StartsWith('PASS:')){Start-Sleep -Milliseconds 300}
    $mods=@((Get-Process -Id $p.Id -ErrorAction SilentlyContinue).Modules|Where-Object ModuleName -ieq 'Shambika.vst3')
    $out.mapped=@($mods|ForEach-Object FileName)
    $out.exact_loaded=($mods.Count -eq 1 -and $mods[0].FileName -ieq $dll -and (Get-FileHash -LiteralPath $mods[0].FileName).Hash -ieq $env:MODULE_SHA)
    $rows=@(Get-Content -LiteralPath $cache|Where-Object {$_ -match '(?i)\.vst3='})
    $out.cache_external_count=$rows.Count
    $out.cache_external_rows=$rows
    $out.runtime_vstpath=@(Get-Content $ini|Where-Object {$_ -match '^vstpath64='})
    $out.status=if($out.lua_result.StartsWith('PASS:') -and $out.exact_loaded -and $rows.Count -eq 1 -and $rows[0] -match '^Shambika\.vst3=' -and (!$seed -or $out.scanner_children.Count -eq 0)){'PASS'}else{'FAIL'}
  }catch{$out.status='ERROR';$out.error=$_.Exception.Message}
  finally{
    if($p){
      $owned=@(Get-CimInstance Win32_Process -Filter "ParentProcessId=$($p.Id)" -ErrorAction SilentlyContinue|Where-Object {$_.CommandLine -match '-__vst_scan__' -and $_.ExecutablePath -ieq $reaper})
      $p.Refresh();if(!$p.HasExited){$p.Kill();$p.WaitForExit()};$p.Dispose()
      foreach($c in $owned){$fresh=Get-CimInstance Win32_Process -Filter "ProcessId=$($c.ProcessId)" -ErrorAction SilentlyContinue;if($fresh -and $fresh.ExecutablePath -ieq $reaper -and $fresh.CommandLine -match '-__vst_scan__'){$fresh|Invoke-CimMethod -MethodName Terminate -ErrorAction SilentlyContinue|Out-Null}}
    }
    $out|ConvertTo-Json -Depth 6|Set-Content -LiteralPath (Join-Path $folder 'result.json') -Encoding UTF8
  }
  return $out
}
try{
  $baseline=Invoke-Case 'baseline-cold' 0 ''
  $summary.baseline=$baseline
  if($baseline.status -ne 'PASS'){throw "Baseline exact-package test failed: $($baseline.status)"}
  $system=Join-Path $env:CommonProgramFiles 'VST3'
  $user=Join-Path $env:LOCALAPPDATA 'Programs\Common\VST3'
  [void](New-Item -ItemType Directory -Force -Path $system)
  [void](New-Item -ItemType Directory -Force -Path $user)
  $sysDecoy=Join-Path $system 'ShambikaSystemScannerDecoy.vst3'
  $usrDecoy=Join-Path $user 'ShambikaLocalScannerDecoy.vst3'
  foreach($target in @($sysDecoy,$usrDecoy)){
    if(Test-Path -LiteralPath $target){throw "Runner decoy already exists: $target"}
    Copy-Item -LiteralPath $bundle -Destination $target -Recurse -ErrorAction Stop
  }
  $summary.decoys=@($sysDecoy,$usrDecoy)
  foreach($flag in @(1,2,3,0)){$summary.tests+=,(Invoke-Case "decoys-flag-$flag" $flag $baseline.cache)}
  $pass=@($summary.tests|Where-Object status -eq 'PASS')
  $summary.qualifying_flags=@($pass|ForEach-Object flag)
  $summary.status=if($pass.Count){'PASS_SUPPORTED_FLAGS'}else{'FAIL_NO_SAFE_FLAG'}
}catch{$summary.status='ERROR_OR_BASELINE_FAILED';$summary.error=$_.Exception.Message}
finally{$summary|ConvertTo-Json -Depth 10|Set-Content -LiteralPath (Join-Path $dir 'result.json') -Encoding UTF8}
Write-Output ($summary|ConvertTo-Json -Depth 4)
if($summary.status -ne 'PASS_SUPPORTED_FLAGS'){exit 1}
