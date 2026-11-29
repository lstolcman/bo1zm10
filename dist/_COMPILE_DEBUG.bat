@echo off
setlocal
rem One-shot rebuild. Runs from the repository root even when started from dist\.
pushd "%~dp0.."

rem --- Windows equivalent of "rm -rf build-dist/Debug" ---
set "TARGET=%CD%\build-dist\Debug"
if exist "%TARGET%" rmdir /s /q "%TARGET%"

set UseEnv=true
cmake -S . -B build-dist -G "Visual Studio 17 2022" -DDXSDK_DIR="C:/dev/software/Microsoft DirectX SDK (June 2010)"
cmake --build build-dist --config Debug
powershell -NoProfile -ExecutionPolicy Bypass -File setup.ps1 -GameDir "C:\dev\projects\github\pluto_t5_full_game" -OutDir "build-dist\Debug"

popd
endlocal
