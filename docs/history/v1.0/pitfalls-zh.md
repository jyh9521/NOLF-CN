# NOLF 简体中文 —— 踩坑记录

整理日期：2026-07-26

这份文档记录一次排查中确认的根因、修法，以及过程里踩过的坑。写给以后的自己，或者接手这个项目的人。**每条都是实际发生过的，不是理论上的注意事项。**

---

## 一、性能：4K 掉到 23 帧

### 现象

中文版在水下关、飞机关等场景帧数暴跌：4K 约 23 帧，1440p 约 19 帧，**分辨率越低反而越慢**。英文版同一存档同一位置稳定 60 帧（帧率被 Modernizer 锁在 60）。

任务管理器只显示约 5.9% CPU 占用，看起来“不吃资源” —— 这是误导。16 线程的机器上单核跑满就是 6.25%，这个游戏是单线程的。

### 根因

CRES 字符串 **id 3763** 的值是 `Chinese` 而不是 `english`。`InterfaceResMgr.cpp::Init()` 拿它跟 `"english"` 比对来设置 `m_bEnglish`，随后在 `InitFonts()` 里分支：

```cpp
// Initialize the bitmap fonts if we are in english
if (IsEnglish()) { ... SetupFont() 加载 interface\fonts\*.pcx 点阵图集 ... }
else             { ... InitEngineFont(...) 引擎字体 ... }
```

- **英文**：PCX 点阵图集 → 当纹理画的四边形 → GPU 负责，CPU 几乎零开销
- **非英文**：LithTech 引擎字体 → `CLTGUIFont::Draw(str, HSURFACE, ...)` → **每段文字、每一帧、GDI 画到 DirectDraw 表面**，每次都要锁表面并等 GPU 排空

游戏中每帧都在画的是 HUD（血量 / 护甲 / 弹药 / 氧气），所以这个代价是持续的。

Very Sleepy 采样 30 秒：`nvd3dum`（NVIDIA D3D 用户态驱动）中文 **22.42 秒** / 英文 **0.79 秒**，而中文代理自身代码只有 **0.09 秒**。补丁不是“算得慢”，而是让驱动干了大量活。

### 修法

在 `InitFonts()` 的非英文分支里，让 `m_pHUDForeFont` 和 `m_pAirFont` **继续用点阵图集**。这两个是唯一每帧绘制的字体，而英文分支本来就只给它们：

```cpp
LTF_INCLUDE_SYMBOLS_1 | LTF_INCLUDE_NUMBERS | LTF_INCLUDE_SYMBOLS_2
```

**只要数字和符号，不含字母** —— 所以它们根本不需要中文字形，可以安全地留在快路径上。菜单、字幕、标题保持引擎字体，中文显示完全不受影响，而那些只在菜单或字幕出现时才绘制。

> [!TIP]
> **教训**：不要因为“CPU 占用低”就排除 CPU 瓶颈。也不要因为“补丁只是改文本”就假定它不碰渲染 —— 一个语言标识符就足以让引擎切换整条文字渲染路径。

---

## 二、高分屏字体缩放：只存在于二进制里的特性

旧的已编译 CShell 有一套高分屏字体缩放，**源码树里从未提交过**。照上游源码重新编译，这个特性会**静默消失**，所有文字退回原生小尺寸，而且不会有任何报错。

从旧日志反推出了算法：

```text
Initialized Font NCN01 base=7x16 scale=3.375 actual=24x54   ← 4K
2160 / 640 = 3.375
```

即 `ScreenHeight / 640`，不依赖任何 cvar。

**注意不要用 `GetUIScale()`**：`g_vtUIScale` 是选项菜单里那个“HUD 缩放”滑块（默认 `0.5`），拿它当字号乘数会把两个无关设置耦合起来，1080p 下算出来只有 `1.125`，字小到看不清。这个弯路走过一次。

> [!TIP]
> **教训**：**改动必须回填源码树。** 只改二进制、不改源码，等于给未来埋了一颗定时炸弹 —— 下次任何人重编都会丢掉这个特性，而且现象是“字忽然变小了”，很难联想到编译。

---

## 三、布局单位 vs 设备像素

