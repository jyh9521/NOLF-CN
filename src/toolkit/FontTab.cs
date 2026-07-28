// ===================================================================
// 页签二:游戏字体
//
// 做的事:把用户选的字体的内部家族名改写成 NCN01,存成
// NOLF_CN\NOLFCN-Regular.otf 和 NOLFCN-Bold.otf。原因见 SfntFont.cs 开头。
//
// 三个实现上的选择,都有理由:
//
// 1) 预览渲染的是**改名后的产物**,不是原始文件。这样看到的就是游戏会拿到
//    的东西 —— 如果改写过程弄坏了字体,预览当场就不对,不用等进游戏才发现。
//
// 2) 覆盖检查用**当前译文里真正出现的字**,而不是一份固定样本。译文里有
//    2400 多个不同的汉字,拿哪些字去试是有答案的,不用猜。
//
// 3) 输出文件名固定带 .otf,哪怕源文件是 .ttf 或 .ttc。AddFontResourceExW
//    看的是文件内容不是扩展名,而代理里那两个文件名是写死的。
//
// 授权:用系统自带字体生成的文件只能自己用,不能随汉化包分发。
// ===================================================================

using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Text;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Windows.Forms;
using Microsoft.Win32;

namespace NolfCnToolkit
{
    class FontEntry
    {
        public string Display;      // 注册表里的显示名
        public string File;         // 完整路径
        public override string ToString() { return Display; }
    }

    class FontTab : UserControl
    {
        MainForm m_owner;

        TextBox m_filter;
        ListBox m_list;
        Label m_lblFile;
        ComboBox m_face;
        Label m_lblFaceCap;
        CheckBox m_chkSeparateBold;
        ComboBox m_boldFace;
        Label m_lblInfo;
        Label m_lblCoverage;
        Panel m_preview;
        Button m_btnApply, m_btnRestore, m_btnBrowse;

        List<FontEntry> m_allFonts = new List<FontEntry>();
        byte[] m_currentFile;               // 选中的字体文件原始字节
        string m_currentPath = "";
        PrivateFontCollection m_pfc;
        IntPtr m_pfcMem = IntPtr.Zero;
        Font m_previewFont;
        HashSet<int> m_coverage;
        List<char> m_missing = new List<char>();
        bool m_loading;                     // 填下拉框时挡住 SelectedIndexChanged

        public FontTab(MainForm owner)
        {
            m_owner = owner;
            BuildUi();
            LoadInstalledFonts();
            UpdateButtons();
        }

