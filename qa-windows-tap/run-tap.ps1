$ErrorActionPreference = 'Stop'
$source = '9ddc0594c111944836fcd97b673a679c7a64f39f'
$run = '48130665890'
$artifactId = '16201940623'
$wrapperHash = 'd714070f2a92ae38d944d5e1f4484a7778adc1c4fabf85cc16adcddb91b12454'
$archiveHash = 'a5d1c1d659b30b6b3256490e9a2ffb9e23cebcad1810ae17d8c47e4b777606a1'
$moduleHash = 'f4692ad5105fa6971e2a27b547bb1131c3278e7a0982f149e80f19318720a4c2'
$evidenceArtifactId = '16199663808'
$evidenceWrapperHash = '6dd0829ae98878509110e8aaaefa9754b0be95890adf9b6fe51106082bc4d1a3'
$evidenceArtifactName = 'Shambika-025-corrected-windows-evidence'
$zipName = 'Shambika-0.2.5-alpha-windows-x64-corrected.zip'
if ($env:FROZEN_COMMIT -cne $source -or $env:NATIVE_RUN_ID -cne $run) { throw 'Dispatch identity mismatch' }
$proof = Join-Path $env:GITHUB_WORKSPACE 'tap-evidence'
[IO.Directory]::CreateDirectory($proof) | Out-Null
$api = 'repos/Phaos2000/shambika/actions'
$producer = gh api "$api/runs/$run" | ConvertFrom-Json
$win = gh api "$api/jobs/147708982726" | ConvertFrom-Json
$package = gh api "$api/artifacts/$artifactId" | ConvertFrom-Json
$evidenceArtifact = gh api "$api/artifacts/$evidenceArtifactId" | ConvertFrom-Json
if ($producer.head_sha -cne $source -or $producer.status -ne 'completed' -or [string]$win.run_id -ne $run -or $win.name -ne 'windows-candidate') { throw 'Invalid corrected Windows producer identity' }
if ($package.expired -or $package.workflow_run.head_sha -cne $source -or [string]$package.workflow_run.id -ne $run -or $package.name -ne 'Shambika-025-corrected-windows-x64' -or $package.digest -ine ('sha256:' + $wrapperHash)) { throw 'Invalid corrected package artifact identity' }
if ($evidenceArtifact.expired -or $evidenceArtifact.workflow_run.head_sha -cne $source -or [string]$evidenceArtifact.workflow_run.id -ne $run -or $evidenceArtifact.name -ne $evidenceArtifactName -or $evidenceArtifact.digest -ine ('sha256:' + $evidenceWrapperHash)) { throw 'Invalid corrected producer evidence artifact identity' }
$evidenceWrapper = Join-Path $env:RUNNER_TEMP 'Windows-producer-evidence.zip'
curl.exe --fail --silent --show-error --location -H "Authorization: Bearer $env:GH_TOKEN" -H 'Accept: application/vnd.github+json' --output $evidenceWrapper "https://api.github.com/$api/artifacts/$evidenceArtifactId/zip"
if ($LASTEXITCODE -ne 0 -or (Get-FileHash $evidenceWrapper).Hash -ine $evidenceWrapperHash) { throw 'Producer evidence wrapper digest mismatch' }
$evidenceIncoming = Join-Path $env:RUNNER_TEMP 'producer-evidence'
Expand-Archive -LiteralPath $evidenceWrapper -DestinationPath $evidenceIncoming
$terminal = Get-Content -LiteralPath (Join-Path $evidenceIncoming 'terminal.json') -Raw | ConvertFrom-Json
$ctestLog = Get-Content -LiteralPath (Join-Path $evidenceIncoming 'preset-ctest.log') -Raw
$ctestFailures = [regex]::Matches($ctestLog, '(?m)^FAIL: (.+)$')
$ctestFailureText = if ($ctestFailures.Count -eq 1) { $ctestFailures[0].Groups[1].Value.Trim() } else { '' }
if ($terminal.source -cne $source -or $terminal.preset_safety -ne 'success' -or $terminal.package_state -ne 'success' -or $terminal.help -ne 'success' -or $terminal.validators -ne 'success') { throw 'Corrected producer did not pass package safety/state/Help/validator gates' }
if ($win.conclusion -eq 'success') {
    if ($producer.conclusion -ne 'success' -or $terminal.preset_ctest -ne 'success' -or $ctestFailures.Count -ne 0) { throw 'Successful producer has inconsistent preset evidence' }
} elseif ($win.conclusion -eq 'failure') {
    if ($producer.conclusion -ne 'failure' -or $terminal.preset_ctest -ne 'failure' -or $ctestFailures.Count -ne 1 -or $ctestFailureText -cne 'Z-to-B rename scrolls upward to the new sorted row') { throw 'Producer failed outside the one isolated, non-filter Z-to-B viewport assertion' }
} else { throw "Unexpected producer job conclusion: $($win.conclusion)" }
$wrapper = Join-Path $env:RUNNER_TEMP 'Windows-native-wrapper.zip'
curl.exe --fail --silent --show-error --location -H "Authorization: Bearer $env:GH_TOKEN" -H 'Accept: application/vnd.github+json' --output $wrapper "https://api.github.com/$api/artifacts/$artifactId/zip"
if ($LASTEXITCODE -ne 0 -or (Get-FileHash $wrapper).Hash -ine $wrapperHash) { throw 'Windows package wrapper digest mismatch' }
$incoming = Join-Path $env:RUNNER_TEMP 'native-incoming'
Expand-Archive -LiteralPath $wrapper -DestinationPath $incoming
$zips = @(Get-ChildItem -LiteralPath $incoming -Recurse -File -Filter $zipName)
if ($zips.Count -ne 1 -or (Get-FileHash $zips[0].FullName).Hash -ine $archiveHash) { throw 'Distributed ZIP digest mismatch' }
$product = Join-Path $env:RUNNER_TEMP 'native-product'
Expand-Archive -LiteralPath $zips[0].FullName -DestinationPath $product
$modules = @(Get-ChildItem -LiteralPath $product -Recurse -File -Filter 'Shambika.vst3')
if ($modules.Count -ne 1 -or (Get-FileHash $modules[0].FullName).Hash -ine $moduleHash) { throw 'VST3 executable digest mismatch' }
$module = $modules[0].FullName
$identity = [ordered]@{source=$source;native_build=$run;producer_conclusion=$producer.conclusion;windows_job=147708982726;windows_job_conclusion=$win.conclusion;isolated_producer_ui_failure=if($win.conclusion -eq 'failure'){'Z-to-B rename scrolls upward to the new sorted row'}else{$null};producer_evidence_artifact=$evidenceArtifactId;producer_evidence_sha256=$evidenceWrapperHash;artifact=$artifactId;wrapper_sha256=$wrapperHash;zip_sha256=$archiveHash;module_sha256=$moduleHash;module=$module;host='Pedalboard 0.9.26';workflow=$env:GITHUB_SHA;workflow_run=$env:GITHUB_RUN_ID;hosted_os=$env:ImageOS}
$identity | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $proof 'identity.json')
$lock = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'runtime-lock.json') -Raw | ConvertFrom-Json
$wheels = foreach ($wheel in $lock.cp312.numpy,$lock.cp312.pedalboard) {
    $p = Join-Path $env:RUNNER_TEMP $wheel.filename
    curl.exe --fail --silent --show-error --location --output $p $wheel.url
    if ($LASTEXITCODE -ne 0 -or (Get-FileHash $p).Hash -ine $wheel.sha256) { throw "Runtime wheel digest mismatch for $($wheel.filename)" }
    $p
}
python -m pip install --no-index --no-deps $wheels
if ($LASTEXITCODE -ne 0) { throw 'Could not install the pinned host runtime' }
python (Join-Path $PSScriptRoot 'verify_tap_recall.py') --bundle $module --module-sha256 $moduleHash --zip $zips[0].FullName --zip-sha256 $archiveHash --output (Join-Path $proof 'recall') 2>&1 | Tee-Object -FilePath (Join-Path $proof 'recall.log')
if ($LASTEXITCODE -ne 0) { throw "SMR4 cold recall returned $LASTEXITCODE" }
$r = Get-Content -LiteralPath (Join-Path $proof 'recall/recall-report.json') -Raw | ConvertFrom-Json
$instances = @($r.fixtures.PSObject.Properties.Value)
if (!$r.pass -or $instances.Count -ne 6 -or @($instances.pid | Sort-Object -Unique).Count -ne 6) { throw 'Missing six independent passing processes' }
if (@($instances | Where-Object { $_.module_sha256 -ine $moduleHash -or $_.mapped_module -ine $module }).Count) { throw 'Mapped module identity mismatch' }
