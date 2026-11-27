# SPDX-License-Identifier: GPL-3.0-only
<# Read-only compatibility assessment of fetched upstream sources. Does not patch, build or install. #>
[CmdletBinding()]
param(
    [string]$WorkDirectory = (Join-Path (Split-Path $PSScriptRoot -Parent) 'maintenance-work'),
    [string]$Manifest = (Join-Path (Split-Path $PSScriptRoot -Parent) 'compatibility-manifest.json')
)
. (Join-Path $PSScriptRoot 'maintenance-common.ps1')
$m = Get-Content -Raw -LiteralPath $Manifest | ConvertFrom-Json
if ($m.schema_version -ne 1) { throw 'Unsupported compatibility manifest.' }
$null = New-Item -ItemType Directory -Force -Path $WorkDirectory
$work = (Resolve-Path $WorkDirectory).Path
$repo = Join-Path $work 'chimera-upstream'
$url = 'https://github.com/SnowyMouse/chimera.git'
if (-not (Test-Path -LiteralPath $repo)) {
    $output = @(& git clone --no-checkout $url $repo 2>&1)
    if ($LASTEXITCODE -ne 0) { throw "Clone failed: $($output -join ' ')" }
}
if ((Invoke-GitChecked $repo @('remote', 'get-url', 'origin')).TrimEnd('/') -ne $url) { throw 'Unexpected repository origin. Use a fresh work directory.' }
Invoke-GitChecked $repo @('fetch', '--tags', 'origin') | Out-Null
$release = Get-HttpsText 'https://api.github.com/repos/SnowyMouse/chimera/releases/latest' | ConvertFrom-Json
if ($release.draft -or $release.prerelease -or $release.tag_name -notmatch '^[A-Za-z0-9._-]+$') { throw 'Unexpected latest release response.' }
$stable = Invoke-GitChecked $repo @('rev-parse', "refs/tags/$($release.tag_name)^{commit}")
$head = Invoke-GitChecked $repo @('rev-parse', 'refs/remotes/origin/master')
$hybridRepository = Join-Path $work 'hybrid-upstream'
$hybridUrl = 'https://github.com/markfmyt/chimera-custom-map-downloader.git'
$hybridReviewed = [string]$m.provider_reference_commit
if ($hybridReviewed -notmatch '^[a-f0-9]{40}$') { throw 'Invalid provider reference SHA in manifest.' }
if (-not (Test-Path -LiteralPath $hybridRepository)) {
    $output = @(& git clone --no-checkout $hybridUrl $hybridRepository 2>&1)
    if ($LASTEXITCODE -ne 0) { throw "Reference clone failed: $($output -join ' ')" }
}
if ((Invoke-GitChecked $hybridRepository @('remote', 'get-url', 'origin')).TrimEnd('/') -ne $hybridUrl) { throw 'Unexpected provider-reference origin. Use a fresh work directory.' }
Invoke-GitChecked $hybridRepository @('fetch', '--tags', 'origin') | Out-Null
$hybridRelease = Get-HttpsText 'https://api.github.com/repos/markfmyt/chimera-custom-map-downloader/releases/latest' | ConvertFrom-Json
if ($hybridRelease.draft -or $hybridRelease.prerelease -or $hybridRelease.tag_name -notmatch '^[A-Za-z0-9._-]+$') { throw 'Unexpected provider-reference release response.' }
$hybridStable = Invoke-GitChecked $hybridRepository @('rev-parse', "refs/tags/$($hybridRelease.tag_name)^{commit}")
$hybridHead = Invoke-GitChecked $hybridRepository @('rev-parse', 'refs/remotes/origin/main')
$auditedMaster = if ($m.PSObject.Properties['audited_master_commit']) { [string]$m.audited_master_commit } else { [string]$m.base_commit }
if ($auditedMaster -notmatch '^[a-f0-9]{40}$') { throw 'Invalid audited master SHA in manifest.' }
$checks = @()
foreach ($entry in $m.base_files) {
    # git diff --quiet compares blobs byte-for-byte without checking out a candidate.
    & git -C $repo diff --quiet $m.base_commit $stable -- $entry.path
    $code = $LASTEXITCODE
    if ($code -gt 1) { throw "Cannot compare $($entry.path)." }
    & git -C $repo diff --quiet $m.base_commit $head -- $entry.path
    $masterCode = $LASTEXITCODE
    if ($masterCode -gt 1) { throw "Cannot compare master file $($entry.path)." }
    $checks += [ordered]@{path=$entry.path; unchanged_from_audited_base=($code -eq 0); master_unchanged_from_audited_base=($masterCode -eq 0)}
}
$unknown = $stable -ne $m.base_commit -or $head -ne $auditedMaster -or $hybridHead -ne $hybridReviewed
$report = [ordered]@{
    schema_version=1; checked_utc=[DateTime]::UtcNow.ToString('o'); repository=$url;
    audited_base=$m.base_commit; latest_stable_tag=$release.tag_name;
    latest_stable_published=$release.published_at; latest_stable_sha=$stable;
    latest_master_sha=$head; audited_master_sha=$auditedMaster; master_changed_since_audit=($head -ne $auditedMaster); guarded_files=$checks;
    provider_reference=[ordered]@{repository=$hybridUrl; reviewed_sha=$hybridReviewed; latest_stable_tag=$hybridRelease.tag_name; latest_stable_published=$hybridRelease.published_at; latest_stable_sha=$hybridStable; latest_main_sha=$hybridHead; changed_from_reviewed=($hybridHead -ne $hybridReviewed); changes=(Invoke-GitChecked $hybridRepository @('diff','--stat',$hybridReviewed,$hybridHead))};
    decision=$(if ($unknown) {'MANUAL_REVIEW_REQUIRED_NEW_REVISION'} else {'KNOWN_BASE_ONLY'});
    automatic_build_allowed=$false;
    explanation='No binary was built or installed. A different stable, previously audited master or provider reference SHA requires manual review. The build target remains only the exact audited stable base; master is inspected, never automatically selected. A new DLL needs regenerated guards and the full test matrix, even when guarded files are unchanged.';
    stable_to_master_commits=(Invoke-GitChecked $repo @('log', '--format=%H %cI %s', "$stable..$head"));
    changes_from_audited_base=(Invoke-GitChecked $repo @('diff', '--stat', $m.base_commit, $stable))
}
$destination = Join-Path $work 'compatibility-report.json'
Write-Utf8File $destination ($report | ConvertTo-Json -Depth 12)
Write-Output "Report: $destination"
Write-Output "Stable $($release.tag_name): $stable"
Write-Output "Master: $head"
Write-Output "Provider reference $($hybridRelease.tag_name): $hybridStable; main: $hybridHead"
if ($unknown) { Write-Warning 'New upstream revision: review the changes before any port/build. No build performed.'; exit 2 }
Write-Output 'Known upstream base. Use apply-patches.ps1 -CheckOnly before rebuilding a clean clone.'
