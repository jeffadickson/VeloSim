[CmdletBinding()]
param(
    [ValidateSet('clang', 'msvc')] [string]$Toolchain = 'clang',
    [switch]$Standalone,
    [switch]$RunTests,
    [string]$BuildDir = '',
    [string]$InstallDir = ''
)
# Native Windows build of VeloSim (+ velosim_cc and vfe-cpp), for the kind of processor it runs on (x64 or ARM64). No WSL required.
$ErrorActionPreference = 'Stop'
$arch = [System.Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString().ToLowerInvariant()
if ($arch -notin 'x64', 'arm64') { throw "No Windows build for $arch processors." }
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not $BuildDir) { $BuildDir = Join-Path $repo 'artifacts\native-win' }
if (-not $InstallDir) { $InstallDir = Join-Path $repo "artifacts\win-$arch" }
$vfe = (Resolve-Path (Join-Path $repo '..\veloformal\velosim-frontend\cpp') -ErrorAction SilentlyContinue)
$compiler = -not $Standalone
if ($compiler -and -not $vfe) { throw 'velosim-frontend/cpp not found next to the repo (needed unless -Standalone).' }

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw 'vswhere.exe not found; install Visual Studio Build Tools (C++ workload).' }
$vs = & $vswhere -latest -products * -property installationPath
if (-not $vs) { throw 'No Visual Studio installation with C++ tools found.' }
$vcvars = Join-Path $vs $(if ($arch -eq 'arm64') { 'VC\Auxiliary\Build\vcvarsarm64.bat' } else { 'VC\Auxiliary\Build\vcvars64.bat' })

$cmakeArgs = @('-S', "`"$repo`"", '-B', "`"$BuildDir`"", '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release')
if ($compiler) { $cmakeArgs += @('-DVELOSIM_BUILD_COMPILER=ON', "-DVELOSIM_VFE_CPP_DIR=`"$($vfe.Path -replace '\\','/')`"") }
if ($Toolchain -eq 'clang') {
    $cmakeArgs += @('-DCMAKE_C_COMPILER="C:/Program Files/LLVM/bin/clang.exe"', '-DCMAKE_CXX_COMPILER="C:/Program Files/LLVM/bin/clang++.exe"')
}

$lines = @('@echo off', "call `"$vcvars`" >nul", "cmake $($cmakeArgs -join ' ') || exit /b 1")
if ($Toolchain -eq 'clang') {
    $lines += "cmake --build `"$BuildDir`" || exit /b 1"
    if ($compiler) { $lines += "cmake --build `"$BuildDir`" --target vfe-cpp vfe_cpp_tests || exit /b 1" }
    $lines += "cmake --install `"$BuildDir`" --prefix `"$InstallDir`" || exit /b 1"
    if ($compiler) { $lines += "if not exist `"$InstallDir\bin`" mkdir `"$InstallDir\bin`""; $lines += "copy /y `"$BuildDir\bin\vfe-cpp.exe`" `"$InstallDir\bin\`" >nul" }
} else {
    if (-not $compiler) { throw 'The msvc toolchain only supports the compiler targets (legacy runtime.h needs unsigned __int128).' }
    $lines += "cmake --build `"$BuildDir`" --target velosim_cc velosim_compiler_tests vfe-cpp vfe_cpp_tests || exit /b 1"
    $lines += "if not exist `"$InstallDir\bin`" mkdir `"$InstallDir\bin`""
    $lines += "copy /y `"$BuildDir\bin\velosim_cc.exe`" `"$InstallDir\bin\`" >nul"
    $lines += "copy /y `"$BuildDir\bin\vfe-cpp.exe`" `"$InstallDir\bin\`" >nul"
}
if ($RunTests) {
    $filter = ''
    if ($Toolchain -eq 'msvc') { $filter = ' -R "compiler_codegen|vfe_cpp_tests"' }
    $lines += "ctest --test-dir `"$BuildDir`" --output-on-failure$filter || exit /b 1"
}
$cmd = Join-Path $env:TEMP 'velosim-build-windows.cmd'
Set-Content -Path $cmd -Value $lines -Encoding ASCII
& cmd.exe /c $cmd
if ($LASTEXITCODE -ne 0) { throw "Windows build failed (exit $LASTEXITCODE)." }
Write-Host "Windows build OK. Binaries: $InstallDir\bin"