这是这个项目最容易反复踩的一类坑。最终一共找到**十二个现场**，分三批修完 —— 第一批以为修完了，后面每一批都是玩到某个界面才发现又漏了一处。

### 根本矛盾

引擎的 UI 布局常量全部是 **640×480 空间的逻辑单位**，绘制时乘 `GetYRatio()`（`= 屏幕高 / 480`）映射到屏幕。而字体度量（`GetHeight()`、`GetTextExtents()`）返回的是**设备像素**。

点阵字体时代这两者近似相等（图集字形本来就约 16 像素），所以上游代码混用也没出问题。中文版把引擎切到**按分辨率放大的引擎字体**之后，这个假设全线崩塌。

### 十二个现场

**第一批：菜单与控件**

| 位置 | 症状 | 原因 |
| --- | --- | --- |
| `BaseFolder` 排版循环 | 菜单行距过宽，**分辨率越高越夸张** | `GetHeight()`（像素）当布局单位累加，之后又乘 `yr`，行距随分辨率**平方**增长 |
| `BaseFolder` 帮助表面 | 底部提示文字被拦腰切断 | 表面在 `Init()` 里创建，那时 `m_fYRatio` 还没就绪被钳成 `1.0`，按原始 `284×28` 建好后再也不重建 |
| `StaticTextCtrl` | 任务简报、任务列表右侧被截断 | `SetFixedWidth(480)` 是布局单位，却直接当像素用作换行宽度和表面宽度 |
| `MessageBoxCtrl` | 退出确认框排版错乱 | `MB_EDGESPACE` 是像素常量、背景不随 UI 放大 |
| `FolderJukebox` | 同帮助表面问题 | 与 `BaseFolder` 各写了一份实现，只修了一处 |

**第二批：对话框本身**

| 位置 | 症状 | 原因 |
| --- | --- | --- |
| `InterfaceMgr` 对话框尺寸 | NPC 台词溢出框外 | `GetDialogueSize()` 是布局单位，直接当窗口像素尺寸 |
| `LTDecisionWnd` 换行宽度 | 对话选项每行两三个字 | `DECISIONWND_MAX_WIDTH 540` 是写死的像素常量 |

**第三批：内边距与换行宽度**

这一批的共同特征是：**容器已经在上一批被缩放了，里面的内边距却没有**，于是分辨率越高留白越薄，文字直接贴上边框。

| 位置 | 症状 | 原因 |
| --- | --- | --- |
| `LTDialogueWnd` 绘制坐标 | 台词贴住框线 | `DialogueTextOffset` 是布局单位，和 `GetWindowLeft()` / `m_nHeight` / `GetHeight()` 这些像素量相加 |
| `LTDialogueWnd` 换行宽度 | 同上 | `m_nWidth - offset*2`，左边像素右边布局单位 |
| `LTDecisionWnd` 内边距 | 选项贴边 | `DecisionTextOffset`，与像素文本尺寸 `ptMax` 相加 |
| `LTMenuWnd` 内边距（两处） | 弹出菜单贴边 | `MenuTextOffset` 同上 |
| `LTMenuWnd` 换行宽度 | 菜单项每行两三个字 | `MENUWND_MAX_WIDTH 540`，和 `DECISIONWND_MAX_WIDTH` 是同一个常量的另一份拷贝，第二批时漏了 |
| `MissionText` 宽度 | 任务简报换行过早、溢出表面底部 | `MissionTextWidth` **同时**是换行宽度和表面宽度，而表面高度已经随字体走了 |

统一入口是 `CInterfaceResMgr::LayoutToPixels(int)`，不要再各处手写钳位逻辑 —— 前两批各写了一份 `GetYRatio()` + 下限钳位的代码，第三批才收敛成一个函数。

**留了一个已知限制**：对话框在 `Init()` 里按启动时的分辨率建一次，游戏内改分辨率不会重建，要重启才对。`MissionText` 顺手接进了 `ScreenDimsChanged()`（注意 `Init()` 要先释放旧表面，否则第二次调用会泄漏一张）。

### 两个反直觉的细节

