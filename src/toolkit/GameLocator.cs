// ===================================================================
// NOLF_CN_Toolkit - 游戏目录的定位与体检
//
// 三个页签都要用游戏目录,所以集中在这里解决一次。
//
// 设计上的一个原则:**不要在功能出错时才告诉用户缺东西**。启动时就把目录
// 体检一遍,缺什么直接写在界面上,对应的页签自己灰掉并说明原因。这个项目
// 之前吃过"报成功但什么都没变"的亏(编译只装进发布包、游戏目录还是旧的),
// 所以宁可啰嗦。
// ===================================================================

using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Windows.Forms;

namespace NolfCnToolkit
{
    class GameStatus
    {
        public string Dir = "";
        public bool HasGameExe;          // lithtech.exe 或 NOLF.exe
        public bool HasModernizer;       // lithtech.exe
        public bool HasCnProxy;          // NOLF_CN\CSHELL_MODERNIZER_ORIG.DLL
        public bool HasCnRez;            // Custom\NOLF_CN_GDI.REZ
        public bool HasFonts;            // NOLF_CN\NOLFCN-Regular.otf

        public bool IsGame { get { return HasGameExe; } }

        // 导入文本只需要汉化包本身。封包的读写和字符串资源的改写都在
        // 本程序里做,不再依赖 LithRez.exe 或 NOLF_CN_TextPacker.exe。
        public bool CanImportText { get { return HasCnRez; } }
        public bool CanChangeFont { get { return HasCnProxy; } }

        public string Summary()
        {
            StringBuilder sb = new StringBuilder();
            sb.Append(HasModernizer ? "Modernizer" : (HasGameExe ? "原版 NOLF" : "不是游戏目录"));
            if (!HasCnProxy) sb.Append("  ·  未安装汉化补丁");
            else if (!HasCnRez) sb.Append("  ·  缺 Custom\\NOLF_CN_GDI.REZ");
            return sb.ToString();
        }
    }

    static class GameLocator
    {
        public const string DefaultDir = @"C:\Games\NOLF";

        public static string CnDir(string game) { return Path.Combine(game, "NOLF_CN"); }
        public static string RezPath(string game) { return Path.Combine(Path.Combine(game, "Custom"), "NOLF_CN_GDI.REZ"); }
        // 注:这里不再有 LithRezPath / PackerPath。封包读写和字符串资源改写
        // 都在本程序内完成(RezArchive.cs / CresStrings.cs / TextImporter.cs),
        // LithRez.exe 与 NOLF_CN_TextPacker.exe 都已不是运行时依赖。
        public static string AutoexecPath(string game) { return Path.Combine(game, "autoexec.cfg"); }
        public static string FontRegular(string game) { return Path.Combine(CnDir(game), "NOLFCN-Regular.otf"); }
        public static string FontBold(string game) { return Path.Combine(CnDir(game), "NOLFCN-Bold.otf"); }

        public static GameStatus Check(string dir)
        {
            GameStatus s = new GameStatus();
            s.Dir = dir ?? "";
            if (string.IsNullOrEmpty(dir) || !Directory.Exists(dir)) return s;

            s.HasModernizer = File.Exists(Path.Combine(dir, "lithtech.exe"));
            s.HasGameExe = s.HasModernizer || File.Exists(Path.Combine(dir, "NOLF.exe"));
            s.HasCnProxy = File.Exists(Path.Combine(CnDir(dir), "CSHELL_MODERNIZER_ORIG.DLL"));
            s.HasCnRez = File.Exists(RezPath(dir));
            s.HasFonts = File.Exists(FontRegular(dir));
            return s;
        }

