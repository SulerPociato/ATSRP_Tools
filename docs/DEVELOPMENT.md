# ATSRP Tool 开发文档

本指南介绍源码结构、构建和发布流程。使用方法见 [README](../README.md)。

## 1. 项目概览

ATSRP Tool 是 Windows x64 桌面键鼠录制/回放工具，使用 C++17、Qt 6 Widgets、
SQLite 和 Win32 低级钩子实现。应用以任务优先界面组织为“主页 / 脚本 / 活动”三页。

- 当前版本：`1.5.0`
- 支持平台：Windows 10/11 x64
- 构建方式：qmake + MSVC 2022（无 CMake）
- 测试框架：QtTest

## 2. 环境要求

| 组件 | 版本 / 路径 |
|---|---|
| Qt | 6.10.0，`msvc2022_64` 套件，默认 `D:\QT\6.10.0\msvc2022_64` |
| 编译器 | Visual Studio 2022，MSVC 14.44 或更新 |
| 构建工具 | qmake、nmake（随 Qt / VS 提供） |
| 打包 | `windeployqt`；可选 Inno Setup 6 |

构建脚本默认值可在命令行覆盖：

```powershell
.\packaging\build-release.ps1 -QtRoot "D:\QT\6.10.0\msvc2022_64" -VsVars "C:\...\vcvars64.bat"
```

## 3. 目录结构

```text
ATSRP_Tool.pro          应用工程（qmake）
main.cpp                应用入口、应用名/版本、主题
mainwindow.h/.cpp/.ui   主窗口与界面状态机
data/                   事件模型、JSON、SQLite、回放参数
driver/                 Win32 钩子、窗口枚举、全局快捷键
service/                业务编排、回放线程、时序与输入过滤
ui/                     主题、状态指示、事件编辑对话框
tests/                  QtTest 工程与用例
packaging/              发布、安装、卸载、Inno Setup
docs/                   开发指南
resources/              qrc 与 SVG 图标
```

生成目录（`build/`、`build-*/`、`dist/`、`.packaging-build/`）均被 `.gitignore`
忽略，不应提交。

## 4. 架构与数据流

### 4.1 分层

- **driver**：不理解业务。`EventDriver` 注册 `WH_MOUSE_LL` / `WH_KEYBOARD_LL`
  并每 10 ms 采样鼠标位置；`WindowHelpers` 提供窗口枚举与根窗口判断；
  `HotkeyManager` 通过 `RegisterHotKey` + 原生事件过滤器转发快捷键。
- **data**：`EventData` 是唯一事件模型；`ScriptDocument` 负责文件格式校验与
  序列化；`ScriptFileService` 负责 UTF-8 JSON；`ScriptManager` 是唯一的 SQLite
  访问点，每个实例使用独立连接名。
- **service**：`CoreService` 编排录制、回放、脚本操作和错误信号；
  `PlaybackWorker` 运行在独立 `QThread` 中，按时间戳、速度、循环和附加延迟
  执行事件；`InputFilters` 提供可单测的纯输入过滤函数；`PlaybackSafety`
  负责环境快照、回放评估、目标窗口激活；`AuditLog`/`Diagnostics` 负责审计与诊断。
- **ui / mainwindow**：只保存视图状态（当前页、模式、披露、选中脚本），
  业务状态以 `CoreService` 为准；不直接访问数据库或钩子；`PlaybackGuardDialog`
  负责回放前检查、确认与倒计时。

### 4.2 录制

1. 主页或全局快捷键触发 `MainWindow`，读取录制范围（全部桌面 / 指定窗口）。
2. `CoreService::startRecording()` 调用 `EventDriver::startCapture()`；钩子失败时
   不进入录制状态，错误经 `errorOccurred` → 活动日志 + 内联提示。
3. 键鼠事件经 `eventCaptured` 追加到 `CoreService` 的内存列表；鼠标移动由定时器
   采样，和钩子事件共用同一套范围过滤（自身进程、目标根窗口）。
4. 停止时移除热键尾部事件（`Ctrl`/`Alt`/`F9`/`F10`），避免回放自我触发；若开启
   自动保存，使用时间戳名称并通过 `ScriptFileService::uniqueName` 去重后写入 SQLite。
