# ATSRP Tool 1.5.0

Windows 10/11 x64 桌面键鼠录制/回放工具，带安全回放守卫、脚本编辑、快捷键/托盘、运行报告和定时任务。

## 下载

- 便携目录：直接运行 `ATSRP_Tool.exe`
- 压缩包：`ATSRP_Tool-1.5.0-win64.zip`
- 校验：`SHA256SUMS.txt`

```text
961CAEDAD37845FFDD519D2EDDE6558EA9789460866DA98BFD869FEA690AF3C8  ATSRP_Tool/ATSRP_Tool.exe
57C9811EAE9D1FEB03B70B1031BE1A1D5FDA474790BFCD394F5562FC5CF0DED0  ATSRP_Tool-1.5.0-win64.zip
```

## 安装

便携：

```text
解压 ZIP，运行 ATSRP_Tool.exe
```

安装到 `%LOCALAPPDATA%\ATSRP_Tool`：

```powershell
powershell -ExecutionPolicy Bypass -File .\install.ps1
```

卸载：

```powershell
powershell -ExecutionPolicy Bypass -File .\uninstall.ps1
```

卸载不会删除 `%APPDATA%\ATSRP` 下的脚本数据库。

## 主要功能

- 全局键鼠录制/回放，全部桌面或指定窗口；
- 窗口相对坐标、回放前检查、3 秒倒计时、逐事件窗口校验；
- 脚本搜索/标签/复制；步骤编辑、文本/按键/注释/等待、撤销/重做；
- 每脚本快捷键、托盘快速运行、本地运行报告；
- **每日定时运行**：脚本设置里勾选后由 Windows 任务计划程序启动；
- 无人值守 CLI：`ATSRP_Tool.exe --run <脚本ID> --scheduled`；
- 旧库迁移备份、审计、自检、诊断。

完整说明见源码仓库的
[README](https://github.com/SulerPociato/ATSRP_Tools_SourceCode/blob/main/README.md)
和 [1.5.0 测试报告](https://github.com/SulerPociato/ATSRP_Tools_SourceCode/blob/main/docs/testing/2026-11-30-test-report-1.5.0.md)。

## 定时任务注意事项

- 只支持“指定窗口”录制的脚本；
- 只在当前用户登录时运行（`/IT`），锁屏/提权/受保护窗口可能失败；
- 任务使用创建时的 EXE 路径，移动或重装后需在脚本设置里重新保存；
- 卸载不会自动删除任务，请先在脚本设置里取消定时；
- 成功/失败写运行报告，任务计划程序历史可看退出码。

## 已知限制

- 仅 Windows x64；
- 坐标回放不识别页面/控件；同进程换页、窗口缩放、输入法差异仍可能失败；
- 文本/按键注入尚未完成所有输入法/管理员窗口的真实 E2E；
- 无 UI Automation/OCR/变量/CSV；
- 无代码签名/自动更新，首次运行可能触发 SmartScreen。

## 源码与许可

- 源码：https://github.com/SulerPociato/ATSRP_Tools_SourceCode
- 版本：`v1.5.0`
- 许可：[MIT](LICENSE)