        // 常见安装位置。找不到也不要紧,后面会让用户自己选。
        static IEnumerable<string> Candidates()
        {
            yield return DefaultDir;
            string exeDir = AppDirectory();
            yield return exeDir;                                  // 工具就放在游戏根目录时
            yield return Path.GetDirectoryName(exeDir) ?? exeDir;  // 放在子目录时
            string[] roots = { @"C:\Games", @"C:\GOG Games", @"D:\Games", @"D:\GOG Games" };
            string[] names = { "NOLF", "No One Lives Forever", "The Operative - No One Lives Forever" };
            foreach (string r in roots)
                foreach (string n in names)
                    yield return Path.Combine(r, n);
            foreach (string pf in new string[] {
                Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86),
                Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles) })
            {
                if (string.IsNullOrEmpty(pf)) continue;
                yield return Path.Combine(Path.Combine(pf, "Steam"), @"steamapps\common\NOLF");
                foreach (string n in names) yield return Path.Combine(pf, n);
            }
        }

        public static string AppDirectory()
        {
            return Path.GetDirectoryName(Application.ExecutablePath) ?? Environment.CurrentDirectory;
        }

        // ---------------------------------------------------------------
        // 配置。写 %APPDATA%,不写 exe 同级 —— 工具可能被放进 Program Files,
        // 那里普通权限写不了,而失败是静默的。
        // ---------------------------------------------------------------
        static string ConfigPath()
        {
            string dir = Path.Combine(
                Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "NOLF_CN_Toolkit");
            try { Directory.CreateDirectory(dir); }
            catch { return Path.Combine(AppDirectory(), "NOLF_CN_Toolkit.ini"); }
            return Path.Combine(dir, "config.ini");
        }

        public static string LoadSavedDir()
        {
            try
            {
                string p = ConfigPath();
                if (!File.Exists(p)) return null;
                foreach (string line in File.ReadAllLines(p, Encoding.UTF8))
                    if (line.StartsWith("GameDir=", StringComparison.OrdinalIgnoreCase))
                        return line.Substring(8).Trim();
            }
            catch { }
            return null;
        }

        public static void SaveDir(string dir)
        {
            try { File.WriteAllText(ConfigPath(), "GameDir=" + dir + Environment.NewLine, Encoding.UTF8); }
            catch { }
        }

        // ---------------------------------------------------------------
        // 启动时调用:自动找,找不到就问。
        // 返回 null 表示用户放弃了。
        // ---------------------------------------------------------------
        public static GameStatus Resolve(IWin32Window owner)
        {
            string saved = LoadSavedDir();
            if (!string.IsNullOrEmpty(saved))
            {
                GameStatus s = Check(saved);
                if (s.IsGame) return s;
            }

            foreach (string c in Candidates())
            {
                if (string.IsNullOrEmpty(c)) continue;
                GameStatus s = Check(c);
                if (s.IsGame) { SaveDir(c); return s; }
            }

            MessageBox.Show(owner,
                "没有在 " + DefaultDir + " 找到《无人永生》,也没能在常见位置找到。\r\n\r\n" +
                "请手动指定游戏目录 —— 就是含有 lithtech.exe(或 NOLF.exe)的那个文件夹。",
                "找不到游戏", MessageBoxButtons.OK, MessageBoxIcon.Information);

            return Ask(owner, null);
        }

        // 让用户选目录,选错了就说明错在哪、允许重选。返回 null 表示放弃。
        public static GameStatus Ask(IWin32Window owner, string startAt)
        {
            while (true)
            {
                using (FolderBrowserDialog dlg = new FolderBrowserDialog())
                {
                    dlg.Description = "选择《无人永生》的安装目录(含 lithtech.exe 或 NOLF.exe)";
                    dlg.ShowNewFolderButton = false;
                    if (!string.IsNullOrEmpty(startAt) && Directory.Exists(startAt)) dlg.SelectedPath = startAt;
                    else if (Directory.Exists(DefaultDir)) dlg.SelectedPath = DefaultDir;

                    if (dlg.ShowDialog(owner) != DialogResult.OK) return null;

                    GameStatus s = Check(dlg.SelectedPath);
                    if (s.IsGame) { SaveDir(s.Dir); return s; }

                    DialogResult again = MessageBox.Show(owner,
                        "这个目录里没有 lithtech.exe,也没有 NOLF.exe:\r\n" + dlg.SelectedPath +
                        "\r\n\r\n要重新选择吗?",
                        "不是游戏目录", MessageBoxButtons.RetryCancel, MessageBoxIcon.Warning);
                    if (again != DialogResult.Retry) return null;
                    startAt = dlg.SelectedPath;
                }
            }
        }

        // ---------------------------------------------------------------
        // 备份:同目录下的 backup 子目录,带时间戳。
        // 另外第一次备份时额外留一份 .orig —— 时间戳备份多了会分不清哪个是
        // 最初的原版,而"还原成原版"是用户最需要的那个操作。
        // ---------------------------------------------------------------
        public static string BackupFile(string path)
        {
            if (!File.Exists(path)) return null;
            string dir = Path.Combine(Path.GetDirectoryName(path), "backup");
            Directory.CreateDirectory(dir);

            string name = Path.GetFileName(path);
            string orig = Path.Combine(dir, name + ".orig");
            if (!File.Exists(orig)) File.Copy(path, orig);

            string stamped = Path.Combine(dir, name + "." + DateTime.Now.ToString("yyyyMMdd-HHmmss") + ".bak");
            File.Copy(path, stamped, true);
            return stamped;
        }

        public static string OrigBackup(string path)
        {
            string p = Path.Combine(Path.Combine(Path.GetDirectoryName(path), "backup"),
                                    Path.GetFileName(path) + ".orig");
            return File.Exists(p) ? p : null;
        }

        public static string HumanSize(long bytes)
        {
            if (bytes >= 1024L * 1024) return (bytes / 1024.0 / 1024.0).ToString("0.0") + " MB";
            if (bytes >= 1024) return (bytes / 1024.0).ToString("0.0") + " KB";
            return bytes + " B";
        }
    }
}
