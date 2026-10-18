# 《无人永生》简体中文汉化

The Operative: No One Lives Forever 的简体中文汉化与可重建工具，基于 NOLF Modernizer，包含译文、中文渲染代理、启动器、玩家工具与引擎排版补丁。

## 支持版本与当前状态

已发布 **v1.0**，以 **NOLF GOTY + Modernizer 1.006 Patch 4** 为重建基线。其他游戏或 Modernizer 版本不作为已验证兼容版本。

已修正 HUD / 氧气字体性能路径与多处高分屏排版，但文字密集界面、高分辨率装备选择及部分场景仍有限制。下载前请阅读[发布说明与已知问题](RELEASE-zh.md)。

## 下载 / 安装

[v1.0 发布页](https://github.com/jyh9521/NOLF-CN/releases/tag/v1.0)，附件为 `1.0.7z`。

1. 准备游戏，退出运行并备份将被覆盖的文件。
2. 将发布包的全部内容复制到游戏根目录，与 `lithtech.exe` 同级，合并并替换；不要只复制中文 REZ，补丁依赖随包运行时。
3. 使用随包汉化启动器进入游戏。画面清晰优先可选原生分辨率；菜单流畅与装备界面优先可选 1080p。
4. 如鼠标无法控制视角，开启“控制 → 鼠标 → 旧版鼠标观察”。改键使用随包的 `NOLF_CN_Toolkit.exe`。

完整设置、高清材质包和操作步骤见 [RELEASE-zh.md](RELEASE-zh.md)。玩家工具为单文件程序，不需安装 Python、.NET SDK 或独立 REZ 打包器。

## 已知限制

- 菜单、任务简报等文字密集界面仍会掉帧，分辨率越高越明显；HUD 优化不代表所有文字路径都已解决。
- 1080p 下中文字边缘较粗糙；高分辨率则可能遇到装备候选列表不可见，可先在 1080p 选好装备并存档。
- 部分场景的动态光照性能问题与引擎有关，不把所有掉帧都归因于汉化。
- X4 高清材质可能触及 32 位进程内存上限；X4 / X2 材质包及修复包的组合按发布说明配置。

## 技术摘要

中文代理将 ANSI 文字绘制转为 Unicode，使用基于思源黑体 SC 的 NCN01 字体。Modernizer 补丁保留 HUD 数字与符号的点阵图集路径，并统一逻辑布局单位到设备像素的换算。

译文以四列 TSV 保存。字符串资源按 16 条整块读写，保留不在译文表中的原始字符串；玩家工具在写回 REZ 前重新打开产物比对，并按实际译文字形检查字体覆盖。

详细定位过程、性能采样与排版问题见[踩坑记录](docs/pitfalls-zh.md)，不在 README 中展开完整调查日志。

## 从源码重建

完整流程见 [docs/REBUILD.md](docs/REBUILD.md)。需要 NOLF GOTY、指定 Modernizer、MSVC v142 x86、Python 3，以及构建发布包所需的 `LithRez.exe`。

重建按以下层次进行：Modernizer 源码与补丁 → 客户端 DLL → 中文代理 → 译文与 REZ → 启动器与玩家工具 → 发布核验。上游源码基线固定在重建文档中，不直接替换为最新分支。

游戏派生的 REZ、CRES / CSHELL DLL 在自己的安装上本地生成，仓库不提供完整游戏。源码树路径有非 ASCII 字符时，按重建指南使用目录联接，不复制成另一份分叉源码树。

## 仓库结构与文档

| 路径 | 内容 |
| --- | --- |
| `src/` | 代理、启动器、打包器与玩家工具源码 |
| `patches/modernizer_cshell/` | Modernizer 客户端补丁 |
| `translations/` | 结构化译文 TSV |
| `tools/` | 构建、资源处理与发布核验 |
| `assets/fonts/` | 字体与来源说明 |
| `docs/` | 重建指南、技术调查和历史记录 |

- [玩家说明与已知问题](RELEASE-zh.md)
- [从零重建](docs/REBUILD.md)
- [踩坑与技术记录](docs/pitfalls-zh.md)
- [译文格式](translations/README.md)
- [许可](LICENSING.md) / [资源声明](NOTICE.md)

## 来源与许可

感谢 [haekb / NOLF Modernizer](https://github.com/haekb/nolf1-modernizer) 及其贡献者、原作 Monolith Productions 与思源黑体作者。

`src/`、`tools/` 与构建脚本采用 MIT；Modernizer CShell 补丁受 NOLF 源码 EULA 约束；字体遵循 SIL OFL 1.1。译文表的英文列与游戏资源归原权利人所有，不能将整个仓库理解为单一 MIT 授权。详见 [LICENSING.md](LICENSING.md)。
