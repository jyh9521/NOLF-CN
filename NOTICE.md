# 仓库内容与第三方声明

## 不包含、也不应提交的内容

本仓库仅收录项目自研的源码、脚本、文档、译文以及允许再分发的开源字体。

> [!WARNING]
> 请**不要**向本仓库提交以下内容：
>
> - 任何 `.rez` 封包
> - 提取出的 `CRES.dll`、`CSHELL.dll`，以及编译生成的 DLL、EXE、目标文件
> - `FontData.fnt`、游戏原始文件、材质、音频、视频、存档或运行日志
> - Modernizer 的二进制发布件

`.gitignore` 已按上述规则配置。所有游戏派生产物都应在使用者本地、基于其自有的正版安装生成，具体方法见 [docs/REBUILD.md](docs/REBUILD.md)。

## 包含的第三方内容

- **字体**：`assets/fonts/` 里的字体由 Noto Sans SC、Noto Serif SC 和 ZCOOL QingKe HuangYou 修改并改名，采用 SIL Open Font License 1.1。来源见 [assets/fonts/README.md](assets/fonts/README.md)，许可全文见 [licenses/OFL.txt](licenses/OFL.txt)。
- **图片用字体**：`assets/image-fonts/` 里的十套字体同样由 OFL 1.1 字体裁剪并改名，来源见 [assets/image-fonts/README.md](assets/image-fonts/README.md)。
- **游戏原文**：`translations/NOLF_en_zh.tsv` 的 `english` 列是从游戏资源中导出的原文，`translations/images.txt` 里的原文抄自游戏图片，版权属于原作者与发行方。收录于此是为了方便译者对照原句工作。如权利方认为不妥，请提 Issue，我们会予以移除。

## 上游项目

Modernizer 游戏代码的补丁基于 [haekb/nolf1-modernizer](https://github.com/haekb/nolf1-modernizer) commit `0fbeba9`，其许可条款以上游仓库为准。

补丁里的部分修复参考了以下项目：

- [DanielGibson/nolf1-modernizer](https://github.com/DanielGibson/nolf1-modernizer)：弹药记忆、关闭弹出文字、瞄准镜黑边
- [StenApp/nolf1-modernizer](https://github.com/StenApp/nolf1-modernizer)：空指针、未初始化变量和数组越界
- [nolffan/nolfsrc](https://github.com/nolffan/nolfsrc)：音乐停止后无法重新播放的原因

`translations/JUKEBOX.TXT` 译自 Modernizer 源码中的 `Jukebox.txt`。

构建出的安装包还会包含 Modernizer、dinputto8 和 SDL2 的文件，说明见 [licenses/THIRD-PARTY.txt](licenses/THIRD-PARTY.txt)。
