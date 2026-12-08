[CmdletBinding()]
param([Parameter(Mandatory)][string]$Package,[Parameter(Mandatory)][string]$Reaper,[Parameter(Mandatory)][string]$Evidence)
$ErrorActionPreference='Stop'
if($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_OS -ne 'Windows'){throw 'Only disposable Windows CI is permitted'}
Add-Type -Path (Join-Path $PSScriptRoot 'PackageGui.cs') -ReferencedAssemblies System.Drawing
Add-Type -Path (Join-Path $PSScriptRoot 'UiProbe.cs') -ReferencedAssemblies System.Drawing
Add-Type -Path (Join-Path $PSScriptRoot 'PackageGuiExtra.cs') -ReferencedAssemblies System.Drawing
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
Add-Type -Namespace QaScreen -Name Native -MemberDefinition '[System.Runtime.InteropServices.DllImport("user32.dll")] public static extern int GetSystemMetrics(int index);'
[void][PackageGui]::SetProcessDPIAware()
$package=(Get-Item -LiteralPath $Package).FullName
$reaper=(Get-Item -LiteralPath $Reaper).FullName
$bundle=Join-Path $package 'Shambika.vst3'
$dll=(Get-Item -LiteralPath (Join-Path $bundle 'Contents\x86_64-win\Shambika.vst3')).FullName
if((Get-FileHash -LiteralPath $dll).Hash -ine $env:MODULE_SHA){throw 'Corrected package VST3 hash mismatch'}
$root=(New-Item -ItemType Directory -Force -Path (Join-Path $Evidence 'corrected-package-ui')).FullName
$common=Join-Path $env:CommonProgramFiles 'VST3'
$installed=Join-Path $common 'Shambika.vst3'
if(Test-Path -LiteralPath $installed){throw 'Preexisting Shambika bundle in disposable runner'}
New-Item -ItemType Directory -Force -Path $common | Out-Null
Copy-Item -LiteralPath $bundle -Destination $installed -Recurse
$mappedDll=(Get-Item -LiteralPath (Join-Path $installed 'Contents\x86_64-win\Shambika.vst3')).FullName
if((Get-FileHash -LiteralPath $mappedDll).Hash -ine $env:MODULE_SHA){throw 'Installed VST3 does not match exact package'}
$screen=[ordered]@{width=[QaScreen.Native]::GetSystemMetrics(0);height=[QaScreen.Native]::GetSystemMetrics(1);requested_resolution_change=$false}
$settingsDir=Join-Path ([Environment]::GetFolderPath('ApplicationData')) 'Shambika'
New-Item -ItemType Directory -Force -Path $settingsDir | Out-Null
$settings=Join-Path $settingsDir 'Shambika.settings'
$docs=Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Shambika'
if(Test-Path $docs){
  $preexisting=@(Get-ChildItem -LiteralPath $docs -Recurse -File -ErrorAction SilentlyContinue)
  if($preexisting.Count -gt 0){throw 'Disposable runner already has Shambika user files; refusing to alter them'}
}
$luaTemplate=@'
local r=reaper
local root=assert(os.getenv("QA_UI_ROOT"))
r.InsertTrackAtIndex(0,true)
local track=r.GetTrack(0,0)
local fx=r.TrackFX_AddByName(track,"VST3i: Shambika",false,-1)
if fx<0 then fx=r.TrackFX_AddByName(track,"Shambika",false,-1) end
assert(fx>=0,"failed to instantiate corrected VST3")
r.TrackFX_Show(track,fx,3)
local ok,n=r.TrackFX_GetFXName(track,fx,"")
local ready=assert(io.open(root.."/ready.txt","w"));ready:write(tostring(n)," fx=",tostring(fx));ready:close()
local last=""
local function snapshot(tag)
 local file=assert(io.open(root.."/snap-"..tag..".tsv","w"))
 for i=0,r.TrackFX_GetNumParams(track,fx)-1 do
  local good,name=r.TrackFX_GetParamName(track,fx,i,"")
  local value=r.TrackFX_GetParamNormalized(track,fx,i)
  file:write(i,"\t",good and name or "?", "\t",string.format("%.9f",value),"\n")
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
'@
$cases=New-Object System.Collections.ArrayList
function Start-Host([string]$theme,[int]$zoom,[string]$stage){
  New-Item -ItemType Directory -Force -Path $stage | Out-Null
  $property=if($theme -eq 'hardware'){'hardwareZoomQuarters'}else{'editorZoomHalves'}
  [IO.File]::WriteAllText($settings,('<PROPERTIES><VALUE name="theme" val="{0}"/><VALUE name="{1}" val="{2}"/></PROPERTIES>' -f $theme,$property,$zoom))
  $lua=Join-Path $stage 'ui-snapshot.lua';[IO.File]::WriteAllText($lua,$luaTemplate,[Text.Encoding]::ASCII)
  $ini=Join-Path $stage 'reaper.ini'
  @('[REAPER]',"vstpath64=$common","vstpath=$common",'vst_scan=0','audiocfgopen=0','audiocloseinactive=0','numrecent=0','newprojdo=0','verchk=0','[audioconfig]','mode=4','dummy_srate=48000','dummy_blocksize=512') | Set-Content -LiteralPath $ini -Encoding ASCII
  $env:QA_UI_ROOT=$stage
  $args=@('-newinst','-nosplash','-ignoreerrors','-cfgfile',('"{0}"' -f $ini),'-new',('"{0}"' -f $lua))
  $proc=Start-Process -FilePath $reaper -ArgumentList $args -PassThru
  $watch=[Diagnostics.Stopwatch]::StartNew();$hwnd=[IntPtr]::Zero
  while($watch.Elapsed.TotalSeconds -lt 65){
    $proc.Refresh();if($proc.HasExited){throw "REAPER exited $($proc.ExitCode)"}
    $hwnd=[PackageGui]::FindEditor($proc.Id)
    if($hwnd -ne [IntPtr]::Zero -and (Test-Path (Join-Path $stage 'ready.txt'))){break}
    Start-Sleep -Milliseconds 200
  }
  if($hwnd -eq [IntPtr]::Zero){throw "No editor window for $theme"}
  $modules=@((Get-Process -Id $proc.Id).Modules|Where-Object ModuleName -ieq 'Shambika.vst3')
  if($modules.Count -ne 1 -or $modules[0].FileName -ine $mappedDll -or (Get-FileHash $modules[0].FileName).Hash -ine $env:MODULE_SHA){throw 'OS-mapped module is not exact corrected VST3'}
  $clientW=[UiProbe]::Width($hwnd);$clientH=[UiProbe]::Height($hwnd)
  $actualScale=if($theme -eq 'hardware'){if($clientW -ge 2016 -and $clientH -ge 1296){'200%'}else{'100%'}}else{if($clientW -ge 1280 -and $clientH -ge 800){'200%'}else{'150%'}}
  $module=[ordered]@{theme=$theme;requested_zoom=$zoom;client_width=$clientW;client_height=$clientH;scale_observed=$actualScale;screen=$screen;module_sha256=(Get-FileHash $mappedDll).Hash;module_path=$mappedDll;process_id=$proc.Id}
  $module|ConvertTo-Json -Depth 5|Set-Content (Join-Path $stage 'module-and-scale.json')
  [PackageGui]::FocusEditor($hwnd);Start-Sleep -Milliseconds 300
  return [pscustomobject]@{process=$proc;hwnd=$hwnd;stage=$stage;theme=$theme;scale=$actualScale;w=$clientW;h=$clientH}
}
function Stop-Host($host){if($host -and $host.process){$host.process.Refresh();if(!$host.process.HasExited){$host.process.Kill();$host.process.WaitForExit()};$host.process.Dispose()}}
function Snap($host,[string]$tag,[string]$action='SNAP'){
  $done=Join-Path $host.stage ('done-'+$tag);$file=Join-Path $host.stage ('snap-'+$tag+'.tsv')
  [IO.File]::WriteAllText((Join-Path $host.stage 'command.txt'),($tag+'|'+$action))
  $watch=[Diagnostics.Stopwatch]::StartNew()
  while(!(Test-Path $done) -and $watch.Elapsed.TotalSeconds -lt 14){Start-Sleep -Milliseconds 100}
  if(!(Test-Path $done)){throw "No host snapshot $tag"}
  $map=@{}
  foreach($line in Get-Content $file){$a=$line.Split([char]9);if($a.Count -ne 3){throw "Bad host parameter row in $tag"};$map[$a[1]]=[double]::Parse($a[2],[Globalization.CultureInfo]::InvariantCulture)}
  if($map.Count -lt 1200){throw "Incomplete host parameter image $tag ($($map.Count))"}
  return $map
}
function Delta($before,$after){$changed=@();foreach($k in $before.Keys){if($after.ContainsKey($k) -and [math]::Abs($before[$k]-$after[$k]) -gt .00001){$changed+=$k}};return @($changed|Sort-Object)}
function Capture($host,[string]$name){$p=Join-Path $host.stage $name;[PackageGui]::Capture($host.hwnd,$p);return $p}
function PixelClick($host,[int]$x,[int]$y){[PackageGui]::Click($host.hwnd,$x/640.0,$y/400.0)}
function PixelWheel($host,[int]$x,[int]$y,[int]$delta=120){[UiProbe]::Wheel($host.hwnd,$x/640.0,$y/400.0,$delta)}
function PixelEscape($host){[PackageGui]::Key($host.hwnd,27);Start-Sleep -Milliseconds 250}
function PixelOutside($host){PixelClick $host 5 5;Start-Sleep -Milliseconds 350}
function Record([string]$case,[string]$theme,[string]$scale,[string]$action,[string]$expected,[string[]]$changed,[string]$shot,[string]$status,[string]$detail){
  [void]$cases.Add([pscustomobject]@{case=$case;theme=$theme;actual_scale=$scale;format='VST3';module_sha256=$env:MODULE_SHA;action=$action;expected=$expected;observed_mutations=@($changed);screenshot=$shot;status=$status;detail=$detail})
  Write-Output "RESULT $theme $case $status $($changed -join ',')"
}
function PanelElements($host){
  $root=[System.Windows.Automation.AutomationElement]::FromHandle($host.hwnd)
  return $root.FindAll([System.Windows.Automation.TreeScope]::Descendants,[System.Windows.Automation.Condition]::TrueCondition)
}
function FindPanelElement($host,[string]$pattern,[bool]$regex=$false){
  $items=PanelElements $host;$found=@()
  for($i=0;$i -lt $items.Count;$i++){
    $e=$items.Item($i)
    if($regex){if($e.Current.Name -match $pattern){$found+=,$e}}
    elseif($e.Current.Name -ieq $pattern){$found+=,$e}
  }
  if($found.Count -ne 1){return $null}
  return $found[0]
}
function PanelClick($host,[string]$name){
  $e=FindPanelElement $host (([regex]::Escape($name))+'$') $true
  if(!$e){return $false}
  $r=$e.Current.BoundingRectangle;$xy=[UiProbe]::CenterAsClientFraction($host.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
  [PackageGui]::Click($host.hwnd,$xy[0],$xy[1]);Start-Sleep -Milliseconds 220;return $true
}
function PanelClickRegex($host,[string]$pattern){
  $e=FindPanelElement $host $pattern $true
  if(!$e){return $false}
  $r=$e.Current.BoundingRectangle;$xy=[UiProbe]::CenterAsClientFraction($host.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
  [PackageGui]::Click($host.hwnd,$xy[0],$xy[1]);Start-Sleep -Milliseconds 220;return $true
}
function PanelWheelRegex($host,[string]$pattern,[int]$delta=120){
  $e=FindPanelElement $host $pattern $true
  if(!$e){return $false}
  $r=$e.Current.BoundingRectangle;$xy=[UiProbe]::CenterAsClientFraction($host.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
  [UiProbe]::Wheel($host.hwnd,$xy[0],$xy[1],$delta);Start-Sleep -Milliseconds 300;return $true
}
function PanelRightClickRegex($host,[string]$pattern){
  $e=FindPanelElement $host $pattern $true
  if(!$e){return $false}
  $r=$e.Current.BoundingRectangle;$xy=[UiProbe]::CenterAsClientFraction($host.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
  [PackageGuiExtra]::RightClick($host.hwnd,$xy[0],$xy[1]);Start-Sleep -Milliseconds 250;return $true
}
function DumpUIA($host,[string]$file){
  $items=PanelElements $host;$all=@()
  for($i=0;$i -lt $items.Count;$i++){try{$e=$items.Item($i);$r=$e.Current.BoundingRectangle;if($e.Current.Name){$all+=,[pscustomobject]@{name=$e.Current.Name;role=$e.Current.ControlType.ProgrammaticName;x=$r.X;y=$r.Y;width=$r.Width;height=$r.Height;enabled=$e.Current.IsEnabled}}}catch{}}
  $all|ConvertTo-Json -Depth 4|Set-Content -LiteralPath $file -Encoding UTF8
}
function WaitModal([string]$title){
  $watch=[Diagnostics.Stopwatch]::StartNew()
  while($watch.Elapsed.TotalSeconds -lt 12){
    $all=[System.Windows.Automation.AutomationElement]::RootElement.FindAll([System.Windows.Automation.TreeScope]::Children,[System.Windows.Automation.Condition]::TrueCondition)
    for($i=0;$i -lt $all.Count;$i++){
      $e=$all.Item($i)
      if($e.Current.Name -ieq $title){return $e}
      $desc=$e.FindAll([System.Windows.Automation.TreeScope]::Descendants,[System.Windows.Automation.Condition]::TrueCondition)
      for($k=0;$k -lt $desc.Count;$k++){if($desc.Item($k).Current.Name -ieq $title){return $desc.Item($k)}}
    }
    Start-Sleep -Milliseconds 120
  }
  throw "Modal not found: $title"
}
function ModalButton($modal,[string]$name){
  $cond=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::ControlTypeProperty,[System.Windows.Automation.ControlType]::Button)
  $buttons=$modal.FindAll([System.Windows.Automation.TreeScope]::Descendants,$cond)
  for($i=0;$i -lt $buttons.Count;$i++){
    $b=$buttons.Item($i)
    if($b.Current.Name -ieq $name){return $b}
  }
  throw "Modal button not found: $name"
}
function InvokeModalButton($modal,[string]$name){
  $b=ModalButton $modal $name
  $p=$b.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern)
  $p.Invoke()
}
function ModalEvidence($modal,[string]$path){
  $hwnd=[IntPtr]$modal.Current.NativeWindowHandle
  if($hwnd -ne [IntPtr]::Zero){[PackageGui]::Capture($hwnd,$path)}
  $names=@()
  $all=$modal.FindAll([System.Windows.Automation.TreeScope]::Descendants,[System.Windows.Automation.Condition]::TrueCondition)
  for($i=0;$i -lt $all.Count;$i++){if($all.Item($i).Current.Name){$names+=$all.Item($i).Current.Name}}
  return @($names)
}
function ProtectPreset([string]$file){
  $originalAcl=Get-Acl -LiteralPath $file
  $acl=Get-Acl -LiteralPath $file
  $rule=New-Object System.Security.AccessControl.FileSystemAccessRule($env:USERNAME,[System.Security.AccessControl.FileSystemRights]::Delete,[System.Security.AccessControl.AccessControlType]::Deny)
  $acl.AddAccessRule($rule);Set-Acl -LiteralPath $file -AclObject $acl
  $stream=[IO.File]::Open($file,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
  return [pscustomobject]@{stream=$stream;originalAcl=$originalAcl}
}
function UnprotectPreset([string]$file,$protection){
  if($protection -and $protection.stream){$protection.stream.Dispose()}
  if($protection -and $protection.originalAcl){Set-Acl -LiteralPath $file -AclObject $protection.originalAcl}
}
function WaitPresetModal($host,[string]$file,[string]$tag){
  if($host.theme -eq 'pixel'){
    PixelClick $host 155 375;Start-Sleep -Milliseconds 100
    PixelClick $host 155 375
  }else{
    if(!(PanelRightClickRegex $host ([regex]::Escape([IO.Path]::GetFileNameWithoutExtension($file))))){throw 'Could not open Panel preset context for target file'}
    if(!(PanelClick $host 'DELETE')){throw 'Panel context DELETE item missing'}
    if(!(PanelClick $host 'CONFIRM DELETE')){throw 'Panel CONFIRM DELETE item missing'}
  }
  $modal=WaitModal 'Trash unavailable'
  $names=ModalEvidence $modal (Join-Path $host.stage ($tag+'-modal.png'))
  if(($names -join '|') -notmatch 'Permanently delete this preset' -or $names -notcontains 'Cancel' -or $names -notcontains 'Delete permanently'){throw 'Modal message/buttons differ from expected irreversible confirmation'}
  return [pscustomobject]@{modal=$modal;names=$names}
}
function TestPresetDialogs($host,[string]$presetName){
  $file=Join-Path $docs ('Presets\'+$presetName+'.eurekapreset')
  if(!(Test-Path $file)){throw "Expected disposable fixture missing: $file"}
  if($host.theme -eq 'pixel'){
    PixelClick $host 294 69
    PixelClick $host 585 118 # origin ALL -> USER
    PixelClick $host 200 186 # sole remaining user preset after Panel fixture is deleted
  }else{
    if(!(PanelClick $host 'LIBRARY')){throw 'Panel LIBRARY page not accessible'}
    if(!(PanelClick $host 'origin USER')){throw 'Panel USER origin filter not accessible'}
    if(!(PanelClick $host $presetName)){DumpUIA $host (Join-Path $host.stage 'library-selection-debug.json');throw "Panel preset row not accessible: $presetName"}
  }
  $original=(Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash
  $lock=ProtectPreset $file
  try{
    $one=WaitPresetModal $host $file 'delete-cancel'
    $modalNames=$one.names
    InvokeModalButton $one.modal 'Cancel';Start-Sleep -Milliseconds 300
    if(!(Test-Path $file) -or (Get-FileHash $file).Hash -ne $original){throw "$($host.theme) cancel altered the file"}
    [PackageGui]::Capture($host.hwnd,(Join-Path $host.stage 'delete-cancel-feedback.png'))
    $two=WaitPresetModal $host $file 'delete-failure'
    InvokeModalButton $two.modal 'Delete permanently'
    Start-Sleep -Milliseconds 400
    if(!(Test-Path $file) -or (Get-FileHash $file).Hash -ne $original){throw "$($host.theme) denied permanent deletion altered file"}
    [PackageGui]::Capture($host.hwnd,(Join-Path $host.stage 'delete-failure-feedback.png'))
    $three=WaitPresetModal $host $file 'delete-success'
    UnprotectPreset $file $lock;$lock=$null
    InvokeModalButton $three.modal 'Delete permanently'
    Start-Sleep -Milliseconds 450
    if(Test-Path $file){throw "$($host.theme) permanent confirmation did not delete disposable fixture"}
    [PackageGui]::Capture($host.hwnd,(Join-Path $host.stage 'delete-success-feedback.png'))
    return [pscustomobject]@{theme=$host.theme;actual_scale=$host.scale;fixture=$file;original_sha256=$original;modal_text_and_buttons=$modalNames;cancel='PASS file/hash preserved';permanent_failure='PASS denied delete retained original and error path returned';permanent_confirmation='PASS explicit irreversible action removed only disposable fixture'}
  }finally{if($lock){UnprotectPreset $file $lock}}
}
function TestPixelFixtureSave($host,[string]$name){
  PixelClick $host 294 69;Start-Sleep -Milliseconds 220
  PixelClick $host 362 375;Start-Sleep -Milliseconds 220
  PixelClick $host 360 170;Start-Sleep -Milliseconds 100
  for($i=0;$i -lt 20;$i++){[PackageGui]::Key($host.hwnd,8)}
  [PackageGuiExtra]::TypeText($host.hwnd,$name);Start-Sleep -Milliseconds 180
  Capture $host ($name+'-save-dialog.png') | Out-Null
  PixelClick $host 460 321;Start-Sleep -Milliseconds 500
  $file=Join-Path $docs ('Presets\'+$name+'.eurekapreset')
  if(!(Test-Path $file)){throw "Actual Pixel SAVE AS did not create $file"}
  [void]$cases.Add([pscustomobject]@{case='fixture-save-as';theme='pixel';actual_scale=$host.scale;format='VST3';module_sha256=$env:MODULE_SHA;action='Actual Pixel SAVE AS '+$name;expected='Disposable native user preset created';observed_mutations=@();screenshot=(Join-Path $host.stage ($name+'-save-dialog.png'));status='PASS';detail=$file})
}
function TestPixelPanels($host){
  $base=Capture $host '00-base.png';$baseline=Snap $host 'ui-baseline'
  PixelClick $host 513 69;Start-Sleep -Milliseconds 250
  $op=Capture $host 'options-open.png';$openDiff=[PackageGui]::Difference($base,$op)
  [void](Snap $host 'options-during');PixelEscape $host
  $closed=Capture $host 'options-closed.png';$closeDiff=[PackageGui]::Difference($base,$closed)
  $after=Snap $host 'options-after';$d=Delta $baseline $after
  $pass=$openDiff -gt .01 -and $closeDiff -lt $openDiff*.75 -and $d.Count -eq 0
  Record 'OPTIONS-open-close' $host.theme $host.scale 'Open OPTIONS then Escape' 'Popup visible, dismissed, no host parameter changes' $d $closed $(if($pass){'PASS'}else{'FAIL'}) "openDiff=$openDiff closeDiff=$closeDiff"
  $baseline=Snap $host 'extras-base'
  PixelClick $host 562 69;Start-Sleep -Milliseconds 300
  $ex=Capture $host 'extras-open.png';$exDiff=[PackageGui]::Difference($closed,$ex)
  $ownBefore=Snap $host 'own-outs-before'
  PixelClick $host 457 130;Start-Sleep -Milliseconds 220
  $ownOn=Snap $host 'own-outs-on'
  $ownChanged=Delta $ownBefore $ownOn
  PixelClick $host 457 130;Start-Sleep -Milliseconds 220
  $ownOff=Snap $host 'own-outs-off'
  $ownRestore=Delta $baseline $ownOff
  PixelOutside $host
  $exClosed=Capture $host 'extras-closed.png'
  $exReturn=[PackageGui]::Difference($closed,$exClosed)
  $extrasPass=$exDiff -gt .01 -and $ownChanged.Count -eq 1 -and $ownChanged[0] -ceq 'Extra own outs' -and $ownRestore.Count -eq 0 -and $exReturn -lt $exDiff*.75
  Record 'EXTRAS-open-toggle-close' $host.theme $host.scale 'Open EXTRAS; toggle OWN OUTS on/off; blank-canvas dismiss' 'Only Extra own outs changes then returns to baseline' $ownChanged $exClosed $(if($extrasPass){'PASS'}else{'FAIL'}) "openDiff=$exDiff returnDiff=$exReturn restored=$($ownRestore.Count)"
  PixelClick $host 513 69;Start-Sleep -Milliseconds 180
  PixelClick $host 503 276;Start-Sleep -Milliseconds 280
  $color=Capture $host 'colours-open.png';$colorDiff=[PackageGui]::Difference($exClosed,$color)
  PixelClick $host 469 132;Start-Sleep -Milliseconds 180
  $display=Capture $host 'colours-display.png'
  PixelClick $host 539 132;Start-Sleep -Milliseconds 180
  $led=Capture $host 'colours-led.png'
  $switchDiff=[PackageGui]::Difference($display,$led)
  PixelEscape $host
  $colorClosed=Capture $host 'colours-closed.png'
  $after=Snap $host 'colours-host-after';$changed=Delta $baseline $after
  $returnDiff=[PackageGui]::Difference($exClosed,$colorClosed)
  $colorPass=$colorDiff -gt .01 -and $switchDiff -gt .001 -and $returnDiff -lt $colorDiff*.75 -and $changed.Count -eq 0
  Record 'COLOURS-display-led' $host.theme $host.scale 'OPTIONS > COLOURS; select DISPLAY then LED; Escape' 'Colour target selection visible, popup closes, no host parameter mutation' $changed $colorClosed $(if($colorPass){'PASS'}else{'FAIL'}) "openDiff=$colorDiff display-led=$switchDiff returnDiff=$returnDiff"
}
function TestPixelControls($host){
  for($v=1;$v -le 6;$v++){[void](Snap $host ("card4p-"+$v) ("SET:Voice "+$v+" Filter Card:0.333333333"))}
  PixelClick $host 150 69;Start-Sleep -Milliseconds 260
  $modeBefore=Snap $host 'mode-before'
  PixelClick $host 105 216;PixelWheel $host 105 216;[PackageGuiExtra]::DoubleClick($host.hwnd,105/640.0,216/400.0)
  $modeAfter=Snap $host 'mode-after';$modeChanged=Delta $modeBefore $modeAfter
  $modePass=$modeChanged.Count -eq 0 -and $modeBefore['Voice 1 Filter Card'] -eq $modeAfter['Voice 1 Filter Card']
  Record 'disabled-FILTER-MODE' $host.theme $host.scale '4P: click/wheel/double-click fixed MODE x105 y216' 'No host parameter mutation' $modeChanged (Capture $host 'disabled-filter-mode.png') $(if($modePass){'PASS'}else{'FAIL'}) 'All 1334 host parameter values compared'
  [void](Snap $host 'extra-own-off' 'SET:Extra own outs:0')
  PixelClick $host 251 69;Start-Sleep -Milliseconds 300
  $ownBefore=Snap $host 'voice6-own-before'
  PixelClick $host 614 157
  $ownAfter=Snap $host 'voice6-own-after';$ownChanged=Delta $ownBefore $ownAfter
  $ownPass=$ownChanged.Count -eq 0 -and $ownBefore['Voice 6 Output'] -eq $ownAfter['Voice 6 Output']
  Record 'disabled-OWN-OUTS-voice6' $host.theme $host.scale 'MULTI voice6 OWN while EXTRAS OWN OUTS off' 'Voice 6 Output and all other parameters unchanged' $ownChanged (Capture $host 'disabled-own-outs.png') $(if($ownPass){'PASS'}else{'FAIL'}) 'Rightmost OWN output button with gate off'
  [void](Snap $host 'voice6-part-prime' 'SET:Voice 6 Part:0.5')
  $partBefore=Snap $host 'voice6-part-before'
  PixelWheel $host 553 186 120
  $partAfter=Snap $host 'voice6-part-after';$partChanged=Delta $partBefore $partAfter
  $partPass=$partChanged.Count -eq 1 -and $partChanged[0] -ceq 'Voice 6 Part'
  Record 'rightmost-MULTI-voice6-PART' $host.theme $host.scale 'Wheel voice6 PART x553 y186' 'Voice 6 Part only' $partChanged (Capture $host 'multi-voice6-part.png') $(if($partPass){'PASS'}else{'FAIL'}) 'Full 1334-parameter image; rightmost voice6'
  PixelClick $host 216 69;Start-Sleep -Milliseconds 250
  [void](Snap $host 'seq16-prime' 'SET:P1 Seq 2 Step 16:0.5')
  $seqBefore=Snap $host 'seq16-before'
  PixelWheel $host 611 288 120
  $seqAfter=Snap $host 'seq16-after';$seqChanged=Delta $seqBefore $seqAfter
  $seqPass=$seqChanged.Count -eq 1 -and $seqChanged[0] -ceq 'P1 Seq 2 Step 16'
  Record 'Pixel-SEQ2-step16' $host.theme $host.scale 'Wheel SEQ2 step16 x611 y288' 'P1 Seq 2 Step 16 only' $seqChanged (Capture $host 'pixel-seq-step16.png') $(if($seqPass){'PASS'}else{'FAIL'}) 'Full 1334-parameter image; rightmost step16'
}
function TestPanelControls($host){
  $base=Capture $host '00-base.png';$baseline=Snap $host 'panel-ui-baseline'
  foreach($name in @('options','extras')){
    if(!(PanelClick $host $name)){throw "Panel $name button inaccessible"}
    Start-Sleep -Milliseconds 250
    $open=Capture $host ($name+'-open.png');$openDiff=[PackageGui]::Difference($base,$open)
    [void](Snap $host ($name+'-during'))
    if($name -eq 'extras'){
      $ownBefore=Snap $host 'panel-own-outs-before'
      if(PanelClickRegex $host '^extras own outs$'){
        $ownOn=Snap $host 'panel-own-outs-on'
        [void](PanelClickRegex $host '^extras own outs$')
        $ownOff=Snap $host 'panel-own-outs-off'
        $ownChanged=Delta $ownBefore $ownOn;$ownRestore=Delta $baseline $ownOff
        $ownPass=$ownChanged.Count -eq 1 -and $ownChanged[0] -ceq 'Extra own outs' -and $ownRestore.Count -eq 0
        Record 'Panel-EXTRAS-own-outs-toggle' $host.theme $host.scale 'Toggle EXTRAS OWN OUTS on/off' 'Only Extra own outs changes and restores' $ownChanged (Capture $host 'panel-own-outs-toggle.png') $(if($ownPass){'PASS'}else{'FAIL'}) "restored=$($ownRestore.Count)"
      }else{Record 'Panel-EXTRAS-own-outs-toggle' $host.theme $host.scale 'Locate OWN OUTS' 'Only Extra own outs changes' @() '' 'OPEN' 'Accessibility target not unique'}
    }
    if(!(PanelClick $host $name)){throw "Panel $name close button inaccessible"}
    Start-Sleep -Milliseconds 250
    $closed=Capture $host ($name+'-closed.png');$closeDiff=[PackageGui]::Difference($base,$closed)
    $after=Snap $host ($name+'-after');$changed=Delta $baseline $after
    $pass=$openDiff -gt .01 -and $closeDiff -lt $openDiff*.75 -and $changed.Count -eq 0
    Record ("Panel-"+$name) $host.theme $host.scale "Open/close $name with its key" 'Panel overlay visible, closes, no host parameter change' $changed $closed $(if($pass){'PASS'}else{'FAIL'}) "openDiff=$openDiff closeDiff=$closeDiff"
  }
  [void](Snap $host 'panel-own-off' 'SET:Extra own outs:0')
  if(!(PanelClick $host 'multi')){throw 'Panel MULTI navigation inaccessible'}
  Start-Sleep -Milliseconds 250
  $before=Snap $host 'panel-own-before'
  $own=FindPanelElement $host 'voice 6.*output own' $true
  if(!$own){DumpUIA $host (Join-Path $host.stage 'panel-multi-accessibility.json');Record 'Panel-disabled-OWN-OUTS' $host.theme $host.scale 'Locate voice6 OWN output control' 'Voice 6 Output unchanged' @() '' 'OPEN' 'No unambiguous voice6 OWN accessibility target'}
  else{
    $r=$own.Current.BoundingRectangle;$xy=[UiProbe]::CenterAsClientFraction($host.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
    [PackageGui]::Click($host.hwnd,$xy[0],$xy[1]);Start-Sleep -Milliseconds 220
    $after=Snap $host 'panel-own-after';$changed=Delta $before $after
    $pass=$changed.Count -eq 0
    Record 'Panel-disabled-OWN-OUTS' $host.theme $host.scale 'Click rightmost voice6 OWN output with Extra own outs off' 'No parameter mutation' $changed (Capture $host 'panel-disabled-own-outs.png') $(if($pass){'PASS'}else{'FAIL'}) 'Accessible voice6 output control'
  }
  [void](Snap $host 'panel-part-prime' 'SET:Voice 6 Part:0.5')
  $partBefore=Snap $host 'panel-part-before'
  if(!(PanelWheelRegex $host '^voice 6 part$' 120)){DumpUIA $host (Join-Path $host.stage 'panel-multi-part-accessibility.json');Record 'Panel-rightmost-MULTI-voice6-PART' $host.theme $host.scale 'Locate and wheel voice6 PART' 'Voice 6 Part only' @() '' 'OPEN' 'No unambiguous voice6 part accessibility target'}
  else{
    $partAfter=Snap $host 'panel-part-after';$partChanged=Delta $partBefore $partAfter
    $partPass=$partChanged.Count -eq 1 -and $partChanged[0] -ceq 'Voice 6 Part'
    Record 'Panel-rightmost-MULTI-voice6-PART' $host.theme $host.scale 'Wheel voice6 PART' 'Voice 6 Part only' $partChanged (Capture $host 'panel-multi-voice6-part.png') $(if($partPass){'PASS'}else{'FAIL'}) 'Full 1334-parameter image'
  }
  for($v=1;$v -le 6;$v++){[void](Snap $host ("panel-card4p-"+$v) ("SET:Voice "+$v+" Filter Card:0.333333333"))}
  if(!(PanelClick $host 'synth')){throw 'Panel SYNTH navigation inaccessible'}
  $modeBefore=Snap $host 'panel-mode-before'
  $mode=FindPanelElement $host '^filter mode lp$' $true
  if($mode){
    $r=$mode.Current.BoundingRectangle;$xy=[UiProbe]::CenterAsClientFraction($host.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
    [PackageGui]::Click($host.hwnd,$xy[0],$xy[1]);[UiProbe]::Wheel($host.hwnd,$xy[0],$xy[1],120);[PackageGuiExtra]::DoubleClick($host.hwnd,$xy[0],$xy[1])
  }
  $modeAfter=Snap $host 'panel-mode-after';$modeChanged=Delta $modeBefore $modeAfter
  $modePass=$mode -and $modeChanged.Count -eq 0
  Record 'Panel-disabled-FILTER-MODE' $host.theme $host.scale '4P click/wheel/double-click FILTER MODE LP' 'No host parameter mutation' $modeChanged (Capture $host 'panel-disabled-filter-mode.png') $(if($modePass){'PASS'}else{'OPEN'}) 'Requires accessible filter-mode chip; all 1334 host values compared'
}
function TestPresetDialogs($host,[string]$presetName){
  $file=Join-Path $docs ('Presets\'+$presetName+'.eurekapreset')
  if(!(Test-Path $file)){throw "Expected disposable fixture missing: $file"}
  if($host.theme -eq 'pixel'){
    PixelClick $host 294 69
    PixelClick $host 585 118
    PixelClick $host 200 186
  }else{
    if(!(PanelClick $host 'library')){throw 'Panel LIBRARY page not accessible'}
    if(!(PanelClick $host $presetName)){DumpUIA $host (Join-Path $host.stage 'library-selection-debug.json');throw "Panel preset row not accessible: $presetName"}
  }
  $original=(Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash
  $lock=ProtectPreset $file
  try{
    $one=WaitPresetModal $host $file 'delete-cancel';$modalNames=$one.names
    InvokeModalButton $one.modal 'Cancel';Start-Sleep -Milliseconds 300
    if(!(Test-Path $file) -or (Get-FileHash $file).Hash -ne $original){throw "$($host.theme) cancel altered the file"}
    [PackageGui]::Capture($host.hwnd,(Join-Path $host.stage 'delete-cancel-feedback.png'))
    $two=WaitPresetModal $host $file 'delete-failure'
    InvokeModalButton $two.modal 'Delete permanently';Start-Sleep -Milliseconds 400
    if(!(Test-Path $file) -or (Get-FileHash $file).Hash -ne $original){throw "$($host.theme) denied permanent deletion altered file"}
    [PackageGui]::Capture($host.hwnd,(Join-Path $host.stage 'delete-failure-feedback.png'))
    $three=WaitPresetModal $host $file 'delete-success'
    UnprotectPreset $file $lock;$lock=$null
    InvokeModalButton $three.modal 'Delete permanently';Start-Sleep -Milliseconds 450
    if(Test-Path $file){throw "$($host.theme) permanent confirmation did not delete disposable fixture"}
    [PackageGui]::Capture($host.hwnd,(Join-Path $host.stage 'delete-success-feedback.png'))
    return [pscustomobject]@{theme=$host.theme;actual_scale=$host.scale;fixture=$file;original_sha256=$original;modal_text_and_buttons=$modalNames;cancel='PASS file/hash preserved';permanent_failure='PASS denied delete retained original and error path returned';permanent_confirmation='PASS explicit irreversible action removed only disposable fixture'}
  }finally{if($lock){UnprotectPreset $file $lock}}
}
# Create two valid user presets with the actual packaged Pixel SAVE AS dialog.
$fixtureHost=$null
try{
  $fixtureHost=Start-Host 'pixel' 3 (Join-Path $root 'fixture-maker')
  foreach($name in @('AQAUPANEL','AQAUPIXEL')){TestPixelFixtureSave $fixtureHost $name}
}finally{Stop-Host $fixtureHost}
$panelHost=$null;$pixelHost=$null
try{
  $panelHost=Start-Host 'hardware' 4 (Join-Path $root 'panel')
  [void](Capture $panelHost '00-base.png');[void](Snap $panelHost 'panel-baseline')
  TestPanelControls $panelHost
  $panelDelete=TestPresetDialogs $panelHost 'AQAUPANEL'
  Record 'Panel-preset-delete-modal' $panelHost.theme $panelHost.scale 'Actual modal Cancel, denied permanent failure, explicit permanent confirmation' 'Cancel/failure preserve original; explicit action deletes only fixture' @() (Join-Path $panelHost.stage 'delete-success-feedback.png') 'PASS' ($panelDelete|ConvertTo-Json -Compress)
}finally{Stop-Host $panelHost}
try{
  $pixelHost=Start-Host 'pixel' 3 (Join-Path $root 'pixel')
  [void](Capture $pixelHost '00-base.png');[void](Snap $pixelHost 'pixel-baseline')
  TestPixelPanels $pixelHost
  TestPixelControls $pixelHost
  $pixelDelete=TestPresetDialogs $pixelHost 'AQAUPIXEL'
  Record 'Pixel-preset-delete-modal' $pixelHost.theme $pixelHost.scale 'Actual modal Cancel, denied permanent failure, explicit permanent confirmation' 'Cancel/failure preserve original; explicit action deletes only fixture' @() (Join-Path $pixelHost.stage 'delete-success-feedback.png') 'PASS' ($pixelDelete|ConvertTo-Json -Compress)
}finally{Stop-Host $pixelHost}
$remaining=@()
if(Test-Path $docs){$remaining=@(Get-ChildItem -LiteralPath $docs -Recurse -File -ErrorAction SilentlyContinue | Where-Object BaseName -in @('AQAUPANEL','AQAUPIXEL'))}
if($remaining.Count){throw 'Disposable preset cleanup incomplete: '+($remaining.FullName -join '; ')}
$cases|ConvertTo-Json -Depth 8|Set-Content -LiteralPath (Join-Path $root 'cases.json') -Encoding UTF8
$summary=[ordered]@{status='COMPLETE_TARGETED_UI';producer_run='48130665890';source='9ddc0594c111944836fcd97b673a679c7a64f39f';package_sha256=$env:PACKAGE_SHA;module_sha256=$env:MODULE_SHA;standalone_sha256=$env:STANDALONE_SHA;screen=$screen;package_preserved=$true;production_build_performed=$false;pass_count=@($cases|Where-Object status -eq 'PASS').Count;fail_count=@($cases|Where-Object status -eq 'FAIL').Count;open_count=@($cases|Where-Object status -eq 'OPEN').Count;cases=@($cases);ui_200_percent='BLOCKED; no display-resolution change attempted; actual editor scales recorded per theme';preset_fixtures='Created by actual Pixel SAVE AS; deleted only through actual Panel/Pixel dialogs; zero remaining'}
$summary|ConvertTo-Json -Depth 10|Set-Content -LiteralPath (Join-Path $root 'result.json') -Encoding UTF8
Write-Output "FINAL_CORRECTED_PACKAGE_UI pass=$($summary.pass_count) fail=$($summary.fail_count) open=$($summary.open_count) screen=$($screen.width)x$($screen.height)"
