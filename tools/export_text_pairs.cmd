@echo off
setlocal EnableExtensions

rem Usage: export_text_pairs.cmd "C:\Games\NOLF"
rem Exports only a TSV text table in this source checkout.  It never changes
rem any game package.
if "%~1"=="" (
    echo Usage: %~nx0 ^<NOLF game directory^>
    exit /b 2
)

for %%I in ("%~1") do set "GAME_DIR=%%~fI"
set "ROOT=%~dp0.."
set "BUILD_DIR=%ROOT%\build"
if not exist "%GAME_DIR%\NOLFCRES003.REZ" (
    echo [FAIL] Missing original English CRES REZ: %GAME_DIR%\NOLFCRES003.REZ
    exit /b 1
)
if not exist "%GAME_DIR%\Custom\NOLF_CN_GDI.REZ" (
    echo [FAIL] Missing stable Chinese REZ: %GAME_DIR%\Custom\NOLF_CN_GDI.REZ
    exit /b 1
)
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"

if defined NOLF_PYTHON (
    set "PYTHON=%NOLF_PYTHON%"
) else (
    set "PYTHON=py -3"
)

%PYTHON% "%ROOT%\tools\rez_entry.py" extract "%GAME_DIR%\NOLFCRES003.REZ" CRES "%BUILD_DIR%\CRES_english.dll"
if errorlevel 1 exit /b 1
%PYTHON% "%ROOT%\tools\rez_entry.py" extract "%GAME_DIR%\Custom\NOLF_CN_GDI.REZ" CRES "%BUILD_DIR%\CRES_current_chinese.dll"
if errorlevel 1 exit /b 1
%PYTHON% "%ROOT%\tools\cres_strings.py" export "%BUILD_DIR%\CRES_english.dll" "%BUILD_DIR%\CRES_current_chinese.dll" "%ROOT%\translations\NOLF_en_zh.tsv"
if errorlevel 1 exit /b 1

echo [OK] Refreshed translations\NOLF_en_zh.tsv only.
