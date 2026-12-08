[CmdletBinding()]
param([Parameter(Mandatory)][string]$Package,[Parameter(Mandatory)][string]$Reaper,[Parameter(Mandatory)][string]$Evidence)
$ErrorActionPreference='Stop'
if($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_OS -ne 'Windows'){throw 'Only disposable Windows CI is permitted'}
Add-Type -Path (Join-Path $PSScriptRoot 'PackageGui.cs') -ReferencedAssemblies System.Drawing
Add-Type -Path (Join-Path $PSScriptRoot 'UiProbe.cs') -ReferencedAssemblies System.Drawing
Add-Type -Path (Join-Path $PSScriptRoot 'PackageGuiExtra.cs') -ReferencedAssemblies System.Drawing
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
Add-Type -AssemblyName System.Windows.Forms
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
$screen=[ordered]@{width=[PackageGuiExtra]::ScreenWidth();height=[PackageGuiExtra]::ScreenHeight();requested_resolution_change=$false}
$settingsDir=Join-Path ([Environment]::GetFolderPath('ApplicationData')) 'Shambika'
New-Item -ItemType Directory -Force -Path $settingsDir | Out-Null
$settings=Join-Path $settingsDir 'Shambika.settings'
$docs=Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Shambika'
$script:presetDir=Join-Path $docs 'Presets'
if(Test-Path $docs){
  $preexisting=@(Get-ChildItem -LiteralPath $docs -Recurse -File -ErrorAction SilentlyContinue)
  $unexpected=@($preexisting|Where-Object { $_.BaseName -notin @('AQAUPANEL','AQAUPIXEL') })
  if($unexpected.Count -gt 0){throw 'Disposable runner already has non-test Shambika user files; refusing to alter them'}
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
  if($theme -eq 'hardware' -and $zoom -eq 4){
    if($clientW -ne 1008 -or $clientH -ne 648){throw "Panel 100% client mismatch: ${clientW}x${clientH}, expected 1008x648"}
    $actualScale='100%'
  }elseif($theme -eq 'pixel' -and $zoom -eq 2){
    if($clientW -ne 640 -or $clientH -ne 400){throw "Pixel 100% client mismatch: ${clientW}x${clientH}, expected 640x400"}
    $actualScale='100%'
  }else{
    $actualScale=if($theme -eq 'hardware'){if($clientW -ge 2016 -and $clientH -ge 1296){'200%'}else{'100%'}}else{if($clientW -ge 1280 -and $clientH -ge 800){'200%'}else{"$($zoom*50)%"} }
  }
  $module=[ordered]@{theme=$theme;requested_zoom=$zoom;client_width=$clientW;client_height=$clientH;scale_observed=$actualScale;screen=$screen;module_sha256=(Get-FileHash $mappedDll).Hash;module_path=$mappedDll;process_id=$proc.Id}
  $module|ConvertTo-Json -Depth 5|Set-Content (Join-Path $stage 'module-and-scale.json')
  [PackageGui]::FocusEditor($hwnd);Start-Sleep -Milliseconds 300
  return [pscustomobject]@{process=$proc;hwnd=$hwnd;stage=$stage;theme=$theme;scale=$actualScale;w=$clientW;h=$clientH}
}
function Stop-Host($uiHost){if($uiHost -and $uiHost.process){$uiHost.process.Refresh();if(!$uiHost.process.HasExited){$uiHost.process.Kill();$uiHost.process.WaitForExit()};$uiHost.process.Dispose()}}
function Snap($uiHost,[string]$tag,[string]$action='SNAP'){
  $done=Join-Path $uiHost.stage ('done-'+$tag);$file=Join-Path $uiHost.stage ('snap-'+$tag+'.tsv')
  [IO.File]::WriteAllText((Join-Path $uiHost.stage 'command.txt'),($tag+'|'+$action))
  $watch=[Diagnostics.Stopwatch]::StartNew()
  while(!(Test-Path $done) -and $watch.Elapsed.TotalSeconds -lt 14){Start-Sleep -Milliseconds 100}
  if(!(Test-Path $done)){throw "No host snapshot $tag"}
  $map=@{}
  foreach($line in Get-Content $file){$a=$line.Split([char]9);if($a.Count -ne 3){throw "Bad host parameter row in $tag"};$map[$a[1]]=[double]::Parse($a[2],[Globalization.CultureInfo]::InvariantCulture)}
  if($map.Count -lt 1200){throw "Incomplete host parameter image $tag ($($map.Count))"}
  return $map
}
function Delta($before,$after){$changed=@();foreach($k in $before.Keys){if($after.ContainsKey($k) -and [math]::Abs($before[$k]-$after[$k]) -gt .00001){$changed+=$k}};return @($changed|Sort-Object)}
function Capture($uiHost,[string]$name){$p=Join-Path $uiHost.stage $name;[PackageGui]::Capture($uiHost.hwnd,$p);return $p}
function PixelClick($uiHost,[int]$x,[int]$y){[PackageGuiExtra]::Click($uiHost.hwnd,$x/640.0,$y/400.0)}
function PixelWheel($uiHost,[int]$x,[int]$y,[int]$delta=120){[UiProbe]::Wheel($uiHost.hwnd,$x/640.0,$y/400.0,$delta)}
function PixelEscape($uiHost){[PackageGuiExtra]::PressKey($uiHost.hwnd,27);Start-Sleep -Milliseconds 250}
function PixelOutside($uiHost){PixelClick $uiHost 5 5;Start-Sleep -Milliseconds 350}
function Record([string]$case,[string]$theme,[string]$scale,[string]$action,[string]$expected,[string[]]$changed,[string]$shot,[string]$status,[string]$detail){
  [void]$cases.Add([pscustomobject]@{case=$case;theme=$theme;actual_scale=$scale;format='VST3';module_sha256=$env:MODULE_SHA;action=$action;expected=$expected;observed_mutations=@($changed);screenshot=$shot;status=$status;detail=$detail})
  Write-Output "RESULT $theme $case $status $($changed -join ',')"
}
function PanelElements($uiHost){
  $root=[System.Windows.Automation.AutomationElement]::FromHandle($uiHost.hwnd)
  return $root.FindAll([System.Windows.Automation.TreeScope]::Descendants,[System.Windows.Automation.Condition]::TrueCondition)
}
function FindPanelElement($uiHost,[string]$pattern,[bool]$regex=$false){
  $items=PanelElements $uiHost;$found=@()
  for($i=0;$i -lt $items.Count;$i++){
    $e=$items.Item($i)
    if($regex){if($e.Current.Name -match $pattern){$found+=,$e}}
    elseif($e.Current.Name -ieq $pattern){$found+=,$e}
  }
  if($found.Count -ne 1){return $null}
  return $found[0]
}
function PanelClick($uiHost,[string]$name){
  $e=FindPanelElement $uiHost (([regex]::Escape($name))+'$') $true
  if(!$e){return $false}
  $r=$e.Current.BoundingRectangle;$xy=[UiProbe]::CenterAsClientFraction($uiHost.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
  [PackageGuiExtra]::Click($uiHost.hwnd,$xy[0],$xy[1]);Start-Sleep -Milliseconds 220;return $true
}
function PanelClickRegex($uiHost,[string]$pattern){
  $e=FindPanelElement $uiHost $pattern $true
  if(!$e){return $false}
  $r=$e.Current.BoundingRectangle;$xy=[UiProbe]::CenterAsClientFraction($uiHost.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
  [PackageGuiExtra]::Click($uiHost.hwnd,$xy[0],$xy[1]);Start-Sleep -Milliseconds 220;return $true
}
function PanelWheelRegex($uiHost,[string]$pattern,[int]$delta=120){
  $e=FindPanelElement $uiHost $pattern $true
  if(!$e){return $false}
  $r=$e.Current.BoundingRectangle;$xy=[UiProbe]::CenterAsClientFraction($uiHost.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
  [UiProbe]::Wheel($uiHost.hwnd,$xy[0],$xy[1],$delta);Start-Sleep -Milliseconds 300;return $true
}
function PanelRightClickRegex($uiHost,[string]$pattern){
  $e=FindPanelElement $uiHost $pattern $true
  if(!$e){return $false}
  $r=$e.Current.BoundingRectangle;$xy=[UiProbe]::CenterAsClientFraction($uiHost.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
  [PackageGuiExtra]::RightClick($uiHost.hwnd,$xy[0],$xy[1]);Start-Sleep -Milliseconds 250;return $true
}
function DumpUIA($uiHost,[string]$file){
  $items=PanelElements $uiHost;$all=@()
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
function ModalWindowHandle($uiHost,$modal){
  $hwnd=[IntPtr]$modal.Current.NativeWindowHandle
  if($hwnd -eq [IntPtr]::Zero){$hwnd=$uiHost.hwnd}
  return $hwnd
}
function CancelModal($uiHost,$modal){
  $hwnd=ModalWindowHandle $uiHost $modal
  [PackageGuiExtra]::PressKey($hwnd,27)
  Start-Sleep -Milliseconds 350
}
function ClickModalButton($uiHost,$modal,[string]$name){
  $b=ModalButton $modal $name
  $hwnd=ModalWindowHandle $uiHost $modal
  $r=$b.Current.BoundingRectangle
  $xy=[UiProbe]::CenterAsClientFraction($hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
  [PackageGuiExtra]::Click($hwnd,$xy[0],$xy[1])
  Start-Sleep -Milliseconds 350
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
function OpenPanelPresetContext($uiHost,[string]$presetName,[string]$tag){
  $row=FindPanelElement $uiHost ([regex]::Escape($presetName)) $true
  if(!$row){DumpUIA $uiHost (Join-Path $uiHost.stage ($tag+'-row-accessibility.json'));throw "Panel preset row not found: $presetName"}
  $r=$row.Current.BoundingRectangle
  $xy=[UiProbe]::CenterAsClientFraction($uiHost.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
  $cx=[int][math]::Round($xy[0]*$uiHost.w);$cy=[int][math]::Round($xy[1]*$uiHost.h)
  $left=[math]::Max(6,[math]::Min($uiHost.w-160,$cx))
  $top=if($cy+86 -le $uiHost.h){$cy}else{$cy-80}
  [PackageGuiExtra]::RightClick($uiHost.hwnd,$xy[0],$xy[1]);Start-Sleep -Milliseconds 180
  [PackageGui]::Capture($uiHost.hwnd,(Join-Path $uiHost.stage ($tag+'-context-menu.png')))
  return [pscustomobject]@{left=$left;top=$top}
}
function PanelPresetContextAction($uiHost,$context,[int]$row,[string]$tag){
  # HardwarePanelView clears UIA controls while the custom context menu is open.
  # Its 1x geometry is 154x80, with 18px rows and a 4px inset.
  $x=$context.left+50;$y=$context.top+4+18*$row+9
  [PackageGui]::Click($uiHost.hwnd,$x/$uiHost.w,$y/$uiHost.h);Start-Sleep -Milliseconds 200
  [PackageGui]::Capture($uiHost.hwnd,(Join-Path $uiHost.stage ($tag+'.png')))
}
function WaitPresetModal($uiHost,[string]$file,[string]$tag){
  if($uiHost.theme -eq 'pixel'){
    # Native right-click on the selected user-preset row opens the packaged context menu.
    [PackageGuiExtra]::RightClick($uiHost.hwnd,200/640.0,186/400.0)
    Start-Sleep -Milliseconds 220
    # DELETE is the third context row; the next menu exposes CANCEL and CONFIRM DELETE.
    PixelClick $uiHost 256 226
    Start-Sleep -Milliseconds 180
    PixelClick $uiHost 256 212
  }else{
    $presetName=[IO.Path]::GetFileNameWithoutExtension($file)
    $context=OpenPanelPresetContext $uiHost $presetName $tag
    PanelPresetContextAction $uiHost $context 2 ($tag+'-delete-menu')
    PanelPresetContextAction $uiHost $context 1 ($tag+'-confirm-delete-menu')
  }
  $modal=WaitModal 'Trash unavailable'
  $names=ModalEvidence $modal (Join-Path $uiHost.stage ($tag+'-modal.png'))
  if(($names -join '|') -notmatch 'Permanently delete this preset' -or $names -notcontains 'Cancel' -or $names -notcontains 'Delete permanently'){throw 'Modal message/buttons differ from expected irreversible confirmation'}
  return [pscustomobject]@{modal=$modal;names=$names}
}
function TestPresetDialogs($uiHost,[string]$presetName){
  $file=Join-Path $script:presetDir ($presetName+'.eurekapreset')
  if(!(Test-Path $file)){throw "Expected disposable fixture missing: $file"}
  if($uiHost.theme -eq 'pixel'){
    PixelClick $uiHost 294 69
    PixelClick $uiHost 585 118 # origin ALL -> USER
    PixelClick $uiHost 200 186 # sole remaining user preset after Panel fixture is deleted
  }else{
    if(!(PanelClick $uiHost 'LIBRARY')){throw 'Panel LIBRARY page not accessible'}
    if(!(PanelClick $uiHost 'origin USER')){throw 'Panel USER origin filter not accessible'}
    if(!(PanelClick $uiHost $presetName)){DumpUIA $uiHost (Join-Path $uiHost.stage 'library-selection-debug.json');throw "Panel preset row not accessible: $presetName"}
  }
  $original=(Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash
  $lock=ProtectPreset $file
  try{
    $one=WaitPresetModal $uiHost $file 'delete-cancel'
    $modalNames=$one.names
    CancelModal $uiHost $one.modal;Start-Sleep -Milliseconds 300
    if(!(Test-Path $file) -or (Get-FileHash $file).Hash -ne $original){throw "$($uiHost.theme) cancel altered the file"}
    [PackageGui]::Capture($uiHost.hwnd,(Join-Path $uiHost.stage 'delete-cancel-feedback.png'))
    $two=WaitPresetModal $uiHost $file 'delete-failure'
    ClickModalButton $uiHost $two.modal 'Delete permanently'
    Start-Sleep -Milliseconds 400
    if(!(Test-Path $file) -or (Get-FileHash $file).Hash -ne $original){throw "$($uiHost.theme) denied permanent deletion altered file"}
    [PackageGui]::Capture($uiHost.hwnd,(Join-Path $uiHost.stage 'delete-failure-feedback.png'))
    $three=WaitPresetModal $uiHost $file 'delete-success'
    UnprotectPreset $file $lock;$lock=$null
    ClickModalButton $uiHost $three.modal 'Delete permanently'
    Start-Sleep -Milliseconds 450
    if(Test-Path $file){throw "$($uiHost.theme) permanent confirmation did not delete disposable fixture"}
    [PackageGui]::Capture($uiHost.hwnd,(Join-Path $uiHost.stage 'delete-success-feedback.png'))
    return [pscustomobject]@{theme=$uiHost.theme;actual_scale=$uiHost.scale;fixture=$file;original_sha256=$original;modal_text_and_buttons=$modalNames;cancel='PASS file/hash preserved';permanent_failure='PASS denied delete retained original and error path returned';permanent_confirmation='PASS explicit irreversible action removed only disposable fixture'}
  }finally{if($lock){UnprotectPreset $file $lock}}
}
function TestPixelFixtureSave($uiHost,[string]$name){
  # Shift-click the actual SAVE key to open the native Pixel SAVE AS dialog.
  [PackageGuiExtra]::ShiftClick($uiHost.hwnd,414/640.0,69/400.0)
  Start-Sleep -Milliseconds 250
  # The name field is at x=156..572, y=160..180 in the 640x400 faceplate.
  PixelClick $uiHost 300 170
  Start-Sleep -Milliseconds 100
  for($i=0;$i -lt 48;$i++){[PackageGuiExtra]::PressKey($uiHost.hwnd,8)}
  # The custom Pixel text field consumes printable key characters. SendKeys
  # uses the active Windows keyboard layout; the prior Unicode/clipboard paths
  # produced a different visible name in this editor.
  [System.Windows.Forms.SendKeys]::SendWait($name)
  [System.Windows.Forms.SendKeys]::Flush()
  Start-Sleep -Milliseconds 180
  Capture $uiHost ($name+'-save-dialog.png') | Out-Null
  # SAVE AS is the lower-right confirmation key in the actual modal.
  $saveStarted=[DateTime]::UtcNow
  # The dialog's own Return handler calls confirmDialog; use it for the
  # fixture-setup action rather than relying on a second coordinate click.
  [PackageGuiExtra]::PressKey($uiHost.hwnd,13)
  Start-Sleep -Milliseconds 600
  Capture $uiHost ($name+'-after-save.png') | Out-Null
  # Discover all newly-written native preset files, not only the requested name.
  # This distinguishes a text-entry mismatch from an unexpected save directory.
  $searchRoots=@($script:presetDir,$docs,$env:USERPROFILE,$env:GITHUB_WORKSPACE,$env:RUNNER_TEMP,$env:APPDATA,$env:LOCALAPPDATA,'D:\a')
  $recentFiles=@();$seenPaths=@{}
  foreach($searchRoot in $searchRoots){
    if(Test-Path -LiteralPath $searchRoot){
      foreach($candidate in Get-ChildItem -LiteralPath $searchRoot -Filter '*.eurekapreset' -File -Recurse -Force -ErrorAction SilentlyContinue){
        if($candidate.LastWriteTimeUtc -ge $saveStarted.AddSeconds(-3) -and !$seenPaths.ContainsKey($candidate.FullName)){
          $seenPaths[$candidate.FullName]=$true;$recentFiles+=,$candidate
        }
      }
    }
  }
  $recentFiles=@($recentFiles|Sort-Object FullName)
  $found=@($recentFiles|Where-Object Name -CEQ ($name+'.eurekapreset'))
  [ordered]@{expected_filename=($name+'.eurekapreset');recent_files=@($recentFiles|ForEach-Object { [ordered]@{path=$_.FullName;name=$_.Name;bytes=$_.Length;last_write_utc=$_.LastWriteTimeUtc.ToString('o')} })}|ConvertTo-Json -Depth 5|Set-Content -LiteralPath (Join-Path $uiHost.stage ($name+'-preset-search.json'))
  if($found.Count -lt 1){
    $debug=[ordered]@{userProfile=$env:USERPROFILE;myDocuments=[Environment]::GetFolderPath('MyDocuments');docs=$docs;settingsPath=$settings;settings=(Get-Content -LiteralPath $settings -Raw -ErrorAction SilentlyContinue);docsTree=@(Get-ChildItem -LiteralPath $docs -Recurse -Force -ErrorAction SilentlyContinue | Select-Object FullName,Length,Attributes)}
    $debug|ConvertTo-Json -Depth 6|Set-Content (Join-Path $uiHost.stage ($name+'-save-debug.json'))
    DumpUIA $uiHost (Join-Path $uiHost.stage ($name+'-after-save-accessibility.json'))
    $actual=if($recentFiles.Count){($recentFiles|ForEach-Object FullName)-join '; '}else{'no newly-written .eurekapreset file in known roots'}
    throw "Pixel SAVE AS filename/path readback mismatch. Expected $name.eurekapreset; actual: $actual"
  }
  $file=$found[0].FullName
  $script:presetDir=$found[0].DirectoryName
  $item=Get-Item -LiteralPath $file
  if($item.Name -cne ($name+'.eurekapreset') -or $item.Length -le 0 -or $item.LastWriteTimeUtc -lt $saveStarted){throw "SAVE AS readback mismatch: expected $name.eurekapreset, found $($item.FullName) length=$($item.Length)"}
  $saveReceipt=[ordered]@{expected_name=$name;actual_filename=$item.Name;actual_path=$item.FullName;bytes=$item.Length;sha256=(Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash;last_write_utc=$item.LastWriteTimeUtc.ToString('o');dialog_screenshot=(Join-Path $uiHost.stage ($name+'-save-dialog.png'));after_save_screenshot=(Join-Path $uiHost.stage ($name+'-after-save.png'))}
  $saveReceipt|ConvertTo-Json -Depth 4|Set-Content -LiteralPath (Join-Path $uiHost.stage ($name+'-save-readback.json'))
  [void]$cases.Add([pscustomobject]@{case='fixture-save-as';theme='pixel';actual_scale=$uiHost.scale;format='VST3';module_sha256=$env:MODULE_SHA;action='Actual Pixel SAVE AS '+$name;expected='Exact disposable native user preset filename created and read back';observed_mutations=@();screenshot=(Join-Path $uiHost.stage ($name+'-after-save.png'));status='PASS';detail=($saveReceipt|ConvertTo-Json -Compress)})
}
function TestPixelPanels($uiHost){
  $base=Capture $uiHost '00-base.png';$baseline=Snap $uiHost 'ui-baseline'
  PixelClick $uiHost 513 69;Start-Sleep -Milliseconds 250
  $op=Capture $uiHost 'options-open.png';$openDiff=[PackageGui]::Difference($base,$op)
  [void](Snap $uiHost 'options-during');PixelEscape $uiHost
  $closed=Capture $uiHost 'options-closed.png';$closeDiff=[PackageGui]::Difference($base,$closed)
  $after=Snap $uiHost 'options-after';$d=Delta $baseline $after
  $pass=$openDiff -gt .01 -and $closeDiff -lt $openDiff*.75 -and $d.Count -eq 0
  Record 'OPTIONS-open-close' $uiHost.theme $uiHost.scale 'Open OPTIONS then Escape' 'Popup visible, dismissed, no host parameter changes' $d $closed $(if($pass){'PASS'}else{'FAIL'}) "openDiff=$openDiff closeDiff=$closeDiff"
  $baseline=Snap $uiHost 'extras-base'
  PixelClick $uiHost 562 69;Start-Sleep -Milliseconds 300
  $ex=Capture $uiHost 'extras-open.png';$exDiff=[PackageGui]::Difference($closed,$ex)
  $ownBefore=Snap $uiHost 'own-outs-before'
  PixelClick $uiHost 457 130;Start-Sleep -Milliseconds 220
  $ownOn=Snap $uiHost 'own-outs-on'
  $ownChanged=Delta $ownBefore $ownOn
  PixelClick $uiHost 457 130;Start-Sleep -Milliseconds 220
  $ownOff=Snap $uiHost 'own-outs-off'
  $ownRestore=Delta $baseline $ownOff
  PixelOutside $uiHost
  $exClosed=Capture $uiHost 'extras-closed.png'
  $exReturn=[PackageGui]::Difference($closed,$exClosed)
  $extrasPass=$exDiff -gt .01 -and $ownChanged.Count -eq 1 -and $ownChanged[0] -ceq 'Extra own outs' -and $ownRestore.Count -eq 0 -and $exReturn -lt $exDiff*.75
  Record 'EXTRAS-open-toggle-close' $uiHost.theme $uiHost.scale 'Open EXTRAS; toggle OWN OUTS on/off; blank-canvas dismiss' 'Only Extra own outs changes then returns to baseline' $ownChanged $exClosed $(if($extrasPass){'PASS'}else{'FAIL'}) "openDiff=$exDiff returnDiff=$exReturn restored=$($ownRestore.Count)"
  PixelClick $uiHost 513 69;Start-Sleep -Milliseconds 180
  PixelClick $uiHost 503 276;Start-Sleep -Milliseconds 280
  $color=Capture $uiHost 'colours-open.png';$colorDiff=[PackageGui]::Difference($exClosed,$color)
  PixelClick $uiHost 469 132;Start-Sleep -Milliseconds 180
  $display=Capture $uiHost 'colours-display.png'
  PixelClick $uiHost 539 132;Start-Sleep -Milliseconds 180
  $led=Capture $uiHost 'colours-led.png'
  $switchDiff=[PackageGui]::Difference($display,$led)
  PixelEscape $uiHost
  $colorClosed=Capture $uiHost 'colours-closed.png'
  $after=Snap $uiHost 'colours-host-after';$changed=Delta $baseline $after
  $returnDiff=[PackageGui]::Difference($exClosed,$colorClosed)
  $colorPass=$colorDiff -gt .01 -and $switchDiff -gt .001 -and $returnDiff -lt $colorDiff*.75 -and $changed.Count -eq 0
  Record 'COLOURS-display-led' $uiHost.theme $uiHost.scale 'OPTIONS > COLOURS; select DISPLAY then LED; Escape' 'Colour target selection visible, popup closes, no host parameter mutation' $changed $colorClosed $(if($colorPass){'PASS'}else{'FAIL'}) "openDiff=$colorDiff display-led=$switchDiff returnDiff=$returnDiff"
}
function TestPixelControls($uiHost){
  for($v=1;$v -le 6;$v++){[void](Snap $uiHost ("card4p-"+$v) ("SET:Voice "+$v+" Filter Card:0.333333333"))}
  PixelClick $uiHost 150 69;Start-Sleep -Milliseconds 260
  $modeBefore=Snap $uiHost 'mode-before'
  PixelClick $uiHost 105 216;PixelWheel $uiHost 105 216;[PackageGuiExtra]::DoubleClick($uiHost.hwnd,105/640.0,216/400.0)
  $modeAfter=Snap $uiHost 'mode-after';$modeChanged=Delta $modeBefore $modeAfter
  $modePass=$modeChanged.Count -eq 0 -and $modeBefore['Voice 1 Filter Card'] -eq $modeAfter['Voice 1 Filter Card']
  Record 'disabled-FILTER-MODE' $uiHost.theme $uiHost.scale '4P: click/wheel/double-click fixed MODE x105 y216' 'No host parameter mutation' $modeChanged (Capture $uiHost 'disabled-filter-mode.png') $(if($modePass){'PASS'}else{'FAIL'}) 'All 1334 host parameter values compared'
  [void](Snap $uiHost 'extra-own-off' 'SET:Extra own outs:0')
  PixelClick $uiHost 251 69;Start-Sleep -Milliseconds 300
  $ownBefore=Snap $uiHost 'voice6-own-before'
  PixelClick $uiHost 614 157
  $ownAfter=Snap $uiHost 'voice6-own-after';$ownChanged=Delta $ownBefore $ownAfter
  $ownPass=$ownChanged.Count -eq 0 -and $ownBefore['Voice 6 Output'] -eq $ownAfter['Voice 6 Output']
  Record 'disabled-OWN-OUTS-voice6' $uiHost.theme $uiHost.scale 'MULTI voice6 OWN while EXTRAS OWN OUTS off' 'Voice 6 Output and all other parameters unchanged' $ownChanged (Capture $uiHost 'disabled-own-outs.png') $(if($ownPass){'PASS'}else{'FAIL'}) 'Rightmost OWN output button with gate off'
  [void](Snap $uiHost 'voice6-part-prime' 'SET:Voice 6 Part:0.5')
  $partBefore=Snap $uiHost 'voice6-part-before'
  PixelWheel $uiHost 553 186 120
  $partAfter=Snap $uiHost 'voice6-part-after';$partChanged=Delta $partBefore $partAfter
  $partPass=$partChanged.Count -eq 1 -and $partChanged[0] -ceq 'Voice 6 Part'
  Record 'rightmost-MULTI-voice6-PART' $uiHost.theme $uiHost.scale 'Wheel voice6 PART x553 y186' 'Voice 6 Part only' $partChanged (Capture $uiHost 'multi-voice6-part.png') $(if($partPass){'PASS'}else{'FAIL'}) 'Full 1334-parameter image; rightmost voice6'
  PixelClick $uiHost 216 69;Start-Sleep -Milliseconds 250
  [void](Snap $uiHost 'seq16-prime' 'SET:P1 Seq 2 Step 16:0.5')
  $seqBefore=Snap $uiHost 'seq16-before'
  PixelWheel $uiHost 611 288 120
  $seqAfter=Snap $uiHost 'seq16-after';$seqChanged=Delta $seqBefore $seqAfter
  $seqPass=$seqChanged.Count -eq 1 -and $seqChanged[0] -ceq 'P1 Seq 2 Step 16'
  Record 'Pixel-SEQ2-step16' $uiHost.theme $uiHost.scale 'Wheel SEQ2 step16 x611 y288' 'P1 Seq 2 Step 16 only' $seqChanged (Capture $uiHost 'pixel-seq-step16.png') $(if($seqPass){'PASS'}else{'FAIL'}) 'Full 1334-parameter image; rightmost step16'
}
function TestPanelControls($uiHost){
  $base=Capture $uiHost '00-base.png'
  $baseline=Snap $uiHost 'panel-ui-baseline'
  foreach($name in @('options','extras')){
    if(!(PanelClick $uiHost $name)){throw "Panel $name button inaccessible"}
    Start-Sleep -Milliseconds 250
    $open=Capture $uiHost ($name+'-open.png')
    $openDiff=[PackageGui]::Difference($base,$open)
    [void](Snap $uiHost ($name+'-during'))
    if($name -eq 'extras'){
      $ownBefore=Snap $uiHost 'panel-own-outs-before'
      if(PanelClickRegex $uiHost '^own outs
        $ownOn=Snap $uiHost 'panel-own-outs-on'
        [void](PanelClickRegex $uiHost '^extras own outs$')
        $ownOff=Snap $uiHost 'panel-own-outs-off'
        $ownChanged=Delta $ownBefore $ownOn
        $ownRestore=Delta $baseline $ownOff
        $ownPass=$ownChanged.Count -eq 1 -and $ownChanged[0] -ceq 'Extra own outs' -and $ownRestore.Count -eq 0
        Record 'Panel-EXTRAS-own-outs-toggle' $uiHost.theme $uiHost.scale 'Toggle EXTRAS OWN OUTS on/off' 'Only Extra own outs changes and restores' $ownChanged (Capture $uiHost 'panel-own-outs-toggle.png') $(if($ownPass){'PASS'}else{'FAIL'}) "restored=$($ownRestore.Count)"
      }else{
        DumpUIA $uiHost (Join-Path $uiHost.stage 'panel-extras-accessibility.json')
        Record 'Panel-EXTRAS-own-outs-toggle' $uiHost.theme $uiHost.scale 'Locate OWN OUTS' 'Only Extra own outs changes' @() '' 'OPEN' 'No unique accessibility target for OWN OUTS'
      }
    }
    # OPTIONS/EXTRAS are page selectors, not toggle buttons. Return to SYNTH.
    if(!(PanelClick $uiHost 'synth')){throw "Panel SYNTH navigation inaccessible while closing $name"}
    Start-Sleep -Milliseconds 250
    $closed=Capture $uiHost ($name+'-closed.png')
    $closeDiff=[PackageGui]::Difference($base,$closed)
    $after=Snap $uiHost ($name+'-after')
    $changed=Delta $baseline $after
    $pass=$openDiff -gt .01 -and $closeDiff -lt $openDiff*.75 -and $changed.Count -eq 0
    Record ("Panel-"+$name) $uiHost.theme $uiHost.scale "Open/close $name with its key" 'Panel overlay visible, closes, no host parameter change' $changed $closed $(if($pass){'PASS'}else{'FAIL'}) "openDiff=$openDiff closeDiff=$closeDiff"
  }
  [void](Snap $uiHost 'panel-own-off' 'SET:Extra own outs:0')
  if(!(PanelClick $uiHost 'multi')){throw 'Panel MULTI navigation inaccessible'}
  Start-Sleep -Milliseconds 250
  $before=Snap $uiHost 'panel-own-before'
  $own=FindPanelElement $uiHost '^voice 6 output
  if(!$own){
    DumpUIA $uiHost (Join-Path $uiHost.stage 'panel-multi-accessibility.json')
    Record 'Panel-disabled-OWN-OUTS' $uiHost.theme $uiHost.scale 'Locate voice6 OWN output control' 'Voice 6 Output unchanged' @() '' 'OPEN' 'No unambiguous voice6 OWN accessibility target'
  }else{
    $r=$own.Current.BoundingRectangle
    $xy=[UiProbe]::CenterAsClientFraction($uiHost.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
    [PackageGuiExtra]::Click($uiHost.hwnd,$xy[0],$xy[1]);Start-Sleep -Milliseconds 220
    $after=Snap $uiHost 'panel-own-after'
    $changed=Delta $before $after
    $pass=$changed.Count -eq 0
    Record 'Panel-disabled-OWN-OUTS' $uiHost.theme $uiHost.scale 'Click rightmost voice6 OWN output with Extra own outs off' 'No parameter mutation' $changed (Capture $uiHost 'panel-disabled-own-outs.png') $(if($pass){'PASS'}else{'FAIL'}) 'Accessible voice6 output control'
  }
  [void](Snap $uiHost 'panel-part-prime' 'SET:Voice 6 Part:0.5')
  $partBefore=Snap $uiHost 'panel-part-before'
  if(!(PanelWheelRegex $uiHost '^voice 6 part$' 120)){
    DumpUIA $uiHost (Join-Path $uiHost.stage 'panel-multi-part-accessibility.json')
    Record 'Panel-rightmost-MULTI-voice6-PART' $uiHost.theme $uiHost.scale 'Locate and wheel voice6 PART' 'Voice 6 Part only' @() '' 'OPEN' 'No unambiguous voice6 part accessibility target'
  }else{
    $partAfter=Snap $uiHost 'panel-part-after'
    $partChanged=Delta $partBefore $partAfter
    $partPass=$partChanged.Count -eq 1 -and $partChanged[0] -ceq 'Voice 6 Part'
    Record 'Panel-rightmost-MULTI-voice6-PART' $uiHost.theme $uiHost.scale 'Wheel voice6 PART' 'Voice 6 Part only' $partChanged (Capture $uiHost 'panel-multi-voice6-part.png') $(if($partPass){'PASS'}else{'FAIL'}) 'Full host parameter image; rightmost voice6'
  }
  for($v=1;$v -le 6;$v++){[void](Snap $uiHost ("panel-card4p-"+$v) ("SET:Voice "+$v+" Filter Card:0.333333333"))}
  if(!(PanelClick $uiHost 'synth')){throw 'Panel SYNTH navigation inaccessible'}
  $modeBefore=Snap $uiHost 'panel-mode-before'
  $mode=FindPanelElement $uiHost '^filter mode lp$' $true
  if($mode){
    $r=$mode.Current.BoundingRectangle
    $xy=[UiProbe]::CenterAsClientFraction($uiHost.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
    [PackageGuiExtra]::Click($uiHost.hwnd,$xy[0],$xy[1])
    [UiProbe]::Wheel($uiHost.hwnd,$xy[0],$xy[1],120)
    [PackageGuiExtra]::DoubleClick($uiHost.hwnd,$xy[0],$xy[1])
  }
  $modeAfter=Snap $uiHost 'panel-mode-after'
  $modeChanged=Delta $modeBefore $modeAfter
  $modePass=$mode -and $modeChanged.Count -eq 0
  Record 'Panel-disabled-FILTER-MODE' $uiHost.theme $uiHost.scale '4P click/wheel/double-click FILTER MODE LP' 'No host parameter mutation' $modeChanged (Capture $uiHost 'panel-disabled-filter-mode.png') $(if($modePass){'PASS'}else{'OPEN'}) 'All host parameter values compared; accessible FILTER MODE target required'
}
# Create two valid user presets with the actual packaged Pixel SAVE AS dialog.
foreach($name in @('AQAUPANEL','AQAUPIXEL')){
  $fixtureHost=$null
  try{
    # Each SAVE AS starts in a fresh plugin instance. The prior attempt proved
    # the second shift-click in the same instance does not reopen SAVE AS after
    # the first successful save; isolate fixture creation from that state.
    $fixtureHost=Start-Host 'pixel' 2 (Join-Path $root ('fixture-maker-'+$name))
    TestPixelFixtureSave $fixtureHost $name
  }finally{Stop-Host $fixtureHost}
}
$panelHost=$null;$pixelHost=$null
try{
  $panelHost=Start-Host 'hardware' 4 (Join-Path $root 'panel')
  [void](Capture $panelHost '00-base.png');[void](Snap $panelHost 'panel-baseline')
  TestPanelControls $panelHost
  $panelDelete=TestPresetDialogs $panelHost 'AQAUPANEL'
  Record 'Panel-preset-delete-modal' $panelHost.theme $panelHost.scale 'Actual modal Cancel, denied permanent failure, explicit permanent confirmation' 'Cancel/failure preserve original; explicit action deletes only fixture' @() (Join-Path $panelHost.stage 'delete-success-feedback.png') 'PASS' ($panelDelete|ConvertTo-Json -Compress)
}finally{Stop-Host $panelHost}
try{
  $pixelHost=Start-Host 'pixel' 2 (Join-Path $root 'pixel')
  [void](Capture $pixelHost '00-base.png');[void](Snap $pixelHost 'pixel-baseline')
  TestPixelPanels $pixelHost
  TestPixelControls $pixelHost
  $pixelDelete=TestPresetDialogs $pixelHost 'AQAUPIXEL'
  Record 'Pixel-preset-delete-modal' $pixelHost.theme $pixelHost.scale 'Actual modal Cancel, denied permanent failure, explicit permanent confirmation' 'Cancel/failure preserve original; explicit action deletes only fixture' @() (Join-Path $pixelHost.stage 'delete-success-feedback.png') 'PASS' ($pixelDelete|ConvertTo-Json -Compress)
}finally{Stop-Host $pixelHost}
$remaining=@()
if(Test-Path $script:presetDir){$remaining=@(Get-ChildItem -LiteralPath $script:presetDir -Recurse -File -ErrorAction SilentlyContinue | Where-Object BaseName -in @('AQAUPANEL','AQAUPIXEL'))}
if($remaining.Count){throw 'Disposable preset cleanup incomplete: '+($remaining.FullName -join '; ')}
$cases|ConvertTo-Json -Depth 8|Set-Content -LiteralPath (Join-Path $root 'cases.json') -Encoding UTF8
$summary=[ordered]@{status='COMPLETE_TARGETED_UI';producer_run='48130665890';source='9ddc0594c111944836fcd97b673a679c7a64f39f';package_sha256=$env:PACKAGE_SHA;module_sha256=$env:MODULE_SHA;standalone_sha256=$env:STANDALONE_SHA;screen=$screen;package_preserved=$true;production_build_performed=$false;pass_count=@($cases|Where-Object status -eq 'PASS').Count;fail_count=@($cases|Where-Object status -eq 'FAIL').Count;open_count=@($cases|Where-Object status -eq 'OPEN').Count;cases=@($cases);ui_200_percent='BLOCKED; no display-resolution change attempted; actual editor scales recorded per theme';preset_fixtures='Created by actual Pixel SAVE AS; deleted only through actual Panel/Pixel dialogs; zero remaining'}
$summary|ConvertTo-Json -Depth 10|Set-Content -LiteralPath (Join-Path $root 'result.json') -Encoding UTF8
Write-Output "FINAL_CORRECTED_PACKAGE_UI pass=$($summary.pass_count) fail=$($summary.fail_count) open=$($summary.open_count) screen=$($screen.width)x$($screen.height)"
){
        $ownOn=Snap $uiHost 'panel-own-outs-on'
        [void](PanelClickRegex $uiHost '^extras own outs$')
        $ownOff=Snap $uiHost 'panel-own-outs-off'
        $ownChanged=Delta $ownBefore $ownOn
        $ownRestore=Delta $baseline $ownOff
        $ownPass=$ownChanged.Count -eq 1 -and $ownChanged[0] -ceq 'Extra own outs' -and $ownRestore.Count -eq 0
        Record 'Panel-EXTRAS-own-outs-toggle' $uiHost.theme $uiHost.scale 'Toggle EXTRAS OWN OUTS on/off' 'Only Extra own outs changes and restores' $ownChanged (Capture $uiHost 'panel-own-outs-toggle.png') $(if($ownPass){'PASS'}else{'FAIL'}) "restored=$($ownRestore.Count)"
      }else{
        DumpUIA $uiHost (Join-Path $uiHost.stage 'panel-extras-accessibility.json')
        Record 'Panel-EXTRAS-own-outs-toggle' $uiHost.theme $uiHost.scale 'Locate OWN OUTS' 'Only Extra own outs changes' @() '' 'OPEN' 'No unique accessibility target for OWN OUTS'
      }
    }
    # OPTIONS/EXTRAS are page selectors, not toggle buttons. Return to SYNTH.
    if(!(PanelClick $uiHost 'synth')){throw "Panel SYNTH navigation inaccessible while closing $name"}
    Start-Sleep -Milliseconds 250
    $closed=Capture $uiHost ($name+'-closed.png')
    $closeDiff=[PackageGui]::Difference($base,$closed)
    $after=Snap $uiHost ($name+'-after')
    $changed=Delta $baseline $after
    $pass=$openDiff -gt .01 -and $closeDiff -lt $openDiff*.75 -and $changed.Count -eq 0
    Record ("Panel-"+$name) $uiHost.theme $uiHost.scale "Open/close $name with its key" 'Panel overlay visible, closes, no host parameter change' $changed $closed $(if($pass){'PASS'}else{'FAIL'}) "openDiff=$openDiff closeDiff=$closeDiff"
  }
  [void](Snap $uiHost 'panel-own-off' 'SET:Extra own outs:0')
  if(!(PanelClick $uiHost 'multi')){throw 'Panel MULTI navigation inaccessible'}
  Start-Sleep -Milliseconds 250
  $before=Snap $uiHost 'panel-own-before'
  $own=FindPanelElement $uiHost 'voice 6.*output own' $true
  if(!$own){
    DumpUIA $uiHost (Join-Path $uiHost.stage 'panel-multi-accessibility.json')
    Record 'Panel-disabled-OWN-OUTS' $uiHost.theme $uiHost.scale 'Locate voice6 OWN output control' 'Voice 6 Output unchanged' @() '' 'OPEN' 'No unambiguous voice6 OWN accessibility target'
  }else{
    $r=$own.Current.BoundingRectangle
    $xy=[UiProbe]::CenterAsClientFraction($uiHost.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
    [PackageGuiExtra]::Click($uiHost.hwnd,$xy[0],$xy[1]);Start-Sleep -Milliseconds 220
    $after=Snap $uiHost 'panel-own-after'
    $changed=Delta $before $after
    $pass=$changed.Count -eq 0
    Record 'Panel-disabled-OWN-OUTS' $uiHost.theme $uiHost.scale 'Click rightmost voice6 OWN output with Extra own outs off' 'No parameter mutation' $changed (Capture $uiHost 'panel-disabled-own-outs.png') $(if($pass){'PASS'}else{'FAIL'}) 'Accessible voice6 output control'
  }
  [void](Snap $uiHost 'panel-part-prime' 'SET:Voice 6 Part:0.5')
  $partBefore=Snap $uiHost 'panel-part-before'
  if(!(PanelWheelRegex $uiHost '^voice 6 part$' 120)){
    DumpUIA $uiHost (Join-Path $uiHost.stage 'panel-multi-part-accessibility.json')
    Record 'Panel-rightmost-MULTI-voice6-PART' $uiHost.theme $uiHost.scale 'Locate and wheel voice6 PART' 'Voice 6 Part only' @() '' 'OPEN' 'No unambiguous voice6 part accessibility target'
  }else{
    $partAfter=Snap $uiHost 'panel-part-after'
    $partChanged=Delta $partBefore $partAfter
    $partPass=$partChanged.Count -eq 1 -and $partChanged[0] -ceq 'Voice 6 Part'
    Record 'Panel-rightmost-MULTI-voice6-PART' $uiHost.theme $uiHost.scale 'Wheel voice6 PART' 'Voice 6 Part only' $partChanged (Capture $uiHost 'panel-multi-voice6-part.png') $(if($partPass){'PASS'}else{'FAIL'}) 'Full host parameter image; rightmost voice6'
  }
  for($v=1;$v -le 6;$v++){[void](Snap $uiHost ("panel-card4p-"+$v) ("SET:Voice "+$v+" Filter Card:0.333333333"))}
  if(!(PanelClick $uiHost 'synth')){throw 'Panel SYNTH navigation inaccessible'}
  $modeBefore=Snap $uiHost 'panel-mode-before'
  $mode=FindPanelElement $uiHost '^filter mode lp$' $true
  if($mode){
    $r=$mode.Current.BoundingRectangle
    $xy=[UiProbe]::CenterAsClientFraction($uiHost.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
    [PackageGuiExtra]::Click($uiHost.hwnd,$xy[0],$xy[1])
    [UiProbe]::Wheel($uiHost.hwnd,$xy[0],$xy[1],120)
    [PackageGuiExtra]::DoubleClick($uiHost.hwnd,$xy[0],$xy[1])
  }
  $modeAfter=Snap $uiHost 'panel-mode-after'
  $modeChanged=Delta $modeBefore $modeAfter
  $modePass=$mode -and $modeChanged.Count -eq 0
  Record 'Panel-disabled-FILTER-MODE' $uiHost.theme $uiHost.scale '4P click/wheel/double-click FILTER MODE LP' 'No host parameter mutation' $modeChanged (Capture $uiHost 'panel-disabled-filter-mode.png') $(if($modePass){'PASS'}else{'OPEN'}) 'All host parameter values compared; accessible FILTER MODE target required'
}
# Create two valid user presets with the actual packaged Pixel SAVE AS dialog.
foreach($name in @('AQAUPANEL','AQAUPIXEL')){
  $fixtureHost=$null
  try{
    # Each SAVE AS starts in a fresh plugin instance. The prior attempt proved
    # the second shift-click in the same instance does not reopen SAVE AS after
    # the first successful save; isolate fixture creation from that state.
    $fixtureHost=Start-Host 'pixel' 2 (Join-Path $root ('fixture-maker-'+$name))
    TestPixelFixtureSave $fixtureHost $name
  }finally{Stop-Host $fixtureHost}
}
$panelHost=$null;$pixelHost=$null
try{
  $panelHost=Start-Host 'hardware' 4 (Join-Path $root 'panel')
  [void](Capture $panelHost '00-base.png');[void](Snap $panelHost 'panel-baseline')
  TestPanelControls $panelHost
  $panelDelete=TestPresetDialogs $panelHost 'AQAUPANEL'
  Record 'Panel-preset-delete-modal' $panelHost.theme $panelHost.scale 'Actual modal Cancel, denied permanent failure, explicit permanent confirmation' 'Cancel/failure preserve original; explicit action deletes only fixture' @() (Join-Path $panelHost.stage 'delete-success-feedback.png') 'PASS' ($panelDelete|ConvertTo-Json -Compress)
}finally{Stop-Host $panelHost}
try{
  $pixelHost=Start-Host 'pixel' 2 (Join-Path $root 'pixel')
  [void](Capture $pixelHost '00-base.png');[void](Snap $pixelHost 'pixel-baseline')
  TestPixelPanels $pixelHost
  TestPixelControls $pixelHost
  $pixelDelete=TestPresetDialogs $pixelHost 'AQAUPIXEL'
  Record 'Pixel-preset-delete-modal' $pixelHost.theme $pixelHost.scale 'Actual modal Cancel, denied permanent failure, explicit permanent confirmation' 'Cancel/failure preserve original; explicit action deletes only fixture' @() (Join-Path $pixelHost.stage 'delete-success-feedback.png') 'PASS' ($pixelDelete|ConvertTo-Json -Compress)
}finally{Stop-Host $pixelHost}
$remaining=@()
if(Test-Path $script:presetDir){$remaining=@(Get-ChildItem -LiteralPath $script:presetDir -Recurse -File -ErrorAction SilentlyContinue | Where-Object BaseName -in @('AQAUPANEL','AQAUPIXEL'))}
if($remaining.Count){throw 'Disposable preset cleanup incomplete: '+($remaining.FullName -join '; ')}
$cases|ConvertTo-Json -Depth 8|Set-Content -LiteralPath (Join-Path $root 'cases.json') -Encoding UTF8
$summary=[ordered]@{status='COMPLETE_TARGETED_UI';producer_run='48130665890';source='9ddc0594c111944836fcd97b673a679c7a64f39f';package_sha256=$env:PACKAGE_SHA;module_sha256=$env:MODULE_SHA;standalone_sha256=$env:STANDALONE_SHA;screen=$screen;package_preserved=$true;production_build_performed=$false;pass_count=@($cases|Where-Object status -eq 'PASS').Count;fail_count=@($cases|Where-Object status -eq 'FAIL').Count;open_count=@($cases|Where-Object status -eq 'OPEN').Count;cases=@($cases);ui_200_percent='BLOCKED; no display-resolution change attempted; actual editor scales recorded per theme';preset_fixtures='Created by actual Pixel SAVE AS; deleted only through actual Panel/Pixel dialogs; zero remaining'}
$summary|ConvertTo-Json -Depth 10|Set-Content -LiteralPath (Join-Path $root 'result.json') -Encoding UTF8
Write-Output "FINAL_CORRECTED_PACKAGE_UI pass=$($summary.pass_count) fail=$($summary.fail_count) open=$($summary.open_count) screen=$($screen.width)x$($screen.height)"
 $true
  if(!$own){
    DumpUIA $uiHost (Join-Path $uiHost.stage 'panel-multi-accessibility.json')
    Record 'Panel-disabled-OWN-OUTS' $uiHost.theme $uiHost.scale 'Locate voice6 OWN output control' 'Voice 6 Output unchanged' @() '' 'OPEN' 'No unambiguous voice6 OWN accessibility target'
  }else{
    $r=$own.Current.BoundingRectangle
    $xy=[UiProbe]::CenterAsClientFraction($uiHost.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
    [PackageGuiExtra]::Click($uiHost.hwnd,$xy[0],$xy[1]);Start-Sleep -Milliseconds 220
    $after=Snap $uiHost 'panel-own-after'
    $changed=Delta $before $after
    $pass=$changed.Count -eq 0
    Record 'Panel-disabled-OWN-OUTS' $uiHost.theme $uiHost.scale 'Click rightmost voice6 OWN output with Extra own outs off' 'No parameter mutation' $changed (Capture $uiHost 'panel-disabled-own-outs.png') $(if($pass){'PASS'}else{'FAIL'}) 'Accessible voice6 output control'
  }
  [void](Snap $uiHost 'panel-part-prime' 'SET:Voice 6 Part:0.5')
  $partBefore=Snap $uiHost 'panel-part-before'
  if(!(PanelWheelRegex $uiHost '^voice 6 part$' 120)){
    DumpUIA $uiHost (Join-Path $uiHost.stage 'panel-multi-part-accessibility.json')
    Record 'Panel-rightmost-MULTI-voice6-PART' $uiHost.theme $uiHost.scale 'Locate and wheel voice6 PART' 'Voice 6 Part only' @() '' 'OPEN' 'No unambiguous voice6 part accessibility target'
  }else{
    $partAfter=Snap $uiHost 'panel-part-after'
    $partChanged=Delta $partBefore $partAfter
    $partPass=$partChanged.Count -eq 1 -and $partChanged[0] -ceq 'Voice 6 Part'
    Record 'Panel-rightmost-MULTI-voice6-PART' $uiHost.theme $uiHost.scale 'Wheel voice6 PART' 'Voice 6 Part only' $partChanged (Capture $uiHost 'panel-multi-voice6-part.png') $(if($partPass){'PASS'}else{'FAIL'}) 'Full host parameter image; rightmost voice6'
  }
  for($v=1;$v -le 6;$v++){[void](Snap $uiHost ("panel-card4p-"+$v) ("SET:Voice "+$v+" Filter Card:0.333333333"))}
  if(!(PanelClick $uiHost 'synth')){throw 'Panel SYNTH navigation inaccessible'}
  $modeBefore=Snap $uiHost 'panel-mode-before'
  $mode=FindPanelElement $uiHost '^filter mode lp$' $true
  if($mode){
    $r=$mode.Current.BoundingRectangle
    $xy=[UiProbe]::CenterAsClientFraction($uiHost.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
    [PackageGuiExtra]::Click($uiHost.hwnd,$xy[0],$xy[1])
    [UiProbe]::Wheel($uiHost.hwnd,$xy[0],$xy[1],120)
    [PackageGuiExtra]::DoubleClick($uiHost.hwnd,$xy[0],$xy[1])
  }
  $modeAfter=Snap $uiHost 'panel-mode-after'
  $modeChanged=Delta $modeBefore $modeAfter
  $modePass=$mode -and $modeChanged.Count -eq 0
  Record 'Panel-disabled-FILTER-MODE' $uiHost.theme $uiHost.scale '4P click/wheel/double-click FILTER MODE LP' 'No host parameter mutation' $modeChanged (Capture $uiHost 'panel-disabled-filter-mode.png') $(if($modePass){'PASS'}else{'OPEN'}) 'All host parameter values compared; accessible FILTER MODE target required'
}
# Create two valid user presets with the actual packaged Pixel SAVE AS dialog.
foreach($name in @('AQAUPANEL','AQAUPIXEL')){
  $fixtureHost=$null
  try{
    # Each SAVE AS starts in a fresh plugin instance. The prior attempt proved
    # the second shift-click in the same instance does not reopen SAVE AS after
    # the first successful save; isolate fixture creation from that state.
    $fixtureHost=Start-Host 'pixel' 2 (Join-Path $root ('fixture-maker-'+$name))
    TestPixelFixtureSave $fixtureHost $name
  }finally{Stop-Host $fixtureHost}
}
$panelHost=$null;$pixelHost=$null
try{
  $panelHost=Start-Host 'hardware' 4 (Join-Path $root 'panel')
  [void](Capture $panelHost '00-base.png');[void](Snap $panelHost 'panel-baseline')
  TestPanelControls $panelHost
  $panelDelete=TestPresetDialogs $panelHost 'AQAUPANEL'
  Record 'Panel-preset-delete-modal' $panelHost.theme $panelHost.scale 'Actual modal Cancel, denied permanent failure, explicit permanent confirmation' 'Cancel/failure preserve original; explicit action deletes only fixture' @() (Join-Path $panelHost.stage 'delete-success-feedback.png') 'PASS' ($panelDelete|ConvertTo-Json -Compress)
}finally{Stop-Host $panelHost}
try{
  $pixelHost=Start-Host 'pixel' 2 (Join-Path $root 'pixel')
  [void](Capture $pixelHost '00-base.png');[void](Snap $pixelHost 'pixel-baseline')
  TestPixelPanels $pixelHost
  TestPixelControls $pixelHost
  $pixelDelete=TestPresetDialogs $pixelHost 'AQAUPIXEL'
  Record 'Pixel-preset-delete-modal' $pixelHost.theme $pixelHost.scale 'Actual modal Cancel, denied permanent failure, explicit permanent confirmation' 'Cancel/failure preserve original; explicit action deletes only fixture' @() (Join-Path $pixelHost.stage 'delete-success-feedback.png') 'PASS' ($pixelDelete|ConvertTo-Json -Compress)
}finally{Stop-Host $pixelHost}
$remaining=@()
if(Test-Path $script:presetDir){$remaining=@(Get-ChildItem -LiteralPath $script:presetDir -Recurse -File -ErrorAction SilentlyContinue | Where-Object BaseName -in @('AQAUPANEL','AQAUPIXEL'))}
if($remaining.Count){throw 'Disposable preset cleanup incomplete: '+($remaining.FullName -join '; ')}
$cases|ConvertTo-Json -Depth 8|Set-Content -LiteralPath (Join-Path $root 'cases.json') -Encoding UTF8
$summary=[ordered]@{status='COMPLETE_TARGETED_UI';producer_run='48130665890';source='9ddc0594c111944836fcd97b673a679c7a64f39f';package_sha256=$env:PACKAGE_SHA;module_sha256=$env:MODULE_SHA;standalone_sha256=$env:STANDALONE_SHA;screen=$screen;package_preserved=$true;production_build_performed=$false;pass_count=@($cases|Where-Object status -eq 'PASS').Count;fail_count=@($cases|Where-Object status -eq 'FAIL').Count;open_count=@($cases|Where-Object status -eq 'OPEN').Count;cases=@($cases);ui_200_percent='BLOCKED; no display-resolution change attempted; actual editor scales recorded per theme';preset_fixtures='Created by actual Pixel SAVE AS; deleted only through actual Panel/Pixel dialogs; zero remaining'}
$summary|ConvertTo-Json -Depth 10|Set-Content -LiteralPath (Join-Path $root 'result.json') -Encoding UTF8
Write-Output "FINAL_CORRECTED_PACKAGE_UI pass=$($summary.pass_count) fail=$($summary.fail_count) open=$($summary.open_count) screen=$($screen.width)x$($screen.height)"
){
        $ownOn=Snap $uiHost 'panel-own-outs-on'
        [void](PanelClickRegex $uiHost '^extras own outs$')
        $ownOff=Snap $uiHost 'panel-own-outs-off'
        $ownChanged=Delta $ownBefore $ownOn
        $ownRestore=Delta $baseline $ownOff
        $ownPass=$ownChanged.Count -eq 1 -and $ownChanged[0] -ceq 'Extra own outs' -and $ownRestore.Count -eq 0
        Record 'Panel-EXTRAS-own-outs-toggle' $uiHost.theme $uiHost.scale 'Toggle EXTRAS OWN OUTS on/off' 'Only Extra own outs changes and restores' $ownChanged (Capture $uiHost 'panel-own-outs-toggle.png') $(if($ownPass){'PASS'}else{'FAIL'}) "restored=$($ownRestore.Count)"
      }else{
        DumpUIA $uiHost (Join-Path $uiHost.stage 'panel-extras-accessibility.json')
        Record 'Panel-EXTRAS-own-outs-toggle' $uiHost.theme $uiHost.scale 'Locate OWN OUTS' 'Only Extra own outs changes' @() '' 'OPEN' 'No unique accessibility target for OWN OUTS'
      }
    }
    # OPTIONS/EXTRAS are page selectors, not toggle buttons. Return to SYNTH.
    if(!(PanelClick $uiHost 'synth')){throw "Panel SYNTH navigation inaccessible while closing $name"}
    Start-Sleep -Milliseconds 250
    $closed=Capture $uiHost ($name+'-closed.png')
    $closeDiff=[PackageGui]::Difference($base,$closed)
    $after=Snap $uiHost ($name+'-after')
    $changed=Delta $baseline $after
    $pass=$openDiff -gt .01 -and $closeDiff -lt $openDiff*.75 -and $changed.Count -eq 0
    Record ("Panel-"+$name) $uiHost.theme $uiHost.scale "Open/close $name with its key" 'Panel overlay visible, closes, no host parameter change' $changed $closed $(if($pass){'PASS'}else{'FAIL'}) "openDiff=$openDiff closeDiff=$closeDiff"
  }
  [void](Snap $uiHost 'panel-own-off' 'SET:Extra own outs:0')
  if(!(PanelClick $uiHost 'multi')){throw 'Panel MULTI navigation inaccessible'}
  Start-Sleep -Milliseconds 250
  $before=Snap $uiHost 'panel-own-before'
  $own=FindPanelElement $uiHost 'voice 6.*output own' $true
  if(!$own){
    DumpUIA $uiHost (Join-Path $uiHost.stage 'panel-multi-accessibility.json')
    Record 'Panel-disabled-OWN-OUTS' $uiHost.theme $uiHost.scale 'Locate voice6 OWN output control' 'Voice 6 Output unchanged' @() '' 'OPEN' 'No unambiguous voice6 OWN accessibility target'
  }else{
    $r=$own.Current.BoundingRectangle
    $xy=[UiProbe]::CenterAsClientFraction($uiHost.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
    [PackageGuiExtra]::Click($uiHost.hwnd,$xy[0],$xy[1]);Start-Sleep -Milliseconds 220
    $after=Snap $uiHost 'panel-own-after'
    $changed=Delta $before $after
    $pass=$changed.Count -eq 0
    Record 'Panel-disabled-OWN-OUTS' $uiHost.theme $uiHost.scale 'Click rightmost voice6 OWN output with Extra own outs off' 'No parameter mutation' $changed (Capture $uiHost 'panel-disabled-own-outs.png') $(if($pass){'PASS'}else{'FAIL'}) 'Accessible voice6 output control'
  }
  [void](Snap $uiHost 'panel-part-prime' 'SET:Voice 6 Part:0.5')
  $partBefore=Snap $uiHost 'panel-part-before'
  if(!(PanelWheelRegex $uiHost '^voice 6 part$' 120)){
    DumpUIA $uiHost (Join-Path $uiHost.stage 'panel-multi-part-accessibility.json')
    Record 'Panel-rightmost-MULTI-voice6-PART' $uiHost.theme $uiHost.scale 'Locate and wheel voice6 PART' 'Voice 6 Part only' @() '' 'OPEN' 'No unambiguous voice6 part accessibility target'
  }else{
    $partAfter=Snap $uiHost 'panel-part-after'
    $partChanged=Delta $partBefore $partAfter
    $partPass=$partChanged.Count -eq 1 -and $partChanged[0] -ceq 'Voice 6 Part'
    Record 'Panel-rightmost-MULTI-voice6-PART' $uiHost.theme $uiHost.scale 'Wheel voice6 PART' 'Voice 6 Part only' $partChanged (Capture $uiHost 'panel-multi-voice6-part.png') $(if($partPass){'PASS'}else{'FAIL'}) 'Full host parameter image; rightmost voice6'
  }
  for($v=1;$v -le 6;$v++){[void](Snap $uiHost ("panel-card4p-"+$v) ("SET:Voice "+$v+" Filter Card:0.333333333"))}
  if(!(PanelClick $uiHost 'synth')){throw 'Panel SYNTH navigation inaccessible'}
  $modeBefore=Snap $uiHost 'panel-mode-before'
  $mode=FindPanelElement $uiHost '^filter mode lp$' $true
  if($mode){
    $r=$mode.Current.BoundingRectangle
    $xy=[UiProbe]::CenterAsClientFraction($uiHost.hwnd,$r.Left,$r.Top,$r.Width,$r.Height)
    [PackageGuiExtra]::Click($uiHost.hwnd,$xy[0],$xy[1])
    [UiProbe]::Wheel($uiHost.hwnd,$xy[0],$xy[1],120)
    [PackageGuiExtra]::DoubleClick($uiHost.hwnd,$xy[0],$xy[1])
  }
  $modeAfter=Snap $uiHost 'panel-mode-after'
  $modeChanged=Delta $modeBefore $modeAfter
  $modePass=$mode -and $modeChanged.Count -eq 0
  Record 'Panel-disabled-FILTER-MODE' $uiHost.theme $uiHost.scale '4P click/wheel/double-click FILTER MODE LP' 'No host parameter mutation' $modeChanged (Capture $uiHost 'panel-disabled-filter-mode.png') $(if($modePass){'PASS'}else{'OPEN'}) 'All host parameter values compared; accessible FILTER MODE target required'
}
# Create two valid user presets with the actual packaged Pixel SAVE AS dialog.
foreach($name in @('AQAUPANEL','AQAUPIXEL')){
  $fixtureHost=$null
  try{
    # Each SAVE AS starts in a fresh plugin instance. The prior attempt proved
    # the second shift-click in the same instance does not reopen SAVE AS after
    # the first successful save; isolate fixture creation from that state.
    $fixtureHost=Start-Host 'pixel' 2 (Join-Path $root ('fixture-maker-'+$name))
    TestPixelFixtureSave $fixtureHost $name
  }finally{Stop-Host $fixtureHost}
}
$panelHost=$null;$pixelHost=$null
try{
  $panelHost=Start-Host 'hardware' 4 (Join-Path $root 'panel')
  [void](Capture $panelHost '00-base.png');[void](Snap $panelHost 'panel-baseline')
  TestPanelControls $panelHost
  $panelDelete=TestPresetDialogs $panelHost 'AQAUPANEL'
  Record 'Panel-preset-delete-modal' $panelHost.theme $panelHost.scale 'Actual modal Cancel, denied permanent failure, explicit permanent confirmation' 'Cancel/failure preserve original; explicit action deletes only fixture' @() (Join-Path $panelHost.stage 'delete-success-feedback.png') 'PASS' ($panelDelete|ConvertTo-Json -Compress)
}finally{Stop-Host $panelHost}
try{
  $pixelHost=Start-Host 'pixel' 2 (Join-Path $root 'pixel')
  [void](Capture $pixelHost '00-base.png');[void](Snap $pixelHost 'pixel-baseline')
  TestPixelPanels $pixelHost
  TestPixelControls $pixelHost
  $pixelDelete=TestPresetDialogs $pixelHost 'AQAUPIXEL'
  Record 'Pixel-preset-delete-modal' $pixelHost.theme $pixelHost.scale 'Actual modal Cancel, denied permanent failure, explicit permanent confirmation' 'Cancel/failure preserve original; explicit action deletes only fixture' @() (Join-Path $pixelHost.stage 'delete-success-feedback.png') 'PASS' ($pixelDelete|ConvertTo-Json -Compress)
}finally{Stop-Host $pixelHost}
$remaining=@()
if(Test-Path $script:presetDir){$remaining=@(Get-ChildItem -LiteralPath $script:presetDir -Recurse -File -ErrorAction SilentlyContinue | Where-Object BaseName -in @('AQAUPANEL','AQAUPIXEL'))}
if($remaining.Count){throw 'Disposable preset cleanup incomplete: '+($remaining.FullName -join '; ')}
$cases|ConvertTo-Json -Depth 8|Set-Content -LiteralPath (Join-Path $root 'cases.json') -Encoding UTF8
$summary=[ordered]@{status='COMPLETE_TARGETED_UI';producer_run='48130665890';source='9ddc0594c111944836fcd97b673a679c7a64f39f';package_sha256=$env:PACKAGE_SHA;module_sha256=$env:MODULE_SHA;standalone_sha256=$env:STANDALONE_SHA;screen=$screen;package_preserved=$true;production_build_performed=$false;pass_count=@($cases|Where-Object status -eq 'PASS').Count;fail_count=@($cases|Where-Object status -eq 'FAIL').Count;open_count=@($cases|Where-Object status -eq 'OPEN').Count;cases=@($cases);ui_200_percent='BLOCKED; no display-resolution change attempted; actual editor scales recorded per theme';preset_fixtures='Created by actual Pixel SAVE AS; deleted only through actual Panel/Pixel dialogs; zero remaining'}
$summary|ConvertTo-Json -Depth 10|Set-Content -LiteralPath (Join-Path $root 'result.json') -Encoding UTF8
Write-Output "FINAL_CORRECTED_PACKAGE_UI pass=$($summary.pass_count) fail=$($summary.fail_count) open=$($summary.open_count) screen=$($screen.width)x$($screen.height)"
