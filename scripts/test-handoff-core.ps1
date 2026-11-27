[CmdletBinding()]
param([string]$BuildDirectory='')
$ErrorActionPreference='Stop'
$projectRoot=Split-Path -Parent $PSScriptRoot
if (-not $BuildDirectory) { $BuildDirectory=Join-Path $projectRoot 'build\handoff-core-tests' }
$testRoot=[System.IO.Path]::GetFullPath($BuildDirectory)
$compiler=(Get-Command g++ -ErrorAction Stop).Source
if ((& $compiler -dumpmachine).Trim() -ne 'i686-w64-mingw32') { throw 'Expected the native MINGW32 i686 compiler' }
New-Item -ItemType Directory -Path $testRoot -Force | Out-Null
$fixtureRoot=Join-Path $testRoot 'synthetic-fixtures'
New-Item -ItemType Directory -Path $fixtureRoot -Force | Out-Null
$includeRoot=Join-Path $projectRoot 'source\chimera\src'
$cases=@(
    @{Name='browser'; Sources=@('tests/custom_content_tests.cpp','source/chimera/src/chimera/settings_panels/custom_content.cpp'); Fixture='parent'},
    @{Name='font-policy'; Sources=@('tests/font_categories/custom_font_policy_tests.cpp'); Fixture='none'},
    @{Name='source-identity'; Sources=@('tests/map_loading/source_identity_tests.cpp'); Fixture='new'}
)
foreach ($case in $cases) {
    $sources=@($case.Sources | ForEach-Object { Join-Path $projectRoot $_ })
    $executable=Join-Path $testRoot ($case.Name+'.exe')
    & $compiler -std=c++23 -O1 -static -I $includeRoot @sources -o $executable
    if ($LASTEXITCODE -ne 0) { throw ('Compilation failed: '+$case.Name) }
    if ($case.Fixture -eq 'parent') { & $executable $fixtureRoot }
    elseif ($case.Fixture -eq 'new') { & $executable (Join-Path $fixtureRoot ('identity-'+[guid]::NewGuid().ToString('N'))) }
    else { & $executable }
    if ($LASTEXITCODE -ne 0) { throw ('Test failed: '+$case.Name) }
}
Write-Host 'Core checks only. Synthetic fixtures; no Halo launch, game-file access or deployment.'
