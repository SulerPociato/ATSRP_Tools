# ATSRP Tool

在 Windows 上录制键盘和鼠标操作，保存为可编辑的脚本，用快捷键或每日定时任务回放。脚本保存在本机的 SQLite 数据库中。

**[下载 Windows x64 便携包](https://github.com/SulerPociato/ATSRP_Tools/releases/download/v1.5.0/ATSRP_Tool-1.5.0-win64.zip)** · [版本说明](https://github.com/SulerPociato/ATSRP_Tools/releases/tag/v1.5.0) · [SHA-256 校验值](https://github.com/SulerPociato/ATSRP_Tools/releases/download/v1.5.0/SHA256SUMS.txt) · [源码压缩包](https://github.com/SulerPociato/ATSRP_Tools/releases/download/v1.5.0/ATSRP_Tool-1.5.0-source.zip)

当前版本 `1.5.0` 支持 Windows 10 和 11 的 64 位系统。解压整个便携包，在 `ATSRP_Tool` 文件夹中双击 `ATSRP_Tool.exe`。请保留同目录的 DLL 和插件文件夹。

> 首次使用时，建议在记事本中录制一小段测试文字。录制期间请勿输入密码或其他敏感信息。

准备参与开发？请查看[构建与测试指南](docs/DEVELOPMENT.md)、[手工验收步骤](tests/manual/README.md)和 [Windows CI](https://github.com/SulerPociato/ATSRP_Tools/actions/workflows/windows-ci.yml)。

## 快速上手

1. 启动目标程序，在 ATSRP 的「高级设置」中选择要录制的窗口。
2. 按 `Ctrl+Alt+F9` 开始录制，再按一次停止。脚本会自动保存。
3. 恢复目标窗口的初始状态，选中脚本后按 `Ctrl+Alt+F10` 回放，再按一次停止。

## 功能

### 录制与回放

- 录制全局键盘、鼠标移动、鼠标按键和滚轮事件。
- 可录制全部桌面，也可只录制指定窗口；指定窗口的鼠标事件按窗口相对坐标保存，窗口移动后仍可回放。
- 回放速度、循环次数、附加事件延迟；暂停、恢复、停止、单步执行。
- 回放前检查、3 秒倒计时、目标窗口激活、隐藏 ATSRP、逐事件窗口校验。

### 脚本与编辑

- 自动保存脚本，支持手动命名、重命名、删除、复制、搜索和标签。
- 步骤编辑：修改间隔/坐标/键码/滚轮/说明；插入等待、文本、按键、注释；撤销/重做。
- 带版本号的 UTF-8 JSON 导入/导出，兼容旧脚本。
- 任务优先的“主页 / 脚本 / 活动”布局，高级参数按需展开；浅色/深色主题。

### 触发与托盘

- 全局快捷键 `Ctrl+Alt+F9/F10` 控制录制/回放。
- 每个脚本可绑定 `Ctrl+Alt+...` 快捷键。
- 托盘菜单可运行脚本、暂停全局快捷键、打开报告、显示主窗口或退出。
- 空闲时关闭窗口隐藏到托盘，快捷键仍可用。
- 指定窗口脚本可配置**每日定时运行**，由 Windows 任务计划程序在当前用户登录时启动。
- CLI 支持 `ATSRP_Tool.exe --run <脚本ID> --scheduled`，用于无人值守任务。

### 安全、数据与运维

- 录制环境元数据（目标窗口/屏幕/DPI/时间），回放前检查与逐事件锚点。
- 旧数据库自动迁移并备份；`user_version=4`、完整性检查、失败降级。
- 本地审计日志、启动自检、诊断文本导出、运行报告。
- 首页隐私提示、导出明文警告、SQLite `secure_delete`。
- Hook、数据库和回放错误会在当前界面、状态栏和活动记录中显示。

## 系统要求

| 项目 | 要求 |
|---|---|
| 操作系统 | Windows 10/11 x64 |
| 开发环境 | Qt 6.10、MSVC 2022 x64、qmake |
| 运行环境 | 发布 ZIP 已包含 Qt、SQLite 插件和 VC++ 运行库安装器 |

## 安装

### 便携包

解压 `ATSRP_Tool-1.5.0-win64.zip`（或 `dist\ATSRP_Tool\`），直接运行 `ATSRP_Tool.exe`。
便携包包含 Qt/SQLite 插件，不需要额外安装 Qt。

### 安装脚本

在解压后的 `ATSRP_Tool` 目录中运行安装脚本。

```powershell
powershell -ExecutionPolicy Bypass -File .\install.ps1
```

默认安装到 `%LOCALAPPDATA%\ATSRP_Tool`，创建桌面和开始菜单快捷方式；加 `-NoShortcut` 可跳过快捷方式。
卸载运行 `uninstall.ps1`，**不会删除** `%APPDATA%\ATSRP` 下的脚本数据库。

### Inno Setup

如果安装了 Inno Setup 6，可编译 `packaging\ATSRP_Tool.iss` 生成 EXE 安装程序。

## 基本使用

1. 打开 ATSRP Tool。
2. 默认主页会显示当前录制范围和唯一的开始操作。
3. 需要指定窗口时展开“高级设置”，再选择“全部桌面”或目标窗口。
4. 点击“开始录制”，或按 `Ctrl+Alt+F9`。
5. 再次点击“停止录制”或按 `Ctrl+Alt+F9`。默认会使用时间戳名称自动保存。
6. 切换到“脚本”选择脚本，再点击“回放脚本”或按 `Ctrl+Alt+F10`。
7. 在“设置”里编辑标签、脚本快捷键和每日定时；之后可用托盘、快捷键或任务计划触发。
8. 在主页切到“回放”模式，或再次展开“高级设置”调整速度、循环和附加延迟。
9. 活动页“报告”可打开最近回放报告；空闲时关闭窗口会隐藏到托盘。

界面分为三部分：

- **主页**：只显示当前任务、主操作和必要状态；回放时显示进度与暂停、停止、单步控制。
- **脚本**：左侧脚本库与右侧选中脚本详情，支持搜索/标签、回放、编辑、重命名、复制、快捷键设置、导入和导出。
- **活动**：集中查看录制、回放、快捷键和错误恢复信息；可打开运行报告目录、导出诊断。

指定窗口录制规则：

- 键盘事件只在该窗口位于前台时记录。
- 鼠标事件只在光标位于该窗口区域时记录。
- ATSRP 自身窗口中的操作不会被录制。

## 默认快捷键

| 快捷键 | 功能 |
|---|---|
| `Ctrl+Alt+F9` | 开始或停止录制 |
| `Ctrl+Alt+F10` | 开始或停止回放 |
| `Ctrl+Alt+字母/数字` | 可选：脚本详情“设置”里为单个脚本绑定 |

空闲时关闭窗口会隐藏到托盘，脚本快捷键仍可用；从托盘菜单“退出”才会结束进程。
如果快捷键已被其他程序占用，ATSRP 会在界面和活动记录中提示，操作按钮仍可正常使用。

## 定时任务（自动运行）

在脚本详情点击“设置”，勾选“每日定时运行”并选择时间，保存后会创建 Windows 任务计划程序任务：

```text
ATSRP_Tool_Scheduled_<脚本ID>
```

- 仅在**当前用户登录**时运行（`/IT`、`InteractiveToken`）；
- 只允许“指定窗口”录制的脚本，防止全桌面脚本在无人值守时乱注入；
- 到点后启动 `ATSRP_Tool.exe --run <脚本ID> --scheduled`，不显示主窗口；
- 仍然执行目标窗口激活、注入前复核和逐事件锚点；需要确认/阻断时直接失败，不弹窗；
- 成功/失败都会写运行报告和审计；取消勾选会删除任务；
- 删除脚本时会先删除任务。

CLI 退出码：

| 退出码 | 含义 |
|---|---|
| `0` | 回放完成 |
| `2` | 参数错误（缺少 `--scheduled` 或脚本 ID） |
| `3` | 脚本不存在 |
| `4` | 脚本未标记为可定时运行 |
| `5` | 安全检查未通过（需要确认/阻断/全桌面） |
| `6` | 目标窗口不存在或无法激活 |
| `7` | 回放失败/超时 |
| `8` | 已有定时回放正在运行 |

注意：

- 任务使用创建时的 EXE 路径；移动/重装程序后需要在脚本设置里重新保存。
- 卸载程序不会自动删除任务，需要先在脚本设置里取消定时或手动删除任务。
- 目标程序必须已启动且能被激活；锁屏、UAC 提权窗口、受保护应用可能失败。
- 任务计划程序的历史记录可查看退出码；详细步骤见数据目录 `reports\*.json`。

## 脚本管理

- **重命名**：修改选中脚本的名称；名称不能为空，也不能与现有脚本重复。
- **删除脚本**：删除数据库中的脚本。
- **编辑事件**：修改间隔、坐标/键码、滚轮和说明；插入等待、文本、按键、注释；支持撤销/重做。
- **导入**：读取版本化 JSON，校验格式；重名时自动添加编号。
- **导出**：将当前脚本保存为 UTF-8 JSON。

脚本文件格式：

```json
{
  "format": "atsrp-script",
  "version": 1,
  "name": "示例脚本",
  "tags": ["工作", "浏览器"],
  "hotkey": "Ctrl+Alt+1",
  "events": [
    {
      "type": "MOUSE_LEFT_PRESS",
      "x": 100,
      "y": 200,
      "relativeToWindow": true,
      "windowOffsetX": 10,
      "windowOffsetY": 20,
      "windowProcess": "msedge",
      "windowClass": "Chrome_WidgetWin_1",
      "windowHandle": "12345",
      "keyCode": 0,
      "wheelDelta": 0,
      "durationMs": 0,
      "timestamp": "1730000000000",
      "description": "点击搜索框"
    },
    {
      "type": "TEXT",
      "text": "hello",
      "timestamp": "1730000000500",
      "description": "文本输入"
    },
    {
      "type": "WAIT",
      "durationMs": 500,
      "timestamp": "1730000001000",
      "description": "等待"
    }
  ],
  "metadata": {
    "windowScoped": true,
    "targetProcess": "msedge",
    "recordedAt": "2025-10-27T12:00:00"
  }
}
```

`tags`、`hotkey`、`metadata`、`relativeToWindow`、`text`、`durationMs` 均为可选字段；
旧版文件没有这些字段仍可读取。

## 数据位置

默认数据目录：

```text
%APPDATA%\ATSRP\ATSRP_Tool\
```

| 文件/目录 | 内容 |
|---|---|
| `scripts.db` | 脚本、事件、元数据、标签、快捷键 |
| `scripts.db.bak-*` | 数据库迁移前备份 |
| `audit.log` | 本地审计日志（1 MiB 轮转，不含脚本名/按键/坐标） |
| `reports\*.json` | 最近 50 次回放报告 |
| `diagnostics.txt` | 手动导出的诊断文本（默认建议路径） |

- 可用环境变量 `ATSRP_DATA_DIR` 指定其他数据目录（便携/测试场景）。
- 升级或卸载程序**不会自动删除**脚本数据库；备份脚本可复制整个数据目录。
- 迁移失败时会创建备份并进入无元数据/无标签模式，避免直接破坏旧库。

## 安全与隐私

- 回放前检查目标进程/窗口、同程序多窗口、桌面/任务栏点击和显示器状态；危险项不可一键覆盖。
- 每个按键/点击/滚轮/文本步骤在注入前校验录制时窗口；不匹配立即停止。
- 审计日志不记录脚本名、按键字符、坐标和剪贴板内容。
- 导出的 JSON 是明文，包含原始按键和窗口信息；导出前会提示，请自行加密保管。
- `secure_delete` 只清理当前数据库页；备份、导出 JSON、WAL/journal 不在清理承诺范围内。
- 录制期间会捕获当前桌面或目标窗口的键鼠操作，请勿录制密码等敏感内容。

## 从源码构建

### Qt Creator

1. 使用 Qt Creator 打开 `ATSRP_Tool.pro`。
2. 选择 Qt 6.10 MSVC 2022 64-bit 构建套件。
3. 选择 Release 构建配置并运行。

### 命令行

在仓库根目录执行：

```powershell
New-Item -ItemType Directory -Force build | Out-Null
Set-Location build
$env:PATH = "D:\QT\6.10.0\msvc2022_64\bin;$env:PATH"
cmd /c '"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" && qmake ..\ATSRP_Tool.pro && nmake'
```

建议使用独立构建目录，避免把中间文件写进仓库根目录。

## 自动测试

测试工程位于 `tests/ATSRP_Tool_Tests.pro`，覆盖任务主页、页面导航、渐进披露、
紧凑窗口、脚本 CRUD、JSON 往返、重名检查、事件编辑、回放时序、暂停恢复、停止响应、
安全退出、键鼠录制范围、快捷键、窗口过滤、回放守卫、窗口锚点、数据库迁移、审计、
脚本标签/搜索/复制、文本/按键/注释/等待步骤、热键解析/注册、运行报告和相对坐标。

```powershell
New-Item -ItemType Directory -Force build-tests | Out-Null
Set-Location build-tests
$env:PATH = "D:\QT\6.10.0\msvc2022_64\bin;$env:PATH"
cmd /c '"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" && qmake ..\tests\ATSRP_Tool_Tests.pro -o Makefile && nmake'
.\release\tst_atsrp_tool.exe -o result.txt,txt
```

测试会把数据库、`QSettings` 和临时文件写到 `build-tests\release\test-workdir`，
不会读写 `%APPDATA%\ATSRP` 下的真实脚本库。当前套件为 87 项；退出码为 `0` 且
`Totals: N passed, 0 failed` 才算通过。详细约定见
[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md)。

Windows GitHub Actions 工作流见
[.github/workflows/windows-ci.yml](.github/workflows/windows-ci.yml)（构建测试 + 应用）。

发布前校验版本/资源一致性：

```powershell
powershell -ExecutionPolicy Bypass -File .\packaging\verify-version.ps1 -Version 1.5.0
```

## 生成发布包

```powershell
powershell -ExecutionPolicy Bypass -File .\packaging\build-release.ps1 -Version 1.5.0
```

脚本会使用 `windeployqt` 生成便携目录和 ZIP，并附带可用的 VC++ 运行库安装器。若机器安装了 Inno Setup，可使用 `packaging/ATSRP_Tool.iss` 生成 EXE 安装程序。

## 项目结构

```text
data/       脚本文档、元数据、JSON、SQLite、数据路径
driver/     键鼠 Hook、窗口工具、每脚本快捷键
service/    录制/回放编排、安全守卫、审计、诊断、运行报告
ui/         主题、状态指示、回放守卫、脚本事件编辑
tests/      QtTest 单元/集成测试与手工 E2E
packaging/  构建、版本校验、安装、卸载和 Inno Setup 配置
.github/    Windows CI
docs/       开发指南
```

## 已知限制

- 仅支持 Windows x64。
- 事件编辑器支持改间隔/坐标/键码、插入等待/文本/按键/注释、撤销/重做；不支持复制/多选事件。
- 文本/按键步骤已实现 Unicode/`SendInput` 注入，但**真实 Notepad/Edge 文本 E2E 尚未完成**；
  部分输入法、管理员权限窗口或受保护应用可能不生效。
- 回放无法向权限高于 ATSRP 的窗口注入输入。
- 回放前会校验目标进程/窗口和逐事件锚点，但**无法校验同一应用内的页面、标签页或控件布局**；
  仍建议用窗口范围录制，并在回放前恢复窗口位置、页面状态和显示器布局。
- 尚不支持 UI Automation 控件选择器、图像/OCR 和变量/CSV；复杂页面仍建议用键盘路径或重新录制。
- 窗口相对坐标只做**左上角平移**，窗口缩放不会按比例缩放事件坐标；大小变化/DPI 变化仍要求确认。
- 包含桌面/任务栏点击的旧脚本会被阻断；请打开目标窗口后用“指定窗口”重新录制。
- 没有逐事件窗口锚点的旧脚本需要输入脚本名称才能强制回放；建议重新录制。
- `secure_delete` 只清理当前数据库页；备份、导出 JSON、WAL/journal 不在承诺范围内，
  敏感脚本请自行加密保管。
- 回放没有“识别页面内容”的能力，也不会自动修复脚本；它只按录制的事件回放。
- 录制期间会捕获当前桌面或目标窗口的键鼠操作，请勿录制密码等敏感内容。
- 托盘菜单目前没有自动化 UI 测试；如遇托盘不显示，请从主窗口“活动”页查看日志。
- 定时任务只在当前用户登录时运行，锁屏/未登录/提权窗口/受保护应用可能无法注入；任务使用创建时的 EXE 路径。
- 当前没有代码签名和自动更新，首次运行可能触发 Windows SmartScreen 提示。

## 开发与许可

- [开发文档](docs/DEVELOPMENT.md)介绍架构、编译环境、数据隔离和发布步骤。
- [版本历史](CHANGELOG.md)列出各版本的功能和修复。
- 源码采用 [MIT 许可证](LICENSE)。

仓库从 1.5.0 开始集中维护源码和发布包。历史标签 `v1.5.0` 保留原来的便携目录，若需编译该版本，请下载上方的专用源码压缩包。