- **宽度换算用 `GetYRatio()`，不是 `GetXRatio()`，也不是字号缩放。** `BaseFolder` 的定位是 `SetPos((x*yr)+xo, y*yr)` —— 整个 4:3 的 UI 框**横竖都按 `yr` 缩放**，`xo` 只负责居中。用字号缩放会少 25%，导致换行偏早。
- **定高不能缩放。** 同一个 `CreateStaticTextItem(..., width, height, ...)` 接口里，宽度调用方传的是布局常量，高度传的却是 `pFont->GetHeight()`（已经是像素）。两者单位不同，缩放高度会让它翻倍。这个不一致本身就是这类 bug 的温床。

### 好消息

系统性排查后发现**上游大部分地方是对的**：`Subtitle`、`PopupText`、`MessageMgr`、`PlayerStats` 的目标文本，都规规矩矩写了 `GetXRatio() × 布局宽度`。

### 也有“不能改”的

按“布局几何量在整个文件里是否被缩放过”扫描，能扫出 49 处未见缩放的位置，但**绝不能全改**。判据是**这个量是否约束文字**：

- `PlayerStats` 的 13 个 HUD 偏移：**勿动**。它们与同样未缩放的基准位置配对，单独缩放会让图标和血条错位 —— 典型的“改了反而更糟”。
- `InterfaceMeter` 的 `BossRect`、`Credits` 的位置：无关，那是血条和滚动字幕。

分批改、每批进游戏验证，不要一次性全改。

---

## 四、字号与行距：两个参数，职责必须分清

### 两个 cvar

| cvar | 作用 | 默认 | 生效时机 |
| --- | --- | --- | --- |
| `FontScale` | UI 字号总体倍率（在 `ScreenHeight / 640` 基础上再乘） | `1.25` | **重启后**（字体在 `InitFonts()` 里只创建一次） |
| `MenuRowScale` | 菜单行距系数 | `0.65` | **实时**（菜单每帧重排） |

写入 `autoexec.cfg`：

```text
"FontScale" "1.5"
"MenuRowScale" "0.55"
```

### 一个过度修正

修完“行距随分辨率平方增长”之后，我把行距写成：

```cpp
size.y = GetHeight() / GetFontScale() * MenuRowScale
```

`GetHeight()` 里已经含了 `FontScale`，除以 `GetFontScale()` 又把它约掉了 —— **行距完全不随字号变化**。菜单项少的界面看不出问题，但任务总结那种密集界面，字放大 25% 而行距纹丝不动，标题直接压到下一行上。

正解是只除掉**分辨率**那一份：

```cpp
size.y = GetHeight() / GetFontLayoutScale() * MenuRowScale
```

`GetFontLayoutScale()` 只含 `ScreenHeight / 640`，不含用户倍率。这样：

- 字号放大 → 行距按比例放大（密集界面不会撞）
- 换分辨率 → 行距完全中性（不会退回平方增长）

**要记住的是那个原则**：行距应该跟着**字号**走，不该跟着**分辨率**走。

---

## 五、文本导入

### 数据链路

```text
translations/NOLF_en_zh.tsv
    ↓  写入 PE 字符串资源
CRES.DLL
    ↓  打包
Custom/NOLF_CN_GDI.REZ
```

TSV 是四列制表符分隔：`id / language / english / chinese`，UTF-8 带 BOM，CRLF 换行，`#` 开头是注释。正文里的换行、制表符、反斜杠写作 `\n` `\t` `\\`。

### 两条路径

**开发用**（需要 Python + Windows）：

```bat
tools/cres_strings.py export  <英文CRES> <中文CRES> <输出.tsv>
tools/cres_strings.py import  <源CRES> <pairs.tsv> <输出CRES>
tools/rez_entry.py    replace <rez> CRES <新CRES> <输出rez>
tools/compact_rez.py  <输入rez> <输出rez> --lithrez <LithRez.exe>
```

注意 `cres_strings.py import` 用的是 Win32 的 `BeginUpdateResourceW`，**只能在 Windows 上跑**。

**玩家用**（单个 exe，无依赖）：

`NOLF_CN_TextPacker.exe` + `LithRez.exe` + `NOLF_en_zh.tsv` 放进游戏根目录，双击即可（现在已被三合一小工具 `NOLF_CN_Toolkit.exe` 取代）。

