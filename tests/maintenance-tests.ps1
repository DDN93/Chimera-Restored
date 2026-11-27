# SPDX-License-Identifier: GPL-3.0-only
# Host-only development tests. Never invoked by Halo.
param([string]$PackageRoot = (Split-Path $PSScriptRoot -Parent))
$ErrorActionPreference = 'Stop'
. (Join-Path $PackageRoot 'scripts/maintenance-common.ps1')
$passed = 0
function Assert-Throws {
    param([scriptblock]$Action,[string]$Name)
    $caught = $false
    try { & $Action | Out-Null } catch { $caught = $true }
    if (-not $caught) { throw "FAIL: $Name did not reject" }
    $script:passed++; Write-Output "PASS $Name"
}
foreach ($file in Get-ChildItem (Join-Path $PackageRoot 'scripts') -Filter '*.ps1') {
    $tokens=$null; $errors=$null
    [Management.Automation.Language.Parser]::ParseFile($file.FullName,[ref]$tokens,[ref]$errors) | Out-Null
    if (@($errors).Count -ne 0) { throw "PowerShell syntax error: $($file.Name)" }
    $passed++; Write-Output "PASS syntax $($file.Name)"
}
$tokens=$null; $errors=$null
$ast = [Management.Automation.Language.Parser]::ParseFile((Join-Path $PackageRoot 'scripts/update-map-index.ps1'),[ref]$tokens,[ref]$errors)
$definition = $ast.Find({param($node) $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Test-MapIndex'}, $true)
if (-not $definition) { throw 'Missing index validation function' }
# Extract only this package's own validator; do not execute the updater/network path.
Invoke-Expression $definition.Extent.Text
$indexPath = Join-Path $PackageRoot 'config/halonet_map_index.json'
if (-not (Test-Path $indexPath)) { $indexPath = Join-Path $PackageRoot 'reference/hybrid/halonet_map_index.json' }
if (-not (Test-Path $indexPath)) { $indexPath = Join-Path $PackageRoot 'upstream/hybrid/halonet_map_index.json' }
$raw = Get-Content -Raw -LiteralPath $indexPath
$data = $raw | ConvertFrom-Json
if ((Test-MapIndex $data) -ne 7124) { throw 'Unexpected audited index size' }
$passed++; Write-Output 'PASS audited index with exact case and whitespace preserved'
$data.complete=$false; Assert-Throws {Test-MapIndex $data} 'incomplete index'; $data=$raw|ConvertFrom-Json
$data.format_version=2; Assert-Throws {Test-MapIndex $data} 'wrong schema'; $data=$raw|ConvertFrom-Json
$data.map_count=1; Assert-Throws {Test-MapIndex $data} 'wrong counts'; $data=$raw|ConvertFrom-Json
$prop=@($data.index.PSObject.Properties)[0]; $prop.Value=@('../map'); Assert-Throws {Test-MapIndex $data} 'unsafe indexed path'; $data=$raw|ConvertFrom-Json
$prop=@($data.index.PSObject.Properties)[0]; $prop.Value=[string]$prop.Value[0]; Assert-Throws {Test-MapIndex $data} 'scalar instead of name array'
Assert-Throws {Get-SafeChildPath $PackageRoot '../outside'} 'manifest traversal'
Assert-Throws {Get-SafeChildPath $PackageRoot ([IO.Path]::GetPathRoot([IO.Path]::GetFullPath($PackageRoot)))} 'manifest rooted path'
if ((Get-BytesSha256 ([Text.Encoding]::UTF8.GetBytes('abc'))) -ne 'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad') { throw 'SHA256 test failed' }
$passed++; Write-Output 'PASS byte hash known vector'
Write-Output "PASS $passed maintenance checks; no game execution performed"
