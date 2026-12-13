@echo off
setlocal
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do set "VS_DIR=%%i"
call :build amd64 release || exit /b 1
call :build x86 release-x86 || exit /b 1
exit /b 0

:build
setlocal
call "%VS_DIR%\Common7\Tools\VsDevCmd.bat" -arch=%1 -host_arch=amd64 -no_logo || exit /b 1
cmake --preset %2 || exit /b 1
cmake --build --preset %2 || exit /b 1
endlocal
exit /b 0
