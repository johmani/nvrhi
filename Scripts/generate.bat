@echo off
cd /d "%~dp0.."

set "PREMAKE=%~dp0..\ThirdParty\premake\premake5.exe"
if not exist "%PREMAKE%" set "PREMAKE=premake5"

set "INTERACTIVE=0"
set "ACTION=%*"
if defined ACTION goto run

set "INTERACTIVE=1"
echo Choose an option:
echo.
echo   1  amalgamate     generate nvrhi.h
echo   2  vs2022         generate the example projects
echo   3  build          amalgamate + build examples (Release)
echo   4  build debug    amalgamate + build examples (Debug)
echo.
choice /c 1234 /n /m "Option: "
if errorlevel 4 (
    set "ACTION=build --config=Debug"
) else if errorlevel 3 (
    set "ACTION=build --config=Release"
) else if errorlevel 2 (
    set "ACTION=vs2022"
) else (
    set "ACTION=amalgamate"
)
echo.

:run
"%PREMAKE%" %ACTION%
set "ERR=%errorlevel%"
if not "%ERR%"=="0" echo failed (exit %ERR%)

if "%INTERACTIVE%"=="1" (
    echo.
    echo %cmdcmdline% | find /i "/c" >nul && pause
)
exit /b %ERR%
