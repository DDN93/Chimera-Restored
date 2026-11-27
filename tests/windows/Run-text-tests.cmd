@echo off
setlocal
cd /d "%~dp0"
echo Running native Windows x86 text calibration core tests. Halo is not started.
echo This checks synthetic geometry and profiles, not D3DX or game rendering.
:choose_temp
set "CTC_TEST_DIR=%TEMP%\ChimeraTextCoreTests-%RANDOM%-%RANDOM%"
if exist "%CTC_TEST_DIR%" goto choose_temp
mkdir "%CTC_TEST_DIR%"
if errorlevel 1 exit /b 2
ctc_core_tests.exe "%CTC_TEST_DIR%" "%~dp0..\..\config\text_calibration.ini" > text-core-tests-result.txt 2>&1
set "CTC_TEST_EXIT=%ERRORLEVEL%"
type text-core-tests-result.txt
rem Remove only an empty directory; retain any unexpected contents for diagnosis.
rmdir "%CTC_TEST_DIR%" 2>nul
echo.
echo Exit code: %CTC_TEST_EXIT%
echo Log: %~dp0text-core-tests-result.txt
pause
exit /b %CTC_TEST_EXIT%
