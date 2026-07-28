# 无人永生 简体中文汉化

*The Operative: No One Lives Forever* 的简体中文汉化工程,基于
[NOLF Modernizer](https://github.com/haekb/nolf1-modernizer)。

包含译文、渲染代理、启动器、玩家工具,以及对 Modernizer 客户端 DLL 的
性能与排版补丁。

**本仓库不提供游戏本体,也不提供任何游戏文件。** 所有游戏派生的产物
(REZ 封包、CRES.dll、CSHELL.dll)都在你自己的正版安装上本地生成。

---

## 我想……

**玩汉化版** —— 去 Releases 下载发布包。安装步骤、已知问题、作弊码都在
**[RELEASE-zh.md](RELEASE-zh.md)**,建议先看一眼「已知问题」那一章。

**改译文、换字体、改键位** —— 用发布包里的 `NOLF_CN_Toolkit.exe`。单个
exe,不需要装任何东西。用法见 [RELEASE-zh.md 第六章](RELEASE-zh.md)。

**从零重建整个工程** —— 见 **[docs/REBUILD.md](docs/REBUILD.md)**。
只要有本仓库和一份正版游戏就够了。

**了解踩过哪些坑** —— 见 **[docs/pitfalls-zh.md](docs/pitfalls-zh.md)**。
性能、排版、文本导入、构建工具链,每一条都是实际发生过的。

**知道能不能拿去用** —— 见 **[LICENSING.md](LICENSING.md)**。仓库里不是
同一个许可,`patches/` 那部分受上游 EULA 约束,不能自由使用。

---

## 这个工程解决了什么

### 4K 掉到 23 帧

CRES 字符串 `id 3763` 的值是 `Chinese` 而非 `english`,导致
`InterfaceResMgr::InitFonts()` 走进非英文分支:引擎放弃 PCX 点阵字体图集,
改用 LithTech 引擎字体,也就是**每段文字、每一帧、GDI 画到 DirectDraw 表面**。
HUD 每帧都在画,代价是持续的。

采样 30 秒:`nvd3dum`(显卡用户态驱动)中文 22.42 秒 / 英文 0.79 秒,
而汉化代理自身代码只占 0.09 秒。

修法是让 HUD 与氧气字体继续用点阵图集 —— 英文分支本来就只给这两个字体
`LTF_INCLUDE_NUMBERS | LTF_INCLUDE_SYMBOLS_*`,只要数字和符号,不需要中文字形。

定位过程里,基于读代码的推断**连着错了八次**。真正解决问题的是采样分析器和
对字符串表的机械二分。

### 高分屏排版

引擎的 UI 布局常量是 640×480 逻辑单位,而文字度量是设备像素。点阵字体时代
两者近似相等,换成按分辨率放大的引擎字体后假设全线崩塌,一共找到**十二处**
混用,分三批修完:菜单行距、底部提示条、定宽文本控件、消息框、对话框尺寸与
内边距、选项换行宽度、任务简报宽度……

统一入口是 `CInterfaceResMgr::LayoutToPixels(int)`。新增两个 cvar:
`FontScale`(字号倍率)与 `MenuRowScale`(菜单行距),都可实时调整。

### 玩家可自行修改译文与字体

`NOLF_CN_Toolkit.exe` 是个三合一工具:文本翻译、游戏字体、按键设置。
**单文件,没有运行时依赖** —— 不需要 .NET SDK、不需要 Python,也不需要
`LithRez.exe` 或独立的打包器。

- 替换 REZ 条目只是「写数据 + 改目录项的 offset/size」,不必解包重打包
- 字符串资源按 16 条一块整块改写,**先读原块再填** —— 封包里有 471 条
  字符串不在译文表里,不先读就会被清空
- 写完**重新打开产物,逐条比对内容**,校验不通过就不碰游戏目录里的封包
- 换字体时会拿**你译文里真正出现过的每一个汉字**去查覆盖,缺字直接列出来

---

## 目录

```
src/            代理、启动器、命令行打包器的源码
  toolkit/      三合一小工具(C# 5 / WinForms,零依赖)
patches/        对 Modernizer CShell 的补丁(13 个文件,439 行)
tools/          构建脚本、REZ / CRES 工具、发布前核验
translations/   译文表(四列 TSV,UTF-8)
assets/fonts/   NCN01 字体(Source Han Sans SC,OFL 1.1)
docs/           重建指南与踩坑记录
```

---

## 许可

仓库里**不是同一个许可**,详见 **[LICENSING.md](LICENSING.md)**:

| 部分 | 许可 |
|---|---|
| `src/`、`tools/`、构建脚本 | MIT |
| `patches/modernizer_cshell/` | NOLF 源码 EULA,**不能**自由使用 |
| `assets/fonts/*.otf` | SIL OFL 1.1 |
| 译文 `english` 列 | 游戏原文,版权属原权利人 |

游戏本体、材质、音频、视频、存档等一概不在本仓库中,也不应被提交进来。
详见 [NOTICE.md](NOTICE.md)。

---

## 致谢

- [haekb](https://github.com/haekb) 与 NOLF Modernizer 的贡献者 ——
  他在上游 README 里专门写了一节 Localization,说明并鼓励社区做本地化,
  本项目正是沿着那条路径做的
- Monolith Productions,原作
- Adobe,Source Han Sans
