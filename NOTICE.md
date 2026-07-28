# 关于本仓库内容的说明

## 不包含、也不应被提交的东西

本仓库只放本项目自有的源码、脚本、文档、译文,以及可再分发的字体。

**不要**提交以下内容:

- `NOLF_CN_GDI.REZ` 或任何 `.rez` 封包
- 提取出的 `CRES.dll`、`CSHELL.dll`,编译出的代理 DLL、EXE、目标文件
- `FontData.fnt`、游戏原始文件、材质、音频、视频、存档、日志
- Modernizer 的二进制发布件

`.gitignore` 已按此配置。所有游戏派生产物都应在使用者本地、
从其自有的正版安装生成,做法见 [docs/REBUILD.md](docs/REBUILD.md)。

## 包含的第三方内容

**字体**:`assets/fonts/` 下是 Source Han Sans SC(思源黑体)2.005,
Adobe 出品,SIL Open Font License 1.1。内部字体名已按 OFL 第 3 条要求
改为 `NCN01`(`Source` 是保留字体名称)。许可证全文见
[licenses/OFL.txt](licenses/OFL.txt)。

**游戏原文**:`translations/NOLF_en_zh.tsv` 的 `english` 一列是从游戏资源中
导出的原文,版权属于原作者与发行方。收录于此是为了让译者能对照原句工作。
如果权利方认为不妥,请提 issue,会予以移除。

## 上游

Modernizer 客户端 DLL 的补丁基于
[haekb/nolf1-modernizer](https://github.com/haekb/nolf1-modernizer)
commit `0fbeba9`,其许可条款以上游仓库为准。
