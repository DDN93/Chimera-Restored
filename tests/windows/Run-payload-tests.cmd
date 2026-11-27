@echo off
setlocal
cd /d "%~dp0"
echo Running native Windows x86 payload fixtures. Halo is not started.
echo The test executable creates and removes only its temporary fixture directory.
cmf_payload_tests.exe > payload-tests-result.txt 2>&1
set "CMF_TEST_EXIT=%ERRORLEVEL%"
type payload-tests-result.txt
echo.
echo Exit code: %CMF_TEST_EXIT%
echo Log: %~dp0payload-tests-result.txt
pause
exit /b %CMF_TEST_EXIT%
