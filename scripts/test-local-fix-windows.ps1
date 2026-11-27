[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$BuildDirectory,
    [Parameter(Mandatory=$true)][string]$EvidenceDirectory,
    [string]$EncryptedFixtures='',
    [string[]]$CalibrationIni=@()
)
$ErrorActionPreference='Stop'
$packageRoot=Split-Path -Parent $PSScriptRoot
$workspacePrefix='C:\HaloCE-Dev\'
foreach ($taskPath in @($BuildDirectory,$EvidenceDirectory)) {
    $taskFull=[IO.Path]::GetFullPath($taskPath)
    if (-not $taskFull.StartsWith($workspacePrefix,[StringComparison]::OrdinalIgnoreCase)) {
        throw 'This local test script is restricted to C:\HaloCE-Dev.'
    }
}
if (Test-Path -LiteralPath $EvidenceDirectory) { throw 'Use a fresh evidence directory; existing data is never removed.' }
New-Item -ItemType Directory -Path $EvidenceDirectory | Out-Null
$taskTemp=Join-Path $EvidenceDirectory 'tmp'
New-Item -ItemType Directory -Path $taskTemp | Out-Null
$savedEnv=@{}
foreach ($taskName in @('TMP','TEMP','TMPDIR','CMF_TEST_EVIDENCE','CMF_ARCHIVE_FIXTURES','CMF_ENCRYPTED_FIXTURES')) {
    $savedEnv[$taskName]=[Environment]::GetEnvironmentVariable($taskName,'Process')
}
function Invoke-LoggedNative([string]$Executable,[string[]]$Arguments,[string]$LogName,[int]$ExpectedExit=0) {
    # Windows PowerShell5 wraps native stderr as NativeCommandError. A benign
    # locale warning must be logged, rather than replacing the actual exit
    # code. Failures remain fatal and expected-negative exits stay explicit.
    $previousPreference=$ErrorActionPreference
    try {
        $ErrorActionPreference='Continue'
        & $Executable @Arguments 2>&1 | Tee-Object -FilePath (Join-Path $EvidenceDirectory $LogName)
        $nativeExit=$LASTEXITCODE
    } finally { $ErrorActionPreference=$previousPreference }
    if($nativeExit -ne $ExpectedExit){throw "$Executable failed: exit $nativeExit; expected $ExpectedExit"}
}
function Invoke-LocalTest([string]$Name,[string[]]$Arguments=@()) {
    Invoke-LoggedNative (Join-Path $BuildDirectory ($Name+'.exe')) $Arguments ($Name+'.log')
}
try {
    $env:TMP=$taskTemp; $env:TEMP=$taskTemp; $env:TMPDIR=$taskTemp
    $env:CMF_ENCRYPTED_FIXTURES=$EncryptedFixtures
    if($CalibrationIni.Count) {
        if($CalibrationIni.Count -ne 8){throw 'Provide calibration INIs in DE, EN, ES, FR, IT, JP, KR, TW order.'}
        Invoke-LocalTest cfc_config_tests $CalibrationIni
    } else { Invoke-LocalTest cfc_config_tests }
    Invoke-LocalTest settings_panels_tests $CalibrationIni
    Invoke-LocalTest safe_zone_command_tests
    Invoke-LocalTest cfc_legacy_ini_tests
    foreach($iniNegative in @('invalid-font-utf8','invalid-other-utf8','second-line-bom')) {
        Invoke-LoggedNative (Join-Path $BuildDirectory 'cfc_legacy_ini_tests.exe') @($iniNegative) ('ini_'+$iniNegative+'.log') 136
    }
    Invoke-LocalTest cmf_download_overlay_layout_tests
    Invoke-LocalTest ctc_core_tests
    Invoke-LocalTest ctc_geometry_tests @($taskTemp)
    Invoke-LocalTest ctc_validation_tests
    Invoke-LocalTest ctc_native_metrics_tests
    Invoke-LocalTest ctc_reference_layout_tests
    Invoke-LocalTest ctc_reference_fit_envelope_tests
    Invoke-LocalTest ctc_server_cell_fit_tests
    Invoke-LocalTest ctc_scoped_com_reference_tests
    Invoke-LocalTest ctc_reference_multiline_layout_tests
    Invoke-LocalTest ctc_native_snapshot_tests
    Invoke-LocalTest ctc_role_profile_tests
    foreach ($traceMode in @('disabled','enabled','bad_path')) {
        Invoke-LoggedNative (Join-Path $BuildDirectory 'ctc_trace_tests.exe') @($traceMode,(Join-Path $EvidenceDirectory ('trace_'+$traceMode))) ('trace_'+$traceMode+'.log')
    }
    Invoke-LocalTest cmf_payload_tests
    $archiveFixtures=Join-Path $EvidenceDirectory 'archives'
    Invoke-LocalTest cmf_archive_tests @($archiveFixtures)
    Invoke-LocalTest cmf_html_tests
    Invoke-LocalTest cmf_downloader_lifecycle_test
    $env:CMF_ARCHIVE_FIXTURES=$archiveFixtures
    $env:CMF_TEST_EVIDENCE=Join-Path $EvidenceDirectory 'http'
    $python=(Get-Command python3 -ErrorAction Stop).Source
    Invoke-LoggedNative $python @('-B',(Join-Path $packageRoot 'tests\engine_integration.py'),(Join-Path $BuildDirectory 'cmf_engine_runner.exe')) 'http.log'
    Write-Host 'Native tests completed. HTTP/TLS fixtures use loopback only; no game files were changed.'
    if (-not $EncryptedFixtures) { Write-Host 'Six additional encrypted-archive cases require the optional public libarchive fixtures.' }
} finally {
    foreach ($taskName in $savedEnv.Keys) { [Environment]::SetEnvironmentVariable($taskName,$savedEnv[$taskName],'Process') }
}