5. 每个事件记录窗口锚点（`windowProcess`/`windowClass`/`windowHandle`）；目标窗口、
   屏幕签名、录制时间/时长写入 `ScriptMetadata`，随脚本保存。

### 4.3 回放

1. `MainWindow::beginGuardedPlayback()` 读取脚本和元数据，调用
   `PlaybackSafety::evaluate()` 做静态检查并弹出 `PlaybackGuardDialog`。
   Block 不允许勾选覆盖；Confirm 需要显式确认；倒计时结束才接受。
2. 窗口范围脚本先激活目标窗口并复核前台；成功后隐藏 ATSRP，再调用
   `CoreService::startPlayback(document, enforceStart=true)`。任一步失败都
   不注入事件并恢复窗口。
3. `CoreService` 复制事件、递增回放代次，把事件/元数据/enforce 标志投递到回放线程。
4. 工作线程在事件之间等待 `playbackDelayMs()` 计算出的间隔；暂停时在条件变量上
   等待，单步只放行一个事件，停止会唤醒等待并退出。
5. 旧代次线程在下一个检查点发现代次不匹配会静默退出；`CoreService` 只接受当前
   代次的 `playbackFinished` / `playbackError`。
6. 每个按键按下/释放、鼠标按下、滚轮注入前，`EventDriver::playEvent()` 校验
   事件窗口锚点；进程/窗口类/可用 HWND 不匹配立即返回错误，worker 停止。
7. 回放结束、出错或用户停止都会回到 `Stopped`，UI 恢复窗口和“就绪”。

### 4.4 脚本持久化

- 默认数据库：`%APPDATA%\ATSRP\ATSRP_Tool\scripts.db`。
- 测试/便携场景可用环境变量 `ATSRP_DATA_DIR` 覆盖数据目录；目录不存在时自动创建。
- `scripts` 表保存事件、元数据、标签、快捷键、定时设置与时间戳。1.5.0 使用 `PRAGMA user_version=4`。
- 旧库缺列时先检查完整性和创建备份，再在事务中补齐字段。完整性检查发现异常时进入只读模式，备份失败时保留原表结构。
- 打开库后执行 `PRAGMA busy_timeout=3000`、`PRAGMA secure_delete=ON`。
- 文件格式为版本化 JSON（`format: atsrp-script`, `version: 1`），导入时校验
  格式、版本、事件类型、非空名称和非空事件；`metadata` 和事件
  `windowProcess/windowClass/windowHandle` 为可选字段，旧文件可读。

### 4.5 审计与诊断

- `audit.log` 在数据目录，1 MiB 轮转为 `.1`；只记动作、脚本 ID、目标进程、
  检查结果，控制字符替换，单条 ≤300 字符；不含脚本名/按键/坐标。
- 启动自检写活动页：数据目录、DB 状态、脚本数、元数据模式、快捷键、屏幕签名。
- “导出诊断”生成文本（`Diagnostics::buildReport`），用户名路径替换为
  `%USERPROFILE%`，审计尾部最多 50 行。

## 5. 构建

### 5.1 应用

```powershell
$env:PATH = "D:\QT\6.10.0\msvc2022_64\bin;$env:PATH"
cmd /c '"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" && qmake ..\ATSRP_Tool.pro -o Makefile && nmake'
```

