@echo off
setlocal
set "PLATFORMIO_BUILD_DIR=%TEMP%\baby-monitor-native-tests\build"
set "PLATFORMIO_LIBDEPS_DIR=%TEMP%\baby-monitor-native-tests\libdeps"
where g++ >nul 2>nul
if errorlevel 1 if exist "C:\Program Files\CodeBlocks\MinGW\bin\g++.exe" set "PATH=C:\Program Files\CodeBlocks\MinGW\bin;%PATH%"
pushd "%~dp0"
call pio test -e native
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
