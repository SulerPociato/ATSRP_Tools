# 手工验收：真实录制 / 回放

本脚本用记事本做一次真实的 `Ctrl+Alt+F9` 录制 → 自动保存 → `Ctrl+Alt+F10` 回放 → 文本比对。

2026-11-29 已在 Windows 11 会话用 1.4.0 发布包实际通过：

- 31 个事件、30 个按键事件、31 个窗口锚点；
- 回放文本一致：`hello atsrp 123`；
- 没有捕获 `Ctrl/Alt/F9/F10` 热键。

建议使用普通完整性运行；脚本包含 `AttachThreadInput` + Alt 解锁的前台焦点重试。
如果当前会话禁止切换前台窗口，脚本会以 `failed to focus process ...` 退出，
此时先手动点一下记事本窗口再重跑。

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\tests\manual\e2e-record-replay.ps1 `
  -AppPath .\dist\ATSRP_Tool\ATSRP_Tool.exe `
  -DataDir .\build-app\manual-e2e-data `
  -ShellLaunch
```

打包目录包含 Qt/SQLite 插件，不需要额外配置 `PATH`。`-ShellLaunch` 让应用在
交互式 Shell 上下文启动；如果省略，脚本用 `CreateProcess` 启动，适合普通桌面会话。

脚本会：

1. 用隔离的 `ATSRP_DATA_DIR` 启动应用；
2. 启动记事本并把焦点切到记事本；
3. 按一次 `Ctrl+Alt+F9` 开始录制，输入 `hello atsrp 123`，再按一次停止；
4. 读取 SQLite，确认自动保存、事件数量、没有 `Ctrl/Alt/F9/F10` 按键；
5. 清空记事本，按 `Ctrl+Alt+F10` 回放，复制回放结果并比对；
6. 关闭记事本和应用，退出码 0 表示通过。

注意：脚本会短暂接管键盘焦点并注入按键；运行前保存其他应用的工作。

实现说明：脚本正文只使用 ASCII 字符，以兼容 Windows PowerShell 5.1。
如果把中文写进 `.ps1` 且文件是无 BOM 的 UTF-8，Windows PowerShell 5.1 会按
ANSI 解析并报“字符串缺少终止符”等语法错误；需要中文说明时保留在本 README，
不要把中文写回脚本。

本脚本只覆盖普通键盘录制/回放，不覆盖手动插入的 `TEXT`/`KEY_TAP` 步骤；
这两类步骤仍需单独做真实窗口注入验收。
