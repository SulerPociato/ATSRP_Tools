param(
    [switch]$NoShortcut
)

$ErrorActionPreference = "Stop"
$source = $PSScriptRoot
$destination = Join-Path $env:LOCALAPPDATA "ATSRP_Tool"
if (Get-Process -Name "ATSRP_Tool" -ErrorAction SilentlyContinue) {
    throw "ATSRP Tool is running. Close it before installing or upgrading."
}
New-Item -ItemType Directory -Path $destination -Force | Out-Null

Get-ChildItem -LiteralPath $source -File |
    Where-Object { $_.Name -notin @("install.ps1", "uninstall.ps1") } |
    ForEach-Object {
        Copy-Item -LiteralPath $_.FullName -Destination $destination -Force
    }
Get-ChildItem -LiteralPath $source -Directory |
    ForEach-Object {
        Copy-Item -LiteralPath $_.FullName -Destination $destination -Recurse -Force
    }

$vcRedist = Join-Path $destination "vc_redist.x64.exe"
if (Test-Path -LiteralPath $vcRedist) {
    try {
        Start-Process -FilePath $vcRedist `
            -ArgumentList "/install", "/quiet", "/norestart" `
            -Wait -Verb RunAs
    }
    catch {
        Write-Warning "VC++ runtime installation was skipped or cancelled."
    }
}

if (-not $NoShortcut) {
    $shell = New-Object -ComObject WScript.Shell
    $desktop = [Environment]::GetFolderPath("Desktop")
    $desktopShortcut = $shell.CreateShortcut(
        (Join-Path $desktop "ATSRP Tool.lnk"))
    $desktopShortcut.TargetPath = Join-Path $destination "ATSRP_Tool.exe"
    $desktopShortcut.WorkingDirectory = $destination
    $desktopShortcut.Save()

    $startMenu = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs"
    $startShortcut = $shell.CreateShortcut(
        (Join-Path $startMenu "ATSRP Tool.lnk"))
    $startShortcut.TargetPath = Join-Path $destination "ATSRP_Tool.exe"
    $startShortcut.WorkingDirectory = $destination
    $startShortcut.Save()
}

Write-Host "ATSRP Tool installed to $destination"
