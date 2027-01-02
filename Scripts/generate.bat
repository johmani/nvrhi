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
echo   5  newproject     generate a new standalone project
echo.
choice /c 12345 /n /m "Option: "
if errorlevel 5 goto newproject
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
goto run

:newproject
echo.
set "PROJ_NAME="
set "PROJ_OUT="
set /p "PROJ_NAME=Project name: "
if not defined PROJ_NAME (
    echo Project name is required.
    set "ERR=1"
    goto done
)
set /p "PROJ_OUT=Output parent dir (blank = parent of NVRHI): "
if defined PROJ_OUT (
    set "ACTION=newproject --name="%PROJ_NAME%" --out="%PROJ_OUT%""
) else (
    set "ACTION=newproject --name="%PROJ_NAME%""
)
echo.

:run
"%PREMAKE%" %ACTION%
set "ERR=%errorlevel%"
if not "%ERR%"=="0" echo failed (exit %ERR%)

:done
if "%INTERACTIVE%"=="1" (
    echo.
    echo %cmdcmdline% | find /i "/c" >nul && pause
)
exit /b %ERR%
