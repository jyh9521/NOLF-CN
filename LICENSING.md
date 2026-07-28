# 许可说明

这个仓库里的东西**不是同一个许可**。原因很实际:它同时叠着自己写的代码、
上游项目的衍生补丁、开源字体,以及从游戏里导出的原文。下面逐层说明。

**动手复制、fork 或再分发之前,请先读完这一页。**

---

## 一览

| 部分 | 许可 | 能不能自由使用 |
|---|---|---|
| `src/`、`tools/`、构建脚本 | **MIT**(见 [`LICENSE`](LICENSE)) | 可以 |
| `patches/modernizer_cshell/` | **NOLF 源码 EULA**(见下) | **不可以**,受限 |
| `assets/fonts/*.otf` | **SIL OFL 1.1**(见 [`licenses/OFL.txt`](licenses/OFL.txt)) | 可以,但有条件 |
| `translations/NOLF_en_zh.tsv` 的 `english` 列 | 游戏原文,版权属原权利人 | **不可以** |
| `translations/NOLF_en_zh.tsv` 的 `chinese` 列 | 本项目译作 | 见下 |
| `docs/` | 本项目文档 | 可以 |

---

## 1. 本项目自己写的代码 —— MIT

包括:

- `src/toolkit/` —— 三合一小工具(C#)
- `src/cshell_proxy_smoke.cpp` / `.def` —— GDI 中文渲染代理
- `src/gdi_fullscreen_launcher.cpp` —— 启动器
- `src/cn_text_packer.cpp` —— 命令行文本打包器
- `tools/` —— 全部构建脚本与 REZ / CRES 工具

这些是从零写的,不含上游源码,采用 **MIT**。拿去用、改、再分发都可以,
保留版权声明即可。

---

## 2. `patches/` —— 受 NOLF 源码 EULA 约束,**不能**改成自由许可

这是最需要注意的一层。

[nolf1-modernizer](https://github.com/haekb/nolf1-modernizer) 的 README 明确写着:

> This code is still bound to the original EULA found in the
> NO ONE LIVES FOREVER Source Code v1.003.

也就是说上游**不是** OSI 意义上的开源项目,而是受 2001 年那份
《无人永生》源码发布 EULA 约束。`patches/modernizer_cshell/` 里的 13 个补丁
是那份源码的**衍生作品**,因此:

- 它们**不能**被重新授权为 MIT、GPL 或任何自由许可 —— 本项目没有这个权利
- 使用、修改、再分发它们,必须遵守原始 EULA 的条款
- 那份 EULA 的全文在 Modernizer 源码包的 `readme.txt` 里

**仓库里只放 patch、不放上游源码,一部分原因正是如此**:上游代码应当由使用者
自己从上游获取,并在上游的条款下使用。

好消息是,上游作者 haekb 在 README 里**专门写了一节 Localization**,
说明并鼓励社区制作本地化补丁。本项目正是按那条路径做的。

---

## 3. 字体 —— SIL Open Font License 1.1

`assets/fonts/NOLFCN-Regular.otf` 与 `NOLFCN-Bold.otf` 是
**思源黑体 SC(Source Han Sans SC)2.005** 改名而来。

- 许可全文见 [`licenses/OFL.txt`](licenses/OFL.txt)
- **改名是 OFL 的强制要求,不是本项目的选择**:`Source` 是保留字体名称
  (Reserved Font Name),衍生版本不得沿用
- OFL 明确允许再分发,所以这两个文件可以留在仓库里
- 如果你用小工具把字体换成了别的(比如微软雅黑),**那个产物只能自己用**,
  不要随补丁分发 —— 系统自带字体是有版权的

---

## 4. 译文 —— 两列两种性质

`translations/NOLF_en_zh.tsv` 是四列表,其中两列性质完全不同:

**`english` 列**是从游戏资源里导出的**原文**,著作权属于原作者与发行方。
它收录在此仅为对照翻译之用,**不授予任何权利**。

**`chinese` 列**是本项目的翻译作品。作为一部受版权保护作品的译作,它在法律上
是衍生作品——本项目可以许可自己的劳动成果,但无法凭空授予原作的权利。
实际操作上:欢迎在非商业的《无人永生》本地化用途中使用和改进,注明来源即可。

---

## 5. 不在本仓库里的东西

**本仓库不含任何游戏本体文件。** 没有 REZ 封包、没有 `CRES.dll`、
没有 `CSHELL.dll`、没有贴图音频视频。所有游戏派生的产物都必须由使用者
在**自己的正版安装**上本地生成。

这不只是许可问题,也是这个仓库的设计前提:见
[`docs/REBUILD.md`](docs/REBUILD.md)。

高清纹理包同理——那是第三方作品,请从 ModDB 自行下载。

---

## 简单版

- 想用这里的**工具和代码** → MIT,随便用
- 想用 **`patches/`** → 去看 NOLF 源码 EULA,那不是我能授权的
- 想用**字体** → OFL,注意保留字体名称条款
- 想要**游戏文件** → 这里没有,也不会有

拿不准就开个 issue 问。
