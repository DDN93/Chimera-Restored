[CmdletBinding()]
param([string]$BuildDirectory='', [int]$Jobs=4)
$ErrorActionPreference='Stop'
$packageRoot=Split-Path -Parent $PSScriptRoot
if (-not $BuildDirectory) { $BuildDirectory=Join-Path $packageRoot 'build\custom-content-x86' }
$target=(& gcc -dumpmachine).Trim()
if ($LASTEXITCODE -ne 0 -or $target -ne 'i686-w64-mingw32') { throw "Expected native MINGW32 i686 compiler, found $target" }
$python=(Get-Command python -ErrorAction Stop).Source
& $python (Join-Path $PSScriptRoot 'verify-source.py') --manifest (Join-Path $packageRoot 'source-current-manifest.json')
if ($LASTEXITCODE -ne 0) { throw 'Delivered production source does not match its complete manifest' }
$audio=Join-Path $packageRoot 'build-assets\focus'
& cmake -S (Join-Path $packageRoot 'source\chimera') -B $BuildDirectory -G Ninja -DCMAKE_BUILD_TYPE=Release "-DPython3_EXECUTABLE=$python" -DCHIMERA_BUILD_TEXT_TESTS=OFF -DCHIMERA_BUILD_FALLBACK_TESTS=OFF "-DCHIMERA_FOCUS_AUDIO_DIR=$audio"
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed' }
& cmake --build $BuildDirectory --target monolith --parallel $Jobs
if ($LASTEXITCODE -ne 0) { throw 'Native i686 build failed; no game files were changed' }
Get-FileHash -LiteralPath (Join-Path $BuildDirectory 'strings.dll') -Algorithm SHA256
Write-Host 'Build only. No game deployment or SFX modification performed.'
