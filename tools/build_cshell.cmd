@echo off
setlocal EnableExtensions
REM ===================================================================
REM Builds the patched Modernizer CShell.dll and installs it into a
REM game folder as NOLF_CN\CSHELL_MODERNIZER_ORIG.DLL - the file the
REM Chinese GDI proxy forwards to.
REM
REM   build_cshell.cmd <modernizer source tree> [game folder]
REM
REM   <modernizer source tree>  a checkout of haekb/nolf1-modernizer
REM                             WITH this project's patches applied
REM                             (see docs/REBUILD.md step 1)
REM   [game folder]             optional, e.g. "C:\Games\NOLF"
REM
REM It builds THE SOURCE TREE ITSELF, reached through a junction at
REM C:\nolfsrc created by setup_src_junction.ps1. There is deliberately
REM no second copy of the source: one was kept for a while to dodge a
REM non-ASCII path, every edit landed only in that copy, the two
REM diverged, and at one point the header lost a declaration the .cpp
REM was still calling. A junction is another door into the same files,
REM so divergence is impossible.
REM
REM Four msbuild details, each of which cost a build attempt:
REM
REM   * Configuration is "Final Release" WITH A SPACE. Final_Release is
REM     the output directory name, not the configuration name.
REM   * SolutionDir must be passed explicitly. Pointing msbuild at a
REM     .vcxproj silently defaults it to the PROJECT directory, so every
REM     $(SolutionDir)... include path resolves one level too deep and
REM     you get a wall of C1083 errors with nothing actually missing.
REM   * SolutionDir needs quotes AND a trailing backslash, which fight:
REM     a lone backslash before a closing quote escapes the quote. Write
REM     it doubled - "...\NOLF\\".
REM   * PlatformToolset v142 (VS2019). Install it from the Visual Studio
REM     Installer under Individual components if it is missing. The
REM     project is written for it and upstream CI uses it.
REM
REM Pure ASCII on purpose - no chcp. cmd.exe parses batch files by byte
REM offset, so switching code pages mid-file corrupts every later line.
REM ===================================================================

set "HERE=%~dp0"
set "TREE=%~1"
set "GAMEDIR=%~2"

if "%TREE%"=="" (
    echo Usage: %~nx0 ^<modernizer source tree^> [game folder]
    echo   e.g. %~nx0 "D:\src\nolf1-modernizer" "C:\Games\NOLF"
    exit /b 2
)
if not exist "%TREE%\NOLF\NOLF.sln" (
    echo [FAIL] not a Modernizer source tree ^(no NOLF\NOLF.sln^): "%TREE%"
    exit /b 1
)

echo ===== preparing source junction =====
powershell -NoProfile -ExecutionPolicy Bypass -File "%HERE%setup_src_junction.ps1" -Tree "%TREE%"
if errorlevel 1 (echo [FAIL] could not prepare the source junction & exit /b 1)

set "SRC=C:\nolfsrc"
set "PROJ=%SRC%\NOLF\ClientShellDLL\ClientShellDLL.vcxproj"
set "OUTDLL=%SRC%\NOLF\ClientShellDLL\Final_Release\CShell.dll"
set "LOG=%HERE%..\build\build_cshell.log"

if not exist "%PROJ%" (echo [FAIL] project missing: "%PROJ%" & exit /b 1)
if not exist "%HERE%..\build" mkdir "%HERE%..\build"

REM Adjust this path if your Build Tools live elsewhere.
set "VSDEVCMD=%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\Common7\Tools\VsDevCmd.bat"
if not exist "%VSDEVCMD%" (
    echo [FAIL] Visual Studio Build Tools not found at:
    echo        "%VSDEVCMD%"
    echo        Edit VSDEVCMD in this script to point at your install.
    exit /b 1
)
call "%VSDEVCMD%" -arch=x86 -host_arch=x86
if errorlevel 1 (echo [FAIL] VsDevCmd & exit /b 1)

if exist "%OUTDLL%" del /q "%OUTDLL%"

echo.
echo ===== building CShell ("Final Release" ^| Win32 ^| v142) =====
msbuild "%PROJ%" /p:Configuration="Final Release" /p:Platform=Win32 /p:PlatformToolset=v142 /p:SolutionDir="%SRC%\NOLF\\" /m /v:normal /fl /flp:"logfile=%LOG%;verbosity=normal"

if not exist "%OUTDLL%" (
    echo.
    echo [FAIL] no CShell.dll produced - see "%LOG%"
    exit /b 1
)
echo.
echo [OK] "%OUTDLL%"

if "%GAMEDIR%"=="" goto :done
if not exist "%GAMEDIR%\NOLF_CN" (
    echo [--] no NOLF_CN folder in "%GAMEDIR%" - not installing
    goto :done
)
REM Installing into the game folder matters: building only into a
REM package and then testing the game is a trap - everything reports
REM success and nothing changes, because the game still loads the
REM previous DLL.
copy /y "%OUTDLL%" "%GAMEDIR%\NOLF_CN\CSHELL_MODERNIZER_ORIG.DLL" >nul
if errorlevel 1 (echo [WARN] could not install into "%GAMEDIR%") else (echo [OK] installed into "%GAMEDIR%\NOLF_CN")

:done
echo.
echo ============================================
echo   After launching, check Debug.log:
echo   the "Initialized Font ... scale=" line should read
echo   ScreenHeight/640 times the FontScale cvar
echo   ^(default 1.25^), e.g. 2.109 at 1080p.
echo ============================================
