# SPDX-License-Identifier: GPL-3.0-only
<# Updates only the external filename index; never changes the DLL or chimera.ini. Close Halo first. #>
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$ConfigDirectory,
    [ValidateSet('GitHub','HaloNet')][string]$Source = 'GitHub',
    [switch]$AllowShrink
)
. (Join-Path $PSScriptRoot 'maintenance-common.ps1')
function Test-MapIndex {
    param($Data)
    if (($Data.format_version -isnot [int] -and $Data.format_version -isnot [long]) -or $Data.format_version -ne 1 -or $Data.complete -isnot [bool] -or $Data.complete -ne $true -or -not $Data.index) { throw 'Incomplete or unsupported map index.' }
    $properties = @($Data.index.PSObject.Properties)
    if ($properties.Count -lt 5000 -or $properties.Count -gt 100000) { throw 'Unexpected index size; previous index retained.' }
    $count = 0
    foreach ($property in $properties) {
        $key = [string]$property.Name
        $values = @($property.Value)
        if ($property.Value -isnot [Array] -or $key -cne $key.ToLowerInvariant() -or $values.Count -lt 1 -or $values.Count -gt 32) { throw 'Invalid map index entry.' }
        foreach ($name in $values) {
            if ($name -isnot [string] -or $name.Length -lt 1 -or $name.Length -gt 31 -or $name -match '[^\x20-\x7E]|[\\/:*?"<>|]' -or $name -eq '.' -or $name -eq '..' -or $name.ToLowerInvariant() -cne $key) { throw "Unsafe or inconsistent index name: $key" }
            $count++
        }
    }
    if ($Data.map_count -ne $count -or $Data.key_count -ne $properties.Count) { throw 'Index counts do not match its contents.' }
    return $count
}
$directory = (Resolve-Path $ConfigDirectory).Path
$target = Join-Path $directory 'halonet_map_index.json'
$provenance = ''
if ($Source -eq 'GitHub') {
    $commit = Get-HttpsText 'https://api.github.com/repos/markfmyt/chimera-custom-map-downloader/commits/main' | ConvertFrom-Json
    $sha = [string]$commit.sha
    if ($sha -notmatch '^[a-f0-9]{40}$') { throw 'Invalid upstream SHA.' }
    $content = Get-HttpsText "https://raw.githubusercontent.com/markfmyt/chimera-custom-map-downloader/$sha/halonet_map_index.json"
    $data = $content | ConvertFrom-Json
    $provenance = "GitHub commit $sha"
} else {
    $origin = 'https://maps.halonet.net/maplist.php?fulllist=y'
    $page = Get-HttpsText $origin -MaxBytes 16777216 -TimeoutSeconds 90
    $names = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::Ordinal)
    foreach ($match in [regex]::Matches($page, '(?is)href\s*=\s*["'']([^"'']+)["'']')) {
        $href = [Net.WebUtility]::HtmlDecode($match.Groups[1].Value)
        try { $uri = New-Object Uri([Uri]$origin, $href) } catch { continue }
        if ($uri.Scheme -notin @('http','https') -or $uri.Host -ne 'maps.halonet.net' -or $uri.AbsolutePath -notmatch '^/maps/([^/]+)\.zip$') { continue }
        $stem = [Uri]::UnescapeDataString($Matches[1])
        $null = $names.Add($stem)
    }
    $index = [ordered]@{}
    foreach ($name in ($names | Sort-Object -CaseSensitive)) {
        $key = $name.ToLowerInvariant()
        if (-not $index.Contains($key)) { $index[$key] = @() }
        $index[$key] += $name
    }
    $data = [PSCustomObject][ordered]@{format_version=1; complete=$true; source=$origin; generated_utc=[DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ssZ'); map_count=$names.Count; key_count=$index.Count; index=[PSCustomObject]$index}
    $content = $data | ConvertTo-Json -Depth 6
    $provenance = $origin
}
$count = Test-MapIndex $data
if (Test-Path -LiteralPath $target) {
    try { $previous = Get-Content -Raw -LiteralPath $target | ConvertFrom-Json; $previousCount = Test-MapIndex $previous }
    catch { throw 'Existing index cannot be validated. Preserve it and resolve the issue manually before replacing.' }
    if (-not $AllowShrink -and $count -lt $previousCount) { throw "New index shrank from $previousCount to $count. Existing index retained. Review changes before using -AllowShrink." }
}
$temp = Join-Path $directory ('.halonet-index-' + [Guid]::NewGuid().ToString('N') + '.tmp')
try {
    Write-Utf8File $temp ($content.TrimEnd() + "`n")
    $null = Test-MapIndex (Get-Content -Raw -LiteralPath $temp | ConvertFrom-Json)
    if (Test-Path -LiteralPath $target) {
        $backup = $target + '.' + [DateTime]::UtcNow.ToString('yyyyMMddTHHmmssfffZ') + '.bak'
        [IO.File]::Replace($temp, $target, $backup)
        Write-Output "Previous index: $backup"
    } else { [IO.File]::Move($temp, $target) }
    Write-Output "Installed $count exact filenames from $provenance. No DLL rebuild required."
    Write-Output "SHA256: $((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash.ToLowerInvariant())"
} finally { if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp -Force } }
