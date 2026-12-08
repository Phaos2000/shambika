[CmdletBinding()]
param([Parameter(Mandatory)][string]$Package,[Parameter(Mandatory)][string]$Reaper,[Parameter(Mandatory)][string]$Evidence)
$ErrorActionPreference='Stop'
if($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_OS -ne 'Windows'){throw 'Only isolated Windows CI'}
Add-Type -Path (Join-Path $PSScriptRoot 'PackageGui.cs') -ReferencedAssemblies System.Drawing
Add-Type -Path (Join-Path $PSScriptRoot 'UiProbe.cs') -ReferencedAssemblies System.Drawing
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
[void][PackageGui]::SetProcessDPIAware()
$package=(Get-Item -LiteralPath $Package).FullName
$reaper=(Get-Item -LiteralPath $Reaper).FullName
$bundle=(Get-Item -LiteralPath (Join-Path $package 'Shambika.vst3')).FullName
$dll=(Get-Item -LiteralPath (Join-Path $bundle 'Contents\x86_64-win\Shambika.vst3')).FullName
if((Get-FileHash -LiteralPath $dll).Hash -ine $env:MODULE_SHA){throw 'Extracted frozen VST3 hash mismatch'}
$root=(New-Item -ItemType Directory -Force -Path (Join-Path $Evidence 'focused-ui')).FullName
$common=Join-Path $env:CommonProgramFiles 'VST3'
$installed=Join-Path $common 'Shambika.vst3'
if(Test-Path -LiteralPath $installed){throw 'Preexisting Shambika in disposable Windows VM'}
[void](New-Item -ItemType Directory -Force -Path $common)
Copy-Item -LiteralPath $bundle -Destination $installed -Recurse -ErrorAction Stop
$mappedDll=(Get-Item -LiteralPath (Join-Path $installed 'Contents\x86_64-win\Shambika.vst3')).FullName
if((Get-FileHash -LiteralPath $mappedDll).Hash -ine $env:MODULE_SHA){throw 'Installed disposable VST3 differs from frozen ZIP'}
$settingsDir=Join-Path ([Environment]::GetFolderPath('ApplicationData')) 'Shambika'
[void](New-Item -ItemType Directory -Force -Path $settingsDir)
$settings=Join-Path $settingsDir 'Shambika.settings'
$lua=Join-Path $root 'ui-snapshot.lua'
@'
local r=reaper
local root=assert(os.getenv("QA_UI_ROOT"))
r.InsertTrackAtIndex(0,true)
local track=r.GetTrack(0,0)
local fx=r.TrackFX_AddByName(track,"VST3i: Shambika",false,-1)
if fx<0 then fx=r.TrackFX_AddByName(track,"Shambika",false,-1) end
assert(fx>=0,"failed to instantiate VST3i Shambika")
r.TrackFX_Show(track,fx,3)
local ok,n=r.TrackFX_GetFXName(track,fx,"")
local ready=assert(io.open(root.."/ready.txt","w"))
ready:write(tostring(n)," fx=",tostring(fx)," ok=",tostring(ok));ready:close()
local last=""
local function snapshot(tag)
 local file=assert(io.open(root.."/snap-"..tag..".tsv","w"))
 for i=0,r.TrackFX_GetNumParams(track,fx)-1 do
  local good,name=r.TrackFX_GetParamName(track,fx,i,"")
  local value=r.TrackFX_GetParamNormalized(track,fx,i)
  file:write(i,"\t",good and name or "?","\t",string.format("%.9f",value),"\n")
 end
 file:close()
 local done=assert(io.open(root.."/done-"..tag,"w"));done:write("OK");done:close()
end
local function poll()
 local f=io.open(root.."/command.txt","r")
 if f then
  local raw=f:read("*a");f:close()
  if raw~="" and raw~=last then
   last=raw
   local tag,command=raw:match("^([^|]+)|([^\r\n]+)")
   if tag then
    if command:sub(1,4)=="SET:" then
     local name,v=command:sub(5):match("^(.-):([%d%.%-]+)$")
     assert(name and v,"bad SET command")
     local found=-1
     for i=0,r.TrackFX_GetNumParams(track,fx)-1 do
      local good,p=r.TrackFX_GetParamName(track,fx,i,"")
      if good and p==name then found=i;break end
     end
     assert(found>=0,"no host parameter "..tostring(name))
     assert(r.TrackFX_SetParamNormalized(track,fx,found,tonumber(v)),"could not set "..name)
    end
    snapshot(tag)
   end
  end
 end
 r.defer(poll)
