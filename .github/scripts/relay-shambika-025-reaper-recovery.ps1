# Hosted Windows orchestration for the single-instance REAPER campaign only.
param(
  [Parameter(Mandatory)] [string] $Lua,
  [Parameter(Mandatory)] [string] $Evidence
)
$ErrorActionPreference = 'Stop'
[System.Diagnostics.Process]::GetCurrentProcess().PriorityClass = 'BelowNormal'
$root = $env:REAPER_TEST_ROOT
$hostExe = $env:REAPER_TEST_EXE
$vst = [IO.Path]::GetFullPath($env:SHAMBIKA_VST3_PATH)
$scriptPath = (Resolve-Path -LiteralPath $Lua).Path
$Evidence = (Resolve-Path -LiteralPath $Evidence).Path
$expected = $env:SHAMBIKA_VST3_SHA256
$cfg = Join-Path $root 'reaper.ini'
$logPath = Join-Path $root 'reaper-torture.log'
$project = Join-Path $root 'reaper-torture.rpp'
$phases = [Collections.Generic.List[object]]::new()
$status = [ordered]@{
  workflow_run=$env:GITHUB_RUN_ID; workflow_attempt=$env:GITHUB_RUN_ATTEMPT; workflow_head=$env:GITHUB_SHA
  source=$env:SHAMBIKA_SOURCE; tree=$env:SHAMBIKA_TREE; producer_run=$env:SHAMBIKA_PACKAGE_RUN
  package_sha256=$env:SHAMBIKA_ZIP_SHA256; expected_vst3_sha256=$expected
  lua_sha256=(Get-FileHash -LiteralPath $scriptPath).Hash.ToLowerInvariant()
  result='FAIL'; audio='REAPER 7.86/x64 Dummy Audio, 48 kHz / 512 frames'
  phases=$phases; error=$null
}
function Read-AuditLog {
  if (!(Test-Path -LiteralPath $logPath -PathType Leaf)) { return '' }
  if ((Get-Item -LiteralPath $logPath).Length -gt 256KB) { throw 'Unexpectedly large REAPER audit log' }
  # The Lua writer opens and closes individually; share reads during a concurrent short write.
  $stream = [IO.File]::Open($logPath, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
  $reader = [IO.StreamReader]::new($stream)
  try { return $reader.ReadToEnd() } finally { $reader.Dispose() }
}
function Test-Marker([string]$log, [string]$marker) {
  return $log -match ('(?m)^[0-9]{2}:[0-9]{2}:[0-9]{2} ' + [regex]::Escape($marker) + '\r?$')
}
function Run-Phase([string]$phase, [string[]]$argsForPhase, [string]$loadMarker, [string]$terminalMarker) {
  $p = [System.Diagnostics.Process]::new()
  $p.StartInfo.FileName = $hostExe
  $p.StartInfo.WorkingDirectory = $root
  $p.StartInfo.UseShellExecute = $false
  $p.StartInfo.Environment['SHAMBIKA_REAPER_PHASE'] = $phase
  foreach ($arg in (@('-newinst','-nosplash','-ignoreerrors','-cfgfile',$cfg) + $argsForPhase + @($scriptPath))) {
    $p.StartInfo.ArgumentList.Add($arg)
  }
  $record = [ordered]@{
    phase=$phase; pid=$null; started_utc=$null; finished_utc=$null; exit_code=$null
    mapped_vst3_path=$null; mapped_vst3_sha256=$null
    required_marker=$terminalMarker; terminal_seen=$false; close_mode=$null; confirmed_exit=$false
    module_enumeration_last_error=$null
  }
  $phases.Add($record)
  $started = $false
  try {
    $started = $p.Start()
    if (!$started) { throw "REAPER process failed to start ($phase)" }
    $record.pid = $p.Id
    $record.started_utc = $p.StartTime.ToUniversalTime().ToString('o')
    $p.PriorityClass = 'BelowNormal'
    $timer = [Diagnostics.Stopwatch]::StartNew()
    while (!$p.HasExited -and $timer.Elapsed.TotalSeconds -lt 150) {
      $progress = Read-AuditLog
      if ($progress -match '(?m)^\d{2}:\d{2}:\d{2} FAIL ') { throw "REAPER Lua assertion failed ($phase)" }
      if (!$record.mapped_vst3_path -and (Test-Marker $progress $loadMarker)) {
        $mods = @()
        try {
          $p.Refresh()
          $mods = @($p.Modules | Where-Object { $_.ModuleName -ieq 'Shambika.vst3' })
        } catch {
          $record.module_enumeration_last_error = $_.Exception.Message
        }
        if ($mods.Count -gt 0) {
          if ($mods.Count -ne 1 -or [IO.Path]::GetFullPath($mods[0].FileName) -ine $vst) {
            throw "REAPER mapped a noncanonical or ambiguous Shambika VST3 ($phase)"
          }
          $record.mapped_vst3_path = $mods[0].FileName
          $record.mapped_vst3_sha256 = (Get-FileHash -LiteralPath $record.mapped_vst3_path).Hash.ToLowerInvariant()
          if ($record.mapped_vst3_sha256 -cne $expected) { throw "Wrong mapped VST3 hash ($phase)" }
        }
      }
      if (Test-Marker $progress $terminalMarker) { $record.terminal_seen = $true; break }
      Start-Sleep -Milliseconds 150
      $p.Refresh()
    }
    if (!$record.terminal_seen) { throw "REAPER $phase did not reach $terminalMarker" }
    if (!$record.mapped_vst3_path) { throw "No live exact-module witness for REAPER $phase" }
  } finally {
    if ($started) {
      $p.Refresh()
      if ($p.HasExited) { $record.close_mode = 'already_exited' }
      elseif ($p.CloseMainWindow() -and $p.WaitForExit(5000)) { $record.close_mode = 'window_close' }
      else {
        # This mirrors the accepted hosted harness fallback; never silently call it a graceful close.
        if (!$p.HasExited) {
          $p.Kill()
          $record.close_mode = 'forced_cleanup'
          if (!$p.WaitForExit(10000)) { throw "REAPER process $($p.Id) did not exit ($phase)" }
        } else { $record.close_mode = 'window_close' }
      }
      $p.WaitForExit()
      $record.confirmed_exit = $p.HasExited
      $record.finished_utc = $p.ExitTime.ToUniversalTime().ToString('o')
      $record.exit_code = $p.ExitCode
    }
    $p.Dispose()
    Read-AuditLog | Write-Host
  }
}
try {
  if (Test-Path -LiteralPath $logPath) { throw 'Refusing to reuse a prior log' }
  if (!(Test-Path -LiteralPath $cfg -PathType Leaf) -or !(Test-Path -LiteralPath $hostExe -PathType Leaf)) {
    throw 'REAPER 7.86 runner or isolated config missing'
  }
  $gate = Get-Content -LiteralPath (Join-Path $Evidence 'lua-syntax.json') -Raw | ConvertFrom-Json
  if ($gate.result -cne 'PASS' -or $gate.lua -cne 'Lua 5.4' -or $gate.sha256 -cne $status.lua_sha256) {
    throw 'Missing or different exact-script syntax witness'
  }
  if ((Get-FileHash -LiteralPath $vst).Hash.ToLowerInvariant() -cne $expected) {
    throw 'Package module changed before live execution'
  }
  Run-Phase 'create' @('-new') 'PASS scan/instantiate' 'PASS PHASE1'
  if (!$phases[0].confirmed_exit) { throw 'Prior process not confirmed exited' }
  if (!(Test-Path -LiteralPath $project -PathType Leaf)) { throw 'Missing saved torture project' }
  $status['saved_rpp_sha256'] = (Get-FileHash -LiteralPath $project).Hash.ToLowerInvariant()
  Run-Phase 'reopen' @($project) 'PASS fresh project reload' 'PASS COMPLETE'
  if (!$phases[1].confirmed_exit -or [DateTime]$phases[1].started_utc -lt [DateTime]$phases[0].finished_utc) {
    throw 'Fresh-process chronology not proven'
  }
  $finalLog = Read-AuditLog
  if ($finalLog -notmatch '(?m)^\d{2}:\d{2}:\d{2} MIDI_WINDOW_CONTINUOUS .*last_note_off=9\.6\d+\r?$') {
    throw 'MIDI project-tail witness absent'
  }
  $status.result = 'PASS'
} catch {
  $status.error = $_.Exception.Message
  throw
} finally {
  $status | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $Evidence 'reaper-single-host-terminal.json') -Encoding utf8
}
