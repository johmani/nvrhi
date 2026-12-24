@echo off
cd /d "%~dp0.."

set "PREMAKE=%~dp0..\ThirdParty\premake\premake5.exe"
if not exist "%PREMAKE%" set "PREMAKE=premake5"

set "ACTION=%*"
if defined ACTION goto run

echo Choose an option:
echo.
echo   1  amalgamate   generate nvrhi.h
echo   2  vs2022       generate the example projects
echo.
choice /c 12 /n /m "Option: "
if errorlevel 2 (set "ACTION=vs2022") else set "ACTION=amalgamate"
echo.

:run
"%PREMAKE%" %ACTION%
if errorlevel 1 echo failed

echo.
echo %cmdcmdline% | find /i "/c" >nul && pause