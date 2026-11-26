# 《无人永生》简体中文汉化

*The Operative: No One Lives Forever*（NOLF）的简体中文汉化与可重建工程，基于 [NOLF Modernizer](https://github.com/haekb/nolf1-modernizer)，包含结构化译文、中文渲染代理、启动器、玩家工具与引擎排版补丁。

## 支持版本与当前状态

- **当前版本**：**v1.0**
- **支持基线**：**NOLF GOTY + Modernizer 1.006 Patch 4**（未在其他游戏版本或 Modernizer 版本上验证兼容性）
- **当前进展**：已修复 HUD 与氧气字体的性能路径，并修正了多处高分屏排版问题；但文字密集界面、高分辨率装备选择以及部分引擎原生场景仍存在已知限制。

> [!IMPORTANT]
> 下载和安装前，建议先阅读[发布说明与已知问题](RELEASE-zh.md)，了解各分辨率下的体验取舍与常见问题处理方式。

## 下载与安装

前往 [v1.0 发布页](https://github.com/jyh9521/NOLF-CN/releases/tag/v1.0) 下载附件 `1.0.7z`。

1. 准备好游戏本体，退出正在运行的游戏，并备份将被覆盖的文件。
2. 将发布包中的**全部内容**复制到游戏根目录（与 `lithtech.exe` 同级），按提示合并并替换。
   > 不要只复制中文 REZ 文件，本补丁依赖随包附带的完整 Modernizer 运行时。
3. 使用随包附带的汉化启动器进入游戏：
   - 追求画面与文字边缘清晰，选**原生分辨率**启动器；
   - 追求菜单流畅与装备界面正常显示，选 **1080p** 启动器。
4. 若进游戏后鼠标无法控制视角，请开启 **控制 → 鼠标 → 旧版鼠标观察**。改键请使用随包附带的 `NOLF_CN_Toolkit.exe`。

玩家工具为单文件程序，无需安装 Python、.NET SDK 或独立的 REZ 打包器。完整的画面设置、高清材质包搭配与工具说明见 [RELEASE-zh.md](RELEASE-zh.md)。

## 已知限制

- **文字密集界面掉帧**：菜单、任务简报等文字较多的界面仍会出现掉帧，分辨率越高越明显（HUD 性能路径已修复，但不覆盖所有菜单界面）。
- **分辨率取舍**：1080p 下中文字边缘较粗糙；高于 1080p 时装备候选列表可能不可见，可先用 1080p 启动器选好装备并存档，再切回原生分辨率读档游玩。
- **特定场景动态光照掉帧**：个别场景的严重掉帧源于 LithTech 引擎本身在 64 位 Windows 上的旧问题，与汉化无关。
- **高清材质包内存上限**：X4 高清材质包接近 10 GB，32 位进程仍可能触发内存不足；X4 / X2 材质包与必需修复包的组合方式详见 [RELEASE-zh.md](RELEASE-zh.md)。

## 技术概览

- **中文渲染**：代理 DLL 拦截引擎的 ANSI 文字绘制调用并转为 Unicode 渲染，使用基于思源黑体 SC 改名而来的 `NCN01` 字体。
- **引擎补丁**：Modernizer 客户端补丁让 HUD 数字与符号继续走点阵图集快路径，并统一了 640×480 逻辑布局单位到设备像素的换算。
- **译文与工具**：译文以四列 TSV 维护；写入 `CRES.dll` 字符串资源时按 16 条整块读写，完整保留不在译文表中的原始字符串。玩家工具写回 REZ 前会重新打开产物逐条比对，换字体时也会按译文中实际出现的全部汉字检查字形覆盖。

完整的排查过程、性能采样数据与排版定位记录见[踩坑记录](docs/pitfalls-zh.md)。

## 从源码重建

只要有本仓库和一份正版游戏，即可在本地从零重建完整汉化包，详细步骤见 [docs/REBUILD.md](docs/REBUILD.md)。

- **环境要求**：NOLF GOTY、指定版本的 Modernizer、MSVC v142（VS2019）x86 工具链、Python 3，以及构建发布包所需的 `LithRez.exe`。
- **重建流程**：Modernizer 源码与补丁 → 客户端 DLL → 中文渲染代理 → 译文与 REZ → 启动器与玩家工具 → 发布核验。
- **注意事项**：
  - 上游 Modernizer 源码基线固定在重建文档指定的 commit，请勿直接替换为最新分支；
  - 所有游戏派生的 REZ、CRES / CSHELL DLL 均需在自己的安装上本地生成，本仓库不提供任何游戏本体文件；
  - 若源码路径包含非 ASCII 字符，请按重建文档使用目录联接（Junction），不要复制出另一份源码树。

## 仓库结构与文档

| 路径 | 说明 |
| --- | --- |
| `src/` | 渲染代理、启动器、命令行打包器与玩家工具源码 |
| `patches/modernizer_cshell/` | Modernizer 客户端补丁（13 个文件） |
| `translations/` | 结构化译文 TSV 与格式说明 |
| `tools/` | 构建、资源处理与发布核验脚本 |
| `assets/fonts/` | `NCN01` 字体与来源说明 |
| `docs/` | 从零重建指南、踩坑记录与历史开发日志 |

相关文档：

- [玩家说明与已知问题（RELEASE-zh.md）](RELEASE-zh.md)
- [从零重建指南（docs/REBUILD.md）](docs/REBUILD.md)
- [踩坑与技术记录（docs/pitfalls-zh.md）](docs/pitfalls-zh.md)
- [译文表格式说明（translations/README.md）](translations/README.md)
- [许可说明（LICENSING.md）](LICENSING.md) / [仓库内容声明（NOTICE.md）](NOTICE.md)

## 致谢与许可

感谢 [haekb / NOLF Modernizer](https://github.com/haekb/nolf1-modernizer) 及其贡献者、原作开发商 Monolith Productions 以及思源黑体（Source Han Sans）的作者。

本仓库各部分采用不同许可，并非整体单一 MIT 授权：

- `src/`、`tools/` 与构建脚本：MIT 许可
- `patches/modernizer_cshell/`：受 NOLF 源码 EULA 约束
- `assets/fonts/`：SIL Open Font License 1.1
- 译文表的 `english` 列与游戏原始资源：版权归原权利人所有

完整条款请阅读 [LICENSING.md](LICENSING.md)。
