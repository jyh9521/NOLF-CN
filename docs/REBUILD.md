# 从零重建

这份文档的目标是:**只有本仓库和一份正版游戏,就能把整个汉化重新做出来。**
如果照着做不通,那是文档的缺陷,请提 issue。

游戏本体不在仓库里,也不会在。所有游戏派生的文件(REZ、CRES.dll、CSHELL.dll)
都在本地从你自己的安装生成。

---

## 0. 你需要准备的

| 项目 | 说明 |
|---|---|
| 正版 NOLF GOTY | 本仓库不提供,也不提供任何游戏文件 |
| NOLF Modernizer 1.006 Patch 4 | 上游发布包,提供 `lithtech.exe`、`Custom/MODERNIZER.REZ` 等 |
| Visual Studio Build Tools | 需勾选 **MSVC v142(VS2019)** 与 x86 工具链 |
| Python 3 | 供 `tools/` 下的脚本使用 |
| `LithRez.exe` | NOLF SDK 里的封包工具,也随 Modernizer 源码树分发。**只有构建发布包时要用**,玩家运行小工具不需要 |

编小工具**不需要 .NET SDK** —— 用的是 Windows 自带的 csc.exe,见第 6 节。

**为什么必须是 v142**:项目按 v142 编写,上游 CI 也用它。VS2026 生成工具默认
只装 v145,用它编 2000 年的 LithTech 代码会有大量诊断。安装方式:
Visual Studio Installer → 修改 → 单个组件 → 搜 `v142`。

---

## 1. 拿到 Modernizer 源码并打补丁

本项目的核心改动是对 Modernizer 客户端 DLL 的修改。仓库里只放 patch,不放
上游源码。

```bash
git clone https://github.com/haekb/nolf1-modernizer.git
cd nolf1-modernizer
git checkout 0fbeba976d19fb2e0919e2b3b75a400726513b44
```