        // ---------------------------------------------------------------
        void BuildUi()
        {
            // 左:字体列表
            Panel left = new Panel();
            left.Dock = DockStyle.Left;
            left.Width = 330;

            Label cap = new Label(); cap.Text = "已安装的字体"; cap.AutoSize = true; cap.Location = new Point(0, 0);

            m_filter = new TextBox();
            m_filter.Location = new Point(0, 22);
            m_filter.Width = 320;
            m_filter.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;
            m_filter.TextChanged += delegate { FillList(); };

            m_list = new ListBox();
            m_list.Location = new Point(0, 52);
            m_list.Size = new Size(320, 380);
            m_list.Anchor = AnchorStyles.Top | AnchorStyles.Bottom | AnchorStyles.Left | AnchorStyles.Right;
            m_list.IntegralHeight = false;
            m_list.SelectedIndexChanged += OnPickInstalled;

            m_btnBrowse = Ui.Btn("从文件选择…", 320, OnBrowseFile);
            m_btnBrowse.Location = new Point(0, 440);
            m_btnBrowse.Anchor = AnchorStyles.Bottom | AnchorStyles.Left | AnchorStyles.Right;

            Label tip = Ui.Note("支持 .ttf / .otf / .ttc;.fon 点阵字体不行");
            tip.Location = new Point(0, 474);
            tip.Size = new Size(320, 34);
            tip.Anchor = AnchorStyles.Bottom | AnchorStyles.Left | AnchorStyles.Right;

            left.Controls.AddRange(new Control[] { cap, m_filter, m_list, m_btnBrowse, tip });

            // 右:详情
            Panel right = new Panel();
            right.Dock = DockStyle.Fill;
            right.Padding = new Padding(16, 0, 0, 0);

            m_lblFile = new Label();
            m_lblFile.Location = new Point(16, 2);
            m_lblFile.Size = new Size(640, 20);
            m_lblFile.AutoEllipsis = true;
            m_lblFile.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;

            m_lblFaceCap = new Label(); m_lblFaceCap.Text = "字体"; m_lblFaceCap.AutoSize = true; m_lblFaceCap.Location = new Point(16, 30);
            m_face = new ComboBox();
            m_face.Location = new Point(66, 26);
            m_face.Width = 300;
            m_face.DropDownStyle = ComboBoxStyle.DropDownList;
            m_face.SelectedIndexChanged += delegate { if (!m_loading) OnFaceChanged(); };

            m_chkSeparateBold = new CheckBox();
            m_chkSeparateBold.Text = "单独指定粗体(不选则由系统合成)";
            m_chkSeparateBold.AutoSize = true;
            m_chkSeparateBold.Location = new Point(16, 58);
            m_chkSeparateBold.CheckedChanged += delegate { m_boldFace.Enabled = m_chkSeparateBold.Checked; };

            m_boldFace = new ComboBox();
            m_boldFace.Location = new Point(66, 82);
            m_boldFace.Width = 300;
            m_boldFace.DropDownStyle = ComboBoxStyle.DropDownList;
            m_boldFace.Enabled = false;

            m_lblInfo = new Label();
            m_lblInfo.Location = new Point(16, 114);
            m_lblInfo.Size = new Size(640, 40);
            m_lblInfo.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;

            m_lblCoverage = new Label();
            m_lblCoverage.Location = new Point(16, 156);
            m_lblCoverage.Size = new Size(640, 46);
            m_lblCoverage.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;

            Label pcap = new Label(); pcap.Text = "预览(改名后的实际产物)"; pcap.AutoSize = true; pcap.Location = new Point(16, 208);

            m_preview = new Panel();
            m_preview.Location = new Point(16, 230);
            m_preview.Size = new Size(640, 190);
            m_preview.BorderStyle = BorderStyle.FixedSingle;
            m_preview.BackColor = Color.Black;
            m_preview.Anchor = AnchorStyles.Top | AnchorStyles.Bottom | AnchorStyles.Left | AnchorStyles.Right;
            m_preview.Paint += OnPreviewPaint;

            m_btnApply = Ui.Btn("生成并应用到游戏", 170, OnApply);
            m_btnApply.Location = new Point(16, 434);
            m_btnApply.Anchor = AnchorStyles.Bottom | AnchorStyles.Left;
            m_btnApply.Font = new Font(Font, FontStyle.Bold);

            m_btnRestore = Ui.Btn("还原为原版字体", 150, OnRestore);
            m_btnRestore.Location = new Point(196, 434);
            m_btnRestore.Anchor = AnchorStyles.Bottom | AnchorStyles.Left;

            Label warn = Ui.Note(
                "提示:换完字体要重新启动游戏才会生效。\r\n" +
                "用系统自带字体(微软雅黑等)生成的文件只能自己用 —— 那些字体有版权,不要随汉化包分发。");
            warn.Location = new Point(16, 470);
            warn.Size = new Size(640, 44);
            warn.Anchor = AnchorStyles.Bottom | AnchorStyles.Left | AnchorStyles.Right;

            right.Controls.AddRange(new Control[] {
                m_lblFile, m_lblFaceCap, m_face, m_chkSeparateBold, m_boldFace,
                m_lblInfo, m_lblCoverage, pcap, m_preview, m_btnApply, m_btnRestore, warn });

            Controls.Add(right);
            Controls.Add(left);
        }

        public void OnGameDirChanged() { UpdateButtons(); m_preview.Invalidate(); }

        // ---------------------------------------------------------------
        // 枚举已安装字体。走注册表而不是 InstalledFontCollection,因为我们
        // 需要的是**文件路径**,而 InstalledFontCollection 只给家族名。
        // ---------------------------------------------------------------
        void LoadInstalledFonts()
        {
            Dictionary<string, FontEntry> byPath = new Dictionary<string, FontEntry>(StringComparer.OrdinalIgnoreCase);
            string sysFonts = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows), "Fonts");

            ReadFontKey(Registry.LocalMachine, sysFonts, byPath);
            ReadFontKey(Registry.CurrentUser, sysFonts, byPath);

