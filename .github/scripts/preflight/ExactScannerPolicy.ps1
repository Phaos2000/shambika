# Shared disposable Windows REAPER VST3 path policy. This is QA-only.
# Deliberately excludes all global VST2/VST3 roots and environment macros.
Set-StrictMode -Version 2

function Get-ExactScannerVstRows {
    [CmdletBinding()]
    param([Parameter(Mandatory)][string]$VstDirectory)
    $full=[IO.Path]::GetFullPath($VstDirectory).TrimEnd([char]'\',[char]'/')
    if(!$full -or !$([IO.Path]::IsPathRooted($full)) -or
       $full -match '[;%\$]' -or
       !(Test-Path -LiteralPath (Join-Path $full 'Shambika.vst3\Contents\x86_64-win\Shambika.vst3') -PathType Leaf)){
        throw 'Not an absolute, single extracted Shambika VST3 parent directory'
    }
    return @("vstpath64=$full","vstpath=$full")
}

function Assert-ExactScannerReaperIni {
    [CmdletBinding()]
    param([Parameter(Mandatory)][string]$IniPath,[Parameter(Mandatory)][string]$VstDirectory)
    if(!(Test-Path -LiteralPath $IniPath -PathType Leaf)){throw "Missing generated REAPER INI: $IniPath"}
    $expected=([IO.Path]::GetFullPath($VstDirectory)).TrimEnd([char]'\',[char]'/')
    $lines=@(Get-Content -LiteralPath $IniPath)
    if(@($lines|Where-Object {$_ -ceq '[REAPER]'}).Count -ne 1) {throw 'Expected exactly one [REAPER] section'}
    foreach($key in @('vstpath64','vstpath')) {
        $found=@($lines | Where-Object {$_ -match ("(?i)^\s*"+[regex]::Escape($key)+"\s*=")})
        if($found.Count -ne 1) {throw "Unexpected $key setting count: $($found.Count)"}
        $value=($found[0] -split '=',2)[1].Trim()
        if($value -ine $expected -or $value.Contains(';') -or $value.Contains('%') -or
           $value -match '(?i)(commonprogramfiles|programfiles|appdata|vstplugins|steinberg|common files)' -and
           $expected -notmatch '(?i)(commonprogramfiles|programfiles|appdata|vstplugins|steinberg|common files)') {
            throw "Unexpected external/default path in $key : $value"
        }
    }
    $scan=@($lines|Where-Object {$_ -match '(?i)^\s*vst_scan\s*='})
    if($scan.Count -ne 1 -or $scan[0] -notmatch '^vst_scan=0\s*$') {throw 'Startup VST scanning must be disabled in actual generated INI'}
    $extra=@($lines|Where-Object {$_ -match '(?i)^\s*(vstpath32|vstpath_root)\s*='})
    if(@($extra|Where-Object {$_ -notmatch '^vstpath_root=0\s*$'}).Count -gt 0){throw 'Unexpected additional VST path/root setting'}
    $raw=[IO.File]::ReadAllText((Get-Item -LiteralPath $IniPath).FullName)
    $systemPaths=($raw -match '(?i)(%COMMONPROGRAMFILES%|%LOCALAPPDATA%|\\common files\\vst3|\\programs\\common\\vst3)')
    if($systemPaths){throw 'Global VST3 directory leaked into generated INI'}
    [pscustomobject]@{
        status='pass'
        ini=(Get-Item -LiteralPath $IniPath).FullName
        ini_sha256=(Get-FileHash -LiteralPath $IniPath).Hash
        expected_directory=$expected
        vstpath64=$expected
        vstpath=$expected
        path_count=1
        system_paths_in_private_ini=$systemPaths
        scan_new_plugins_on_startup=$false
    }
}

# REAPER 7.86 may append default VST3 macros after it starts. The initial
# INI remains package-only. Runtime macros are allowed ONLY when the child
# inherited private, empty replacements for those environment roots.
function Assert-ContainedScannerRuntimeIni {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory)][string]$IniPath,
        [Parameter(Mandatory)][string]$VstDirectory,
        [Parameter(Mandatory)][string]$PrivateCommon,
        [Parameter(Mandatory)][string]$PrivateLocal
    )
    $expected=([IO.Path]::GetFullPath($VstDirectory)).TrimEnd([char]'\',[char]'/')
    $common=([IO.Path]::GetFullPath($PrivateCommon)).TrimEnd([char]'\',[char]'/')
    $local=([IO.Path]::GetFullPath($PrivateLocal)).TrimEnd([char]'\',[char]'/')
    $safeCommon=(Join-Path $common 'VST3')
    $safeLocal=(Join-Path $local 'Programs\Common\VST3')
    foreach($safe in @($safeCommon,$safeLocal)){
        if(!(Test-Path -LiteralPath $safe -PathType Container) -or
           @(Get-ChildItem -LiteralPath $safe -Force).Count -ne 0){
            throw "Runtime default VST3 redirect is absent or not empty: $safe"
        }
    }
    $lines=@(Get-Content -LiteralPath $IniPath)
    if(@($lines|Where-Object {$_ -ceq '[REAPER]'}).Count -ne 1){throw 'Runtime INI has an unexpected REAPER section'}
    $scan=@($lines|Where-Object {$_ -match '(?i)^\s*vst_scan\s*='})
    if($scan.Count -ne 1 -or $scan[0] -notmatch '^vst_scan=0\s*$'){throw 'Runtime REAPER enabled VST startup scan'}
    $seenSystemMacro=$false; $seenLocalMacro=$false
    $observed=[ordered]@{}
    foreach($key in @('vstpath64','vstpath')){
        $settings=@($lines|Where-Object {$_ -match ("(?i)^\s*"+[regex]::Escape($key)+"\s*=")})
        if($settings.Count -ne 1){throw "Runtime $key count invalid"}
        $entries=@((($settings[0] -split '=',2)[1]) -split ';')
        $paths=@()
        $packageCount=0
        foreach($entry in $entries){
            $value=$entry.Trim()
            if($value -ieq $expected){$packageCount++;$paths+=($expected);continue}
            if($value -ieq '%COMMONPROGRAMFILES%\VST3'){
                $seenSystemMacro=$true;$paths+=($safeCommon);continue
            }
            if($value -ieq '%LOCALAPPDATA%\Programs\Common\VST3'){
                $seenLocalMacro=$true;$paths+=($safeLocal);continue
            }
            throw "REAPER reintroduced uncontained VST discovery in $key : $value"
        }
        if($packageCount -ne 1 -or @($paths|Select-Object -Unique).Count -ne $paths.Count){
            throw "Runtime $key must contain the extracted package exactly once with no duplicate roots"
        }
        $observed[$key]=[ordered]@{raw_entries=$entries;effective_directories=$paths}
    }
    [pscustomobject]@{
        status='pass'; ini=(Get-Item -LiteralPath $IniPath).FullName
        ini_sha256=(Get-FileHash -LiteralPath $IniPath).Hash
        package_only_prelaunch=$true
        reaper_reintroduced_default_macros=($seenSystemMacro -or $seenLocalMacro)
        default_system_macro_seen=$seenSystemMacro
        default_local_macro_seen=$seenLocalMacro
        effective_system_vst3_roots_exposed=$false
        private_common_files_redirect=$common
        private_local_appdata_redirect=$local
        runtime_paths=$observed
    }
}
