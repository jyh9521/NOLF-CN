# ===================================================================
# Create a directory junction at an ASCII-only path (C:\nolfsrc)
# pointing at a Modernizer source tree, so msbuild never has to deal
# with a non-ASCII or space-heavy checkout path.
#
# Usage:
#   setup_src_junction.ps1 -Tree "D:\src\nolf1-modernizer"
#   setup_src_junction.ps1 -Base "D:\src"      # search under here
#   setup_src_junction.ps1 -Remove
#
# WHY THIS FILE IS PURE ASCII
# ---------------------------
# It used to carry Chinese comments and it broke on a machine whose
# ANSI code page is 932 (Japanese). PowerShell 5.1 decodes a UTF-8
# file WITHOUT a BOM using the ANSI code page. 932 is double-byte, so
# when the last byte of a multi-byte character lands in the lead-byte
# range, the decoder swallows the following CR as its trail byte and
# MERGES TWO LINES INTO ONE. Ten such characters here merged ten line
# breaks; the file was 67 lines on disk but errors pointed at line 24
# for code living on line 34. One of the merges pulled an assignment
# up into the preceding comment, so a variable was silently $null.
#
# Tell-tale sign of this bug anywhere: the reported error line number
# does not match the code the error message quotes.
#
# Keep this file ASCII, or save it as UTF-8 WITH BOM.
#
# WHY A JUNCTION AND NOT A COPY
# -----------------------------
# Earlier a copy of the source tree was made to dodge a non-ASCII
# path; every edit landed only in the copy, the two diverged, and at
# one point the header had lost a declaration the .cpp was still
# calling. A junction is a second door into the SAME files, so
# divergence is impossible.
# ===================================================================

param(
    [string]$Tree,
    [string]$Base,
    [switch]$Remove
)

$ErrorActionPreference = 'Stop'
$LinkPath = 'C:\nolfsrc'

function Write-Info($msg) { Write-Host "  $msg" }

if ($Remove) {
    if (Test-Path -LiteralPath $LinkPath) {
        # Delete the junction itself only. NEVER recurse - that would
        # delete the real source tree through the link.
        (Get-Item -LiteralPath $LinkPath).Delete()
        Write-Info "removed junction $LinkPath"
    } else {
        Write-Info "no junction present, nothing to do"
    }
    exit 0
}

$target = $null

if ($Tree) {
    if (-not (Test-Path -LiteralPath $Tree)) {
        Write-Host "[FAIL] source tree not found: '$Tree'" -ForegroundColor Red
        exit 1
    }
    $target = (Resolve-Path -LiteralPath $Tree).ProviderPath
}
else {
    if (-not $Base) {
        if ($PSScriptRoot) { $Base = Split-Path -Parent $PSScriptRoot }
        elseif ($MyInvocation.MyCommand.Path) {
            $Base = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
        }
    }
    if (-not $Base -or -not (Test-Path -LiteralPath $Base)) {
        Write-Host "[FAIL] pass -Tree <source tree>, or -Base <folder to search>" -ForegroundColor Red
        exit 1
    }
    $Base = (Resolve-Path -LiteralPath $Base).ProviderPath
    Write-Info "searching under: $Base"

    # -Depth keeps this off huge sibling folders; a checkout is not deep.
    $found = Get-ChildItem -LiteralPath $Base -Directory -Recurse -Depth 6 `
                 -Filter 'nolf1-modernizer' -ErrorAction SilentlyContinue |
             Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName 'NOLF\NOLF.sln') } |
             Select-Object -First 1
    if (-not $found) {
        Write-Host "[FAIL] no source tree found under: $Base" -ForegroundColor Red
        exit 1
    }
    $target = $found.FullName
}

if (-not (Test-Path -LiteralPath (Join-Path $target 'NOLF\NOLF.sln'))) {
    Write-Host "[FAIL] not a Modernizer source tree (no NOLF\NOLF.sln): $target" -ForegroundColor Red
    exit 1
}
Write-Info "source tree: $target"

if (Test-Path -LiteralPath $LinkPath) {
    $item = Get-Item -LiteralPath $LinkPath
    if ($item.LinkType -eq 'Junction') {
        if (@($item.Target) -contains $target) {
            Write-Info "junction already present and correct: $LinkPath"
            exit 0
        }
        Write-Info "junction points elsewhere, rebuilding"
        $item.Delete()
    } else {
        Write-Host "[FAIL] $LinkPath exists and is not a junction" -ForegroundColor Red
        Write-Host "       (left untouched on purpose - handle it yourself)"
        exit 1
    }
}

New-Item -ItemType Junction -Path $LinkPath -Target $target | Out-Null
Write-Info "junction created: $LinkPath  ->  source tree"
Write-Info "this is NOT a copy - edits through it hit the source tree directly"
exit 0
