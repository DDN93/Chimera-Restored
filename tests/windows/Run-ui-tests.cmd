@echo off
setlocal
cd /d "%~dp0"
echo Native x86 unit tests ONLY. This does not start or validate Halo.
:choose_temp
set "CTC_UI_TEST_DIR=%TEMP%\ChimeraUI020-%RANDOM%-%RANDOM%"
if exist "%CTC_UI_TEST_DIR%" goto choose_temp
mkdir "%CTC_UI_TEST_DIR%"
if errorlevel 1 exit /b 2
ctc_geometry_tests.exe "%CTC_UI_TEST_DIR%" > ui-geometry-result.txt 2>&1
set "CTC_UI_EXIT=%ERRORLEVEL%"
type ui-geometry-result.txt
echo Exit code: %CTC_UI_EXIT%
echo Test profile retained in %CTC_UI_TEST_DIR%
pause
exit /b %CTC_UI_EXIT%
