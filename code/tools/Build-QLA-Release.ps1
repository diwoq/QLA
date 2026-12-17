param(
    [ValidateSet('x64','arm64')][string]$Platform = 'x64',
    [string]$Destination,
    [switch]$PackageOnly,
    [switch]$BuildOnly
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$output = Join-Path $repo "build\Release\$Platform"
$arch = if ($Platform -eq 'x64') { 'x86_64' } else { 'arm64' }
if (!$Destination) { $Destination = Join-Path $repo 'build\packages' }
if ($BuildOnly -and $PackageOnly) { throw 'Choose one build mode.' }

if (!$PackageOnly) {
    if ($Platform -ne 'x64') { throw 'For ARM64, use -PackageOnly after the ARM64 build.' }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $msbuild = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'MSBuild\**\Bin\amd64\MSBuild.exe' |
        Select-Object -First 1
    if (!$msbuild) {
        throw 'Visual Studio Build Tools with the C++ x64 toolchain were not found.'
    }

    Write-Host 'Building QLA Release x64 (OpenGL 1, OpenGL 2, Vulkan)...'
    $solution = Join-Path $repo 'misc\msvc\qla.sln'
    $log = Join-Path $repo 'build\qla-local-build.log'
    $buildTools = Join-Path $repo 'build\local-build-tools'
    New-Item -ItemType Directory -Path $buildTools -Force | Out-Null
    $python = (Get-Command python.exe -CommandType Application | Select-Object -First 1).Source
    $env:QLA_LOCAL_PYTHON = $python
    # The projects invoke py, but the installed Python works directly as python.exe.
    Set-Content -LiteralPath (Join-Path $buildTools 'py.cmd') -Encoding Ascii -Value '@"%QLA_LOCAL_PYTHON%" %*'
    $env:Path = "$buildTools;$env:Path"
    & $python (Join-Path $PSScriptRoot 'make_git_version_header.py') (Join-Path $repo 'code\qcommon\git_version.h')
    if ($LASTEXITCODE -ne 0) { throw 'Could not generate the Git version header.' }

    & $msbuild $solution /m /nr:false /nologo /v:minimal /p:Configuration=Release /p:Platform=x64 "/flp:logfile=$log;verbosity=normal"
    if ($LASTEXITCODE -ne 0) {
        throw "MSBuild failed with exit code $LASTEXITCODE. See $log"
    }

    # The engine selects Vulkan from the executable name.
    Copy-Item -LiteralPath (Join-Path $output 'qla.exe') -Destination (Join-Path $output 'qla-vulkan.exe') -Force

    # Regenerate both packages even when MSBuild reuses existing binaries.
    foreach ($packTool in 'Make-BinPk3.ps1', 'Make-Pak01Pk3.ps1') {
        & powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot $packTool) $output
        if ($LASTEXITCODE -ne 0) {
            throw "$packTool failed with exit code $LASTEXITCODE."
        }
    }
}
if ($BuildOnly) { return }

$match = Select-String -LiteralPath (Join-Path $repo 'code\qcommon\qla_version.h') -Pattern '^#define PRODUCT_VERSION "([0-9A-Za-z.-]+)"'
if (!$match) { throw 'Missing QLA version' }
$version = $match.Matches[0].Groups[1].Value
$files = [ordered]@{}
foreach ($name in 'qla.exe','qla-vulkan.exe','SDL3.dll',"opengl1$arch.dll","opengl2$arch.dll","vulkan$arch.dll",
                  'baseq3/iobin.pk3','baseq3/pak01.pk3') {
    $files[$name] = (Get-Item -LiteralPath (Join-Path $output $name)).FullName
}
$files['COPYING.txt'] = Join-Path $repo 'COPYING.txt'
$files['README.txt'] = Join-Path $repo 'misc\q3a\README.txt'
$files['q3a/Copy pak0-pak8 here.txt'] = Join-Path $repo 'misc\q3a\Copy pak0-pak8 here.txt'

Add-Type -AssemblyName System.IO.Compression.FileSystem
$pak = [IO.Compression.ZipFile]::OpenRead($files['baseq3/iobin.pk3'])
try {
    foreach ($module in 'cgame','cgame_q3a','qagame','ui') {
        if (!$pak.GetEntry("$module$arch.dll")) { throw "Missing $module$arch.dll in iobin.pk3" }
    }
    if ($pak.Entries.Count -ne 4) { throw 'Unexpected files in iobin.pk3. Check the build directory.' }
} finally { $pak.Dispose() }
$pak = [IO.Compression.ZipFile]::OpenRead($files['baseq3/pak01.pk3'])
try {
    if (!$pak.GetEntry('qla_default.cfg')) { throw 'Missing qla_default.cfg in pak01.pk3' }
} finally { $pak.Dispose() }

$dir = (New-Item -ItemType Directory -Force -Path $Destination).FullName
$zip = Join-Path $dir "qla-$version-windows-$arch.zip"
$temp = Join-Path $dir ([IO.Path]::GetRandomFileName())
$archive = [IO.Compression.ZipFile]::Open($temp, 'Create')
try {
    foreach ($entry in $files.GetEnumerator()) {
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $entry.Value, $entry.Key) | Out-Null
    }
} finally { $archive.Dispose() }
Move-Item -LiteralPath $temp -Destination $zip -Force
Write-Host "Release: $zip"
