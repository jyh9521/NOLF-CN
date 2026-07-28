@echo off
setlocal EnableExtensions
REM ===================================================================
REM Builds the end-user text packer into dist_wenben (the folder that
REM ships next to LithRez.exe and the TSV).
REM
REM /utf-8 matters: the source has Chinese literals in its console
REM output. Without it MSVC reads them in the ANSI code page and the
REM messages come out as mojibake.
REM
REM Pure ASCII on purpose - no chcp, no non-ASCII paths.
REM ===================================================================

REM The sources live at the REPO ROOT, not next to this script. The
REM published version of this file used "%HERE%src\..." and could never
REM have worked for anyone who cloned the repo.
set "HERE=%~dp0"
set "SRC=%HERE%..\src\cn_text_packer.cpp"
set "OBJ=%HERE%..\build"

REM Output: an argument if given, otherwise a dist_* folder next to the repo.
set "OUT=%~1"
if not defined OUT for /d %%D in ("%HERE%..\dist_*") do set "OUT=%%~fD"
if not defined OUT set "OUT=%OBJ%"

if not exist "%SRC%" (echo [FAIL] source missing: "%SRC%" & pause & exit /b 1)
if not exist "%OBJ%" mkdir "%OBJ%"
if not exist "%OUT%" mkdir "%OUT%"
echo Output folder: "%OUT%"

call "%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x86 -host_arch=x86
if errorlevel 1 (echo [FAIL] VsDevCmd & pause & exit /b 1)

echo.
echo ===== building text packer =====
cl /nologo /std:c++14 /W4 /EHsc /O2 /MT /utf-8 ^
  /Fo:"%OBJ%\cn_text_packer.obj" ^
  /Fe:"%OUT%\NOLF_CN_TextPacker.exe" ^
  "%SRC%" /link /MACHINE:X86 /SUBSYSTEM:CONSOLE user32.lib
if errorlevel 1 (echo [FAIL] compile - send me the error text above & pause & exit /b 1)

echo.
echo ============================================
echo [OK] "%OUT%\NOLF_CN_TextPacker.exe"
echo   Ships alongside LithRez.exe and NOLF_en_zh.tsv.
echo ============================================
pause
