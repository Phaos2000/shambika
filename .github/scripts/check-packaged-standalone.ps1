param(
    [Parameter(Mandatory)][string]$PackageDir,
    [Parameter(Mandatory)][string]$ExpectedExeHash,
    [Parameter(Mandatory)][string]$Evidence
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes
$exe = (Get-Item -LiteralPath (Join-Path $PackageDir 'Shambika.exe')).FullName
$hash = (Get-FileHash -LiteralPath $exe).Hash
if ($hash -ne $ExpectedExeHash) { throw 'Extracted standalone identity mismatch' }
$runtime = Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64'
if ($runtime.Installed -ne 1) { throw 'x64 VC runtime missing' }
$startup = @()
foreach ($round in 1,2) {
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $p = Start-Process -FilePath $exe -WorkingDirectory $PackageDir -PassThru
    try {
        $ok = $false
        while ($clock.Elapsed.TotalSeconds -lt 45) {
            Start-Sleep -Milliseconds 250
            $p.Refresh()
            if ($p.HasExited) { throw "Standalone exited early: $($p.ExitCode)" }
            if ($p.MainWindowHandle -ne 0 -and $p.MainWindowTitle -like '*Shambika*' -and $p.Responding) { $ok = $true; break }
        }
        if (!$ok) { throw 'Standalone did not present a responsive window' }
        $millis = $clock.ElapsedMilliseconds
        if ($p.MainModule.FileName -ine $exe) { throw 'OS reports another standalone image' }
        $ui = [System.Windows.Automation.AutomationElement]::FromHandle($p.MainWindowHandle)
        $rect = $ui.Current.BoundingRectangle
        if ($ui.Current.ProcessId -ne $p.Id -or $rect.Width -lt 100 -or $rect.Height -lt 100) { throw 'Invalid editor surface' }
        Start-Sleep -Seconds 3
        $p.Refresh()
        if (!$p.Responding -or $p.HasExited) { throw 'Standalone stopped responding after startup' }
        $title = $p.MainWindowTitle
        $dimensions = @($rect.Width,$rect.Height)
        if (!$p.CloseMainWindow() -or !$p.WaitForExit(20000)) { throw 'Normal standalone close failed' }
        $p.Refresh()
        if ($p.ExitCode -ne 0) { throw "Standalone returned $($p.ExitCode)" }
        $startup += [pscustomobject]@{round=$round; pid=$p.Id; title=$title; dimensions=$dimensions; window_ms=$millis; exit_code=$p.ExitCode}
    } finally {
        if (!$p.HasExited) { $p.Kill(); $p.WaitForExit() }
        $p.Dispose()
    }
}
[ordered]@{executable=$exe; sha256=$hash; runtime=$runtime.Version; file_version=(Get-Item $exe).VersionInfo.FileVersion; windows=$startup} |
    ConvertTo-Json -Depth 6 | Tee-Object -FilePath (Join-Path $Evidence 'standalone.json')
