param(
    [string]$Version = "1.5.0",
    [string]$ExePath = ""
)

$ErrorActionPreference = "Stop"
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$failures = New-Object System.Collections.Generic.List[string]

function Require-Text([string]$relativePath, [string]$needle) {
    $path = Join-Path $projectRoot $relativePath
    if (-not (Test-Path -LiteralPath $path)) {
        $failures.Add("missing file: $relativePath")
        return
    }
    $content = Get-Content -LiteralPath $path -Raw -Encoding UTF8
    if ($content -notmatch [regex]::Escape($needle)) {
        $failures.Add("$relativePath does not contain '$needle'")
    }
}

Require-Text "main.cpp" "setApplicationVersion(`"$Version`")"
Require-Text "README.md" "``$Version``"
Require-Text "CHANGELOG.md" "## [$Version]"
Require-Text "mainwindow.ui" "<string>v$Version</string>"
Require-Text "packaging\ATSRP_Tool.iss" "AppVersion=$Version"
Require-Text "packaging\ATSRP_Tool.iss" "ATSRP_Tool-$Version-win64-installer"
Require-Text "packaging\build-release.ps1" "`$version = `"$Version`""
Require-Text "resources\app.rc" "FILEVERSION $($Version.Replace('.', ','))"
Require-Text "docs\DEVELOPMENT.md" "``$Version``"

if ($ExePath -ne "" -and (Test-Path -LiteralPath $ExePath)) {
    $fileVersion = (Get-Item -LiteralPath $ExePath).VersionInfo.FileVersion
    if ($fileVersion -notlike "$Version*") {
        $failures.Add("EXE FileVersion is '$fileVersion', expected $Version")
    }
}

if ($failures.Count -gt 0) {
    Write-Host "Version verification failed:" -ForegroundColor Red
    $failures | ForEach-Object { Write-Host " - $_" -ForegroundColor Red }
    exit 1
}
Write-Host "Version $Version is consistent across release files."
exit 0
