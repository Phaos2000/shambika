[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Package,
    [Parameter(Mandatory)][string]$Evidence
)
$ErrorActionPreference='Stop'
if ($env:GITHUB_ACTIONS -cne 'true' -or $env:RUNNER_OS -cne 'Windows') {throw 'Use disposable Windows Actions host only'}
Add-Type -Path (Join-Path $PSScriptRoot 'PackageGui.cs') -ReferencedAssemblies System.Drawing
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
[void][PackageGui]::SetProcessDPIAware()
$package=(Get-Item -LiteralPath $Package).FullName
$exe=(Get-Item -LiteralPath (Join-Path $package 'Shambika.exe')).FullName
$realHash=(Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash.ToLowerInvariant()
if($realHash -cne $env:STANDALONE_SHA){throw 'Packaged executable SHA mismatch'}
$dir=(New-Item -ItemType Directory -Force -Path (Join-Path $Evidence 'panel-seq-step16')).FullName
$settingsDir=Join-Path ([Environment]::GetFolderPath('ApplicationData')) 'Shambika'
[void](New-Item -ItemType Directory -Force -Path $settingsDir)
[IO.File]::WriteAllText((Join-Path $settingsDir 'Shambika.settings'),'<PROPERTIES><VALUE name="theme" val="hardware"/></PROPERTIES>')
$seqX=654.0/1008.0
$seqY=564.0/648.0
function LocateTarget([IntPtr]$hwnd) {
    $ui=[System.Windows.Automation.AutomationElement]::FromHandle($hwnd)
    $children=$ui.FindAll([System.Windows.Automation.TreeScope]::Descendants,[System.Windows.Automation.Condition]::TrueCondition)
    $rows=@(foreach($idx in 0..($children.Count-1)) {
        $node=$children.Item($idx)
        if($node.Current.Name -match 'seq 2|sequence|\\b16\\b') {
            [pscustomobject]@{name=$node.Current.Name;role=$node.Current.ControlType.ProgrammaticName}
        }
    })
    $rows | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $dir 'accessible-seq-controls.json') -Encoding UTF8
    $matching=@(foreach($idx in 0..($children.Count-1)) {
        $node=$children.Item($idx)
        if($node.Current.Name -ceq 'seq 2 16') {$node}
    })
    if($matching.Count -ne 1){throw "Unable to identify unique seq 2 16 editor control; matches=$($matching.Count)"}
    return $matching[0]
}
function SetStep([IntPtr]$hwnd,[double]$value) {
    $control=LocateTarget $hwnd
    $pattern=$control.GetCurrentPattern([System.Windows.Automation.RangeValuePattern]::Pattern)
    if($null -eq $pattern){throw 'SEQ 2 16 is not an accessible range control'}
    if($pattern.Current.IsReadOnly -or $pattern.Current.Minimum -gt $value -or $pattern.Current.Maximum -lt $value){throw 'SEQ 2 16 range invalid'}
    $pattern.SetValue($value)
    Start-Sleep -Milliseconds 500
    $control=LocateTarget $hwnd
    $current=$control.GetCurrentPattern([System.Windows.Automation.RangeValuePattern]::Pattern).Current.Value
    if([Math]::Abs($current-$value) -gt 0.00001){throw "SEQ 2 16 current value did not become ${value}: $current"}
    return $current
}
function DifferenceScore([string]$before,[string]$after) {
    $a=[System.Drawing.Bitmap]::new($before)
    $b=[System.Drawing.Bitmap]::new($after)
    try {
        if($a.Width -ne $b.Width -or $a.Height -ne $b.Height){throw 'Window geometry changed between images'}
        # Default 1x Panel is 1008x648; the difference in height is the
        # window's non-client title bar. The right LCD cell maps to glyph 39.
        $ox=[int][Math]::Round(($a.Width-1008)/2.0)
        $oy=$a.Height-648
        if($ox -lt 0 -or $ox -gt 16 -or $oy -lt 0 -or $oy -gt 54){throw "Unexpected Panel capture geometry $($a.Width)x$($a.Height)"}
        $xLast=$ox+212+39*14
        $yLast=$oy+87
        $changed=0;$changedRow=@{}
        $leaks=0
        for($y=0;$y -lt 16;$y++) {
            for($x=0;$x -lt 10;$x++) {
                $old=$a.GetPixel($xLast+$x,$yLast+$y)
                $new=$b.GetPixel($xLast+$x,$yLast+$y)
                $delta=[Math]::Abs([int]$old.R-[int]$new.R)+[Math]::Abs([int]$old.G-[int]$new.G)+[Math]::Abs([int]$old.B-[int]$new.B)
                if($delta -gt 40){$changed++;$changedRow[[int]($y/2)]=1}
            }
            for($x=14;$x -le 33;$x++) {
                $old=$a.GetPixel($xLast+$x,$yLast+$y)
                $new=$b.GetPixel($xLast+$x,$yLast+$y)
                $delta=[Math]::Abs([int]$old.R-[int]$new.R)+[Math]::Abs([int]$old.G-[int]$new.G)+[Math]::Abs([int]$old.B-[int]$new.B)
                if($delta -gt 40){$leaks++}
            }
        }
        if($changed -lt 35 -or $changedRow.Count -lt 6){throw "Rightmost cell did not change through six or more bar rows: pixels=$changed rows=$($changedRow.Count)"}
        if($leaks -gt 2){throw "Changes found outside rightmost LCD cell: $leaks pixels"}
        return [pscustomobject]@{capture_width=$a.Width;capture_height=$a.Height;last_cell_x=$xLast;last_cell_y=$yLast;last_cell_changed_pixels=$changed;last_cell_changed_dot_rows=$changedRow.Count;outside_lcd_cell_changed_pixels=$leaks;minimum_one_dot_to_maximum_eight_dots=($changedRow.Count -ge 6)}
    } finally {$a.Dispose();$b.Dispose()}
}
$p=$null
$result=[ordered]@{status='started';source=$env:BUILD_SHA;native_run=$env:NATIVE_RUN;zip_sha256=$env:PACKAGE_SHA;loaded_binary=$exe;loaded_binary_sha256=$realHash}
try {
    $p=Start-Process -FilePath $exe -PassThru
    $result.pid=$p.Id
    $timer=[Diagnostics.Stopwatch]::StartNew();$hwnd=[IntPtr]::Zero
    while($timer.Elapsed.TotalSeconds -lt 45 -and $hwnd -eq [IntPtr]::Zero) {
        $p.Refresh()
        if($p.HasExited){throw "Packaged executable exited before editor test: $($p.ExitCode)"}
        $hwnd=[PackageGui]::FindEditor($p.Id)
        if($hwnd -eq [IntPtr]::Zero){Start-Sleep -Milliseconds 200}
    }
    if($hwnd -eq [IntPtr]::Zero){throw 'No packaged Panel editor window'}
    if($p.MainModule.FileName -ine $exe){throw 'Packaged executable was not the loaded process'}
    [PackageGui]::Click($hwnd,$seqX,$seqY)
    Start-Sleep -Milliseconds 650
    [PackageGui]::Capture($hwnd,(Join-Path $dir '01-seq-page.png'))
    $result.step_16_min=SetStep $hwnd 0.0
    Start-Sleep -Milliseconds 3000
    $before=Join-Path $dir '02-seq2-step16-min.png'
    [PackageGui]::Capture($hwnd,$before)
    $result.step_16_max=SetStep $hwnd 1.0
    Start-Sleep -Milliseconds 3000
    $after=Join-Path $dir '03-seq2-step16-max.png'
    [PackageGui]::Capture($hwnd,$after)
    $result.lcd=DifferenceScore $before $after
    $p.Refresh()
    if($p.HasExited){throw 'Shambika crashed or exited while editing SEQ 2, step 16'}
    $result.status='passed'
}catch{
    $result.status='failed'
    $result.error=$_.Exception.Message
    throw
}finally{
    if($p) {
        $p.Refresh()
        if(!$p.HasExited) {
            [void]$p.CloseMainWindow()
            if(!$p.WaitForExit(4000)) {$result.normal_close=$false;$p.Kill();$p.WaitForExit()}
            else{$result.normal_close=$true}
        } else {$result.normal_close=$false;$result.exit_code=$p.ExitCode}
        if($p.HasExited){$result.exit_code=$p.ExitCode}
        $p.Dispose()
    }
    $result|ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $dir 'result.json') -Encoding UTF8
}
if(!$result.normal_close -or $result.exit_code -ne 0){throw 'Standalone failed to close normally after GUI test'}
$result|ConvertTo-Json -Depth 8
