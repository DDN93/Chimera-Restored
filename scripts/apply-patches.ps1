# SPDX-License-Identifier: GPL-3.0-only
<# Apply the delivered patch only to its exact audited upstream base. Never ports a patch automatically. #>
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$SourceDir,
    [string]$Manifest = (Join-Path (Split-Path $PSScriptRoot -Parent) 'compatibility-manifest.json'),
    [switch]$CheckOnly
)
. (Join-Path $PSScriptRoot 'maintenance-common.ps1')
$manifestPath = (Resolve-Path $Manifest).Path
$packageRoot = Split-Path $manifestPath -Parent
$m = Get-Content -Raw -LiteralPath $manifestPath | ConvertFrom-Json
if ($m.schema_version -ne 1) { throw 'Unsupported compatibility manifest.' }
$repo = (Resolve-Path $SourceDir).Path
$head = Invoke-GitChecked $repo @('rev-parse', 'HEAD')
if ($head -ne $m.base_commit) { throw "Unsupported source SHA $head. Expected $($m.base_commit). Manual port/review required; no patch applied." }
if ((Invoke-GitChecked $repo @('status', '--porcelain')) -ne '') { throw 'Working tree must be completely clean. Use a separate clone/worktree.' }
$deleted = if ($m.PSObject.Properties['deleted_files']) { @($m.deleted_files) } else { @() }
Assert-OptionalAssetRemovalPreimages $repo $deleted
foreach ($entry in $m.base_files) {
    $file = Get-SafeChildPath $repo $entry.path
    if (-not (Test-Path -LiteralPath $file -PathType Leaf) -or (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant() -ne $entry.sha256) {
        throw "Upstream file changed: $($entry.path). No patch applied."
    }
}
$patch = Get-SafeChildPath $packageRoot $m.patch.path
if ((Get-FileHash -LiteralPath $patch -Algorithm SHA256).Hash.ToLowerInvariant() -ne $m.patch.sha256) { throw 'Patch SHA256 mismatch.' }
# Preserve upstream license bytes (including their trailing spaces); no whitespace rewriting.
Invoke-GitChecked $repo @('apply', '--check', '--whitespace=warn', $patch) | Out-Null
if ($CheckOnly) { Write-Output 'PASS: exact base, original file hashes, patch hash and dry-run verified. No files changed.'; exit 0 }
Invoke-GitChecked $repo @('apply', '--whitespace=warn', $patch) | Out-Null
Remove-VerifiedOptionalAssets $repo $deleted
foreach ($entry in $m.patched_files) {
    $file = Get-SafeChildPath $repo $entry.path
    if (-not (Test-Path -LiteralPath $file -PathType Leaf) -or (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant() -ne $entry.sha256) {
        throw "Post-apply verification failed: $($entry.path). Do not compile/distribute this tree. Keep it for diagnosis."
    }
}
Write-Output 'PASS: patch applied and all resulting source hashes verified. Build and test before installing.'