            m_allFonts = new List<FontEntry>(byPath.Values);
            m_allFonts.Sort(delegate (FontEntry a, FontEntry b)
            { return string.Compare(a.Display, b.Display, StringComparison.CurrentCulture); });

            FillList();
        }

        static void ReadFontKey(RegistryKey root, string sysFonts, Dictionary<string, FontEntry> byPath)
        {
            try
            {
                using (RegistryKey k = root.OpenSubKey(@"SOFTWARE\Microsoft\Windows NT\CurrentVersion\Fonts"))
                {
                    if (k == null) return;
                    foreach (string name in k.GetValueNames())
                    {
                        string v = k.GetValue(name) as string;
                        if (string.IsNullOrEmpty(v)) continue;

                        string ext = Path.GetExtension(v).ToLowerInvariant();
                        if (ext != ".ttf" && ext != ".otf" && ext != ".ttc" && ext != ".otc") continue;

                        string full = Path.IsPathRooted(v) ? v : Path.Combine(sysFonts, v);
                        if (!File.Exists(full)) continue;

                        FontEntry e = new FontEntry();
                        e.File = full;
                        e.Display = StripSuffix(name);
                        if (!byPath.ContainsKey(full)) byPath[full] = e;
                    }
                }
            }
            catch { /* 读不到就算了,用户还可以从文件选 */ }
        }

        static string StripSuffix(string s)
        {
            int i = s.LastIndexOf(" (", StringComparison.Ordinal);
            return i > 0 ? s.Substring(0, i) : s;
        }

        void FillList()
        {
            string q = m_filter.Text.Trim();
            m_list.BeginUpdate();
            m_list.Items.Clear();
            for (int i = 0; i < m_allFonts.Count; i++)
            {
                FontEntry e = m_allFonts[i];
                if (q.Length > 0 &&
                    e.Display.IndexOf(q, StringComparison.CurrentCultureIgnoreCase) < 0 &&
                    Path.GetFileName(e.File).IndexOf(q, StringComparison.OrdinalIgnoreCase) < 0) continue;
                m_list.Items.Add(e);
            }
            m_list.EndUpdate();
        }

        // ---------------------------------------------------------------
        // 选中一个字体
        // ---------------------------------------------------------------
        void OnPickInstalled(object sender, EventArgs e)
        {
            FontEntry f = m_list.SelectedItem as FontEntry;
            if (f != null) LoadFontFile(f.File);
        }

        void OnBrowseFile(object sender, EventArgs e)
        {
            using (OpenFileDialog dlg = new OpenFileDialog())
            {
                dlg.Title = "选择字体文件";
                dlg.Filter = "字体 (*.ttf;*.otf;*.ttc;*.otc)|*.ttf;*.otf;*.ttc;*.otc|所有文件 (*.*)|*.*";
                if (dlg.ShowDialog(this) == DialogResult.OK)
                {
                    m_list.ClearSelected();
                    LoadFontFile(dlg.FileName);
                }
            }
        }

        void LoadFontFile(string path)
        {
            m_loading = true;
            try
            {
                byte[] data = File.ReadAllBytes(path);
                if (!SfntFont.LooksLikeSfnt(data))
                {
                    m_currentFile = null;
                    m_lblFile.Text = path;
                    m_lblInfo.Text = "这不是 TrueType/OpenType 字体。.fon 这类点阵字体游戏用不了。";
                    m_lblInfo.ForeColor = Color.Firebrick;
                    m_lblCoverage.Text = "";
                    ClearPreview();
                    UpdateButtons();
                    return;
                }

                m_currentFile = data;
                m_currentPath = path;
                m_lblFile.Text = path + "   (" + GameLocator.HumanSize(data.Length) + ")";

                // 每个 face 只解析一次。TTC 动辄二三十 MB(msyh.ttc 里有三个
                // 字体),Parse 会把该 face 的所有表都拷一份 —— 为了填个下拉框
                // 反复解析会白白搬掉几百 MB。
                int n = SfntFont.CountFonts(data);
                m_face.Items.Clear();
                m_boldFace.Items.Clear();

                int regularIndex = -1, boldIndex = -1;
                for (int i = 0; i < n; i++)
                {
                    string label;
                    try
                    {
                        SfntFont f = SfntFont.Parse(data, i);
                        label = f.FamilyName + "  " + f.SubfamilyName;
                        if (f.IsBold) { if (boldIndex < 0) boldIndex = i; }
                        else if (regularIndex < 0) regularIndex = i;
                    }
                    catch { label = "第 " + (i + 1) + " 个(无法解析)"; }
                    m_face.Items.Add(label);
                    m_boldFace.Items.Add(label);
                }

                bool multi = n > 1;
                m_face.Enabled = multi;
                m_chkSeparateBold.Enabled = multi;
                if (!multi) { m_chkSeparateBold.Checked = false; m_boldFace.Enabled = false; }

                if (regularIndex < 0) regularIndex = 0;
                m_face.SelectedIndex = regularIndex;
                m_boldFace.SelectedIndex = boldIndex >= 0 ? boldIndex : regularIndex;
            }
            catch (Exception ex)
            {
                m_currentFile = null;
                Ui.Error(this, "读取字体文件失败。\r\n系统目录里的字体一般是可以读的;如果提示拒绝访问,\r\n可以先把字体文件复制到别处再选。", ex);
            }
            finally { m_loading = false; }
            OnFaceChanged();
        }

        // ---------------------------------------------------------------
        // 生成产物 + 预览 + 覆盖检查
        // ---------------------------------------------------------------
        byte[] BuildRenamed(int faceIndex)
        {
            SfntFont f = SfntFont.Parse(m_currentFile, faceIndex);
            m_coverage = f.BuildCoverage();
            f.SetFamilyName("NCN01");
            return f.Build();
        }

        void OnFaceChanged()
        {
            ClearPreview();
            m_missing.Clear();
            m_lblCoverage.Text = "";

            if (m_currentFile == null || m_face.SelectedIndex < 0) { UpdateButtons(); return; }

            try
            {
                SfntFont probe = SfntFont.Parse(m_currentFile, m_face.SelectedIndex);
                m_lblInfo.ForeColor = SystemColors.ControlText;
                m_lblInfo.Text = string.Format("{0}  ·  {1}  ·  字重 {2}{3}",
                    probe.FamilyName, probe.SubfamilyName, probe.WeightClass, probe.IsBold ? "(粗体)" : "");

                byte[] renamed = BuildRenamed(m_face.SelectedIndex);
                CheckCoverage();
                MakePreviewFont(renamed);
            }
            catch (Exception ex)
            {
                m_lblInfo.ForeColor = Color.Firebrick;
                m_lblInfo.Text = "无法处理这个字体:" + ex.Message;
            }

            m_preview.Invalidate();
            UpdateButtons();
        }

        // 拿当前译文里真正出现过的字去查,而不是一份固定样本
        void CheckCoverage()
        {
            if (m_coverage == null || m_coverage.Count == 0)
            {
                m_lblCoverage.ForeColor = Color.Firebrick;
                m_lblCoverage.Text = "这个字体没有可用的 Unicode 字符表(cmap),游戏用不了。";
                return;
            }

            HashSet<char> want = CollectTranslationChars();
            m_missing.Clear();
            foreach (char c in want) if (!m_coverage.Contains(c)) m_missing.Add(c);
            m_missing.Sort();

            if (m_missing.Count == 0)
            {
                m_lblCoverage.ForeColor = Color.DarkGreen;
                m_lblCoverage.Text = string.Format(
                    "覆盖检查通过:译文用到的 {0} 个字这个字体都有(字体共收录 {1} 个字符)。",
                    want.Count, m_coverage.Count);
            }
            else
            {
                m_lblCoverage.ForeColor = Color.Firebrick;
                StringBuilder sb = new StringBuilder();
                for (int i = 0; i < m_missing.Count && i < 40; i++) sb.Append(m_missing[i]);
                m_lblCoverage.Text = string.Format(
                    "缺 {0} / {1} 个字,游戏里会显示成方框:{2}{3}",
                    m_missing.Count, want.Count, sb.ToString(), m_missing.Count > 40 ? " …" : "");
            }
        }

        HashSet<char> CollectTranslationChars()
        {
            HashSet<char> set = new HashSet<char>();
            string tsv = Path.Combine(m_owner.Status.Dir, "NOLF_en_zh.tsv");
            if (File.Exists(tsv))
            {
                try
                {
                    List<string> problems = new List<string>();
                    TsvFile f = TsvFile.Load(tsv, problems);
                    for (int i = 0; i < f.Rows.Count; i++)
                    {
                        if (f.Rows[i].Kind != TsvLineKind.Data) continue;
                        string s = f.Rows[i].Chinese;
                        for (int k = 0; k < s.Length; k++) if (s[k] > 0x2000) set.Add(s[k]);
                    }
                }
                catch { }
            }
            if (set.Count == 0)
            {
                // 没有译文文件时的兜底样本
                const string sample =
                    "无人永生单人游戏多人游戏选项退出载入保存新建难度设置画面声音键位控制" +
                    "任务目标简报武器弹药生命护甲氧气道具装备继续返回确定取消是否" +
                    "开始暂停恢复重试音量分辨率全屏窗口亮度字幕语言灵敏度反转";
                for (int i = 0; i < sample.Length; i++) set.Add(sample[i]);
            }
            return set;
        }

        void MakePreviewFont(byte[] data)
        {
            ClearPreview();
            try
            {
                m_pfcMem = Marshal.AllocCoTaskMem(data.Length);
                Marshal.Copy(data, 0, m_pfcMem, data.Length);
                m_pfc = new PrivateFontCollection();
                m_pfc.AddMemoryFont(m_pfcMem, data.Length);
                if (m_pfc.Families.Length > 0)
                    m_previewFont = new Font(m_pfc.Families[0], 20f, FontStyle.Regular, GraphicsUnit.Pixel);
            }
            catch { m_previewFont = null; }
        }

        void ClearPreview()
        {
            if (m_previewFont != null) { m_previewFont.Dispose(); m_previewFont = null; }
            if (m_pfc != null) { m_pfc.Dispose(); m_pfc = null; }
            if (m_pfcMem != IntPtr.Zero) { Marshal.FreeCoTaskMem(m_pfcMem); m_pfcMem = IntPtr.Zero; }
        }

        void OnPreviewPaint(object sender, PaintEventArgs e)
        {
            // 这里必须用 Graphics.DrawString(GDI+),不能用 TextRenderer。
            // TextRenderer 走的是 GDI,而 PrivateFontCollection 加进去的字体
            // 只有 GDI+ 看得见 —— 用 TextRenderer 画不会报错,只会**悄悄换成
            // 默认字体**,预览看起来正常但根本没在预览你选的字体。
            e.Graphics.Clear(Color.Black);
            e.Graphics.TextRenderingHint = System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;

            if (m_previewFont == null)
            {
                using (SolidBrush gray = new SolidBrush(Color.Gray))
                    e.Graphics.DrawString("选择一个字体后在这里预览", Font, gray, 12, 12);
                return;
            }

            string[] lines = {
                "无人永生",
                "单人游戏    多人游戏    选项    退出",
                "任务目标已更新",
                "生命 100   护甲 50   弹药 12/48",
                "ABCDEFG abcdefg 0123456789"
            };
            float[] sizes = { 30f, 20f, 18f, 16f, 16f };

            using (SolidBrush white = new SolidBrush(Color.White))
            {
                float y = 10;
                for (int i = 0; i < lines.Length; i++)
                {
                    using (Font f = new Font(m_previewFont.FontFamily, sizes[i], FontStyle.Regular, GraphicsUnit.Pixel))
                    {
                        e.Graphics.DrawString(lines[i], f, white, 12, y);
                        y += sizes[i] + 12;
                    }
                }
            }
        }

        // ---------------------------------------------------------------
        void UpdateButtons()
        {
            GameStatus st = m_owner.Status;
            bool ready = m_currentFile != null && m_face.SelectedIndex >= 0 && st.CanChangeFont;
            m_btnApply.Enabled = ready;

            string reg = GameLocator.FontRegular(st.Dir);
            m_btnRestore.Enabled = st.CanChangeFont && GameLocator.OrigBackup(reg) != null;

            if (!st.CanChangeFont)
            {
                m_lblCoverage.ForeColor = Color.Firebrick;
                m_lblCoverage.Text = "这个游戏目录里没有汉化补丁(缺 NOLF_CN\\CSHELL_MODERNIZER_ORIG.DLL),无法换字体。";
            }
        }

        void OnApply(object sender, EventArgs e)
        {
            GameStatus st = m_owner.Status;
            string reg = GameLocator.FontRegular(st.Dir);
            string bold = GameLocator.FontBold(st.Dir);

            if (m_missing.Count > 0)
            {
                if (!Ui.Confirm(this,
                    "这个字体缺 " + m_missing.Count + " 个译文里用到的字,那些字在游戏里会显示成方框。\r\n\r\n仍然要应用吗?",
                    "覆盖不全")) return;
            }

            if (!Ui.Confirm(this,
                "即将写入:\r\n\r\n  " + reg + "\r\n  " + bold +
                "\r\n\r\n原字体会先备份到 NOLF_CN\\backup。换完需要重启游戏。", "确认换字体")) return;

            Cursor prev = Cursor;
            Cursor = Cursors.WaitCursor;
            try
            {
                byte[] regularData = BuildRenamed(m_face.SelectedIndex);

                int boldIndex = m_chkSeparateBold.Checked && m_boldFace.SelectedIndex >= 0
                    ? m_boldFace.SelectedIndex : m_face.SelectedIndex;
                byte[] boldData = boldIndex == m_face.SelectedIndex ? regularData : BuildRenamed(boldIndex);

                Directory.CreateDirectory(GameLocator.CnDir(st.Dir));
                GameLocator.BackupFile(reg);
                GameLocator.BackupFile(bold);

                WriteAtomic(reg, regularData);
                WriteAtomic(bold, boldData);

                Cursor = prev;
                string extra = boldIndex == m_face.SelectedIndex
                    ? "\r\n\r\n没有单独指定粗体,两个文件写的是同一个字体 —— 家族里只有常规体时,\r\nGDI 会自己合成粗体,这比塞一个假的粗体文件效果好。"
                    : "";
                MessageBox.Show(this,
                    "字体已更换。重新启动游戏即可看到效果。" + extra +
                    "\r\n\r\n改坏了可以点「还原为原版字体」。",
                    "完成", MessageBoxButtons.OK, MessageBoxIcon.Information);
            }
            catch (Exception ex)
            {
                Cursor = prev;
                Ui.Error(this, "写入字体失败。原字体的备份在 NOLF_CN\\backup 里。", ex);
            }
            finally { Cursor = prev; }

            m_owner.RefreshStatus();
            UpdateButtons();
        }

        static void WriteAtomic(string path, byte[] data)
        {
            // 先写临时文件再替换。直接覆盖时若中途失败,原文件已经没了 ——
            // 这个项目在别处踩过一次(open(p,'w') 先截断,编码失败留下 0 字节文件)。
            //
            // 用 File.Replace 而不是「先 Delete 再 Move」:后者在 Delete 成功、
            // Move 失败时会两头落空。Replace 由文件系统保证要么旧的要么新的。
            string tmp = path + ".tmp";
            File.WriteAllBytes(tmp, data);
            if (File.Exists(path)) File.Replace(tmp, path, null);
            else File.Move(tmp, path);
        }

        void OnRestore(object sender, EventArgs e)
        {
            GameStatus st = m_owner.Status;
            string reg = GameLocator.FontRegular(st.Dir);
            string bold = GameLocator.FontBold(st.Dir);
            string regOrig = GameLocator.OrigBackup(reg);
            string boldOrig = GameLocator.OrigBackup(bold);

            if (regOrig == null) { MessageBox.Show(this, "没有找到原版字体的备份。", "无法还原"); return; }
            if (!Ui.Confirm(this, "把 NOLF_CN 里的字体还原成第一次更换前的版本?", "还原字体")) return;

            try
            {
                File.Copy(regOrig, reg, true);
                if (boldOrig != null) File.Copy(boldOrig, bold, true);
                MessageBox.Show(this, "已还原。重新启动游戏生效。", "完成",
                    MessageBoxButtons.OK, MessageBoxIcon.Information);
            }
            catch (Exception ex) { Ui.Error(this, "还原失败。", ex); }
        }

        protected override void Dispose(bool disposing)
        {
            if (disposing) ClearPreview();
            base.Dispose(disposing);
        }
    }
}
