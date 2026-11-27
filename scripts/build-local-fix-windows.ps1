[CmdletBinding()]
param([string]$BuildDirectory='', [int]$Jobs=8)
$ErrorActionPreference='Stop'
$packageRoot=Split-Path -Parent $PSScriptRoot
if (-not $BuildDirectory) { $BuildDirectory=Join-Path $packageRoot 'build\local-fix-x86' }
$target=(& gcc -dumpmachine).Trim()
if ($LASTEXITCODE -ne 0 -or $target -ne 'i686-w64-mingw32') { throw "Expected native MINGW32 i686 compiler, found $target" }
$python=(Get-Command python3 -ErrorAction Stop).Source
& $python (Join-Path $PSScriptRoot 'verify-source.py') --manifest (Join-Path $packageRoot 'reviewed-local-fix-manifest.json')
if ($LASTEXITCODE -ne 0) { throw 'Reviewed local source manifest does not match' }
& cmake -S (Join-Path $packageRoot 'source\chimera') -B $BuildDirectory -G Ninja -DCMAKE_BUILD_TYPE=Release "-DPython3_EXECUTABLE=$python" -DCHIMERA_BUILD_FALLBACK_TESTS=ON -DCHIMERA_BUILD_TEXT_TESTS=ON
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed' }
& cmake --build $BuildDirectory --target monolith settings_panels_tests safe_zone_command_tests cfc_config_tests cfc_legacy_ini_tests cmf_download_overlay_layout_tests ctc_core_tests ctc_geometry_tests ctc_validation_tests ctc_native_metrics_tests ctc_reference_layout_tests ctc_reference_fit_envelope_tests ctc_server_cell_fit_tests ctc_scoped_com_reference_tests ctc_reference_multiline_layout_tests ctc_native_snapshot_tests ctc_role_profile_tests ctc_trace_tests cmf_payload_tests cmf_archive_tests cmf_engine_runner cmf_downloader_lifecycle_test cmf_html_tests --parallel $Jobs
if ($LASTEXITCODE -ne 0) { throw 'Native i686 build failed; no deployment performed' }
Get-FileHash -LiteralPath (Join-Path $BuildDirectory 'strings.dll') -Algorithm SHA256
Write-Host 'Build only. Review the report and obtain deployment confirmation before copying to game\test_it.'
