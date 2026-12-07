param(
    [Parameter(Mandatory=$true)][string]$Repository,
    [Parameter(Mandatory=$true)][string]$RunId,
    [Parameter(Mandatory=$true)][string]$Commit,
    [switch]$SelfTest
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'reaper-retry-provenance.ps1')
function Assert-Run($run, [string]$repo, [string]$id, [string]$sha) {
    if ($id -cnotmatch '^[1-9][0-9]{0,19}$' -or $sha -cnotmatch '^[0-9a-f]{40}$') {
        throw 'Expected numeric run ID and exact lowercase 40-character commit SHA'
    }
    if ([string]$run.id -cne $id -or $run.head_sha -cne $sha -or
        $run.head_branch -cnotin @('ambika-parity', 'qa/launch-20261207') -or
        $run.path -cne '.github/workflows/release-builds.yml' -or
        $run.repository.full_name -ine $repo -or $run.head_repository.full_name -ine $repo -or
        $run.status -cne 'completed' -or $run.conclusion -cne 'success') {
        throw 'Requested native run does not identify a successful same-repository build of the requested revision'
    }
    if (!$run.run_started_at -or [int]$run.run_attempt -lt 1) { throw 'Missing native run attempt metadata' }
}
function Select-Package($list, $run, [switch]$AllowCarried) {
    $matches = @($list.artifacts | Where-Object {
        $_.name -ceq 'Shambika-windows-x64' -and !$_.expired
    })
    if ($matches.Count -ne 1) { throw 'Expected exactly one current, unexpired Windows package artifact' }
    $a = $matches[0]
    if (!$a.created_at -or (([DateTimeOffset]$a.created_at -lt [DateTimeOffset]$run.run_started_at) -and
        !($AllowCarried -and $run.run_attempt -gt 1))) { throw 'Artifact does not belong to this attempt' }
    if ([string]$a.id -cnotmatch '^[1-9][0-9]{0,19}$' -or
        $a.digest -cnotmatch '^sha256:[0-9a-f]{64}$' -or [long]$a.size_in_bytes -le 0) {
        throw 'Missing package ID, digest or size'
    }
    return $a
}
function Get-Api([string]$endpoint) {
    $raw = & gh api $endpoint
    if ($LASTEXITCODE) { throw "GitHub API failed: $endpoint" }
    return ($raw | ConvertFrom-Json)
}
if ($SelfTest) {
    $run = [pscustomobject]@{
        id=123; head_sha=('a'*40); head_branch='ambika-parity';
        path='.github/workflows/release-builds.yml';
        repository=@{full_name=$Repository}; head_repository=@{full_name=$Repository};
        status='completed'; conclusion='success'; run_attempt=1; run_started_at='2026-12-07T00:00:00Z'
    }
    $a = [pscustomobject]@{id=456;name='Shambika-windows-x64';expired=$false;
        created_at='2026-12-07T00:01:00Z';digest=('sha256:'+('b'*64));size_in_bytes=100}
    Assert-Run $run $Repository '123' ('a'*40)
    $qaRun=$run.PSObject.Copy(); $qaRun.head_branch='qa/launch-20261207'
    Assert-Run $qaRun $Repository '123' ('a'*40)
    if ((Select-Package @{artifacts=@($a)} $run).id -ne 456) {throw 'Positive artifact fixture failed'}
    $negative=0
    foreach ($case in @(
        @{property='head_sha';value=('c'*40)}, @{property='head_branch';value='master'},
        @{property='head_branch';value='qa/launch-20261207-other'},
        @{property='path';value='.github/workflows/reaper-host-torture.yml'},
        @{property='status';value='in_progress'}, @{property='conclusion';value='failure'},
        @{property='head_repository';value=@{full_name='other/repo'}},
        @{property='repository';value=@{full_name='other/repo'}},
        @{property='run_attempt';value=0}, @{property='run_started_at';value=$null}
    )) {
        $copy=$run.PSObject.Copy(); $copy.($case.property)=$case.value
        $failed=$false; try {Assert-Run $copy $Repository '123' ('a'*40)} catch {$failed=$true}
        if (!$failed) {throw "Negative run fixture escaped: $($case.property)"}; $negative++
    }
    foreach ($case in @(
        @{property='name';value='Shambika-windows-x64-logs'}, @{property='expired';value=$true},
        @{property='created_at';value='2026-12-06T00:00:00Z'},
        @{property='digest';value='sha256:bad'}, @{property='size_in_bytes';value=0},
        @{property='id';value='bad'}
    )) {
        $copy=$a.PSObject.Copy(); $copy.($case.property)=$case.value
        $failed=$false; try {$null=Select-Package @{artifacts=@($copy)} $run} catch {$failed=$true}
        if (!$failed) {throw "Negative artifact fixture escaped: $($case.property)"}; $negative++
    }
    foreach ($items in @(@{artifacts=@()},@{artifacts=@($a,$a)})) {
        $failed=$false;try {$null=Select-Package $items $run}catch{$failed=$true}
        if(!$failed){throw 'Missing or ambiguous artifact escaped'};$negative++
    }
    & (Join-Path $PSScriptRoot 'test-reaper-retry-provenance.ps1')
    "Self-test: 3 positive and $negative negative cases passed"
    return
}
if ($Repository -cnotmatch '^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$' -or
    $RunId -cnotmatch '^[1-9][0-9]{0,19}$' -or $Commit -cnotmatch '^[0-9a-f]{40}$') {
    throw 'Invalid repository, run ID or commit'
}
$run = Get-Api "repos/$Repository/actions/runs/$RunId"
Assert-Run $run $Repository $RunId $Commit
$list = Get-Api "repos/$Repository/actions/runs/$RunId/artifacts?per_page=100"
if ([int]$list.total_count -gt 100) {throw 'Artifact list exceeds verified pagination limit'}
$artifact=Select-Package $list $run -AllowCarried
$result = [ordered]@{
    repository=$Repository; run_id=$RunId; commit=$Commit; attempt=$run.run_attempt
    artifact_id=[string]$artifact.id; artifact_digest=$artifact.digest; artifact_size=[long]$artifact.size_in_bytes
}
if ([DateTimeOffset]$artifact.created_at -lt [DateTimeOffset]$run.run_started_at) {
    $producer = Get-CarriedPackageOrigin $run $artifact
    $result['producer_attempt'] = $producer.attempt
    $result['windows_job_id'] = $producer.job_id
}
$result | ConvertTo-Json -Compress