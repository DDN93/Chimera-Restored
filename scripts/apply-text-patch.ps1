# SPDX-License-Identifier: GPL-3.0-only
<# Apply ONLY the text-calibration delta to the exact Text Calibration 0.1.0 Candidate source snapshot (including fallback).
   Does not accept arbitrary official/modified Chimera. For official clean clones use apply-patches.ps1. #>
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$SourceDir,
    [string]$Manifest = (Join-Path (Split-Path $PSScriptRoot -Parent) 'text-extension-manifest.json'),
    [switch]$CheckOnly
)
. (Join-Path $PSScriptRoot 'maintenance-common.ps1')
if (-not (Get-Command python3 -ErrorAction SilentlyContinue)) { throw 'Build-time python3 is required to verify the complete snapshot; it is never used in Halo.' }
$manifestPath = (Resolve-Path $Manifest).Path
$packageRoot = Split-Path $manifestPath -Parent
$m = Get-Content -Raw -LiteralPath $manifestPath | ConvertFrom-Json
if ($m.schema_version -ne 1 -or $m.kind -ne 'exact-previous-fallback-snapshot') { throw 'Unsupported text-extension manifest.' }
$repo = (Resolve-Path $SourceDir).Path
# Archive sources have no Git metadata. Git sources must also retain the audited upstream HEAD;
# their expected fallback modifications are checked byte-for-byte by the complete snapshot guard.
if (Test-Path -LiteralPath (Join-Path $repo '.git')) {
    $head = Invoke-GitChecked $repo @('rev-parse', 'HEAD')
    if ($head -ne $m.base_commit) { throw "Unsupported source SHA $head. Expected $($m.base_commit). No text patch applied." }
}
$deleted = if ($m.PSObject.Properties['deleted_files']) { @($m.deleted_files) } else { @() }
Assert-OptionalAssetRemovalPreimages $repo $deleted
& python3 (Join-Path $PSScriptRoot 'verify-source.py') --source $repo --manifest $manifestPath
if ($LASTEXITCODE -ne 0) { throw 'Previous fallback source snapshot mismatch. No text patch applied.' }
$patch = Get-SafeChildPath $packageRoot $m.patch.path
if ((Get-FileHash -LiteralPath $patch -Algorithm SHA256).Hash.ToLowerInvariant() -ne $m.patch.sha256) { throw 'Text patch SHA256 mismatch.' }
Invoke-GitChecked $repo @('apply', '--check', '--whitespace=warn', $patch) | Out-Null
if ($CheckOnly) { Write-Output 'PASS: exact previous fallback snapshot, patch hash and dry-run verified. No files changed.'; exit 0 }
Invoke-GitChecked $repo @('apply', '--whitespace=warn', $patch) | Out-Null
Remove-VerifiedOptionalAssets $repo $deleted
& python3 (Join-Path $PSScriptRoot 'verify-source.py') --source $repo --manifest $manifestPath --section result_files
if ($LASTEXITCODE -ne 0) { throw 'Text extension post-apply snapshot verification failed. Do not compile or distribute this tree.' }
Write-Output 'PASS: text patch applied and complete resulting source snapshot verified. Build and test before installing.'
