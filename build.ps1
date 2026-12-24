# QtFugue - TinyFugue's engine with a Qt user interface
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Build QtFugue on Windows with CMake, Visual Studio's compiler (MSVC), a Qt
# from the Qt installer, and zlib and Hunspell from vcpkg (both optional).
#
#   .\build.ps1                      release build in .\build
#   .\build.ps1 -Config Debug        debug build in .\build-debug
#   .\build.ps1 -Test                build, then run the tests
#   .\build.ps1 -Clean               remove the build folder first
#   .\build.ps1 -Qt C:\Qt\6.8.3\msvc2022_64
#                                    use that Qt (else $env:QTDIR, else the
#                                    newest C:\Qt\6.*\msvc*_64)
#   .\build.ps1 -Vcpkg C:\vcpkg      use that vcpkg (else $env:VCPKG_ROOT)
#   .\build.ps1 -Deploy              install into .\dist with Qt's and the
#                                    libraries' DLLs: a folder that runs on
#                                    a PC without Qt or vcpkg
#   .\build.ps1 -Deploy -Prefix D:\QtFugue -Dictionaries D:\dicts
#                                    the same, into D:\QtFugue, with the
#                                    .dic/.aff files from D:\dicts
#   .\build.ps1 -Installer           -Deploy, then a setup program of it:
#                                    .\build\QtFugue-setup.exe (needs Inno
#                                    Setup 6: winget install JRSoftware.InnoSetup)
#
# Anything after the options goes to CMake, e.g.
#   .\build.ps1 -- -DQTFUGUE_BUILD_TESTS=OFF
# From cmd.exe, build.cmd runs this script with the same options.
#
# If a step fails, the messages say what it was doing, and README.md lists
# what is needed.  .github/workflows/windows.yml runs it on GitHub.

[CmdletBinding()]
param(
    [ValidateSet('Release', 'Debug', 'RelWithDebInfo')]
    [string]$Config = 'Release',
    [switch]$Clean,
    [switch]$Test,
    [switch]$Install,
    [switch]$Deploy,
    [switch]$Installer,
    [string]$Prefix,
    [string]$Qt,
    [string]$Vcpkg = $env:VCPKG_ROOT,
    [string]$Triplet = 'x64-windows',
    [string]$Dictionaries,
    [string]$BuildDir,
    [int]$Jobs = [Environment]::ProcessorCount,
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$CMakeArgs = @()
)

$ErrorActionPreference = 'Stop'
$src = $PSScriptRoot

function Fail([string]$message) {
    Write-Host ""
    Write-Host "build.ps1: $message" -ForegroundColor Red
    exit 1
}

function Step([string]$message) {
    Write-Host "-- $message"
}

# Run a program; stop if it fails.
function Run([string]$exe, [string[]]$arguments) {
    & $exe @arguments
    if ($LASTEXITCODE -ne 0) {
        Fail "$([IO.Path]::GetFileName($exe)) failed (exit code $LASTEXITCODE)."
    }
}

if (-not $BuildDir) {
    $BuildDir = if ($Config -eq 'Release') { Join-Path $src 'build' }
                else { Join-Path $src ('build-' + $Config.ToLower()) }
}
if ($Installer) { $Deploy = $true }
if ($Deploy) {
    $Install = $true
    if (-not $Prefix) { $Prefix = Join-Path $src 'dist' }
}
$CMakeArgs = @($CMakeArgs | Where-Object { $_ -ne '--' })

# ---- CMake ----
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) {
    # Visual Studio ships one
    $vsCMake = Get-ChildItem "${env:ProgramFiles}\Microsoft Visual Studio\*\*\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($vsCMake) { $cmake = $vsCMake.FullName }
}
if (-not $cmake) {
    Fail ("CMake 3.16 or later is needed: winget install Kitware.CMake " +
          "(or https://cmake.org/download/), then open a new window.")
}

# ---- Inno Setup, for -Installer ----
if ($Installer) {
    if ($Config -eq 'Debug') { Fail '-Installer needs a release build: a debug one runs only with Visual Studio.' }
    $iscc = (Get-Command ISCC -ErrorAction SilentlyContinue).Source
    if (-not $iscc) {
        $iscc = @("${env:ProgramFiles(x86)}\Inno Setup 6", "$env:ProgramFiles\Inno Setup 6",
                  "$env:LOCALAPPDATA\Programs\Inno Setup 6") |
            ForEach-Object { Join-Path $_ 'ISCC.exe' } | Where-Object { Test-Path $_ } | Select-Object -First 1
    }
    if (-not $iscc) {
        Fail ("Inno Setup 6 is needed to make the setup program: winget install JRSoftware.InnoSetup " +
              "(or https://jrsoftware.org/isdl.php).")
    }
}

