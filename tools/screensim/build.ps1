# Builds the screen simulator and renders every screen to tools/screensim/out.
# Needs a desktop C++ compiler (clang++ or g++) on PATH, or pass its path:
#   .\build.ps1 -Cxx C:\tools\llvm-mingw\bin\clang++.exe
# Compiler messages are also saved to tools/screensim/build.log.
param(
  [string]$Cxx = "clang++",
  [string]$TftLib = "$PSScriptRoot\..\..\..\libraries\TFT_eSPI"   # for the real font data
)
$ErrorActionPreference = "Stop"
$here = $PSScriptRoot
$sketch = Resolve-Path "$here\..\.."
$out = "$here\out"
$log = "$here\build.log"
New-Item -ItemType Directory -Force $out | Out-Null

$ErrorActionPreference = "Continue"   # compiler warnings go to stderr
& $Cxx -std=c++17 -O1 -Wall -Wno-unused-function -Wno-unused-variable `
  -I "$here\shim" -I $sketch -I $TftLib `
  "$here\sim.cpp" "$sketch\model.cpp" "$sketch\cfg.cpp" -o "$here\screensim.exe" 2>&1 |
  ForEach-Object { "$_" } | Tee-Object -FilePath $log
$rc = $LASTEXITCODE
$ErrorActionPreference = "Stop"
if ($rc -ne 0) { throw "build failed - see $log" }

& "$here\screensim.exe" $out
if ($LASTEXITCODE -ne 0) { throw "simulator failed" }
