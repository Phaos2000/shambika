$ErrorActionPreference='Stop'
$source='ef9f6a074fba51aff074c41d670cf6af96b2eab5'
$run='47945738266'
$jobId='147071570538'
$artifactId='16116644155'
$wrapperHash='5da4ea51d51714de413059e92ef4d38b3c6346ad9730e20b7f605a898276c5a9'
$archiveHash='f491543ab90a87c657d5ab7cdc8e8fd9e6d3e9aceb233d1818fba84d695c1891'
$moduleHash='fcf6aa330d195fd9c57103998d2d61103b6680261fa91633090a1e953d46189b'
$root=$env:GITHUB_WORKSPACE
$proof=Join-Path $root 'factory-evidence'
$null=New-Item -ItemType Directory -Force -Path $proof
if ((git -C $root rev-parse HEAD^).Trim() -cne $source) {throw 'QA revision not based directly on freeze'}
$changed=@(git -C $root diff --name-only $source HEAD)
if (@($changed | Where-Object {$_ -notmatch '^(qa-factory/|\.github/workflows/reaper-host-torture\.yml$)'}).Count) {throw 'QA branch changes product sources'}
$api='repos/Phaos2000/shambika/actions'
$producer=gh api "$api/jobs/$jobId" | ConvertFrom-Json
$artifact=gh api "$api/artifacts/$artifactId" | ConvertFrom-Json
if ($producer.head_sha -cne $source -or [string]$producer.run_id -ne $run -or $producer.name -cne 'windows-x64' -or $producer.conclusion -ne 'success' -or $producer.run_attempt -ne 1){throw 'Windows producer identity mismatch'}
if ($artifact.expired -or $artifact.workflow_run.head_sha -cne $source -or [string]$artifact.workflow_run.id -ne $run -or $artifact.digest -ine ('sha256:'+$wrapperHash)){throw 'Artifact identity mismatch'}
$wrapper=Join-Path $env:RUNNER_TEMP 'AUD005-native-wrapper.zip'
curl.exe --fail --silent --show-error --location -H "Authorization: Bearer $env:GH_TOKEN" -H 'Accept: application/vnd.github+json' --output $wrapper "https://api.github.com/$api/artifacts/$artifactId/zip"
if($LASTEXITCODE -ne 0 -or (Get-FileHash -LiteralPath $wrapper).Hash -ine $wrapperHash){throw 'Actions ZIP mismatch'}
$incoming=Join-Path $env:RUNNER_TEMP 'AUD005-incoming'
Expand-Archive -LiteralPath $wrapper -DestinationPath $incoming
$zip=Join-Path $incoming 'Shambika-windows-x64.zip'
if((Get-FileHash -LiteralPath $zip).Hash -ine $archiveHash){throw 'Release ZIP mismatch'}
$product=Join-Path $env:RUNNER_TEMP 'AUD005-product'
Expand-Archive -LiteralPath $zip -DestinationPath $product
$bundle=Join-Path $product 'Shambika.vst3'
$module=Join-Path $bundle 'Contents\x86_64-win\Shambika.vst3'
if((Get-FileHash -LiteralPath $module).Hash -ine $moduleHash){throw 'Package module mismatch'}
[ordered]@{source=$source;native_run=$run;windows_job=$jobId;producer_attempt=1;artifact=$artifactId;wrapper_sha256=$wrapperHash;zip_sha256=$archiveHash;module_sha256=$moduleHash;module=$module;qa_sha=$env:GITHUB_SHA;qa_run=$env:GITHUB_RUN_ID;os=$env:ImageOS;juce=(git -C (Join-Path $root 'plugin/third_party/JUCE') rev-parse HEAD)} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $proof 'package-identity.json') -Encoding utf8
$cmake=Join-Path $root 'plugin/CMakeLists.txt'
[IO.File]::AppendAllText($cmake,[Environment]::NewLine+[IO.File]::ReadAllText((Join-Path $PSScriptRoot 'factory-target.cmake')),[Text.UTF8Encoding]::new($false))
$build=Join-Path $env:RUNNER_TEMP 'AUD005-host-build'
cmake -S (Join-Path $root 'plugin') -B $build -G 'Visual Studio 17 2022' -A x64 -DAMBIKA_BUILD_PLUGIN=OFF -DBUILD_TESTING=OFF 2>&1 | Tee-Object -FilePath (Join-Path $proof 'configure.log')
if($LASTEXITCODE -ne 0){throw 'Host configure failed'}
cmake --build $build --config Release --target ambika_factory_audit --parallel 2 2>&1 | Tee-Object -FilePath (Join-Path $proof 'host-build.log')
if($LASTEXITCODE -ne 0){throw 'Host-only build failed'}
$hosts=@(Get-ChildItem -LiteralPath $build -Recurse -File -Filter 'ambika_factory_audit.exe')
if($hosts.Count -ne 1){throw 'Expected one audit executable'}
$exe=$hosts[0].FullName
Copy-Item -LiteralPath $exe -Destination (Join-Path $proof 'ambika_factory_audit.exe')
if(@(Get-ChildItem -LiteralPath $build -Recurse -File | Where-Object {$_.Name -in @('Shambika.vst3','Shambika.exe')}).Count){throw 'Unexpected product build'}
$rom=Join-Path $root 'controller/data/programs'
$results=Join-Path $proof 'results'
& $exe $bundle $rom $results 124 127 2>&1 | Tee-Object -FilePath (Join-Path $proof 'host-run.log')
$rc=$LASTEXITCODE
if((Get-FileHash -LiteralPath $module).Hash -ine $moduleHash){throw 'Product changed during audit'}
[ordered]@{exit_code=$rc;host_sha256=(Get-FileHash -LiteralPath $exe).Hash.ToLowerInvariant();host_path=$exe;module_sha256=(Get-FileHash -LiteralPath $module).Hash.ToLowerInvariant()} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $proof 'exit-receipt.json') -Encoding utf8
if($rc -ne 0){throw "Factory audit contains FAIL/OPEN or fixture error ($rc); read per-slot evidence"}
