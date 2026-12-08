param(
    [Parameter(Mandatory)][string]$Package,
    [Parameter(Mandatory)][string]$Reaper,
    [Parameter(Mandatory)][string]$Evidence
)
$ErrorActionPreference='Stop'
if($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_OS -ne 'Windows'){throw 'This probe uses a disposable Windows Actions runner'}
Add-Type -Path (Join-Path $PSScriptRoot 'PackageGui.cs') -ReferencedAssemblies System.Drawing
[void][PackageGui]::SetProcessDPIAware()
$dir=(New-Item -ItemType Directory -Path (Join-Path $Evidence 'editor-help') -Force).FullName
$root=(Get-Item $Package).FullName
$vst=Join-Path $root 'Shambika.vst3'
$installedParent=Join-Path $env:CommonProgramFiles 'VST3'
$installed=Join-Path $installedParent 'Shambika.vst3'
if(Test-Path $installed){throw 'Unexpected pre-existing Shambika installation'}
[void](New-Item -ItemType Directory -Force -Path $installedParent)
Copy-Item -LiteralPath $vst -Destination $installed -Recurse
$module=(Get-Item (Join-Path $installed 'Contents/x86_64-win/Shambika.vst3')).FullName
if((Get-FileHash $module).Hash -ne $env:MODULE_SHA){throw 'Installed VST3 digest mismatch'}
$exe=(Get-Item (Join-Path $root 'Shambika.exe')).FullName
if((Get-FileHash $exe).Hash -ne $env:STANDALONE_SHA){throw 'Standalone digest mismatch'}
$settingDir=Join-Path ([Environment]::GetFolderPath('ApplicationData')) 'Shambika'
[void](New-Item -ItemType Directory -Force -Path $settingDir)
$settings=Join-Path $settingDir 'Shambika.settings'
$fixture=Join-Path $dir 'open-editor.lua'
@'
reaper.InsertTrackAtIndex(0,true)
local track=reaper.GetTrack(0,0)
local fx=reaper.TrackFX_AddByName(track,"VST3i: Shambika",false,-1)
assert(fx>=0,"could not instantiate installed Shambika")
reaper.TrackFX_Show(track,fx,3)
'@ | Set-Content -LiteralPath $fixture -Encoding ASCII
$rows=@()
foreach($format in 'standalone','vst3'){
    foreach($theme in 'pixel','hardware'){
        $row=[ordered]@{format=$format;theme=$theme;status='started'}
        $p=$null
        try{
            [IO.File]::WriteAllText($settings,('<PROPERTIES><VALUE name="theme" val="{0}"/></PROPERTIES>' -f $theme))
            if($format -eq 'standalone'){
                $p=Start-Process -FilePath $exe -PassThru
            }else{
                $ini=Join-Path $dir "$theme-reaper.ini"
                @('[REAPER]',"vstpath64=$installedParent","vstpath=$installedParent",'audiocfgopen=0','audiocloseinactive=0','numrecent=0','newprojdo=0','verchk=0','[audioconfig]','mode=4','dummy_srate=48000','dummy_blocksize=512') | Set-Content -LiteralPath $ini -Encoding ASCII
                $p=Start-Process -FilePath $Reaper -ArgumentList @('-newinst','-nosplash','-ignoreerrors','-cfgfile',('"{0}"' -f $ini),'-new',('"{0}"' -f $fixture)) -PassThru
            }
            $row.pid=$p.Id
            $timer=[Diagnostics.Stopwatch]::StartNew()
            $hwnd=[IntPtr]::Zero
            while($timer.Elapsed.TotalSeconds -lt 45 -and $hwnd -eq [IntPtr]::Zero){
                $p.Refresh()
                if($p.HasExited){throw "Host exited: $($p.ExitCode)"}
                $hwnd=[PackageGui]::FindEditor($p.Id)
                if($hwnd -eq [IntPtr]::Zero){Start-Sleep -Milliseconds 250}
            }
            if($hwnd -eq [IntPtr]::Zero){throw 'No visible JUCE editor window'}
            if($format -eq 'vst3'){
                $loaded=@((Get-Process -Id $p.Id).Modules | Where-Object ModuleName -ieq 'Shambika.vst3')
                if($loaded.Count -ne 1 -or $loaded[0].FileName -ine $module){throw 'Expected exact installed release VST3 path'}
                $row.loaded=$loaded[0].FileName
            }else{
                if($p.MainModule.FileName -ine $exe){throw 'Wrong extracted image'}
                $row.loaded=$exe
            }
            $base=Join-Path $dir "$format-$theme-editor.png"
            $help=Join-Path $dir "$format-$theme-help.png"
            $back=Join-Path $dir "$format-$theme-return.png"
            Start-Sleep -Milliseconds 1000
            $installedPanel=($format -eq 'vst3' -and $theme -eq 'hardware')
            if($installedPanel){[PackageGui]::Click($hwnd,.49,.12)}else{[PackageGui]::FocusEditor($hwnd)}
            Start-Sleep -Milliseconds 400
            [PackageGui]::Capture($hwnd,$base)
            [PackageGui]::Key($hwnd,112)
            Start-Sleep -Milliseconds 850
            [PackageGui]::Capture($hwnd,$help)
            $row.entry='F1'
            if($installedPanel -and [PackageGui]::Difference($base,$help) -lt .08){
                Copy-Item -LiteralPath $help -Destination (Join-Path $dir "$format-$theme-f1.png")
                [PackageGui]::Click($hwnd,.89,.069)
                Start-Sleep -Milliseconds 550
                $about=Join-Path $dir "$format-$theme-about.png"
                [PackageGui]::Capture($hwnd,$about)
                [PackageGui]::ClickPanelAboutHelp($hwnd,$about)
                Start-Sleep -Milliseconds 550
                [PackageGui]::Capture($hwnd,$help)
                $row.entry='Logo > About > Help'
            }
            if([PackageGui]::Difference($base,$help) -lt .08){throw 'Help did not open'}
            $topicViews=New-Object 'System.Collections.Generic.HashSet[string]'
            [void]$topicViews.Add((Get-FileHash -LiteralPath $help).Hash)
            for($topic=2;$topic -le 16;$topic++){
                if($installedPanel){[PackageGui]::Click($hwnd,95.0/1008,(79.0+18*($topic-1))/648)}else{[PackageGui]::Key($hwnd,39)}
                Start-Sleep -Milliseconds 280
                $view=Join-Path $dir ("{0}-{1}-topic-{2:D2}.png" -f $format,$theme,$topic)
                [PackageGui]::Capture($hwnd,$view)
                [void]$topicViews.Add((Get-FileHash -LiteralPath $view).Hash)
            }
            $row.distinct_topic_views=$topicViews.Count
            if($installedPanel){[PackageGui]::Click($hwnd,944.0/1008,54.0/648)}else{[PackageGui]::Key($hwnd,27)}
            Start-Sleep -Milliseconds 850
            [PackageGui]::Capture($hwnd,$back)
            $row.help_fraction=[PackageGui]::Difference($base,$help)
            $row.return_fraction=[PackageGui]::Difference($base,$back)
            if($row.help_fraction -lt 0.08 -or $row.return_fraction -gt ($row.help_fraction*0.45)){throw 'F1 and Escape did not produce a distinct, reversible editor view'}
            if($topicViews.Count -ne 16){throw 'Expected 16 distinct rendered topics'}
            $row.status='passed'
        }catch{
            $row.status='failed'
            $row.error=$_.Exception.Message
        }finally{
            if($p){
                if(!$p.HasExited){
                    if($format -eq 'standalone'){[void]$p.CloseMainWindow();[void]$p.WaitForExit(3000)}
                    if(!$p.HasExited){$p.Kill();$p.WaitForExit()}
                }
                $p.Dispose()
            }
        }
        $rows+=[pscustomobject]$row
        $rows | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $dir 'results.json') -Encoding UTF8
    }
}
foreach($format in 'standalone','vst3'){
    $pixel=Join-Path $dir "$format-pixel-editor.png"
    $panel=Join-Path $dir "$format-hardware-editor.png"
    if((Test-Path $pixel) -and (Test-Path $panel)){
        if([PackageGui]::Difference($pixel,$panel) -lt .12){throw "The two $format theme views were indistinguishable"}
    }
}
$rows | Format-Table -AutoSize
if(@($rows|Where-Object status -ne passed).Count){throw 'One or more package editor Help checks failed'}
