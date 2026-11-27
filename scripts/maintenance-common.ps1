# SPDX-License-Identifier: GPL-3.0-only
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
function Invoke-GitChecked {
    param([string]$Repository, [string[]]$Arguments)
    $output = @(& git -C $Repository @Arguments 2>&1)
    if ($LASTEXITCODE -ne 0) { throw "git failed ($LASTEXITCODE): $($output -join [Environment]::NewLine)" }
    return ($output -join "`n").Trim()
}
function Get-BytesSha256 {
    param([byte[]]$Bytes)
    $sha = [Security.Cryptography.SHA256]::Create()
    try { return ([BitConverter]::ToString($sha.ComputeHash($Bytes))).Replace('-', '').ToLowerInvariant() }
    finally { $sha.Dispose() }
}
function Get-SafeChildPath {
    param([string]$Parent, [string]$Relative)
    if ([IO.Path]::IsPathRooted($Relative) -or $Relative -match '(^|[\\/])\.\.([\\/]|$)') { throw 'Unsafe relative path in manifest.' }
    $base = [IO.Path]::GetFullPath($Parent).TrimEnd([IO.Path]::DirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
    $child = [IO.Path]::GetFullPath((Join-Path $Parent $Relative))
    if (-not $child.StartsWith($base, [StringComparison]::OrdinalIgnoreCase)) { throw 'Manifest path escapes its root.' }
    return $child
}
function Get-HttpsText {
    param([Parameter(Mandatory=$true)][string]$Url, [int]$MaxBytes = 5242880, [int]$TimeoutSeconds = 30)
    Add-Type -AssemblyName System.Net.Http
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $uri = [Uri]$Url
    if ($uri.Scheme -ne 'https' -or $uri.UserInfo -ne '') { throw 'Only HTTPS URLs without credentials are accepted.' }
    $handler = New-Object Net.Http.HttpClientHandler
    $handler.AllowAutoRedirect = $false
    $client = New-Object Net.Http.HttpClient($handler)
    $client.Timeout = [TimeSpan]::FromSeconds($TimeoutSeconds)
    $client.DefaultRequestHeaders.UserAgent.ParseAdd('Halo-Restored-Map-Fallback-Maintenance/0.1')
    $response = $null; $stream = $null; $memory = New-Object IO.MemoryStream
    try {
        # The timeout token also applies to body reads, including a stalled server.
        $token = New-Object Threading.CancellationTokenSource
        $token.CancelAfter($TimeoutSeconds * 1000)
        $response = $client.GetAsync($uri, [Net.Http.HttpCompletionOption]::ResponseHeadersRead, $token.Token).GetAwaiter().GetResult()
        if (-not $response.IsSuccessStatusCode) { throw "HTTP $([int]$response.StatusCode) from $($uri.Host)." }
        if ($response.Content.Headers.ContentLength -gt $MaxBytes) { throw 'Response exceeds size limit.' }
        $stream = $response.Content.ReadAsStreamAsync().GetAwaiter().GetResult()
        $buffer = New-Object byte[] 16384
        while (($read = $stream.ReadAsync($buffer, 0, $buffer.Length, $token.Token).GetAwaiter().GetResult()) -gt 0) {
            if ($memory.Length + $read -gt $MaxBytes) { throw 'Response exceeds size limit.' }
            $memory.Write($buffer, 0, $read)
        }
        return [Text.Encoding]::UTF8.GetString($memory.ToArray())
    }
    finally {
        if ($stream) { $stream.Dispose() }; if ($response) { $response.Dispose() }
        $memory.Dispose(); $client.Dispose(); $handler.Dispose()
        if (Get-Variable token -ErrorAction SilentlyContinue) { $token.Dispose() }
    }
}
function Write-Utf8File {
    param([string]$Path, [string]$Content)
    [IO.File]::WriteAllText($Path, $Content, (New-Object Text.UTF8Encoding($false)))
}

# The only supported source-asset removals. Never delete executable/source/config files.
function Assert-OptionalAssetRemovalPreimages {
    param([string]$Repository, [object[]]$Entries)
    $allowed = @('fonts/Interstate-Bold.otf', 'fonts/InterstateCompressed-Bold.otf')
    $seen = @{}
    foreach ($entry in $Entries) {
        if ($null -eq $entry -or $entry.path -cnotin $allowed -or $seen.ContainsKey([string]$entry.path) -or $entry.sha256 -cnotmatch '^[a-f0-9]{64}$') {
            throw 'Unsupported optional asset deletion in manifest.'
        }
        $seen[[string]$entry.path] = $true
        $file = Get-SafeChildPath $Repository $entry.path
        if (-not (Test-Path -LiteralPath $file -PathType Leaf) -or (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant() -ne $entry.sha256) {
            throw "Optional asset preimage mismatch: $($entry.path). No patch applied."
        }
    }
}
function Remove-VerifiedOptionalAssets {
    param([string]$Repository, [object[]]$Entries)
    # Recheck immediately before removal, even though all entries were checked before patching.
    Assert-OptionalAssetRemovalPreimages $Repository $Entries
    foreach ($entry in $Entries) {
        $file = Get-SafeChildPath $Repository $entry.path
        Remove-Item -LiteralPath $file -Force
        if (Test-Path -LiteralPath $file) { throw "Optional asset remains after removal: $($entry.path). Do not build." }
    }
}
