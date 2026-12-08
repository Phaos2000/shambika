$ErrorActionPreference = 'Stop'
$source = '9ddc0594c111944836fcd97b673a679c7a64f39f'
$run = '48130665890'
$artifactId = '16201940623'
$wrapperHash = 'd714070f2a92ae38d944d5e1f4484a7778adc1c4fabf85cc16adcddb91b12454'
$archiveHash = 'a5d1c1d659b30b6b3256490e9a2ffb9e23cebcad1810ae17d8c47e4b777606a1'
$moduleHash = 'f4692ad5105fa6971e2a27b547bb1131c3278e7a0982f149e80f19318720a4c2'
if ($env:FROZEN_COMMIT -cne $source -or $env:NATIVE_RUN_ID -cne $run) { throw 'Dispatch identity mismatch' }
$proof = Join-Path $env:GITHUB_WORKSPACE 'tap-evidence'
[IO.Directory]::CreateDirectory($proof) | Out-Null
$api = 'repos/Phaos2000/shambika/actions'
$producer = gh api "$api/runs/$run" | ConvertFrom-Json
$win = gh api "$api/jobs/147708982726" | ConvertFrom-Json
$package = gh api "$api/artifacts/$artifactId" | ConvertFrom-Json
if ($producer.head_sha -cne $source -or [string]$win.run_id -ne $run -or $win.name -ne 'windows-candidate' -or $win.conclusion -ne 'success') { throw 'Invalid corrected Windows producer' }
if ($package.expired -or $package.workflow_run.head_sha -cne $source -or [string]$package.workflow_run.id -ne $run -or $package.name -ne 'Shambika-025-corrected-windows-x64' -or $package.digest -ine ('sha256:' + $wrapperHash)) { throw 'Invalid corrected artifact identity' }
$wrapper = Join-Path $env:RUNNER_TEMP 'Windows-native-wrapper.zip'
curl.exe --fail --silent --show-error --location -H "Authorization: Bearer $env:GH_TOKEN" -H 'Accept: application/vnd.github+json' --output $wrapper "https://api.github.com/$api/artifacts/$artifactId/zip"
if ($LASTEXITCODE -ne 0 -or (Get-FileHash $wrapper).Hash -ine $wrapperHash) { throw 'Windows wrapper digest mismatch' }
$incoming = Join-Path $env:RUNNER_TEMP 'native-incoming'
Expand-Archive -LiteralPath $wrapper -DestinationPath $incoming
$zips = @(Get-ChildItem -LiteralPath $incoming -Recurse -File -Filter 'Shambika-0.2.5-alpha-windows-x64-corrected.zip')
if ($zips.Count -ne 1 -or (Get-FileHash $zips[0].FullName).Hash -ine $archiveHash) { throw 'Distributed ZIP digest mismatch' }
$product = Join-Path $env:RUNNER_TEMP 'native-product'
Expand-Archive -LiteralPath $zips[0].FullName -DestinationPath $product
$modules = @(Get-ChildItem -LiteralPath $product -Recurse -File -Filter 'Shambika.vst3')
if ($modules.Count -ne 1 -or (Get-FileHash $modules[0].FullName).Hash -ine $moduleHash) { throw 'VST3 executable digest mismatch' }
$module = $modules[0].FullName
$identity = [ordered]@{source=$source;native_build=$run;windows_job=147708982726;artifact=$artifactId;wrapper_sha256=$wrapperHash;zip_sha256=$archiveHash;module_sha256=$moduleHash;module=$module;host='Pedalboard 0.9.26';workflow=$env:GITHUB_SHA;workflow_run=$env:GITHUB_RUN_ID;hosted_os=$env:ImageOS}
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
