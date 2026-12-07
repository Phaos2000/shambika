# A failed-jobs-only retry can retain a successful Windows job from an older attempt.
# GitHub returns a new job ID for the copy, with the original execution timestamps.
function Get-WindowsJob($jobs, $run, [int]$attempt) {
    if ($jobs.total_count -ne @($jobs.jobs).Count) { throw 'Incomplete attempt jobs list' }
    $windows = @($jobs.jobs | Where-Object { $_.name -ceq 'windows-x64' })
    if ($windows.Count -ne 1) { throw 'Expected one Windows job on every attempt' }
    $job = $windows[0]
    if ([string]$job.id -cnotmatch '^[1-9][0-9]{0,19}$' -or $job.run_id -ne $run.id -or
        $job.run_attempt -ne $attempt -or $job.head_branch -cne $run.head_branch -or
        $job.head_sha -cne $run.head_sha -or $job.status -cne 'completed' -or
        $job.conclusion -cne 'success' -or !$job.started_at -or !$job.completed_at -or
        [DateTimeOffset]$job.completed_at -le [DateTimeOffset]$job.started_at) {
        throw 'Windows attempt identity, execution interval or status mismatch'
    }
    return $job
}

function Get-PackageUploadStep($job, $artifact) {
    $build = @($job.steps | Where-Object { $_.name -ceq 'Build and package' })
    if ($build.Count -ne 1 -or $build[0].conclusion -cne 'success') { throw 'Missing successful package build' }
    $upload = @($job.steps | Where-Object { $_.number -eq ([int]$build[0].number + 1) })
    if ($upload.Count -ne 1 -or $upload[0].name -cne 'Run actions/upload-artifact@v4' -or
        $upload[0].conclusion -cne 'success' -or !$upload[0].started_at -or !$upload[0].completed_at) {
        throw 'Missing successful package upload immediately after the build'
    }
    $begin = [DateTimeOffset]$upload[0].started_at
    $end = [DateTimeOffset]$upload[0].completed_at
    if ($begin -lt [DateTimeOffset]$job.started_at -or $end -lt $begin -or $end -gt [DateTimeOffset]$job.completed_at -or
        [DateTimeOffset]$artifact.created_at -lt $begin -or [DateTimeOffset]$artifact.created_at -ge $end.AddSeconds(1)) {
        throw 'Package creation falls outside the Windows upload interval'
    }
    return $upload[0]
}

function Assert-PackageReceipt($lines, $step, $artifact, $run) {
    # The job log contains two upload-artifact steps. Use the API step's execution
    # window AND the runner's step boundary so the logs upload and test output
    # cannot supply the package receipt. API timestamps have one-second precision.
    $start = [DateTimeOffset]$step.started_at
    $until = ([DateTimeOffset]$step.completed_at).AddSeconds(1)
    $inUpload = $false
    $stepCount = 0
    $payload = [Collections.Generic.List[string]]::new()
    foreach ($line in $lines) {
        if ($line -cnotmatch '^(\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d(?:\.\d{1,7})?Z) (.*)$') { continue }
        $at = [DateTimeOffset]$Matches[1]
        if ($at -lt $start -or $at -ge $until) { continue }
        $message = $Matches[2].TrimEnd([char]13)
        if ($message.StartsWith('##[group]')) {
            $inUpload = $message -ceq '##[group]Run actions/upload-artifact@v4'
            if ($inUpload) { $stepCount++ }
        } elseif ($inUpload) {
            $payload.Add($message)
        }
    }
    if ($stepCount -ne 1) { throw 'Missing or ambiguous Windows upload log step' }
    $name = $artifact.name
    $hash = $artifact.digest.Substring(7)
    $size = $artifact.size_in_bytes
    $id = $artifact.id
    $expected = @(
        "  name: $name"
        "SHA256 digest of uploaded artifact zip is $hash"
        "Artifact $name has been successfully uploaded! Final size is $size bytes. Artifact ID is $id"
        "Artifact download URL: https://github.com/$($run.repository.full_name)/actions/runs/$($run.id)/artifacts/$id"
    )
    $labels = @('  name: ', 'SHA256 digest of uploaded artifact zip is ', "Artifact $name has been successfully uploaded!", 'Artifact download URL: ')
    $previous = -1
    for ($i = 0; $i -lt $expected.Count; $i++) {
        $reported = @($payload | Where-Object { $_.StartsWith($labels[$i], [StringComparison]::Ordinal) })
        $index = $payload.IndexOf($expected[$i])
        if ($reported.Count -ne 1 -or $index -le $previous) { throw 'Windows upload receipt mismatch' }
        $previous = $index
    }
}

function Get-WindowsJobLog([string]$repo, $jobId) {
    # Keep the raw runner log in memory. It can contain color codes from other steps.
    $lines = & gh api --allow-escape-sequences "repos/$repo/actions/jobs/$jobId/logs"
    if ($LASTEXITCODE) { throw 'Could not retrieve producing Windows job log' }
    return $lines
}

function Get-CarriedPackageOrigin($run, $artifact) {
    $repo = $run.repository.full_name
    $origin = $artifact.workflow_run
    if (!$origin -or !$run.repository.id -or $origin.repository_id -ne $run.repository.id -or
        $origin.head_repository_id -ne $run.head_repository.id -or $origin.id -ne $run.id -or
        $origin.head_branch -cne $run.head_branch -or $origin.head_sha -cne $run.head_sha) {
        throw 'Carried package origin does not match the exact native run'
    }
    $base = "repos/$repo/actions/runs/$($run.id)"
    $copy = $null
    for ($n = [int]$run.run_attempt; $n -ge 1; $n--) {
        $attempt = if ($n -eq $run.run_attempt) { $run } else { Get-Api "$base/attempts/$n" }
        if ($attempt.id -ne $run.id -or $attempt.run_attempt -ne $n -or !$attempt.run_started_at -or
            $attempt.head_sha -cne $run.head_sha -or $attempt.path -cne $run.path -or
            $attempt.head_branch -cne $run.head_branch -or $attempt.repository.full_name -ine $repo -or
            $attempt.head_repository.full_name -ine $repo) { throw 'Attempt identity mismatch' }
        $jobs = Get-Api "$base/attempts/$n/jobs?per_page=100"
        $job = Get-WindowsJob $jobs $run $n
        if ($copy -and ([DateTimeOffset]$job.started_at -ne [DateTimeOffset]$copy.started_at -or
            [DateTimeOffset]$job.completed_at -ne [DateTimeOffset]$copy.completed_at)) {
            throw 'A later attempt has a different Windows execution'
        }
        if ([DateTimeOffset]$job.started_at -ge [DateTimeOffset]$attempt.run_started_at) {
            $step = Get-PackageUploadStep $job $artifact
            $lines = Get-WindowsJobLog $repo $job.id
            Assert-PackageReceipt $lines $step $artifact $run
            return @{attempt=$n; job_id=[string]$job.id}
        }
        if ([DateTimeOffset]$job.completed_at -ge [DateTimeOffset]$attempt.run_started_at) {
            throw 'Carried Windows job overlaps the retry start'
        }
        $copy = $job
    }
    throw 'Could not identify the original producing Windows attempt'
}