end
poll()
'@ | Set-Content -LiteralPath $lua -Encoding ASCII
$cases=New-Object System.Collections.ArrayList
$summary=[ordered]@{status='STARTED';source=$env:BUILD_SHA;zip_sha256=$env:PACKAGE_SHA;module_sha256=$env:MODULE_SHA;installed_module=$mappedDll;package_module=$dll;cases=@();ci_only=$true}
function Snap([string]$where,[string]$tag,[string]$action='SNAP'){
  $done=Join-Path $where ('done-'+$tag)
  $file=Join-Path $where ('snap-'+$tag+'.tsv')
  [IO.File]::WriteAllText((Join-Path $where 'command.txt'),($tag+'|'+$action))
  $watch=[Diagnostics.Stopwatch]::StartNew()
  while(!(Test-Path -LiteralPath $done) -and $watch.Elapsed.TotalSeconds -lt 16){Start-Sleep -Milliseconds 100}
  if(!(Test-Path -LiteralPath $done)){throw 'No host parameter image for '+$tag}
  $lines=@(Get-Content -LiteralPath $file)
  if($lines.Count -lt 1200){throw ('Host parameter image incomplete: '+$lines.Count)}
  $map=@{}
  foreach($line in $lines){$items=$line.Split([char]9);if($items.Count -ne 3){throw 'Bad parameter TSV'};$map[$items[1]]=[double]::Parse($items[2],[Globalization.CultureInfo]::InvariantCulture)}
  return $map
}
function Delta($before,$after){
  $changed=@()
  foreach($key in $before.Keys){if($after.ContainsKey($key) -and [math]::Abs($after[$key]-$before[$key]) -gt .00001){$changed+= $key}}
  return @($changed|Sort-Object)
}
function Record([string]$case,[string]$theme,[string]$action,[string]$expected,[string[]]$changed,[string]$shot,[string]$status,[string]$detail){
  [void]$cases.Add([pscustomobject]@{case=$case;theme=$theme;scale='200% requested';format='VST3';module_sha256=$env:MODULE_SHA;action=$action;expected_parameter=$expected;observed_mutations=@($changed);screenshot=$shot;status=$status;detail=$detail})
  Write-Output ('RESULT '+$theme+' '+$case+' '+$status+' delta='+($changed -join ','))
}
function Capture([IntPtr]$h,[string]$path){[PackageGui]::Capture($h,$path);return $path}
function PixelClick([IntPtr]$h,[int]$x,[int]$y){[PackageGui]::Click($h,$x/640.0,$y/400.0)}
function PixelWheel([IntPtr]$h,[int]$x,[int]$y){[UiProbe]::Wheel($h,$x/640.0,$y/400.0,120)}
function Dismiss([IntPtr]$h){
  [PackageGui]::Key($h,27)
  Start-Sleep -Milliseconds 300
}
function PanelClick([IntPtr]$h,[string]$name){
  $rootElement=[System.Windows.Automation.AutomationElement]::FromHandle($h)
  $items=$rootElement.FindAll([System.Windows.Automation.TreeScope]::Descendants,[System.Windows.Automation.Condition]::TrueCondition)
  $matches=@()
  for($i=0;$i -lt $items.Count;$i++){
    $node=$items.Item($i)
    if($node.Current.Name -ieq $name -and $node.Current.ControlType.ProgrammaticName -like '*Button*'){$matches+=,$node}
  }
  if($matches.Count -ne 1){return $false}
  $area=$matches[0].Current.BoundingRectangle
  $coord=[UiProbe]::CenterAsClientFraction($h,$area.Left,$area.Top,$area.Width,$area.Height)
  [PackageGui]::Click($h,$coord[0],$coord[1])
  return $true
}
function DumpControls([IntPtr]$h,[string]$path){
  $rootElement=[System.Windows.Automation.AutomationElement]::FromHandle($h)
  $items=$rootElement.FindAll([System.Windows.Automation.TreeScope]::Descendants,[System.Windows.Automation.Condition]::TrueCondition)
  $all=@()
  for($i=0;$i -lt $items.Count;$i++){
    try{$e=$items.Item($i);$r=$e.Current.BoundingRectangle;if($e.Current.Name){$all+=,[pscustomobject]@{name=$e.Current.Name;role=$e.Current.ControlType.ProgrammaticName;x=$r.X;y=$r.Y;width=$r.Width;height=$r.Height;enabled=$e.Current.IsEnabled}}}catch{}
  }
  ConvertTo-Json -InputObject $all -Depth 5|Set-Content -LiteralPath $path -Encoding UTF8
}