这个 commit 是本项目补丁的基线(2026-01-25,"Update master server to
master.openspy.net")。换基线可能导致 patch 冲突。

**补丁是 LF 行尾的**,而 Windows 上 git 默认会把检出的源码转成 CRLF,这样补丁的
上下文行就对不上。所以检出后先关掉转换:

```bash
git config core.autocrlf false
git checkout -- .
```

应用补丁(`$REPO` 指本仓库所在目录):

```bash
cd NOLF/ClientShellDLL
for f in "$REPO"/patches/modernizer_cshell/*.patch; do
    patch -p1 < "$f"
done
```

补丁头是 `a/<文件名>` / `b/<文件名>`,所以必须在 `NOLF/ClientShellDLL` 里用 `-p1`。
验证方式是「打完补丁的干净检出应当与本项目的源码树逐字节相同」——这一点在每次
重新生成补丁后都实际跑过。

**不要为了避开路径问题复制源码树。** 如果你的检出路径含非 ASCII 字符,
用目录联接(`New-Item -ItemType Junction`)映射到一个纯 ASCII 路径再编译。
本项目吃过复制的亏:改动只落在副本上、忘了回填,两边分叉,一度出现头文件
丢了声明而 .cpp 仍在调用的编译不过状态。联接是同一份文件的另一个入口,
不存在分叉的可能。

**注意换行符**:被改的文件里有一部分是 CRLF、一部分是 LF,混着的。用会做
换行转换的工具编辑(比如某些 Python 文本模式读写)会把整份文件的换行改掉,
导致 diff 全红、review 无从下手。改这些文件时保持原有换行。

补丁内容见 [`docs/pitfalls-zh.md`](pitfalls-zh.md) 第一到第四节,一共 13 个文件、
439 行改动,解决三类问题:

1. **性能**:非英文语言下引擎放弃点阵字体、改走 GDI 打表面,HUD 每帧都画,
   4K 掉到 23 帧
2. **高分屏字体缩放**:这个特性原先只存在于已编译的 DLL 里,源码树中从未提交,
   照上游重编会静默丢失
3. **排版**:布局常量是 640×480 单位而文字度量是设备像素,十二处混用,
   分三批修完(菜单与控件 → 对话框 → 内边距与换行宽度)

### 编译

一条命令搞定(会自动建联接、编译、装进游戏目录):

```bat
tools\build_cshell.cmd "<源码树>" "C:\Games\NOLF"
```

它内部调 `tools\setup_src_junction.ps1` 在 `C:\nolfsrc` 建一个指向源码树的
目录联接,再从那个纯 ASCII 路径编译。想手动来的话:

```bat
powershell -ExecutionPolicy Bypass -File tools\setup_src_junction.ps1 -Tree "<源码树>"

msbuild "C:\nolfsrc\NOLF\ClientShellDLL\ClientShellDLL.vcxproj" ^
  /p:Configuration="Final Release" ^
  /p:Platform=Win32 ^
  /p:PlatformToolset=v142 ^
  /p:SolutionDir="C:\nolfsrc\NOLF\\" ^
  /m
```

拆掉联接:`setup_src_junction.ps1 -Remove`(只删联接本身,不碰源码树)。

三个容易出错的地方:

- 配置名是 **`Final Release`**,中间是空格。`Final_Release` 是输出目录名。
- **`SolutionDir` 必须显式给出**。msbuild 直接编 `.vcxproj` 时它会静默退化成
  项目目录,于是所有 `$(SolutionDir)...` 包含路径偏一层,炸出上百个 C1083,
  而树里其实什么都不缺。
- **末尾反斜杠要写两遍**:`"...\NOLF\\"`。它必须以反斜杠结尾,而单个反斜杠
  紧挨右引号会转义掉引号;路径含空格时又必须加引号。

产物 `NOLF\ClientShellDLL\Final_Release\CShell.dll`,即汉化包里的
`NOLF_CN\CSHELL_MODERNIZER_ORIG.DLL`。

---

## 2. 编译 GDI 代理

代理 CShell 拦截 GDI 文字调用,把游戏的 ANSI 文本换成中文渲染。

```bat
cl /nologo /std:c++14 /EHsc /LD /O2 /MD ^
   /Fe:CSHELL.DLL src\cshell_proxy_smoke.cpp ^
   /link /MACHINE:X86 /DEF:src\cshell_proxy_smoke.def gdi32.lib user32.lib
```

它会转发到同目录 `NOLF_CN\CSHELL_MODERNIZER_ORIG.DLL`,也就是第 1 步的产物。

---

## 3. 编译两个启动器

```bat
tools\build_release_launchers.cmd "C:\Games\NOLF"
```

生成:

- **原生分辨率**:`AUTO_RESOLUTION` + `WINDOWED_PHYSICAL_DPI`,按物理像素开无边框窗口
- **1080p**:DPI 虚拟化放大,给弱机用

两者都带 `WINDOWED_FIT_16_9`(16:10 / 21:9 走黑边而非拉伸变形)和自动识别
X4 / X2 / 无高清包。都不切换独占显示模式——那会让部分外接 HDMI 显示器黑屏。

---

## 4. 生成汉化 REZ

```bat
tools\build_release_package.cmd "C:\Games\NOLF"
```

它做的事:从你本地的 REZ 取出 CRES → 把 `translations/NOLF_en_zh.tsv` 的中文
写进字符串资源 → 编译代理 CShell → 换回 REZ → 合并候选列表布局。

**玩家改译文不走这条路。** 发布包里的 `NOLF_CN_Toolkit.exe`(第 6 节)自己
就能改译文并写回封包,不需要 Python,也不需要 `LithRez.exe`。

`tools\build_text_packer.cmd` 编出的 `NOLF_CN_TextPacker.exe` 是它的命令行
前身,现在只作为脚本化批处理的备用途径保留:

```bat
tools\build_text_packer.cmd
```

---

## 5. 字体

`assets/fonts/` 下的两个 OTF 是 **Source Han Sans SC(思源黑体)2.005**,
改名为 `NCN01` 后使用。

- 许可:**SIL Open Font License 1.1**,见 [`licenses/OFL.txt`](../licenses/OFL.txt)
- 改名是 OFL 的**要求**而非选择:`Source` 是保留字体名称(Reserved Font Name),
  衍生版本不得沿用
- 之所以把字体二进制放进仓库,是因为改名后的版本无法从上游一键复现;
  OFL 明确允许再分发

游戏通过 CRES 字符串 **id 1200–1203** 指定字体名(`NCN01`),
**1204 / 1206 / 1210** 指定字号。

---

## 6. 三合一小工具

`src/toolkit/` 下的 10 个 C# 文件,编出《无人永生》汉化小工具 —— 文本翻译、
游戏字体、按键设置三个页签。它取代了原来的两个独立程序
(`NOLF_CN_TextPacker.exe` 与按键编辑器)。

```bat
tools\build_toolkit.cmd "C:\Games\NOLF"
```

**用的是 Windows 自带的 C# 编译器**
(`%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe`),
不需要 .NET SDK、不需要 Visual Studio、不需要联网。用户拿到 exe 也能直接双击 ——
Windows 7 之后自带 .NET Framework。

代价是**只能用 C# 5 语法**:不能用字符串内插 `$"…"`、`?.`、表达式体成员、
`nameof`。源码是照这个标准写的,"现代化"一下就会用内置编译器编不过,
而"能不能用系统自带的编译器重建"正是这个仓库的可重建性要求。

**`/codepage:65001` 不是可选项。** 源码是不带 BOM 的 UTF-8,里面全是中文界面
文本;csc.exe 默认按系统 ANSI 代码页读源文件,不加这个参数**编译照样成功**,
只是所有中文变成乱码 —— 要运行起来才发现。

这已经是同一个坑在第三个宿主上出现了:`cl.exe` 要 `/utf-8`、PowerShell 要
文件是纯 ASCII(或带 BOM)、现在 `csc.exe` 要 `/codepage`。Windows 上任何
读源码文本的工具,默认都是 ANSI。

**没有运行时依赖。** 一个 exe 就够了 —— 不需要 `LithRez.exe`,
也不需要 `NOLF_CN_TextPacker.exe`。

关键在于:**替换 REZ 里的一个条目不需要解包再重打包。** 目录记录里那 8 个
字节就是 `<位置 uint32><大小 uint32>`,把新数据写进去、改这两个数字就行
(见 `src/toolkit/RezArchive.cs`,格式逆向自 `tools/rez_entry.py`)。
新数据装得下就原地覆盖,封包大小不变;装不下才追加。

字符串资源用 Win32 的 `BeginUpdateResource` / `UpdateResource` 改写,和原来
的 C++ 打包器走同一条路(`src/toolkit/CresStrings.cs`)。

三件不显眼但很致命的事都带过来了,而且校验更强:

| | 怎么处理 |
|---|---|
| CSV 引号转义 | `TsvFile.cs`,读进来再写出去与原文件逐字节相同 |
| 16 条一块整块替换 | 先读原块再填 —— REZ 里有 471 条字符串不在 TSV 里,不先读就会被清空 |
| 回读校验 | 原来只能比对重新解包后各文件的**大小**,现在比对**每一条字符串的内容**,不一致就不写游戏目录 |

`LithRez.exe` 仍然出现在第 4 步,那是**构建发布包**时生成布局覆盖用的,
玩家运行小工具不需要它。

---

## 7. 发布前核验

```bat
python tools\verify_release.py
```

检查四件"改坏了不报错、发出去才发现"的事:

| 检查项 | 出问题时的症状 |
|---|---|
| `lithtech.exe` 的 LAA 标志 | 装 4x 高清材质包时莫名崩溃或内存不足 |
| CShell 是不是修复版 | 性能与排版问题全部回归 |
| 两个启动器是否存在 | —— |
| 发布包译文与译文源是否一致 | 发出去的是旧译文 |

**LAA 尤其值得警惕**:它只是 PE 头里的一个位,任何一次替换 `lithtech.exe`
都会让它回到默认关闭,而且没有任何提示。修复:

```bat
python tools\set_large_address_aware.py <lithtech.exe>
```

译文一致性检查也有来历:打包工具读取的是**它自己所在目录**的 TSV,和仓库里
那份天然分叉。曾经出现过发布包和仓库同时停留在旧译文、而实际修改只存在于
游戏目录的情况——两边一致地错,靠人眼自查发现不了。

---

## 8. 目录对照

```
src/
  cshell_proxy_smoke.cpp      GDI 代理(中文渲染)
  cshell_proxy_smoke.def
  gdi_fullscreen_launcher.cpp 启动器(分辨率/HD 包/DPI)
  cn_text_packer.cpp          文本打包器(命令行,被小工具调用)
  toolkit/                    三合一小工具(C# 5 / WinForms,无运行时依赖)
    Program.cs                入口与主窗口
    GameLocator.cs            游戏目录检测、体检、备份
    TsvFile.cs                译文 TSV 读写(往返逐字节相同)
    RezArchive.cs             LithTech REZ 条目的取出与替换
    CresStrings.cs            CRES.DLL 的 RT_STRING 读写(16 条一块)
    TextImporter.cs           导入流程:.base -> 改 -> 回读校验 -> 写回
    SfntFont.cs               sfnt/TTC 解析、改家族名、汉字覆盖检查
    TextTab.cs                文本翻译页
    FontTab.cs                游戏字体页
    KeybindTab.cs             按键设置页

patches/modernizer_cshell/    对 Modernizer CShell 的 13 个补丁(LF 行尾,-p1)

tools/                        构建脚本与 REZ / CRES 工具
translations/NOLF_en_zh.tsv   译文表(四列,Tab 分隔,UTF-8)
assets/fonts/                 NCN01 字体(Source Han Sans SC,OFL)
docs/pitfalls-zh.md           踩坑记录:根因、修法、方法论
```
