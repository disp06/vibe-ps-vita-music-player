# Build a versioned release: tags the current commit, builds from the source in
# this checkout, and copies the VPK to ../vpk/vibe-<version>.vpk.
#
#   powershell -File tools\release.ps1 1.2.0
#
# Requires VitaSDK installed (VITASDK points at it) and Ninja on PATH.
param(
    [Parameter(Mandatory = $true)]
    [string]$Version
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$tag = "v$Version"
$vita = $env:VITASDK
if (-not $vita) { throw 'Set VITASDK to your VitaSDK directory first.' }

# CMake needs a two-part numeric Vita version, e.g. 01.20
$p = $Version.Split('.')
if ($p.Length -lt 2) { throw "Version must have at least two parts: $Version" }
# VitaSDK takes exactly two components, each no wider than 99.
$num = ('{0:00}.{1:00}' -f [int]$p[0], [int]$p[1])

$existing = & git -C $root tag -l $tag
if ($existing) {
    Write-Host "Using existing tag $tag"
} else {
    Write-Host "Tagging $tag"
    git -C $root tag -a $tag -m "Vibe $Version"
    if ($LASTEXITCODE -ne 0) { throw "Could not create tag $tag" }
}

$build = Join-Path $env:TEMP "vibe-$Version-build"
cmake -S $root -B $build -G Ninja "-DCMAKE_TOOLCHAIN_FILE=$vita/share/vita.toolchain.cmake" "-DVIBE_VERSION=$num"
cmake --build $build

$out = Join-Path (Split-Path -Parent $root) "vpk/vibe-$Version.vpk"
Copy-Item (Join-Path $build 'vibe.vpk') $out -Force
Write-Host "VPK: $out"
Write-Host "Source: git -C $root checkout $tag"