foreach($theme in @('hardware','pixel')){
  $stage=(New-Item -ItemType Directory -Force -Path (Join-Path $root $theme)).FullName
  $p=$null
  try{
    $zoomProperty=if($theme -eq 'hardware'){'hardwareZoomQuarters'}else{'editorZoomHalves'}
    $zoomValue=if($theme -eq 'hardware'){'8'}else{'4'}
    $settingsText='<PROPERTIES><VALUE name="theme" val="{0}"/><VALUE name="{1}" val="{2}"/></PROPERTIES>' -f $theme,$zoomProperty,$zoomValue
    [IO.File]::WriteAllText($settings,$settingsText)
    $ini=Join-Path $stage 'reaper.ini'
    @('[REAPER]',"vstpath64=$common","vstpath=$common",'vst_scan=0','audiocfgopen=0','audiocloseinactive=0','numrecent=0','newprojdo=0','verchk=0','[audioconfig]','mode=4','dummy_srate=48000','dummy_blocksize=512') | Set-Content -LiteralPath $ini -Encoding ASCII
    $env:QA_UI_ROOT=$stage
    $args=@('-newinst','-nosplash','-ignoreerrors','-cfgfile',('"{0}"' -f $ini),'-new',('"{0}"' -f $lua))
    $p=Start-Process -FilePath $reaper -ArgumentList $args -PassThru
    $ready=Join-Path $stage 'ready.txt'
    $watch=[Diagnostics.Stopwatch]::StartNew()
    $hwnd=[IntPtr]::Zero
    while($watch.Elapsed.TotalSeconds -lt 65){
      $p.Refresh();if($p.HasExited){throw ('Host exited before editor '+$p.ExitCode)}
      $hwnd=[PackageGui]::FindEditor($p.Id)
      if($hwnd -ne [IntPtr]::Zero -and (Test-Path -LiteralPath $ready)){break}
      Start-Sleep -Milliseconds 240
    }
    if($hwnd -eq [IntPtr]::Zero -or !(Test-Path -LiteralPath $ready)){throw 'No rendered VST3 editor + Lua host receipt'}
    $modules=@((Get-Process -Id $p.Id).Modules|Where-Object ModuleName -ieq 'Shambika.vst3')
    if($modules.Count -ne 1 -or $modules[0].FileName -ine $mappedDll -or (Get-FileHash $modules[0].FileName).Hash -ine $env:MODULE_SHA){throw 'OS-mapped module is not exact frozen Shambika VST3'}
    $w=[UiProbe]::Width($hwnd);$h=[UiProbe]::Height($hwnd)
    $expectedW=if($theme -eq 'hardware'){2016}else{1280}
    $expectedH=if($theme -eq 'hardware'){1296}else{800}
    $real2x=$w -ge $expectedW -and $h -ge $expectedH
    [ordered]@{client_width=$w;client_height=$h;expected_width=$expectedW;expected_height=$expectedH;actual_200_percent=$real2x;os_mapped_module=$modules[0].FileName;actual_sha256=(Get-FileHash $modules[0].FileName).Hash;pid=$p.Id;host='REAPER 7.86 Dummy'}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $stage 'module-and-scale.json')
    DumpControls $hwnd (Join-Path $stage 'accessible-before.json')
    [PackageGui]::FocusEditor($hwnd)
    Start-Sleep -Milliseconds 500
    $base=Capture $hwnd (Join-Path $stage '01-base.png')
    $baseline=Snap $stage 'baseline'
    foreach($popup in @('options','extras')){
      Dismiss $hwnd
      $opened=$true
      if($theme -eq 'pixel'){
        if($popup -eq 'options'){PixelClick $hwnd 515 78}else{PixelClick $hwnd 558 78}
      }else{
        $opened=PanelClick $hwnd $popup
      }
      Start-Sleep -Milliseconds 550
      $shown=Capture $hwnd (Join-Path $stage ($popup+'-open.png'))
      DumpControls $hwnd (Join-Path $stage ($popup+'-accessible.json'))
      $openedFraction=[PackageGui]::Difference($base,$shown)
      $during=Snap $stage ($popup+'-during')
      # A blank background border is a true no-op. Interactive page headers
      # intentionally receive a click-through after modal dismissal.
      if($theme -eq 'pixel'){PixelClick $hwnd 10 390}else{[PackageGui]::Click($hwnd,.02,.98)}
      Start-Sleep -Milliseconds 600
      $after=Capture $hwnd (Join-Path $stage ($popup+'-after-outside.png'))
      $afterFraction=[PackageGui]::Difference($base,$after)
      $ending=Snap $stage ($popup+'-after')
      $changed=Delta $baseline $ending
      $pass=$real2x -and $opened -and $openedFraction -gt .018 -and $afterFraction -lt $openedFraction*.75 -and $changed.Count -eq 0
      $note='source popup: open_fraction='+$openedFraction+' return_fraction='+$afterFraction+' client='+$w+'x'+$h+' opened='+$opened+' actual2x='+$real2x
      Record ('U1-'+$popup) $theme ('open '+$popup+' then blank-background outside click') 'No unrelated host parameter edit or accidental click through' $changed $after $(if($pass){'PASS'}else{'OPEN'}) $note
      # Escape is an independently supported dismissal mechanism and also
      # resets input state for the next case when mouse dismissal is inconclusive.
      Dismiss $hwnd
    }
    if($theme -eq 'pixel'){
      Dismiss $hwnd
      PixelClick $hwnd 515 78
      Start-Sleep -Milliseconds 250
      PixelClick $hwnd 502 274  # OPTIONS row 7: COLOURS CHOOSE
      Start-Sleep -Milliseconds 500
      $colorOpen=Capture $hwnd (Join-Path $stage 'colours-open.png')
      $colDiff=[PackageGui]::Difference($base,$colorOpen)
      # COLOURS first and last active target buttons (DISPLAY, LED).
      PixelClick $hwnd 470 134
      Start-Sleep -Milliseconds 220
      $colorFirst=Capture $hwnd (Join-Path $stage 'colours-display.png')
      PixelClick $hwnd 540 134
      Start-Sleep -Milliseconds 220
      $colorLast=Capture $hwnd (Join-Path $stage 'colours-led.png')
      $colorSwitch=[PackageGui]::Difference($colorFirst,$colorLast)
      PixelClick $hwnd 10 390 # blank border, not interactive header
      Start-Sleep -Milliseconds 420
      $colorClose=Capture $hwnd (Join-Path $stage 'colours-dismiss.png')
      $colReturn=[PackageGui]::Difference($base,$colorClose)
      $colState=Snap $stage 'colours-ended'
      $colChanges=Delta $baseline $colState
      $colPass=$real2x -and $colDiff -gt .018 -and $colReturn -lt $colDiff*.75 -and $colorSwitch -gt .002 -and $colChanges.Count -eq 0
      Record 'U1-colours' $theme 'OPTIONS > COLOURS; first DISPLAY, last LED, blank-border outside click' 'No underlying host synth parameter mutation' $colChanges $colorClose $(if($colPass){'PASS'}else{'OPEN'}) ('initial_diff='+$colDiff+' first_last_diff='+$colorSwitch+' dismiss_diff='+$colReturn)
      Dismiss $hwnd
      PixelClick $hwnd 148 78
      Start-Sleep -Milliseconds 350
      [void](Capture $hwnd (Join-Path $stage 'synth-before-disabled.png'))
      # Configure and check disabled filter MODE under a six-voice native 4P filter.
      for($v=1;$v -le 6;$v++){[void](Snap $stage ('card-set-'+$v) ('SET:Voice '+$v+' Filter Card:0.333333333'))}
      $modeBefore=Snap $stage 'mode-before'
      PixelClick $hwnd 105 216
      PixelWheel $hwnd 105 216
      [PackageGui]::Click($hwnd,105/640.0,216/400.0)
      Start-Sleep -Milliseconds 115
      [PackageGui]::Click($hwnd,105/640.0,216/400.0)
      Start-Sleep -Milliseconds 320
      $modeAfter=Snap $stage 'mode-after'
      $modeChanged=Delta $modeBefore $modeAfter
      $modePass=$real2x -and $modeChanged.Count -eq 0 -and $modeBefore.ContainsKey('P1 Filter Mode')
      Record 'U2-disabled-filter-mode' $theme 'click/wheel/double-click 4P fixed FILTER MODE at x105 y216' 'P1 Filter Mode must remain unchanged, as must all host parameters' $modeChanged (Capture $hwnd (Join-Path $stage 'disabled-filter-mode.png')) $(if($modePass){'PASS'}else{'OPEN'}) 'P1 Filter Mode and all other host IDs in before/after images'
      # Exact rightmost SEQ2 knob from frozen pixel source (stepX(15)=611; rowY2+knobDy=288).
      Dismiss $hwnd
      PixelClick $hwnd 225 78
      Start-Sleep -Milliseconds 450
      [void](Capture $hwnd (Join-Path $stage 'seq-before-gesture.png'))
      [void](Snap $stage 'seq-prime' 'SET:P1 Seq 2 Step 16:0.5')
      $seqBefore=Snap $stage 'seq-before'
      PixelWheel $hwnd 611 288
      Start-Sleep -Milliseconds 360
      $seqAfter=Snap $stage 'seq-after'
      $seqChanged=Delta $seqBefore $seqAfter
      $seqPass=$real2x -and $seqChanged.Count -eq 1 -and $seqChanged[0] -ceq 'P1 Seq 2 Step 16'
      Record 'U2-pixel-seq2-16' $theme 'wheel x611 y288 on rightmost SEQ2 step16' 'P1 Seq 2 Step 16 only' $seqChanged (Capture $hwnd (Join-Path $stage 'seq2-last-control.png')) $(if($seqPass){'PASS'}else{'OPEN'}) 'All 1334 host IDs compared; neighbor controls must be unchanged'
      # MULTI rightmost voice6 part; expected x553, y186 from source grid.
      Dismiss $hwnd
      PixelClick $hwnd 264 78
      Start-Sleep -Milliseconds 450
      [void](Capture $hwnd (Join-Path $stage 'multi-before-gesture.png'))
      [void](Snap $stage 'multi-prime' 'SET:Voice 6 Part:0.333333333')
      $multiBefore=Snap $stage 'multi-before'
      PixelWheel $hwnd 553 186
      Start-Sleep -Milliseconds 360
      $multiAfter=Snap $stage 'multi-after'
      $multiChanged=Delta $multiBefore $multiAfter
      $multiPass=$real2x -and $multiChanged.Count -eq 1 -and $multiChanged[0] -ceq 'Voice 6 Part'
      Record 'U2-pixel-multi-voice6' $theme 'wheel x553 y186 MULTI VOICE6 PART' 'Voice 6 Part only' $multiChanged (Capture $hwnd (Join-Path $stage 'multi-rightmost.png')) $(if($multiPass){'PASS'}else{'OPEN'}) 'Last voice owner and all neighbor host IDs compared'
      # Disabled EXTRAS OWN OUTS: OWN button must not change rightmost output.
      [void](Snap $stage 'extra-off' 'SET:Extra own outs:0')
      $offBefore=Snap $stage 'extra-off-before'
      PixelClick $hwnd 614 157
      Start-Sleep -Milliseconds 300
      $offAfter=Snap $stage 'extra-off-after'
      $offChanged=Delta $offBefore $offAfter
      $offPass=$real2x -and $offChanged.Count -eq 0
      Record 'U2-disabled-own-output' $theme 'MULTI VOICE6 OWN button with OWN OUTS EXTRA off' 'Voice 6 Output unchanged; zero unrelated IDs' $offChanged (Capture $hwnd (Join-Path $stage 'disabled-own-output.png')) $(if($offPass){'PASS'}else{'OPEN'}) 'Source disabled gate: requires EXTRAS OWN OUTS'
      Record 'U3-long-list' $theme 'deep list wheel/keyboard/Escape' 'selection/dismissal state' @() '' 'OPEN' 'Not rerun by this focused P1 job; prior source-bound selector tests remain accepted'
    }else{
      Record 'U1-colours' $theme 'no distinct Panel COLOURS modal' 'Pixel-only popup' @() '' 'SKIPPED' 'Panel uses OPTIONS inline colour setup'
      Record 'U2-disabled-filter-mode' $theme 'native 4P filter mode' 'P1 Filter Mode' @() '' 'OPEN' 'Requires reliable enabled/disabled chip hit target from 2x accessibility snapshot'
      Record 'U2-panel-multi-rightmost' $theme 'rightmost MULTI control' 'Voice 6 Part' @() '' 'OPEN' 'Requires unambiguous target on native Panel control layout'
    }
  }catch{
    Record 'host-initialization' $theme 'startup, GUI, module verification' 'exact frozen module' @() '' 'OPEN' $_.Exception.Message
  }finally{
    if($p){$p.Refresh();if(!$p.HasExited){$p.Kill();$p.WaitForExit()};$p.Dispose()}
    ConvertTo-Json -InputObject @($cases) -Depth 7|Set-Content -LiteralPath (Join-Path $root 'cases.json') -Encoding UTF8
  }
}
$summary.cases=@($cases)
$summary.pass_count=@($cases|Where-Object status -eq PASS).Count
$summary.open_count=@($cases|Where-Object status -eq OPEN).Count
$summary.skipped_count=@($cases|Where-Object status -eq SKIPPED).Count
$summary.status=if($summary.open_count -eq 0){'PASS_TARGETED'}else{'OPEN_PARTIAL'}
$summary|ConvertTo-Json -Depth 8|Set-Content -LiteralPath (Join-Path $root 'result.json') -Encoding UTF8
Write-Output ('FINAL_UI='+$summary.status+' pass='+$summary.pass_count+' open='+$summary.open_count+' skipped='+$summary.skipped_count)
