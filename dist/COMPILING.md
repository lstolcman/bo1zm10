# Compiling

Run these commands from the repository root (the folder that contains `setup.ps1` and `dist\`), not from `dist\`. Use a **cmd.exe** prompt so `set UseEnv=true` applies to the same process as the CMake commands.

For a one-shot rebuild, run `dist\_COMPILE.BAT` instead. It changes to the repository root with `%~dp0..`, deletes the old `build-dist\Release` folder with `rmdir /s /q` (the Windows replacement for `rm -rf`), then runs the same four commands. It works from any current directory.

```bat
set UseEnv=true
cmake -S . -B build-dist -G "Visual Studio 17 2022" -DDXSDK_DIR="C:/dev/software/Microsoft DirectX SDK (June 2010)"
cmake --build build-dist --config Release
powershell -NoProfile -ExecutionPolicy Bypass -File setup.ps1 -GameDir "C:\dev\projects\github\pluto_t5_full_game" -OutDir "build-dist\Release"
```

What each line does:

1. `set UseEnv=true` — tells the build to take paths from the current environment for this cmd session only.
2. `cmake -S . -B build-dist ...` — configures the `build-dist` build tree with Visual Studio 2022 and the June 2010 DirectX SDK.
3. `cmake --build build-dist --config Release` — builds the Release configuration, producing `build-dist\Release\BO1Zombies.exe`.
4. `setup.ps1 -GameDir ... -OutDir ...` — records the game asset folder and prepares the output folder used by the launchers in this directory.

If you use PowerShell instead of cmd, set the environment variable with `$env:UseEnv = "true"` before the CMake lines. After a successful build, the launchers in `dist/` work without further changes.