### 关键实现细节

- **字符串资源按 16 条一块存储，`UpdateResource` 只能整块替换。** 每个被改到的块，必须先读出原有的 16 条，只替换变化的那几条，再整块写回。否则同块里没动过的字符串**会被清空** —— 现象是大片文本凭空消失，极难定位。
- **每次从原始包重新生成，不要在上次产物上继续改。** 打包工具首次运行会把 REZ 备份成 `.base`，之后永远以它为输入。这样重复运行不会累积、不会残留上一次的错误译文，文件也不会越来越大。
- **打包后要回读校验。** 重新解开产物、逐个文件比对，不一致就报错并保留原包不动。封包工具出问题时，产物往往**能被游戏加载但内容缺失**，那种故障比直接报错难查得多。

### 一个流程漏洞

第四次导入（2026-07-25 15:52）没有写归档记录，`archive/` 里只到 `text_import_03`，而那份 README 记的哈希是 `6A515FA3...`，实际部署的却是 `4D4911C0...`。也就是说发布出去的文本来自一次没有记录的导入。

**每次导入都要留归档**：哈希、条目数，以及和上一版的差异条目数。否则发布后收到文本反馈时对不上账。

---

## 六、构建踩坑

### CShell（msbuild）

四个坑，当时各花了一轮才绕过：

