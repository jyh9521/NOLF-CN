@echo off
setlocal EnableExtensions

rem Usage: build_release_package.cmd "C:\Games\NOLF"
rem Rebuilds the active release package Custom\NOLF_CN_GDI.REZ from the
rem editable UTF-8 TSV and the current stable GDI proxy source.
if "%~1"=="" (
    echo Usage: %~nx0 ^<NOLF game directory^>
    exit /b 2
)

for %%I in ("%~1") do set "GAME_DIR=%%~fI"
set "ROOT=%~dp0.."
set "BUILD_DIR=%ROOT%\build\release_package"
set "PAIRS=%ROOT%\translations\NOLF_en_zh.tsv"
set "ACTIVE_REZ=%GAME_DIR%\Custom\NOLF_CN_GDI.REZ"
set "MODERNIZER_REZ=%GAME_DIR%\Custom\MODERNIZER.REZ"
set "LITHREZ=%NOLF_LITHREZ%"
set "VSDEVCMD=%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\Common7\Tools\VsDevCmd.bat"

if not exist "%ACTIVE_REZ%" (
    echo [FAIL] Missing active Chinese package: %ACTIVE_REZ%
    exit /b 1
)
if not exist "%PAIRS%" (
    echo [FAIL] Missing editable translation TSV: %PAIRS%
    exit /b 1
)
if not exist "%MODERNIZER_REZ%" (
    echo [FAIL] Missing local Modernizer package: %MODERNIZER_REZ%
    exit /b 1
)
if not defined NOLF_LITHREZ (
    echo [FAIL] Set NOLF_LITHREZ to your local LithRez.exe from the NOLF SDK.
    exit /b 1
)
if not exist "%LITHREZ%" (
    echo [FAIL] LithRez.exe was not found: %LITHREZ%
    exit /b 1
)
if not exist "%VSDEVCMD%" (
    echo [FAIL] Visual Studio Build Tools were not found.
    exit /b 1
)
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"

if defined NOLF_PYTHON (
    set "PYTHON=%NOLF_PYTHON%"
) else (
    set "PYTHON=py -3"
)

rem Work exclusively on copies until every stage has succeeded.
%PYTHON% "%ROOT%\tools\rez_entry.py" extract "%ACTIVE_REZ%" CRES "%BUILD_DIR%\CRES_current.dll"
if errorlevel 1 exit /b 1
%PYTHON% "%ROOT%\tools\cres_strings.py" import "%BUILD_DIR%\CRES_current.dll" "%PAIRS%" "%BUILD_DIR%\CRES_translated.dll"
if errorlevel 1 exit /b 1

call "%VSDEVCMD%" -arch=x86 -host_arch=x86
if errorlevel 1 exit /b 1
cl /nologo /std:c++14 /EHsc /LD /O2 /MD ^
  /Fo:"%BUILD_DIR%\cshell_proxy_smoke_release.obj" ^
  /Fe:"%BUILD_DIR%\CSHELL_release.dll" ^
  "%ROOT%\src\cshell_proxy_smoke.cpp" ^
  /link /MACHINE:X86 /DEF:"%ROOT%\src\cshell_proxy_smoke.def" gdi32.lib user32.lib
if errorlevel 1 exit /b 1

%PYTHON% "%ROOT%\tools\rez_entry.py" replace "%ACTIVE_REZ%" CRES "%BUILD_DIR%\CRES_translated.dll" "%BUILD_DIR%\NOLF_CN_GDI_cres.REZ"
if errorlevel 1 exit /b 1
%PYTHON% "%ROOT%\tools\rez_entry.py" replace "%BUILD_DIR%\NOLF_CN_GDI_cres.REZ" CSHELL "%BUILD_DIR%\CSHELL_release.dll" "%BUILD_DIR%\NOLF_CN_GDI_release_core.REZ"
if errorlevel 1 exit /b 1
%PYTHON% "%ROOT%\tools\build_candidate_layout_from_modernizer.py" "%MODERNIZER_REZ%" "%BUILD_DIR%\LayoutNew.TXT" --lithrez "%LITHREZ%"
if errorlevel 1 exit /b 1
%PYTHON% "%ROOT%\tools\merge_layout_rez.py" "%BUILD_DIR%\NOLF_CN_GDI_release_core.REZ" "%BUILD_DIR%\LayoutNew.TXT" "%BUILD_DIR%\NOLF_CN_GDI_release.REZ" --lithrez "%LITHREZ%"
if errorlevel 1 exit /b 1

copy /y "%BUILD_DIR%\NOLF_CN_GDI_release.REZ" "%ACTIVE_REZ%" >nul
if errorlevel 1 exit /b 1

echo [OK] Rebuilt active release package:
echo      %ACTIVE_REZ%
echo [OK] Source TSV:
echo      %PAIRS%
echo [OK] Equipment candidate-list layout was generated from:
echo      %MODERNIZER_REZ%
