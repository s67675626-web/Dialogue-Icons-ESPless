param(
    [string]$PlatformToolset = 'v145',
    [switch]$BuildOnly
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio Build Tools with C++ x86 support are required.' }

Import-Module (Join-Path $vs 'Common7/Tools/Microsoft.VisualStudio.DevShell.dll')
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x86 -host_arch=x64' | Out-Null

Push-Location -LiteralPath $root
try {
    & msbuild DialogueIcons.vcxproj /p:Configuration=Release /p:Platform=Win32 "/p:PlatformToolset=$PlatformToolset" /nologo /v:minimal
    if ($LASTEXITCODE) { throw 'Release build failed.' }

    $out = Join-Path $root 'build/Win32/Release'
    $test = Join-Path $out 'classification-tests.exe'
    $obj = Join-Path $out 'obj/classification-tests.obj'
    & cl.exe /nologo /std:c++20 /EHsc /MT /W4 /WX "/Fo:$obj" "/Fe:$test" tests/classification.cpp
    if ($LASTEXITCODE) { throw 'Classification test build failed.' }
    & $test
    if ($LASTEXITCODE) { throw 'Classification tests failed.' }
    Write-Output 'Classification tests passed.'

    $dll = Join-Path $out 'DialogueIcons.dll'
    $headers = & dumpbin /headers /exports $dll
    if ($LASTEXITCODE -or (($headers -join "`n") -notmatch '14C machine') -or
        (($headers -join "`n") -notmatch 'NVSEPlugin_Query') -or
        (($headers -join "`n") -notmatch 'NVSEPlugin_Load')) {
        throw 'The DLL must be x86 and export NVSEPlugin_Query and NVSEPlugin_Load.'
    }
    if (!$BuildOnly -and (Test-Path -LiteralPath 'tools/package_release.py' -PathType Leaf)) {
        & python -B tools/package_release.py
        if ($LASTEXITCODE) { throw 'Package verification failed.' }
    }
} finally {
    Pop-Location
}
