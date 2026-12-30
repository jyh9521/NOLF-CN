# 玩家说明

适用于 2.0.2。1.0 的说明见 [docs/history/v1.0](docs/history/v1.0/RELEASE-zh.md)。

## 安装

1. 准备 GOTY 版，或已升级到 1.004 的游戏。
2. 解压 `NOLF_CN_2.0.2.7z`，把 `无人永生.exe` 和 `NOLF_CN` 文件夹放进游戏根目录（和 `lithtech.exe` 同级）。
3. 运行 `无人永生.exe`。

启动器不改动任何原版文件。第一次启动时，它会在 `NOLF_CN` 里生成一份打过补丁的 `lithtech.exe` 副本，以后都运行这份副本。游戏以显示器的分辨率无边框运行。

第一次进入时，Modernizer 会把按键恢复成默认设置，需要的话重新设置一次。

如果之前装过 1.0，请先还原成原版游戏，再安装。装过 2.0 或 2.0.1 的直接覆盖 `无人永生.exe` 和 `NOLF_CN` 文件夹，两样都要换，存档和设置不受影响。高清版图片没有变化，继续用 `NOLF_CN_HD_2.0.7z`。

### 2.0.2 的改动

- 没装高清贴图包时，场景里的招牌、海报、铭牌等中文图片不再被放大、只露出一角。
- 中文图片按使用的贴图包（无、X2、X4）分别加载，避免尺寸对不上。

### 2.0.1 的改动

- 退出游戏时不再崩溃。
- 换过几次关卡，或在同一关里反复读档后，音乐不再消失。
- 修正换关时可能发生的崩溃。
- 物品栏里的武器图标不再挡住名称，“锁定帧率”的选项改为“跟随显示器”。

### 卸载

删除 `无人永生.exe`、`无人永生中文版说明.txt` 和 `NOLF_CN` 文件夹。存档在游戏根目录的 `Save` 里，不受影响。

## 设置

- **HUD 太大或太小**：在“选项 → 界面”里调整缩放。
- **鼠标**：固定使用引擎自带的鼠标输入，不需要设置，所以去掉了“旧版鼠标观察”选项。
- **按键**：改键后在界面里返回即可保存，任何语言的系统都一样。
- **启动参数**：写在 `无人永生.exe` 后面的参数会原样传给游戏，例如 `+ScreenWidth 1920 +ScreenHeight 1080`。

## 高清贴图

启动器会自动识别 `Custom` 文件夹里的 ESRGAN 高清贴图包，不需要设置。

| 贴图包 | 需要的文件 |
| --- | --- |
| [X4](https://www.moddb.com/mods/no-one-lives-forever-esrgan-upscale-pack/addons/nolf-esrgan-upscale-pack-x4-v3) | `HD-COMMON1-X4`、`HD-COMMON2-X4`、`HD-TEX1-X4` 到 `HD-TEX4-X4`、`HD-TEX-FIX-V4` |
| [X2](https://www.moddb.com/mods/no-one-lives-forever-esrgan-upscale-pack/addons/nolf-esrgan-upscale-pack-x2-v3) | `HD-COMMON-X2`、`HD-TEX1-X2`、`HD-TEX2-X2`、`HD-TEX-FIX-V4` |

两种都需要[修复包](https://www.moddb.com/mods/no-one-lives-forever-esrgan-upscale-pack/addons/nolf-esrgan-upscale-pack-v4-fix-for-x2-and-x4)（`HD-TEX-FIX-V4.REZ`）。文件不全时启动器不会加载贴图包；两种都齐全时用 X4。

贴图包自带关卡文件，场景里的图片必须和它的倍数一致，所以启动器会按贴图包选择中文图片：

| 贴图包 | 场景里的中文图片 |
| --- | --- |
| 没有 | 随汉化包安装，不用另外下载 |
| X2 | 随汉化包安装，不用另外下载 |
| X4 | 需要 `NOLF_CN_HD.REZ`：下载 `NOLF_CN_HD_2.0.7z`，把解压出来的文件和贴图包一起放进 `Custom` 文件夹。没有它时，场景图片里的文字是贴图包的英文 |

## 已知问题

- **个别场景掉帧**：LithTech 引擎处理动态光照的老问题，和汉化无关。可以在“选项 → 显示 → 高级”里关闭光照贴图。
- **读取存档时可能闪退**：1.0 时期记录过的引擎问题。请常存档，重要节点存到不同的档位。
- **X4 贴图可能内存不足**：游戏是 32 位程序，最多使用 4 GB 内存。遇到时换用 X2。
- **图片里的英文**：游戏标志、品牌标志和原本就看不清的小字保留原样。

## 作弊码

按 **`~`** 打开控制台，输入代码后回车。

- 必须**全小写**，且都以 `mp` 开头
- **多人游戏中无效**（除第三人称切换外）
- 用过作弊码的存档会被标记

### 常用

| 代码 | 效果 |
| --- | --- |
| `mpimyourfather` | 上帝模式 |
| `mpdrdentz` | 生命全满 |
| `mpwonderbra` | 护甲全满 |
| `mpwegotdeathstar` | 弹药全满 |
| `mpsanta` | 生命、护甲、弹药全满 |
| `mpmimimi` | 获得所有武器 |
| `mpkingoftehmonstars` | 所有武器 + 无限弹药 |
| `mpyoulooklikeyouneedamonkey` | 获得所有道具装备 |
| `mpgoattech` | 当前武器的全部改装件 |
| `mphookmeup` | 补齐本关的默认携带装备 |

### 关卡与移动

| 代码 | 效果 |
| --- | --- |
| `mpclip` | 穿墙模式 |
| `mpteleport` | 传送 |
| `mpmaphole` | 直接通过当前关卡 |
| `mpbeenthere` | 解锁全部任务 |
| `mpboyisuck` | 清除本关所有敌人 |
| `mpasscam` | 第三人称视角 |
| `mpracerboy` | 召唤摩托车 |
| `mprosebud` | 召唤雪地摩托 |

### 杂项

| 代码 | 效果 |
| --- | --- |
| `mpexorbitantamounts` | 夸张的血液效果 |
| `mpwhoami` | 重置玩家记录 |
| `mppos` | 显示坐标 |
| `mptriggers` | 显示触发区域 |
| `mpbuild` | 显示版本信息 |