在 `build\` 子目录执行时输出为 `build\release\ATSRP_Tool.exe`。直接在仓库根目录
执行会污染工作区，建议使用独立构建目录。Qt Creator 用户打开 `ATSRP_Tool.pro`，
选择 Qt 6.10 MSVC 2022 64-bit Release 套件即可。

### 5.2 测试

从仓库根目录建立并进入单独的 `build-tests` 文件夹后执行以下命令。

```powershell
$env:PATH = "D:\QT\6.10.0\msvc2022_64\bin;$env:PATH"
cmd /c '"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" && qmake ..\tests\ATSRP_Tool_Tests.pro -o Makefile && nmake'
.\release\tst_atsrp_tool.exe -o result.txt,txt
```

退出码 `0` 且 `Totals: N passed, 0 failed` 才算通过。

### 5.3 发布包

返回仓库根目录后执行以下命令。

```powershell
powershell -ExecutionPolicy Bypass -File .\packaging\build-release.ps1
```

脚本会清理并重建 `.packaging-build`，输出 `dist\ATSRP_Tool\` 与
`dist\ATSRP_Tool-1.5.0-win64.zip`，并调用 `windeployqt --release --compiler-runtime`。
如需安装器，安装 Inno Setup 6 后编译 `packaging\ATSRP_Tool.iss`。

## 6. 测试约定

### 6.1 数据隔离

测试**不得**写入真实用户数据：

- `tests/tst_mainwindow.cpp` 的 `main()` 在创建窗口前调用
  `TestPaths::prepareEnvironment()`，把 `ATSRP_DATA_DIR` 指向
  `<build>\release\test-workdir\data`，并把 `QSettings` 改为该目录下的 INI 文件。
- 每个用例前 `init()` 删除测试数据库并清空设置；文件/数据库用例使用
  `TestPaths::makeTempDir()` 创建**工作区内**的临时目录，不依赖 `%TEMP%`。
- 子进程用例继承同一 `ATSRP_DATA_DIR`，不会污染父进程之外的位置。

### 6.2 新增用例

1. 先写失败用例，确认失败原因是产品行为而不是测试环境。
2. 使用稳定的 `objectName` 查找控件；断言可见性、文案、启用状态和状态转换，
   不要只断言控件存在。
3. 时间敏感用例使用 `QTRY_*` / `QSignalSpy::wait`，不要依赖固定 `sleep`。
4. 避免真实注入键鼠：需要“耗时回放”时使用 `QCursor::pos()` 上的 `MOUSE_MOVE`；
   真实录制/回放放入手工验收。
5. 每个缺陷修复至少配一个回归用例，并在测试报告中记录“修复前失败、修复后通过”。

### 6.3 不可自动化部分

低级全局钩子、真实前台窗口过滤、多显示器/DPI、安装器行为需要真实桌面会话，
请参照[手工验收步骤](../tests/manual/README.md)在独立测试环境中完成。

## 7. 调试

- **活动页**：所有 `CoreService::logMessage` 与 `userError` 都会带时间写入。
- **内联横幅**：普通消息 6.5 秒自动消失；错误保留到用户关闭。
- **数据库打不开**：确认 `%APPDATA%\ATSRP\ATSRP_Tool` 可写，或设置
  `ATSRP_DATA_DIR` 到可写目录；错误会同时出现在活动页和状态栏。
- **快捷键无效**：`RegisterHotKey` 失败通常是被其他程序占用；界面按钮仍可用。
  检查 `HotkeyManager::registerHotkeys()` 的错误信号。
- **钩子失败**：以管理员权限运行的程序可能拒绝低级钩子；确认没有安全软件拦截。
- **回放无响应**：确认目标窗口未被最小化/提权；停止由条件变量唤醒，正常应在
  一个事件周期内返回。

## 8. 发布流程

1. 更新 `main.cpp`、`README.md`、`packaging/ATSRP_Tool.iss`、
   `packaging/build-release.ps1` 中的版本号。
2. 更新 `CHANGELOG.md`。
3. 干净构建应用与测试，运行完整套件。
4. 执行 `build-release.ps1`，启动 `dist\ATSRP_Tool\ATSRP_Tool.exe` 冒烟。
5. 提交并推送；在另一目录从远端重新克隆，按本文档构建并跑测试，确认线上可复现。
6. 在通过验证的源码提交上建立新版本标签，在 [Releases](https://github.com/SulerPociato/ATSRP_Tools/releases) 上传便携 ZIP 和 `SHA256SUMS.txt`。下载后复核文件哈希，更新 README 的下载链接。
7. 保持主分支只存源码、资源和文档。不要提交录制文件、原始测试输出或本机配置。

## 9. 代码约定

- C++17，Qt 6 Widgets；不使用异常做业务控制流。
- 用户可见文本使用中文；日志与错误信息也应可直接展示。
- 业务状态只在 `CoreService` 维护；窗口只保存视图状态。
- 跨线程信号使用队列连接；工作线程不直接操作 UI。
- 每个 `ScriptManager` 使用独立连接名，析构时关闭并移除连接。
- 新增源文件必须同时加入 `ATSRP_Tool.pro` 与 `tests/ATSRP_Tool_Tests.pro`。
- 保持 Windows x64 单平台；不引入网络、云状态或移动端代码。
