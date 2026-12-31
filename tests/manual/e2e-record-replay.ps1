param(
    [string]$AppPath = (Join-Path $PSScriptRoot "..\..\build-app\release\ATSRP_Tool.exe"),
    [string]$DataDir = (Join-Path $PSScriptRoot "..\..\build-app\manual-e2e-data"),
    [switch]$ShellLaunch
)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Windows.Forms
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class AtsrpE2E {
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint pid);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hWnd, int cmd);
  [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint idAttach, uint idAttachTo, bool fAttach);
  [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
  [DllImport("user32.dll")] public static extern void keybd_event(byte bVk, byte bScan, uint dwFlags, IntPtr dwExtraInfo);
}
'@

$AppPath = (Resolve-Path $AppPath).Path
if (Test-Path $DataDir) { Remove-Item $DataDir -Recurse -Force }
New-Item -ItemType Directory -Force $DataDir | Out-Null
$env:ATSRP_DATA_DIR = (Resolve-Path $DataDir).Path
$shell = New-Object -ComObject WScript.Shell
$app = $null
$notepads = @()

function Focus-Window($proc) {
    [void][AtsrpE2E]::ShowWindow($proc.MainWindowHandle, 9)
    for ($attempt = 0; $attempt -lt 4; $attempt++) {
        $fg = [AtsrpE2E]::GetForegroundWindow()
        [uint32]$fgPid = 0
        $fgThread = [AtsrpE2E]::GetWindowThreadProcessId($fg, [ref]$fgPid)
        if ($fgPid -eq $proc.Id) { return }

        # Attach to the current foreground thread so SetForegroundWindow is not
        # rejected by the foreground lock.
        if ($fgThread -ne 0) {
            $currentThread = [AtsrpE2E]::GetCurrentThreadId()
            [void][AtsrpE2E]::AttachThreadInput($currentThread, $fgThread, $true)
            [void][AtsrpE2E]::SetForegroundWindow($proc.MainWindowHandle)
            [void][AtsrpE2E]::AttachThreadInput($currentThread, $fgThread, $false)
        }
        Start-Sleep -Milliseconds 200

        # Alt tap is a second common unlock for the foreground lock.
        [AtsrpE2E]::keybd_event(0x12, 0, 0, [IntPtr]::Zero)
        [AtsrpE2E]::keybd_event(0x12, 0, 2, [IntPtr]::Zero)
        [void][AtsrpE2E]::SetForegroundWindow($proc.MainWindowHandle)
        $shell.AppActivate($proc.Id) | Out-Null
        Start-Sleep -Milliseconds 300

        $fg = [AtsrpE2E]::GetForegroundWindow()
        [uint32]$fgPid = 0
        [void][AtsrpE2E]::GetWindowThreadProcessId($fg, [ref]$fgPid)
        if ($fgPid -eq $proc.Id) { return }
    }
    throw "failed to focus process $($proc.Id) (foreground=$fgPid)"
}

