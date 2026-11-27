# Run from an MSYS2 MINGW32-enabled PowerShell (32-bit MinGW on PATH).
[CmdletBinding()]
param([string]$BuildDirectory = '', [int]$Jobs = 4, [switch]$Diagnostics)
$ErrorActionPreference = 'Stop'
$packageRoot = Split-Path -Parent $PSScriptRoot
if (-not $BuildDirectory) { $BuildDirectory = Join-Path $packageRoot 'build\x86' }
foreach ($tool in @('cmake', 'ninja', 'gcc', 'g++', 'python3')) {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) { throw "Missing build tool: $tool" }
}
$target = (& gcc -dumpmachine).Trim()
if ($LASTEXITCODE -ne 0 -or $target -notmatch '^i686-w64-mingw32$') {
    throw "Expected i686-w64-mingw32 compiler; found: $target. Use MSYS2 MINGW32, not UCRT64 or MINGW64."
}
& python3 (Join-Path $PSScriptRoot 'verify-source.py')
if ($LASTEXITCODE -ne 0) { throw 'Source snapshot verification failed; no build performed' }
$diagnosticFlag = if ($Diagnostics) { 'ON' } else { 'OFF' }
$targets = @('monolith')
if ($Diagnostics) { $targets += @('cmf_payload_tests', 'ctc_core_tests', 'ctc_geometry_tests') }
& cmake -S (Join-Path $packageRoot 'source\chimera') -B $BuildDirectory -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCHIMERA_BUILD_FALLBACK_TESTS=$diagnosticFlag" "-DCHIMERA_BUILD_TEXT_TESTS=$diagnosticFlag"
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed' }
& cmake --build $BuildDirectory --target @targets --parallel $Jobs
if ($LASTEXITCODE -ne 0) { throw 'Compilation failed; no install is performed' }
$dll = Join-Path $BuildDirectory 'strings.dll'
Get-FileHash -Algorithm SHA256 -LiteralPath $dll
Write-Host 'Compiled candidate only. Perform the documented Windows/Halo tests before installing in your main copy.'