# ---- Visual Studio's compiler ----
# The compiler must be on PATH: take Visual Studio's environment (what the
# "x64 Native Tools" prompt sets) when it isn't.  Without Ninja, CMake's
# Visual Studio generator is used instead.
$ninja = (Get-Command ninja -ErrorAction SilentlyContinue).Source
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Get-Command cl -ErrorAction SilentlyContinue)) {
    if (-not (Test-Path $vswhere)) {
        Fail ("Visual Studio 2022 (or its Build Tools) with 'Desktop development with C++' " +
              "is needed: https://visualstudio.microsoft.com/downloads/")
    }
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vs) {
        Fail "Visual Studio has no C++ compiler: add 'Desktop development with C++' in the Visual Studio Installer."
    }
    Step "Using Visual Studio's compiler from $vs"
    $vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
    cmd /c "`"$vcvars`" >nul && set" | ForEach-Object {
        if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
    }
    # Visual Studio has its own Ninja, now on PATH
    if (-not $ninja) { $ninja = (Get-Command ninja -ErrorAction SilentlyContinue).Source }
}

# ---- Qt ----
if (-not $Qt -and $env:QTDIR) { $Qt = $env:QTDIR }
if (-not $Qt) {
    $found = Get-ChildItem 'C:\Qt\6.*\msvc*_64' -Directory -ErrorAction SilentlyContinue |
        Sort-Object { [version]($_.Parent.Name) } -Descending | Select-Object -First 1
    if ($found) { $Qt = $found.FullName }
}
if (-not $Qt -or -not (Test-Path (Join-Path $Qt 'lib\cmake\Qt6'))) {
    Fail ("Qt 6.4 or later for MSVC 64-bit is needed. Install it with the Qt online installer " +
          "(https://www.qt.io/download-qt-installer-oss), choosing 'MSVC 2022 64-bit' (and 'Qt Multimedia', for sounds) under a " +
          "Qt 6 version, then give its folder: .\build.ps1 -Qt C:\Qt\6.8.3\msvc2022_64")
}
Step "Qt: $Qt"

# ---- vcpkg: zlib, Hunspell ----
$toolchain = $null
if ($Vcpkg) {
    $toolchain = Join-Path $Vcpkg 'scripts\buildsystems\vcpkg.cmake'
    if (-not (Test-Path $toolchain)) { Fail "No vcpkg in $Vcpkg (no scripts\buildsystems\vcpkg.cmake)." }
    Step "vcpkg: $Vcpkg ($Triplet); vcpkg.json says what it builds"
} else {
    Write-Host ("-- No vcpkg given (-Vcpkg or VCPKG_ROOT): building without zlib (MCCP) and " +
                "Hunspell (spell checking) unless CMAKE_PREFIX_PATH finds them.") -ForegroundColor Yellow
}

# ---- configure ----
if ($Clean -and (Test-Path $BuildDir)) {
    Step "Removing $BuildDir"
    Remove-Item -Recurse -Force $BuildDir
}

$cfg = @('-S', $src, '-B', $BuildDir, "-DCMAKE_PREFIX_PATH=$Qt")
$multiConfig = $false
if (-not (Test-Path (Join-Path $BuildDir 'CMakeCache.txt'))) {
    if ($ninja) {
        $cfg += @('-G', 'Ninja', "-DCMAKE_BUILD_TYPE=$Config")
    } else {
        $cfg += @('-G', 'Visual Studio 17 2022', '-A', 'x64')
        $multiConfig = $true
    }
} else {
    $cache = Get-Content (Join-Path $BuildDir 'CMakeCache.txt') -Raw
    $multiConfig = $cache -match 'CMAKE_GENERATOR:INTERNAL=Visual Studio'
    if (-not $multiConfig) { $cfg += "-DCMAKE_BUILD_TYPE=$Config" }
}
if ($toolchain) {
    $cfg += @("-DCMAKE_TOOLCHAIN_FILE=$toolchain", "-DVCPKG_TARGET_TRIPLET=$Triplet",
              '-DX_VCPKG_APPLOCAL_DEPS_INSTALL=ON')
}
if ($Prefix) { $cfg += "-DCMAKE_INSTALL_PREFIX=$Prefix" }
if ($Test) { $cfg += '-DQTFUGUE_BUILD_TESTS=ON' }
$cfg += $CMakeArgs

Step "Configuring ($Config) in $BuildDir"
& $cmake @cfg
if ($LASTEXITCODE -ne 0) {
    Fail ("CMake couldn't configure QtFugue. It needs Qt 6.4 or later (Core, Gui, Widgets, " +
          "Network; Test for the tests); zlib and Hunspell are optional. With vcpkg " +
          "(-Vcpkg) the libraries are built for you; README.md says where else to get them.")
}

# ---- build ----
Step 'Building'
$build = @('--build', $BuildDir, '--config', $Config, '--parallel', "$Jobs")
if (-not $multiConfig) { $build += @('--', '-k', '0') }	# show every error, not just the first
Run $cmake $build

$exe = Join-Path $BuildDir 'qtfugue.exe'
if ($multiConfig) { $exe = Join-Path $BuildDir "$Config\qtfugue.exe" }

# Qt's and the libraries' DLLs beside a program, so it starts.
function Deploy-Dlls([string]$program) {
    $windeployqt = Join-Path $Qt 'bin\windeployqt.exe'
    if (-not (Test-Path $windeployqt)) { Fail "No windeployqt.exe in $Qt\bin." }
    $mode = if ($Config -eq 'Debug') { '--debug' } else { '--release' }
    Run $windeployqt @($mode, '--no-translations', '--no-compiler-runtime', $program)
    if ($toolchain) {
        # vcpkg copies its DLLs next to what it builds; make sure of them
        $bin = Join-Path $BuildDir "vcpkg_installed\$Triplet\bin"
        if ($Config -eq 'Debug') { $bin = Join-Path $BuildDir "vcpkg_installed\$Triplet\debug\bin" }
        if (Test-Path $bin) {
            Copy-Item (Join-Path $bin '*.dll') (Split-Path $program) -Force
        }
    }
    # the C++ runtime, for PCs without Visual Studio's
    if ($env:VCToolsRedistDir -and $Config -ne 'Debug') {
        Get-ChildItem (Join-Path $env:VCToolsRedistDir 'x64\Microsoft.VC*.CRT\*.dll') |
            Copy-Item -Destination (Split-Path $program) -Force
    }
}

# ---- test ----
if ($Test) {
    Step 'Testing'
    # Qt's DLLs where the tests can find them
    $env:PATH = (Join-Path $Qt 'bin') + ';' + $env:PATH
    if ($toolchain) {
        $env:PATH = (Join-Path $BuildDir "vcpkg_installed\$Triplet\bin") + ';' + $env:PATH
    }
    # The tests use fake servers on 127.0.0.1 and an empty home folder, so
    # they never read your .tfrc or connect anywhere else.
    $testHome = Join-Path ([IO.Path]::GetTempPath()) ("qtfugue-test-" + [guid]::NewGuid())
    New-Item -ItemType Directory $testHome | Out-Null
    $oldProfile = $env:USERPROFILE
    $oldHome = $env:HOME
    try {
        $env:USERPROFILE = $testHome
        $env:HOME = $testHome
        $env:QT_QPA_PLATFORM = 'offscreen'
        Push-Location $BuildDir
        & (Join-Path (Split-Path $cmake) 'ctest.exe') --output-on-failure -C $Config
        $testResult = $LASTEXITCODE
        Pop-Location
    } finally {
        $env:USERPROFILE = $oldProfile
        $env:HOME = $oldHome
        Remove-Item Env:QT_QPA_PLATFORM -ErrorAction SilentlyContinue
        Remove-Item -Recurse -Force $testHome -ErrorAction SilentlyContinue
    }
    if ($testResult -ne 0) { Fail 'Some tests failed (above).' }
}

# ---- install, deploy ----
if ($Install) {
    Step "Installing into $(if ($Prefix) { $Prefix } else { 'the default prefix' })"
    $inst = @('--install', $BuildDir, '--config', $Config)
    if ($Prefix) { $inst += @('--prefix', $Prefix) }
    Run $cmake $inst
    if ($Prefix) { $exe = Join-Path $Prefix 'qtfugue.exe' }
}
if ($Deploy) {
    Step 'Adding the DLLs QtFugue needs'
    Deploy-Dlls $exe
    if ($Dictionaries) {
        $dicts = Join-Path $Prefix 'dictionaries'
        New-Item -ItemType Directory -Force $dicts | Out-Null
        $n = 0
        foreach ($dic in Get-ChildItem (Join-Path $Dictionaries '*.dic')) {
            $aff = [IO.Path]::ChangeExtension($dic.FullName, '.aff')
            if (Test-Path $aff) {
                Copy-Item $dic.FullName, $aff $dicts -Force
                $n++
            }
        }
        Step "Copied $n dictionaries into $dicts"
    }
} elseif (-not $Install) {
    # a build-tree program needs Qt's DLLs too, to start from Explorer
    Step 'Adding the DLLs QtFugue needs, next to the build'
    Deploy-Dlls $exe
}

if ($Installer) {
    Step 'Making the setup program'
    $version = [regex]::Match((Get-Content (Join-Path $src 'CMakeLists.txt') -Raw),
                              'project\(QtFugue VERSION ([0-9.]+)').Groups[1].Value
    Run $iscc @('/Qp', "/DAppVersion=$version", "/DSource=$((Resolve-Path $Prefix).Path)",
                "/DOutput=$((Resolve-Path $BuildDir).Path)", (Join-Path $src 'packaging\windows\qtfugue.iss'))
    $exe = Join-Path $BuildDir 'QtFugue-setup.exe'
}

Step "Done: $exe"
