$ErrorActionPreference='Stop'
if($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_OS -ne 'Windows'){throw 'DISPOSABLE WINDOWS CI ONLY'}
$bundle=(Resolve-Path incoming/package/Shambika.vst3).Path
$pe=(Resolve-Path incoming/package/Shambika.vst3/Contents/x86_64-win/Shambika.vst3).Path
$evidence=(Resolve-Path evidence).Path
$roots=@((Join-Path $env:CommonProgramFiles 'VST3'),(Join-Path $env:LOCALAPPDATA 'Programs\Common\VST3'))
$placed=@()
$fixture=Join-Path $env:RUNNER_TEMP 'shambika-exact-fixture'
New-Item -ItemType Directory -Path $fixture | Out-Null
$result=[ordered]@{status='OPEN';source=$env:FROZEN;qa_commit=$env:GITHUB_SHA;run=$env:GITHUB_RUN_ID;module=$pe;module_sha256=$env:MODULE_SHA;host=$env:QA_EXE;host_sha256=(Get-FileHash $env:QA_EXE).Hash;physical_device_opened=$false;decoys=@();audit='OPEN'}
$monitor=$null
try {
  # Explicit physical mode must refuse ANY attempt without a separately
  # owner-validated lease. This negative check runs in disposable CI only.
  Remove-Item Env:\SHAMBIKA_025_EXACT_ASIO_GRANT_VALIDATED -ErrorAction SilentlyContinue
  $deniedOut=Join-Path $evidence 'asio-ungranted.stdout'
  $deniedErr=Join-Path $evidence 'asio-ungranted.stderr'
  $deny=Start-Process $env:QA_EXE -ArgumentList @('--vst3',('"{0}"' -f $bundle),'--studio-asio',('"{0}"' -f (Join-Path $evidence 'denied-asio')),'create') -Wait -PassThru -RedirectStandardOutput $deniedOut -RedirectStandardError $deniedErr
  if($deny.ExitCode -eq 0 -or (Get-Content $deniedErr -Raw) -notmatch 'Refusing physical ASIO without separately validated owner-issued lease'){throw 'Physical ASIO grant guard broken'}
  $result.physical_without_grant_rejected=$true
  # A real third-party VST3, not a renamed Shambika file.
  $dp=Join-Path $fixture 'dpf.zip'
  Invoke-WebRequest 'https://github.com/DISTRHO/DPF-Plugins/releases/download/v1.7/DPF-Plugins-v1.7-win64.zip' -OutFile $dp
  Expand-Archive $dp (Join-Path $fixture 'dpf')
  $third=@(Get-ChildItem (Join-Path $fixture 'dpf') -Recurse -Filter '*.vst3' -Directory | Where-Object { $_.Name -notmatch 'Shambika' } | Select-Object -First 1)
  if($third.Count -ne 1){throw 'No real third-party bundle in pinned DPF release'}
  $result.third_party_archive_sha256=(Get-FileHash $dp).Hash
  foreach($root in $roots){
    New-Item -ItemType Directory -Force -Path $root|Out-Null
    $same=Join-Path $root 'Shambika.vst3'
    $other=Join-Path $root $third[0].Name
    foreach($path in @($same,$other)){if(Test-Path -LiteralPath $path){throw "Existing plugin, refuse overwrite: $path"}}
    Copy-Item -LiteralPath $bundle -Destination $same -Recurse
    $placed+=$same
    Copy-Item -LiteralPath $third[0].FullName -Destination $other -Recurse
    $placed+=$other
    $samePe=Join-Path $same 'Contents\x86_64-win\Shambika.vst3'
    if((Get-FileHash $samePe).Hash -ne $env:MODULE_SHA){throw 'Same-class decoy hash mismatch'}
    $thirdPE=@(Get-ChildItem -LiteralPath $other -Recurse -File -Filter '*.vst3')
    if($thirdPE.Count -lt 1){throw 'Third-party PE missing'}
    $result.decoys+=@{same_class=$samePe;sha256=(Get-FileHash $samePe).Hash;third_party=$other;third_party_pe=@($thirdPE|ForEach-Object{@{path=$_.FullName;sha256=(Get-FileHash $_).Hash}})}
  }
  # Process Monitor captures attempted filesystem accesses, not just loaded modules.
  $pmzip=Join-Path $fixture 'procmon.zip'
  Invoke-WebRequest 'https://download.sysinternals.com/files/ProcessMonitor.zip' -OutFile $pmzip
  Expand-Archive $pmzip (Join-Path $fixture 'procmon')
  $monitor=Join-Path $fixture 'procmon\Procmon64.exe'
  $sig=Get-AuthenticodeSignature $monitor
  if($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Subject -notmatch 'Microsoft'){throw 'Untrusted Process Monitor'}
  $result.procmon_sha256=(Get-FileHash $monitor).Hash
  $pml=Join-Path $fixture 'gate.pml'
  $csv=Join-Path $fixture 'gate.csv'
  Start-Process $monitor -ArgumentList @('/AcceptEula','/Quiet','/Minimized','/BackingFile',('"{0}"' -f $pml)) | Out-Null
  Start-Process $monitor -ArgumentList '/WaitForIdle' -Wait
  $out=Join-Path $evidence 'host.stdout'
  $err=Join-Path $evidence 'host.stderr'
  try {
    $p=Start-Process $env:QA_EXE -ArgumentList @('--vst3',('"{0}"' -f $bundle)) -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
    $result.pid=$p.Id
    if(!$p.WaitForExit(120000)){$p.Kill();throw 'Host timeout'}
    $result.exit_code=$p.ExitCode
  } finally {
    Start-Process $monitor -ArgumentList '/Terminate' -Wait
  }
  Start-Process $monitor -ArgumentList @('/AcceptEula','/Quiet','/OpenLog',('"{0}"' -f $pml),'/SaveAs',('"{0}"' -f $csv)) -Wait
  if(!(Test-Path $csv)){throw 'Process Monitor export missing'}
  $events=@(Import-Csv $csv | Where-Object { $_.PID -eq [string]$result.pid })
  if($events.Count -eq 0){throw 'No process audit events'}
  $events | Export-Csv (Join-Path $evidence 'host-events.csv') -NoTypeInformation
  $touch=@($events|Where-Object { $path=$_.Path; @($roots|Where-Object { $path -eq $_ -or $path.StartsWith($_+'\',[StringComparison]::OrdinalIgnoreCase) }).Count -gt 0 })
  $child=@($events|Where-Object Operation -eq 'Process Create')
  # Windows may create its own conhost.exe for a console executable: not a
  # plugin scanner or test-owned subprocess. Preserve full trace and count it.
  $expectedConhost=@($child|Where-Object {$_.Path -ieq (Join-Path $env:SystemRoot 'System32\conhost.exe')})
  $unexpectedChildren=@($child|Where-Object {$_.Path -ine (Join-Path $env:SystemRoot 'System32\conhost.exe')})
  $mapped=@($events|Where-Object { $_.Operation -eq 'Load Image' -and $_.Path -like '*.vst3' })
  $settingsWrites=@($events|Where-Object { $_.Operation -in @('WriteFile','RegSetValue','RegCreateKey','SetRenameInformationFile','SetDispositionInformationFile') -and ($_.Path -like "$env:USERPROFILE\*" -or $_.Path -like 'HKCU\*' -or $_.Path -like 'HKU\*') })
  $result.audit=@{events=$events.Count;default_root_accesses=$touch.Count;child_creates=$child.Count;expected_windows_conhost_creates=$expectedConhost.Count;unexpected_child_creates=$unexpectedChildren.Count;unexpected_children=@($unexpectedChildren|Select-Object Operation,Path,Result,Detail);vst3_image_loads=@($mapped|Select-Object Operation,Path,Result);profile_write_events=@($settingsWrites|Select-Object Operation,Path,Result)}
  $stdout=Get-Content $out -Raw
  $stderr=Get-Content $err -Raw
  Write-Host $stdout
  Write-Host $stderr
  if($result.exit_code -ne 0 -or $stdout -notmatch 'DUMMY_GATE=PASS' -or $stdout -notmatch ('MAPPED_PATH='+[regex]::Escape($pe)+'\r?\n') -or $stdout -notmatch ('MAPPED_SHA='+$env:MODULE_SHA) -or $stdout -notmatch 'ASIO_COMPILED=1'){throw 'Host did not qualify'}
  if($touch.Count -or $unexpectedChildren.Count -or !$mapped.Count -or @($mapped|Where-Object Path -ne $pe).Count){throw 'Isolation trace failed'}
  if($settingsWrites.Count){throw 'Profile write events observed; inspect audit before acceptance'}
  if((Get-FileHash $pe).Hash -ne $env:MODULE_SHA){throw 'Frozen PE changed'}
  # Negative control for relative input: must fail before any discovery.
  $n=Start-Process $env:QA_EXE -ArgumentList @('--vst3','Shambika.vst3') -Wait -PassThru -RedirectStandardOutput (Join-Path $evidence 'relative.stdout') -RedirectStandardError (Join-Path $evidence 'relative.stderr')
  if($n.ExitCode -eq 0){throw 'Relative input accepted'}
  $result.relative_rejected=$true
  $result.status='PASS'
} catch {
  $result.status='FAIL_OR_OPEN'
  $result.error=$_.Exception.Message
  throw
} finally {
  if($monitor -and (Test-Path $monitor)){Start-Process $monitor -ArgumentList '/Terminate' -Wait -ErrorAction SilentlyContinue}
  foreach($path in $placed){Remove-Item -LiteralPath $path -Recurse -Force}
  $result|ConvertTo-Json -Depth 10|Set-Content (Join-Path $evidence 'gate.json')
}
