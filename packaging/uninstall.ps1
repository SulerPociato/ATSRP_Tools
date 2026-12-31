$ErrorActionPreference = "Stop"
$destination = Join-Path $env:LOCALAPPDATA "ATSRP_Tool"
$answer = Read-Host "Remove ATSRP Tool from $destination? [y/N]"
if ($answer -notmatch "^[yY]$") {
    exit 0
}

$desktopLink = Join-Path ([Environment]::GetFolderPath("Desktop")) "ATSRP Tool.lnk"
$startLink = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs\ATSRP Tool.lnk"
Remove-Item -LiteralPath $desktopLink -Force -ErrorAction SilentlyContinue
Remove-Item -LiteralPath $startLink -Force -ErrorAction SilentlyContinue
if (Test-Path -LiteralPath $destination) {
    Remove-Item -LiteralPath $destination -Recurse -Force
}
Write-Host "ATSRP Tool uninstalled. Recorded scripts were not removed."
