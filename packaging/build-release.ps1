param(
    [string]$QtRoot = "D:\QT\6.10.0\msvc2022_64",
    [string]$VsVars = "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat",
    [string]$Version = "1.5.0"
)

$ErrorActionPreference = "Stop"
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$version = $Version
$buildDir = Join-Path $projectRoot ".packaging-build"
$distRoot = Join-Path $projectRoot "dist"
$packageDir = Join-Path $distRoot "ATSRP_Tool"
$zipPath = Join-Path $distRoot "ATSRP_Tool-$version-win64.zip"

if (Test-Path -LiteralPath $buildDir) {
    Remove-Item -LiteralPath $buildDir -Recurse -Force
}
if (Test-Path -LiteralPath $packageDir) {
    Remove-Item -LiteralPath $packageDir -Recurse -Force
}
New-Item -ItemType Directory -Path $buildDir, $packageDir -Force | Out-Null

Push-Location $buildDir
try {
    & (Join-Path $QtRoot "bin\qmake.exe") -spec win32-msvc `
        (Join-Path $projectRoot "ATSRP_Tool.pro")
    if ($LASTEXITCODE -ne 0) {
        throw "qmake failed with exit code $LASTEXITCODE"
    }
    cmd.exe /d /c "call `"$VsVars`" >nul && nmake /NOLOGO"
    if ($LASTEXITCODE -ne 0) {
        throw "nmake failed with exit code $LASTEXITCODE"
    }
}
finally {
    Pop-Location
}

$builtExe = Join-Path $buildDir "release\ATSRP_Tool.exe"
Copy-Item -LiteralPath $builtExe -Destination $packageDir
Copy-Item -LiteralPath (Join-Path $projectRoot "README.md") -Destination $packageDir
Copy-Item -LiteralPath (Join-Path $projectRoot "LICENSE") -Destination $packageDir
Copy-Item -LiteralPath (Join-Path $PSScriptRoot "install.ps1") -Destination $packageDir
Copy-Item -LiteralPath (Join-Path $PSScriptRoot "uninstall.ps1") -Destination $packageDir

$windeployqt = Join-Path $QtRoot "bin\windeployqt.exe"
$packagedExe = Join-Path $packageDir "ATSRP_Tool.exe"
$deployCommand = "call `"$VsVars`" >nul && `"$windeployqt`" " +
    "--release --compiler-runtime --no-translations `"$packagedExe`""
cmd.exe /d /c $deployCommand
if ($LASTEXITCODE -ne 0) {
    throw "windeployqt failed with exit code $LASTEXITCODE"
}

$requiredPlugins = @(
    (Join-Path $packageDir "platforms\qwindows.dll"),
    (Join-Path $packageDir "sqldrivers\qsqlite.dll")
)
foreach ($plugin in $requiredPlugins) {
    if (-not (Test-Path -LiteralPath $plugin)) {
        throw "Required plugin missing from package: $plugin"
    }
}

$fileVersion = (Get-Item -LiteralPath $packagedExe).VersionInfo.FileVersion
if ($fileVersion -notlike "$version*") {
    throw "Packaged EXE FileVersion is '$fileVersion', expected $version"
}

& (Join-Path $PSScriptRoot "verify-version.ps1") -Version $version -ExePath $packagedExe
if ($LASTEXITCODE -ne 0) {
    throw "Version verification failed"
}

if (Test-Path -LiteralPath $zipPath) {
    Remove-Item -LiteralPath $zipPath -Force
}
Compress-Archive -Path $packageDir -DestinationPath $zipPath -CompressionLevel Optimal
Remove-Item -LiteralPath $buildDir -Recurse -Force

$sumsPath = Join-Path $distRoot "SHA256SUMS.txt"
$lines = @(
    (Get-FileHash -LiteralPath $packagedExe -Algorithm SHA256 |
        ForEach-Object { "$($_.Hash)  ATSRP_Tool/ATSRP_Tool.exe" }),
    (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256 |
        ForEach-Object { "$($_.Hash)  $(Split-Path $zipPath -Leaf)" })
)
$lines | Set-Content -LiteralPath $sumsPath -Encoding ASCII

Write-Host "Portable package: $packageDir"
Write-Host "ZIP package: $zipPath"
Write-Host "Checksums: $sumsPath"
Write-Host "Installer: run $packageDir\install.ps1"
