# 技术说明

## UTF-8

引擎和客户端都用 ANSI 接口处理文字。启动器在 `lithtech.exe` 的副本里写入清单（`src/engine/lithtech.manifest`），把进程代码页设为 UTF-8，这样字符串资源、文件名和系统接口都能直接使用中文。这需要 Windows 10 1903 或更高版本。

启动器同时打开“大地址感知”标志，让 32 位进程能使用 4 GB 内存。

## 虚拟画布（UICanvas）

原版界面坐标以 640×480 为准，Modernizer 再逐处乘上缩放比例。只要漏掉一处，文字和背景就会错位。

现在界面代码始终认为屏幕高 480 线，宽度按屏幕比例计算，绘制时由画布统一换算成实际像素。鼠标坐标用同一套换算反向处理。

画布直接调用引擎内部的函数，地址只对 1.004 版的 `lithtech.exe` 有效，所以启动器会检查文件的 MD5。

## 字形贴图集（AtlasFont）

用到的字按屏幕的实际像素大小栅格化一次，存进贴图，之后作为带纹理的四边形绘制。字体文件在 `INTERFACE\FONTS` 里：

| 文件 | 用途 | 来源 |
| --- | --- | --- |
| `SANSBOLD.TTF` | 正文、帮助、字幕 | Noto Sans SC 700 |
| `SANSBLACK.TTF` | 大号菜单 | Noto Sans SC 900 |
| `TITLE.TTF` | 界面标题 | 站酷庆科黄油体 |
| `SERIFBLACK.TTF` | HUD 数字、武器选择条 | Noto Serif SC 900 |

## 文字输入

`EditCtrl` 按整个 UTF-8 字符处理输入、删除和光标移动。只有在输入文字时才启用输入法，避免游戏中按键被输入法截走。

## 鼠标

Modernizer 默认通过 SDL 读取鼠标。在测试机（Windows 11，配合 dinputto8）上，SDL 收不到移动数据，视角不动。因此 `OldMouseLook` 默认改为 1，由引擎读取鼠标。

## 字符串 3763

这条字符串是语言标识，必须是 `Chinese`。改成 `english` 会让客户端改用只有英文字符的点阵字体。

## 字符串资源

`CRES.DLL` 的字符串每 16 条存成一块，只能整块替换。`tools/cres_strings.py` 会先读出整块，再替换其中有译文的条目。

## 加载顺序

后加载的 REZ 优先：原版 5 个 REZ、高清贴图、`MODERNIZER.REZ`、`NOLF_CN.REZ`。

1.0 的排查记录在 [history/v1.0/pitfalls-zh.md](history/v1.0/pitfalls-zh.md)，其中关于 GDI 代理的内容已经不适用。