1. **配置名是 `Final Release`，中间是空格。** `Final_Release` 是输出目录名，不是配置名。
2. **`SolutionDir` 必须显式指定。** 项目里所有包含路径写成 `$(SolutionDir)shared`、`$(SolutionDir)..\lt2\...`；`msbuild` 直接编 `.vcxproj` 时 `$(SolutionDir)` 会**静默退化成项目目录**，不报错也不警告，于是路径整体偏一层，炸出一百多个 C1083“找不到包含文件” —— 而树里其实什么都不缺。
3. **`SolutionDir` 的引号和末尾反斜杠会打架。** 它必须以反斜杠结尾（字符串直接拼接），而单个反斜杠紧挨右引号会被当转义，把引号吃掉，后面的参数全被吞进属性值。路径含空格时又必须加引号。**正解是反斜杠写两遍**：`"...\NOLF\\"`。
4. **工具集是 v142（VS2019）。** VS2026 生成工具默认只装 v145。装法：Visual Studio Installer → 修改 → 单个组件 → 搜 `v142`。注意 MSBuild 目录里的 `VC\v180` 是 targets 版本号，**不是** `PlatformToolset` 的取值；实际可用的看 `MSBuild\Microsoft\VC\v180\Platforms\Win32\PlatformToolsets\`。

### 批处理脚本

**不要在批处理里出现非 ASCII 字符，也不要调 `chcp`。** `cmd.exe` 按字节偏移边读边执行批处理文件，中途切换代码页会让后续每一行从错误的字节位置开始解析，报出各种匪夷所思的错误（`setlocal enabledelayedexpansion` 被砍成 `abledelayedexpansion`）。

目录名含中文时，用通配符匹配：

```bat
for /d %%D in ("%HERE%..\NOLF_CN_*Modernizer_20260722") do set "OUT=%%~fD"
```

### PowerShell 脚本也一样，而且更隐蔽

同样的纪律必须延伸到 `.ps1`。**PowerShell 5.1 读取不带 BOM 的 UTF-8 文件时，按系统 ANSI 代码页解码。** 在 936（简体中文）、932（日文）这类**双字节**代码页下，当某个中文字的末字节落进前导字节区间时，解码器会把紧跟其后的 `\r` 当作它的后续字节一起吃掉 —— **两行被合并成一行**。

实际发生过：`setup_src_junction.ps1` 磁盘上 67 行，PowerShell 报错却指向第 24 行，而报错回显的是文件第 34 行的内容，正好差 10 —— 10 个中文注释各吞掉一个换行。其中一次把：

```powershell
# ...注释以中文结尾
$base = Split-Path -Parent $PSScriptRoot
```

合并成了一整行注释，于是 `$base` 静默变成 `$null`，报出的却是下游 `Get-ChildItem : 无法将参数绑定到 LiteralPath,因为它为 null`。

**比批处理更难查**，因为报错行号本身就是错的，照着行号去看源码只会看见无关的代码。识别特征：**报错行号与报错回显的内容对不上**，基本就是这个。

两种修法，任选其一：

- 脚本写成**纯 ASCII**（本项目采用这条，与批处理保持同一条纪律）
- 或者存成**带 BOM 的 UTF-8** —— 有 BOM 时 PowerShell 5.1 会正确按 UTF-8 解码

顺带：不要依赖 `$PSScriptRoot` 定位路径，由调用方显式传参更稳。

### 编译器读源码的默认编码 —— 同一个坑，三个宿主

源码里有中文（注释或字符串字面量）时，Windows 上**每一种**读源码的工具都默认按系统 ANSI 代码页解码，而不是 UTF-8。三次都栽在这上面，症状各不相同：

| 工具 | 解法 | 不加会怎样 |
| --- | --- | --- |
| `cl.exe`（MSVC） | `/utf-8` | 控制台输出乱码 |
| PowerShell 5.1 | 文件写成纯 ASCII，或存成**带 BOM** 的 UTF-8 | 双字节码页下吞掉换行，**两行并成一行**，报错行号还是错的 |
| `csc.exe`（C#） | `/codepage:65001` | **编译照样成功**，所有界面文字变成乱码，运行起来才发现 |

`csc` 那次最隐蔽，因为它连警告都不给。判据很简单：**只要源文件里有非 ASCII 字符而且没有 BOM，就必须显式告诉编译器编码。**

### 源码文件编码

`nolf1-modernizer` 的源码是 **latin1** 编码。往里写中文注释会失败。更危险的是：如果用 `open(path, 'w')` 这类会先截断的写法，编码失败时会留下一个 **0 字节的空文件**。我这么干过一次，靠 `archive/.../after/` 里的快照才救回来。

**改这类文件时：注释用英文，写入采用“先写临时文件、成功后再替换”。**

### 生成 patch

仓库里只放 patch 不放上游源码，所以 patch 生成错了，别人就重建不出来。踩过三个坑：

1. **补丁头里不能有本地绝对路径。** 直接 `diff -u 旧目录/x.cpp 新目录/x.cpp` 会把两个完整路径写进 `---` / `+++`，别人拿到根本没法用 `-p1` 应用。要显式指定：

   ```bash
   diff -u --label "a/$f" --label "b/$f" old/$f new/$f
   ```

2. **别用 Python `difflib` 生成给 `patch` 吃的补丁。** 它不输出 `\ No newline at end of file` 标记。源码树里 `BaseFolder.h` 恰好末尾没有换行，于是最后一个 `-` 行和 `+` 行被拼进同一物理行，补丁静默损坏 —— 生成时不报错，应用时才失败。GNU `diff` 会正确输出这个标记。
3. **行尾统一成 LF，并在文档里写明。** Git 在 Windows 上默认把检出的源码转成 CRLF，而补丁若是 LF，上下文行就对不上。做法是生成前把两边都规范化成 LF，并要求使用者 `git config core.autocrlf false`。

**验证方式只有一个可信**：干净检出 + 打全部补丁，结果必须与源码树**逐字节相同**。不要靠肉眼看 diff 好不好看。

### 控制台程序显示中文

`wprintf` 默认按控制台代码页转换宽字符，中文全变问号；整行都是中文时干脆什么都不输出，看起来像程序没执行到那里。修法：

```cpp
_setmode(_fileno(stdout), _O_U16TEXT);
```

另外 `RT_STRING` 是 `MAKEINTRESOURCE` 宏，未定义 `UNICODE` 时展开成 ANSI 版本，和 `FindResourceExW` / `UpdateResourceW` 类型对不上。直接写 `MAKEINTRESOURCEW(6)`，比加 `/D UNICODE` 安全（后者会连带改变一批其他宏的 A/W 解析）。

暂停用 `_getwch()` 而不是 `getchar()` —— 它直接从控制台读键，不经过 stdin，不受缓冲和重定向影响。

### 安装位置

构建脚本如果只把产物装进发布包，然后你去游戏目录测试，会看到**全程报成功但什么都没变** —— 因为游戏加载的还是旧 DLL。这个陷阱骗过一次。构建脚本现在会同时刷新发布包和 `C:\Games\NOLF`。

---

## 六之二、换字体是怎么做到的

代理 `CSHELL.DLL` 拿字体的方式是写死的：

```c
AddFontResourceExW(L"NOLF_CN\\NOLFCN-Regular.otf", FR_PRIVATE, NULL);
AddFontResourceExW(L"NOLF_CN\\NOLFCN-Bold.otf",    FR_PRIVATE, NULL);
lstrcpynW(lf.lfFaceName, L"NCN01", LF_FACESIZE);
CreateFontIndirectW(&lf);
```

**文件名固定，家族名也固定是 `NCN01`。** 代理里还有一处 `_stricmp(face, "NCN01")` 用来判断该不该走中文渲染路径。所以换字体的唯一办法是：把用户选的字体的**内部家族名改写成 `NCN01`**，再存成那两个文件名。

这不是投机取巧 —— 思源黑体原本就是因为 OFL 的保留字体名称条款（`Source` 是 Reserved Font Name）才必须改名的，改名这条路径本来就存在。

改 `name` 表要注意的几点（实现见 `src/toolkit/SfntFont.cs`）：

- 要改的是 nameID **1 / 3 / 4 / 6 / 16 / 21**，只改 1 会被 GDI 的“首选家族名”（16）盖过去
- 平台 3（Windows）的字符串是 **UTF-16BE**，平台 1（Mac）按 ASCII
- name table format 1 的 `langTag` 记录改完会失去引用，整条丢掉
- **`DSIG` 数字签名表要删掉**，改完就失效了
- 表目录必须按 tag 升序；每个表 4 字节对齐补零，`checkSum` 算在补零之后
- `head.checkSumAdjustment` 要先清零、算完整文件校验和再回填
- TTC（微软雅黑就是 `msyh.ttc`）要先按 offsets 抽出单个字体重新组装成独立 sfnt，否则大部分 Windows 中文字体都用不了

产物用 `fontTools` 独立复核过：`checkChecksums=2`（校验和不对就抛异常）通过，cmap 覆盖与 `fontTools` 的解析结果零差异。

> [!WARNING]
> **一个静默失效的陷阱：预览用错了绘制 API**  
> 预览私有字体时**必须用 `Graphics.DrawString`（GDI+），不能用 `TextRenderer`（GDI）**。`PrivateFontCollection` 加进去的字体只有 GDI+ 看得见；用 `TextRenderer` 画**不报错、不抛异常**，只是悄悄换成默认字体 —— 预览看起来一切正常，但你根本没在预览自己选的那个字体。

---

## 六之三、一个**不是**我们的问题：动态光照掉帧

写进来是因为它极易被误判成汉化的锅 —— 症状和第一节那个真·汉化性能 bug 很像，而我们已经在这上面浪费过一整轮。

- **症状**：个别地点帧数掉一半（4K 下 `60→33`），走开就恢复，**原地转身背对也恢复**。
- **真因**：LithTech 2.x 施加动态光的方式，是把受影响表面的**光照贴图重新计算并重新上传**。这条路径在 64 位 Windows 上极慢。同引擎的 *AvP 2*、*Blood 2*、*Die Hard: Nakatomi Plaza* 全都有；32 位 XP 上没有；RTX 4090 照样中招，与显卡无关。不用 dgVoodoo、走原生渲染也一样出现。

**怎么一步确定不是自己的锅**：编一个 `NOLF_LAUNCH_NO_CHINESE_REZ=1` 的启动器（`tools/build_release_launchers.cmd` 里已经有这个目标），用它在同一位置测。它省掉 `-rez Custom\NOLF_CN_GDI.REZ`，而那个 REZ 里装着 `CRES`（译文）和 `CSHELL`（GDI 代理）两样东西，一刀两断。**这比读代码猜快得多。**

排除过程里有价值的几条，可复用：

| 观察 | 排除了什么 |
| --- | --- |
| 移走 9.9 GB 的 x4 高清包仍然慢 | 不是贴图 |
| 掉帧时 GPU 只有 52% | 不是 GPU 瓶颈 |
| 转身 180° 就恢复 | 与视角相关，取决于画面里有什么 |
| `EnvMapWorld` / `FarZ` / `LodOffset` / `MaxWorldPoliesToDraw` / `DrawShadows` 全改无效 | 不在几何与材质路径上 |
| 英文构建同样慢 | 与汉化无关 |

**缓解**：关“光照贴图”（`LightMap 0`）立刻见效，但烘焙光照会变平。更精准的是只关动态光（`DynamicLightSetting 0`、`MuzzleLight 0`），保留 `LightMap 1`。想什么都不关，只剩 dgVoodoo 2 + D3D12 后端一条路 —— dgVoodoo 作者说他专门优化过这个问题，但 Modernizer 的 readme 反而建议关掉 dgVoodoo2，那条建议写在 dgVoodoo 还会让情况变糟的年代，**已经过时**。

出处：[VOGONS t=92719](https://www.vogons.org/viewtopic.php?t=92719)

---

## 七、方法论

这次定位过程里，基于代码阅读的推断**错了八次**：

> HD 材质包 → 窗口化呈现 → AlphaBlend → 动态 HUD 文本 → GDI 打表面 → CShell 来源 → 字体名 → 字号

每一次都推得头头是道，每一次都是错的。真正解决问题的是两件事：

1. **采样分析器**（Very Sleepy）：30 秒一份 CSV，直接指到 `nvd3dum`
2. **机械二分**：把 CRES 字符串表对半切，四轮定位到具体的一个 id

### 三条具体的纪律

- **先测再想。** 性能归因尤其如此。任务管理器的百分比、导入表里的符号名、代码读起来的样子，都可能骗人。
- **设计实验前，检查有没有第二条路径绕过你要切断的东西。** EXP11 和 EXP12 各自只堵住了通往 CJK 字体的两条路径之一，所以都仍然落在 `NCN01` 上，两个实验都无效。这比猜错方向更糟 —— 猜错只是浪费一个假设，实验设计有洞则会**浪费一轮验证并给出误导性的结论**。
- **确认部署产物是由哪份源码编译的。** 归档里曾有四份同名不同内容的 `cshell_proxy_smoke.cpp`，`_work\release_build\` 那份是过期的；高分屏字体缩放更是只存在于二进制里。读错源码导致连续几轮的推断建立在不存在的代码上。

---

## 八、遗留问题

- **HUD 数字在高分屏下偏小。** 点阵图集是固定尺寸，`LITHFONTDRAWDATA` 没有缩放字段，Modernizer 也只做了 `font_large_0_hd.pcx` 一个 HD 图集。英文版在 4K 下同样如此。要改善需重新生成 `NumberFontFore.pcx` / `HUD_Nmrs.pcx` 的高分辨率版本。
- **`Custom/NOLF_CN_LAYOUT_1080P.REZ` 是死文件。** 启动器的 `NOLF_LAUNCH_1080P_EQUIPMENT_LAYOUT` 是 `0`，不会加载它。
- **中文包会把屏幕上的帧数计数器裁掉一部分。**
- **同名不同内容的文件。** `cshell_proxy_smoke.cpp` 四份、`gdi_fullscreen_launcher.cpp` 两份。建议只保留 `NOLF_CN_Source_Backup\src\` 一份为准。

---

## 附：相关文件位置

```text
源码（已回填全部修复）
  NOLF_CN_Source_Backup/nolf1-modernizer/NOLF/ClientShellDLL/

改动前后快照与完整排查过程
  NOLF_CN_Source_Backup/archive/2026-07-26_cjk_hidpi_layout_fixes/
    before/  after/  perf_investigation/  README.md

构建工具（纯英文路径，游戏目录清空后仍可用）
  _CN_build_tools/
    BUILD_cshell.cmd              重编 CShell 并装进发布包和游戏目录
    BUILD_release_launchers.cmd   编译两个正式启动器
    BUILD_text_packer.cmd         编译玩家用的文本打包工具
    README_如何重编CShell.md
    modernizer_src/               源码树副本

玩家分发件
  _CN_build_tools/dist_文本打包工具/
    NOLF_CN_TextPacker.exe  LithRez.exe  NOLF_en_zh.tsv  如何修改译文.txt
```
