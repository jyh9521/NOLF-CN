@echo off
setlocal EnableExtensions
REM ===================================================================
REM Builds NOLF_CN_Toolkit.exe - the three-in-one GUI (text / font / keys).
REM
REM Uses the C# compiler that ships WITH WINDOWS:
REM   %WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe
REM No .NET SDK, no Visual Studio, no NuGet. That is the whole point:
REM anyone with a Windows box can rebuild this from the repo.
REM
REM The price is C# 5 - no string interpolation, no null-conditional
REM operator, no expression-bodied members, no nameof. The sources are
REM written to that level on purpose. If you "modernise" them they will
REM stop building with the in-box compiler.
REM
REM /codepage:65001 IS NOT OPTIONAL.
REM   The sources are UTF-8 WITHOUT a BOM and are full of Chinese string
REM   literals. csc.exe assumes the system ANSI code page unless told
REM   otherwise, so without this flag every piece of UI text becomes
REM   mojibake on a non-UTF-8 system locale - and it compiles cleanly,
REM   so you only find out when you run it.
REM
REM   This is the third time this project has hit the same bug in a
REM   different host: cl.exe needed /utf-8, PowerShell needed the file
REM   to be pure ASCII, and now csc.exe needs /codepage. Anything that
REM   reads source text on Windows defaults to ANSI.
REM
REM Optional argument: a game folder to copy the result into.
REM   build_toolkit.cmd "C:\Games\NOLF"
REM
REM Pure ASCII on purpose - no chcp.
REM ===================================================================

set "HERE=%~dp0"
set "SRC=%HERE%..\src\toolkit"
set "OUTDIR=%HERE%..\build"
set "OUT=%OUTDIR%\NOLF_CN_Toolkit.exe"

if not exist "%SRC%\Program.cs" (
    echo [FAIL] sources not found: "%SRC%"
    pause & exit /b 1
)

set "CSC="
if exist "%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" set "CSC=%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
if not defined CSC if exist "%WINDIR%\Microsoft.NET\Framework\v4.0.30319\csc.exe" set "CSC=%WINDIR%\Microsoft.NET\Framework\v4.0.30319\csc.exe"
if not defined CSC (
    echo [FAIL] could not find the in-box C# compiler.
    echo        Expected it under %WINDIR%\Microsoft.NET\Framework[64]\v4.0.30319\
    echo        Install ".NET Framework 4.x" from Windows Features if it is missing.
    pause & exit /b 1
)
echo Compiler: "%CSC%"

if not exist "%OUTDIR%" mkdir "%OUTDIR%"
if exist "%OUT%" del /q "%OUT%"

echo.
echo ===== building NOLF_CN_Toolkit.exe =====
"%CSC%" /nologo /target:winexe /platform:anycpu /optimize+ /codepage:65001 ^
  /out:"%OUT%" ^
  /reference:System.dll ^
  /reference:System.Core.dll ^
  /reference:System.Drawing.dll ^
  /reference:System.Windows.Forms.dll ^
  "%SRC%\Program.cs" ^
  "%SRC%\GameLocator.cs" ^
  "%SRC%\TsvFile.cs" ^
  "%SRC%\RezArchive.cs" ^
  "%SRC%\CresStrings.cs" ^
  "%SRC%\TextImporter.cs" ^
  "%SRC%\SfntFont.cs" ^
  "%SRC%\TextTab.cs" ^
  "%SRC%\FontTab.cs" ^
  "%SRC%\KeybindTab.cs"

if not exist "%OUT%" (
    echo.
    echo [FAIL] no exe produced - see the errors above
    pause & exit /b 1
)

echo.
echo [OK] "%OUT%"

if "%~1"=="" goto :done
if not exist "%~1" (echo [WARN] target folder does not exist: "%~1" & goto :done)
copy /y "%OUT%" "%~1\NOLF_CN_Toolkit.exe" >nul
if errorlevel 1 (echo [WARN] could not copy into "%~1") else (echo [OK] copied into "%~1")

:done
echo.
echo ============================================
echo   Self-contained: no LithRez.exe, no
echo   NOLF_CN_TextPacker.exe, no .NET SDK.
echo   REZ read/write and RT_STRING rewriting are
echo   done in-process.
echo ============================================
pause
