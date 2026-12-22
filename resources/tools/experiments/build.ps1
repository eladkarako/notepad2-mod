# Compiles the standalone RTL/Uniscribe experiments into bin\experiments.
# Uses Visual Studio's vswhere/vcvarsall, the same toolchain as the main build.

$ErrorActionPreference = 'Stop'

$root = Resolve-Path (Join-Path $PSScriptRoot '..\..\..')
$outDir = Join-Path $root 'bin\experiments'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) {
  throw "vswhere.exe not found at $vswhere"
}
$installation = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $installation) {
  throw 'Visual Studio with the C++ build tools was not found.'
}
$vcvars = Join-Path $installation 'VC\Auxiliary\Build\vcvarsall.bat'
if (-not (Test-Path -LiteralPath $vcvars)) {
  throw "vcvarsall.bat not found at $vcvars"
}

$sources = @('rtl-text.cpp', 'measure-uniscribe.cpp')
foreach ($source in $sources) {
  $src = Join-Path $PSScriptRoot $source
  $name = [System.IO.Path]::GetFileNameWithoutExtension($source)
  $exe = Join-Path $outDir "$name.exe"
  $obj = Join-Path $outDir "$name.obj"
  Write-Host "Building $source ..."
  $cmd = "call `"$vcvars`" x64 >nul && cl /nologo /W4 /WX /EHsc /MT /DUNICODE /D_UNICODE /Fo:`"$obj`" `"$src`" /Fe:`"$exe`""
  & cmd /c $cmd
  if ($LASTEXITCODE -ne 0) {
    throw "Compilation failed for $source"
  }
}

Write-Host "Outputs written to $outDir"