try {
    # Use CreateProcess (UseShellExecute=false) so Windows does not show the
    # "Open File - Security Warning" dialog for the unsigned application.
    # -ShellLaunch uses ShellExecute instead; useful when the app must run in
    # the interactive shell context (for example a packaged build).
    if ($ShellLaunch) {
        $app = Start-Process -FilePath $AppPath -PassThru
    } else {
        $startInfo = New-Object System.Diagnostics.ProcessStartInfo
        $startInfo.FileName = $AppPath
        $startInfo.WorkingDirectory = [System.IO.Path]::GetDirectoryName($AppPath)
        $startInfo.UseShellExecute = $false
        $app = [System.Diagnostics.Process]::Start($startInfo)
    }
    for ($i = 0; $i -lt 50; $i++) {
        Start-Sleep -Milliseconds 100
        $app.Refresh()
        if ($app.HasExited) { throw "application exited early" }
        if ($app.MainWindowHandle -ne 0) { break }
    }
    if ($app.MainWindowHandle -eq 0) { throw "application window not found" }
    Write-Host "app pid=$($app.Id)"

    $before = @(Get-Process Notepad -ErrorAction SilentlyContinue |
        ForEach-Object { $_.Id })
    Start-Process notepad.exe | Out-Null
    $np = $null
    for ($i = 0; $i -lt 60; $i++) {
        Start-Sleep -Milliseconds 100
        $np = Get-Process Notepad -ErrorAction SilentlyContinue |
            Where-Object { $_.MainWindowHandle -ne 0 -and $before -notcontains $_.Id } |
            Select-Object -First 1
        if ($np) { break }
    }
    if (-not $np) { throw "Notepad window not found" }
    $notepads += $np.Id
    Focus-Window $np
    Write-Host "notepad pid=$($np.Id)"

    # Start recording from the target application via the global hotkey.
    [System.Windows.Forms.SendKeys]::SendWait("^%{F9}")
    Start-Sleep -Milliseconds 1200
    [System.Windows.Forms.SendKeys]::SendWait("hello atsrp 123")
    Start-Sleep -Milliseconds 600
    [System.Windows.Forms.SendKeys]::SendWait("^%{F9}")
    Start-Sleep -Milliseconds 1800

    $db = Join-Path $env:ATSRP_DATA_DIR "scripts.db"
    if (-not (Test-Path $db)) { throw "auto-save did not create scripts.db" }
    $script = @"
import sqlite3, json
con = sqlite3.connect(r'$db')
rows = con.execute('select id,name,events_json from scripts order by id desc').fetchall()
print('scripts', len(rows))
if not rows:
    raise SystemExit('no scripts')
events = json.loads(rows[0][2])
def is_key(e):
    return e.get('type') in ('KEY_PRESS', 'KEY_RELEASE', 8, 9)
keycodes = sorted({e.get('keyCode') for e in events if is_key(e)})
anchors = sum(1 for e in events if e.get('windowProcess'))
forbidden = {0x11,0x12,0xA2,0xA3,0xA4,0xA5,0x78,0x79}
print('name', rows[0][1])
print('events', len(events))
print('key_event_count', sum(1 for e in events if is_key(e)))
print('anchors', anchors)
print('keycodes', keycodes)
print('has_forbidden_hotkey_keys', any(k in forbidden for k in keycodes))
if sum(1 for e in events if is_key(e)) < 2:
    raise SystemExit('keyboard events were not captured')
if anchors == 0:
    raise SystemExit('window anchors were not captured')
if any(k in forbidden for k in keycodes):
    raise SystemExit('hotkey keys were captured')
"@
    $script | python -
    if ($LASTEXITCODE -ne 0) { throw "database validation failed" }

    Focus-Window $np
    [System.Windows.Forms.SendKeys]::SendWait("^a")
    [System.Windows.Forms.SendKeys]::SendWait("{DEL}")
    Start-Sleep -Milliseconds 300
    [System.Windows.Forms.SendKeys]::SendWait("^%{F10}")
    # The 1.3.0 guard dialog opens in ATSRP; bring it to the foreground and
    # accept with its default primary button.
    Start-Sleep -Milliseconds 800
    $shell.AppActivate($app.Id) | Out-Null
    Start-Sleep -Milliseconds 400
    [System.Windows.Forms.SendKeys]::SendWait("{ENTER}")
    # 3 s countdown + recorded 1.2 s pre-typing delay + playback.
    Start-Sleep -Milliseconds 6500
    Focus-Window $np
    [System.Windows.Forms.SendKeys]::SendWait("^a")
    [System.Windows.Forms.SendKeys]::SendWait("^c")
    Start-Sleep -Milliseconds 300
    $text = Get-Clipboard -Raw
    Write-Host "replayed text: [$text]"
    if ($text -notmatch "hello atsrp 123") { throw "replay text mismatch" }
    Write-Host "E2E OK"
}
finally {
    foreach ($id in $notepads) {
        Stop-Process -Id $id -Force -ErrorAction SilentlyContinue
    }
    if ($app -and -not $app.HasExited) {
        if (-not $app.CloseMainWindow()) { $app.Kill() }
        if (-not $app.WaitForExit(5000)) { $app.Kill() }
    }
}
