# Exercises the same origin resolution used by the verifier, with deterministic GitHub responses.
$ErrorActionPreference = 'Stop'
$script:rejectCount = 0
function Assert-Rejected([scriptblock]$action, [string]$message) {
    try { & $action | Out-Null } catch { $script:rejectCount++; return }
    throw "Expected rejection: $message"
}
$run = [pscustomobject]@{
    id=123; head_sha=('a'*40); head_branch='ambika-parity'; path='.github/workflows/release-builds.yml'
    repository=@{full_name='owner/repo'; id=12}; head_repository=@{full_name='owner/repo'; id=12}
    run_attempt=2; run_started_at='2026-12-07T01:00:00Z'
}
$second = $run.PSObject.Copy()
$first = $run.PSObject.Copy()
$first.run_attempt = 1
$first.run_started_at = '2026-12-07T00:00:00Z'
$step = [pscustomobject]@{name='Run actions/upload-artifact@v4'; number=6; conclusion='success'
    started_at='2026-12-07T00:10:00Z'; completed_at='2026-12-07T00:10:01Z'}
$fixtureJob = [pscustomobject]@{name='windows-x64'; id=111; run_id=123; run_attempt=1;
    head_sha=$run.head_sha; head_branch=$run.head_branch; status='completed'; conclusion='success'
    started_at='2026-12-07T00:01:00Z'; completed_at='2026-12-07T00:12:00Z'
    steps=@(@{name='Build and package'; number=5; conclusion='success'},$step)}
$fixtureCopy = $fixtureJob.PSObject.Copy()
$fixtureCopy.run_attempt = 2
$fixtureCopy.id = 222
$thirdCopy = $fixtureCopy.PSObject.Copy()
$thirdCopy.run_attempt=3
$thirdCopy.id=333
$artifact = [pscustomobject]@{id=456;name='Shambika-windows-x64';created_at='2026-12-07T00:10:01Z'
    expired=$false; size_in_bytes=100; digest=('sha256:'+('b'*64))
    workflow_run=@{id=123;head_sha=$run.head_sha;head_branch=$run.head_branch;repository_id=12;head_repository_id=12}}
$fixtureLines = @(
    '2026-12-07T00:10:00.010Z ##[group]Run actions/upload-artifact@v4'
    '2026-12-07T00:10:00.011Z   name: Shambika-windows-x64'
    '2026-12-07T00:10:00.012Z ##[endgroup]'
    "2026-12-07T00:10:01.123Z SHA256 digest of uploaded artifact zip is $('b'*64)"
    '2026-12-07T00:10:01.321Z Artifact Shambika-windows-x64 has been successfully uploaded! Final size is 100 bytes. Artifact ID is 456'
    '2026-12-07T00:10:01.322Z Artifact download URL: https://github.com/owner/repo/actions/runs/123/artifacts/456'
)
function Get-Api([string]$endpoint) {
    switch -CaseSensitive -Exact ($endpoint) {
        'repos/owner/repo/actions/runs/123/attempts/3/jobs?per_page=100' { return @{jobs=@($thirdCopy);total_count=1} }
        'repos/owner/repo/actions/runs/123/attempts/2' { return $second }
        'repos/owner/repo/actions/runs/123/attempts/2/jobs?per_page=100' { return @{jobs=@($fixtureCopy);total_count=1} }
        'repos/owner/repo/actions/runs/123/attempts/1/jobs?per_page=100' { return @{jobs=@($fixtureJob);total_count=1} }
        'repos/owner/repo/actions/runs/123/attempts/1' { return $first }
        default { throw "Unexpected request $endpoint" }
    }
}
function Get-WindowsJobLog([string]$repo,$jobId) {
    if ($repo -cne 'owner/repo' -or $jobId -ne 111) { throw 'Unexpected job log' }
    return $fixtureLines
}
$origin = Get-CarriedPackageOrigin $run $artifact
if ($origin.attempt -ne 1 -or $origin.job_id -cne '111') { throw 'Wrong producer' }
$third = $run.PSObject.Copy()
$third.run_attempt=3
$third.run_started_at='2026-12-07T02:00:00Z'
$thirdOrigin=Get-CarriedPackageOrigin $third $artifact
if ($thirdOrigin.attempt -ne 1 -or $thirdOrigin.job_id -cne '111') { throw 'Wrong origin after successive retries' }
foreach ($property in @('run_id','run_attempt','head_branch','head_sha','status','conclusion','id')) {
    $bad = $fixtureJob.PSObject.Copy()
    $bad.$property = 'different'
    Assert-Rejected { Get-WindowsJob @{jobs=@($bad);total_count=1} $run 1 } "wrong job $property"
}
Assert-Rejected { Get-WindowsJob @{jobs=@($fixtureJob);total_count=2} $run 1 } 'incomplete job listing'
Assert-Rejected { Get-WindowsJob @{jobs=@($fixtureJob,$fixtureJob);total_count=2} $run 1 } 'ambiguous Windows job'
$fixtureCopy.completed_at='2026-12-07T00:14:00Z'
Assert-Rejected { Get-CarriedPackageOrigin $run $artifact } 'different later Windows execution'
$fixtureCopy.completed_at=$fixtureJob.completed_at
$fixtureCopy.started_at='2026-12-07T01:01:00Z'
$fixtureCopy.completed_at='2026-12-07T01:15:00Z'
Assert-Rejected { Get-CarriedPackageOrigin $run $artifact } 'fresh later Windows execution'
$fixtureCopy.started_at=$fixtureJob.started_at
$fixtureCopy.completed_at=$fixtureJob.completed_at
foreach ($property in @('id','repository_id','head_repository_id','head_branch','head_sha')) {
    $old=$artifact.workflow_run[$property]
    $artifact.workflow_run[$property]='different'
    Assert-Rejected { Get-CarriedPackageOrigin $run $artifact } "wrong artifact $property"
    $artifact.workflow_run[$property]=$old
}
foreach ($property in @('id','name','digest','size_in_bytes','created_at')) {
    $bad=$artifact.PSObject.Copy()
    $bad.$property=if ($property -eq 'created_at') {'2026-12-07T00:09:59Z'} else {'wrong-value'}
    Assert-Rejected { Get-CarriedPackageOrigin $run $bad } "wrong receipt $property"
}
$wrongStep = @($fixtureLines[0..2]) + '2026-12-07T00:10:01.001Z ##[group]Run tests' + @($fixtureLines[3..5])
Assert-Rejected { Assert-PackageReceipt $wrongStep $step $artifact $run } 'correct text in next step'
Assert-Rejected { Assert-PackageReceipt ($fixtureLines+$fixtureLines[0]) $step $artifact $run } 'duplicate step header'
$extra = "2026-12-07T00:10:01.900Z SHA256 digest of uploaded artifact zip is $('c'*64)"
Assert-Rejected { Assert-PackageReceipt ($fixtureLines+$extra) $step $artifact $run } 'contradictory digest'
Assert-Rejected { Assert-PackageReceipt $fixtureLines[0..4] $step $artifact $run } 'missing URL'
Assert-Rejected { Assert-PackageReceipt ($fixtureLines+$fixtureLines[4]) $step $artifact $run } 'duplicate receipt'
$first.run_started_at=$run.run_started_at
Assert-Rejected { Select-Package @{artifacts=@($artifact)} $first -AllowCarried } 'stale first-attempt artifact'
Assert-Rejected { Select-Package @{artifacts=@($artifact,$artifact)} $run -AllowCarried } 'duplicate carried artifacts'
"Carried-package tests: 2 producer identifications and $script:rejectCount expected rejections passed"
