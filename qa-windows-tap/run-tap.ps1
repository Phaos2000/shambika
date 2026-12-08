$ErrorActionPreference = 'Stop'
$source = 'ef9f6a074fba51aff074c41d670cf6af96b2eab5'
$run = '47945738266'
$artifactId = '16116644155'
$wrapperHash = '5da4ea51d51714de413059e92ef4d38b3c6346ad9730e20b7f605a898276c5a9'
$archiveHash = 'f491543ab90a87c657d5ab7cdc8e8fd9e6d3e9aceb233d1818fba84d695c1891'
$moduleHash = 'fcf6aa330d195fd9c57103998d2d61103b6680261fa91633090a1e953d46189b'
if ($env:FROZEN_COMMIT -cne $source -or $env:NATIVE_RUN_ID -cne $run) { throw 'Dispatch identity mismatch' }
$proof = Join-Path $env:GITHUB_WORKSPACE 'tap-evidence'
[IO.Directory]::CreateDirectory($proof) | Out-Null
$api = 'repos/Phaos2000/shambika/actions'
$producer = gh api "$api/runs/$run" | ConvertFrom-Json
$win = gh api "$api/jobs/147071570538" | ConvertFrom-Json
$package = gh api "$api/artifacts/$artifactId" | ConvertFrom-Json
if ($producer.head_sha -cne $source -or [string]$win.run_id -ne $run -or $win.name -ne 'windows-x64' -or $win.conclusion -ne 'success') { throw 'Invalid Windows producer' }
if ($package.expired -or $package.workflow_run.head_sha -cne $source -or [string]$package.workflow_run.id -ne $run -or $package.name -ne 'Shambika-windows-x64' -or $package.digest -ine ('sha256:' + $wrapperHash)) { throw 'Invalid original artifact identity' }
$wrapper = Join-Path $env:RUNNER_TEMP 'Windows-native-wrapper.zip'
curl.exe --fail --silent --show-error --location -H "Authorization: Bearer $env:GH_TOKEN" -H 'Accept: application/vnd.github+json' --output $wrapper "https://api.github.com/$api/artifacts/$artifactId/zip"
if ($LASTEXITCODE -ne 0 -or (Get-FileHash $wrapper).Hash -ine $wrapperHash) { throw 'Windows wrapper digest mismatch' }
$incoming = Join-Path $env:RUNNER_TEMP 'native-incoming'
Expand-Archive -LiteralPath $wrapper -DestinationPath $incoming
$zips = @(Get-ChildItem -LiteralPath $incoming -Recurse -File -Filter 'Shambika-windows-x64.zip')
if ($zips.Count -ne 1 -or (Get-FileHash $zips[0].FullName).Hash -ine $archiveHash) { throw 'Distributed ZIP digest mismatch' }
$product = Join-Path $env:RUNNER_TEMP 'native-product'
Expand-Archive -LiteralPath $zips[0].FullName -DestinationPath $product
$modules = @(Get-ChildItem -LiteralPath $product -Recurse -File -Filter 'Shambika.vst3')
if ($modules.Count -ne 1 -or (Get-FileHash $modules[0].FullName).Hash -ine $moduleHash) { throw 'VST3 executable digest mismatch' }
$module = $modules[0].FullName
$identity = [ordered]@{source=$source;native_build=$run;windows_job=147071570538;artifact=$artifactId;wrapper_sha256=$wrapperHash;zip_sha256=$archiveHash;module_sha256=$moduleHash;module=$module;host='Pedalboard 0.9.26';workflow=$env:GITHUB_SHA;workflow_run=$env:GITHUB_RUN_ID;hosted_os=$env:ImageOS}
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
