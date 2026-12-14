# Start the TalkBoxer window for a local test.
# Uses an existing talkbox-ui executable when one is already built.
# Otherwise configures build-ui with the Visual Studio generator and builds it.
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$candidates = @(
    "build-ui\talkbox-ui_artefacts\Release\talkbox-ui.exe",
    "build\talkbox-ui_artefacts\Release\talkbox-ui.exe",
    "build-ui\talkbox-ui_artefacts\talkbox-ui.exe",
    "build\talkbox-ui_artefacts\talkbox-ui.exe"
)
foreach ($relative in $candidates) {
    $existing = Join-Path $root $relative
    if (Test-Path -LiteralPath $existing) {
        Start-Process -FilePath $existing
        exit 0
    }
}

$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path -LiteralPath $vswhere)) {
    throw "Visual Studio was not found. Install the C++ build tools, then run this script again."
}
$install = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $install) {
    throw "The C++ build tools were not found."
}
$version = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationVersion
$major = ($version -split "\.")[0]
$generators = @{
    "17" = "Visual Studio 17 2022"
    "18" = "Visual Studio 18 2026"
}
if (-not $generators.ContainsKey($major)) {
    throw "Visual Studio $major is installed, and this script does not know its CMake generator."
}
$vcvars = Join-Path $install "VC\Auxiliary\Build\vcvars64.bat"
$cmake = Join-Path $install "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if (-not (Test-Path -LiteralPath $cmake)) {
    $cmake = "cmake.exe"
}
$build = Join-Path $root "build-ui"
$generator = $generators[$major]
if (-not (Test-Path -LiteralPath (Join-Path $build "CMakeCache.txt"))) {
    cmd.exe /c "`"$vcvars`" && `"$cmake`" -S `"$root`" -B `"$build`" -G `"$generator`" -A x64"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
cmd.exe /c "`"$vcvars`" && `"$cmake`" --build `"$build`" --config Release --target talkbox-ui"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$exe = Join-Path $build "talkbox-ui_artefacts\Release\talkbox-ui.exe"
if (-not (Test-Path -LiteralPath $exe)) {
    throw "The build finished, but $exe is missing."
}
Start-Process -FilePath $exe
