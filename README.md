# 《秘密特工：无人永生》简体中文汉化

*The Operative: No One Lives Forever*（NOLF）的简体中文汉化，基于 [NOLF Modernizer](https://github.com/haekb/nolf1-modernizer)。

2.0 沿用 1.0 的译文，文字显示部分全部重做。

## 当前状态

- **2.0.2**：详见[Releases](https://github.com/jyh9521/NOLF-CN/releases)。修正了没装高清贴图包时，场景里的中文图片被放大、只露出一角的问题。
- **1.0**：旧方案的最后一个版本，见 [v1.0 发布页](https://github.com/jyh9521/NOLF-CN/releases/tag/v1.0)和[当时的文档](docs/history/v1.0/)。
- **支持的游戏**：GOTY 版，或已升级到 1.004 的游戏。启动器会检查 `lithtech.exe`，版本不对会直接提示。
- **系统**：Windows 10 1903 或更高版本。

## 2.0 改了什么

| 项目 | 1.0 | 2.0 |
| --- | --- | --- |
| 中文编码 | 代理 DLL 拦截文字调用，用替代编码中转 | 游戏进程直接使用 UTF-8 |
| 文字绘制 | 每段文字每帧用 GDI 画到表面上 | 字形缓存在贴图里，由显卡绘制 |
| 界面排版 | 逐处换算 640×480 坐标，容易遗漏 | 所有界面画在同一块虚拟画布上，统一缩放 |
| 字体 | 全部用思源黑体 | 按原版英文字体的风格配了四套开源字体 |
| 图片文字 | 保留英文 | 312 张图片按原有风格重绘成中文，另有高清版 |
| 换行 | 译文里写死 | 按实际宽度自动换行 |
| 鼠标视角 | 要手动打开“旧版鼠标观察” | 默认可用 |
| 安装 | 覆盖游戏文件，两个启动器 | 只新增文件，一个启动器 |

存档名、聊天和控制台支持输入中文。

## 使用

1. 在 [Releases](https://github.com/jyh9521/NOLF-CN/releases) 下载 `NOLF_CN_2.0.2.7z`，解压后把 `无人永生.exe` 和 `NOLF_CN` 文件夹放进游戏根目录（和 `lithtech.exe` 同级）。
2. 运行 `无人永生.exe`。

详细说明、已知问题、高清贴图和作弊码见[玩家说明](RELEASE-zh.md)。

## 仓库结构

| 路径 | 说明 |
| --- | --- |
| `translations/` | 译文表、图片文字表和格式说明 |
| `patches/modernizer.patch` | 对 Modernizer 客户端的全部改动 |
| `src/` | 启动器 |
| `assets/fonts/` | 四套游戏字体 |
| `assets/image-fonts/` | 重绘图片用的十套字体 |
| `tools/` | 构建脚本、REZ 封包工具、字符串表工具、图片重绘工具、字体生成工具 |
| `docs/` | [重建指南](docs/REBUILD.md)、[技术说明](docs/technical-zh.md)、1.0 的历史文档 |

## 许可

各部分许可不同，不是整体 MIT，详见 [LICENSING.md](LICENSING.md)。仓库不包含任何游戏本体文件。

感谢 Monolith Productions、[NOLF Modernizer](https://github.com/haekb/nolf1-modernizer) 的作者 haekb、[dinputto8](https://github.com/elishacloud/dinputto8) 的作者 Elisha Riedlinger，以及[各套开源字体](licenses/THIRD-PARTY.txt)的作者。
