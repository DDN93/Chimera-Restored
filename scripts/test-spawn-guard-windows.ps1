param([Parameter(Mandatory=$true)][string]$EvidenceDirectory)
$ErrorActionPreference='Stop'
$taskPackage=Split-Path -Parent $PSScriptRoot
$env:PATH='C:\msys64\mingw32\bin;'+$env:PATH
New-Item -ItemType Directory -Path $EvidenceDirectory -Force | Out-Null
foreach($taskTest in @('spawn_runtime_tests','spartan_runtime_tests')) {
    $taskExecutable=Join-Path $EvidenceDirectory ($taskTest+'.exe')
    & g++ -std=c++20 -O2 (Join-Path $taskPackage ('tests/'+$taskTest+'.cpp')) -o $taskExecutable
    if($LASTEXITCODE -ne 0){throw "Compilation failed: $taskTest"}
    & $taskExecutable > (Join-Path $EvidenceDirectory ($taskTest+'.log')) 2>&1
    if($LASTEXITCODE -ne 0){throw "Fixture failed: $taskTest"}
    Get-Content (Join-Path $EvidenceDirectory ($taskTest+'.log'))
}
