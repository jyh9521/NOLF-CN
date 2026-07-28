@echo off
setlocal EnableExtensions

rem Usage: build_release_launchers.cmd "C:\Games\NOLF"
rem Creates the two public release launchers.  Both use the stable package,
rem windowed 16:9 letterboxing, and automatic X4/X2/no-HD selection.
if "%~1"=="" (
    echo Usage: %~nx0 ^<NOLF game directory^>
    exit /b 2
)

for %%I in ("%~1") do set "GAME_DIR=%%~fI"
set "ROOT=%~dp0.."
set "BUILD_DIR=%ROOT%\build\release_launchers"
set "VSDEVCMD=%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\Common7\Tools\VsDevCmd.bat"
if not exist "%VSDEVCMD%" (
    echo [FAIL] Visual Studio Build Tools were not found.
    exit /b 1
)
if not exist "%GAME_DIR%\Custom\NOLF_CN_GDI.REZ" (
    echo [FAIL] Missing active Chinese package: %GAME_DIR%\Custom\NOLF_CN_GDI.REZ
    exit /b 1
)
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"

call "%VSDEVCMD%" -arch=x86 -host_arch=x86
if errorlevel 1 exit /b 1

rem 1080p-class: runs 1920x1080 whenever the logical desktop can hold it;
rem on smaller/16:10 desktops it scales down to a centered 16:9 surface so
rem the game never crops.  It intentionally stays DPI-virtualized.
cl /nologo /std:c++14 /W4 /EHsc /O2 /MD ^
  /D NOLF_LAUNCH_WITH_HD=1 /D NOLF_LAUNCH_WINDOWED=1 ^
  /D NOLF_LAUNCH_WINDOWED_FIT_16_9=1 ^
  /Fo:"%BUILD_DIR%\gdi_launcher_1080p.obj" ^
  /Fe:"%GAME_DIR%\NOLF Chinese - 1080p Windowed Fullscreen Auto HD.exe" ^
  "%ROOT%\src\gdi_fullscreen_launcher.cpp" ^
  /link /MACHINE:X86 /SUBSYSTEM:WINDOWS user32.lib gdi32.lib
if errorlevel 1 exit /b 1

rem Native resolution: detects physical display pixels before launching.  It
rem still fits the game to 16:9, which gives clean letterboxing on 21:9/32:9
rem or 16:10 monitors instead of stretching the legacy interface.
cl /nologo /std:c++14 /W4 /EHsc /O2 /MD ^
  /D NOLF_LAUNCH_WITH_HD=1 /D NOLF_LAUNCH_AUTO_RESOLUTION=1 ^
  /D NOLF_LAUNCH_WINDOWED=1 /D NOLF_LAUNCH_WINDOWED_FIT_16_9=1 ^
  /D NOLF_LAUNCH_WINDOWED_PHYSICAL_DPI=1 ^
  /Fo:"%BUILD_DIR%\gdi_launcher_native.obj" ^
  /Fe:"%GAME_DIR%\NOLF Chinese - Native Resolution Windowed Fullscreen Auto HD.exe" ^
  "%ROOT%\src\gdi_fullscreen_launcher.cpp" ^
  /link /MACHINE:X86 /SUBSYSTEM:WINDOWS user32.lib gdi32.lib
if errorlevel 1 exit /b 1

rem English: identical to the native-resolution launcher in every respect -
rem physical-pixel detection, 16:9 letterboxing, automatic X4/X2/no-HD - and
rem differs ONLY by omitting " -rez Custom\NOLF_CN_GDI.REZ".
rem
rem That single difference removes BOTH halves of the translation, because the
rem Chinese REZ carries two entries: CRES (the translated strings) and CSHELL
rem (the GDI proxy, which is what forwards to our patched Modernizer CShell in
rem NOLF_CN\CSHELL_MODERNIZER_ORIG.DLL). Without the REZ the engine falls back
rem to the stock CShell inside MODERNIZER.REZ.
rem
rem So this is the honest A/B control for "is a problem ours or the engine's" -
rem but read the result carefully: a difference means "Chinese text OR our
rem CShell patches", not "Chinese text" alone.
cl /nologo /std:c++14 /W4 /EHsc /O2 /MD ^
  /D NOLF_LAUNCH_WITH_HD=1 /D NOLF_LAUNCH_AUTO_RESOLUTION=1 ^
  /D NOLF_LAUNCH_WINDOWED=1 /D NOLF_LAUNCH_WINDOWED_FIT_16_9=1 ^
  /D NOLF_LAUNCH_WINDOWED_PHYSICAL_DPI=1 ^
  /D NOLF_LAUNCH_NO_CHINESE_REZ=1 ^
  /Fo:"%BUILD_DIR%\gdi_launcher_english.obj" ^
  /Fe:"%GAME_DIR%\NOLF English - Native Resolution Windowed Fullscreen Auto HD.exe" ^
  "%ROOT%\src\gdi_fullscreen_launcher.cpp" ^
  /link /MACHINE:X86 /SUBSYSTEM:WINDOWS user32.lib gdi32.lib
if errorlevel 1 exit /b 1

echo [OK] Created launchers:
echo      NOLF Chinese - 1080p Windowed Fullscreen Auto HD.exe
echo      NOLF Chinese - Native Resolution Windowed Fullscreen Auto HD.exe
echo      NOLF English - Native Resolution Windowed Fullscreen Auto HD.exe
echo.
echo      The English one shares every display code path with the Chinese
echo      native launcher and differs only by omitting the Chinese REZ.
