// ===================================================================
// 《无人永生》汉化小工具 —— 入口与主窗口
//
// 三个页签合一:文本导入、字体更换、按键修改。它们共用同一个游戏目录,
// 所以目录只在启动时确认一次,顶部常驻显示。
//
// 为什么是 .NET Framework 4.x / C# 5
// ---------------------------------
// Windows 7 之后系统自带 .NET Framework,用户双击就能跑,不用装运行时。
// 编译也只需要系统内置的
//   %WINDIR%\Microsoft.NET\Framework\v4.0.30319\csc.exe
// 不需要 .NET SDK,不需要 Visual Studio。代价是只能用 C# 5 的语法:
// **不要用字符串内插、null 条件运算符、表达式体成员、nameof**,
// 否则用内置 csc 编不过 —— 而"能不能用系统自带的编译器重建"正是这个
// 项目对可重建性的要求。
//
// 文件名用 ASCII(NOLF_CN_Toolkit.exe),窗口标题才是中文。这个项目在
// 非 ASCII 路径上栽过好几次(批处理按字节偏移解析、PowerShell 按 ANSI
// 解码把两行并成一行),构建产物一律不带中文。
// ===================================================================

using System;
using System.Drawing;
using System.IO;
using System.Windows.Forms;

namespace NolfCnToolkit
{
    static class Program
    {
        [STAThread]
        static void Main()
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);

            GameStatus st = GameLocator.Resolve(null);
            if (st == null) return;      // 用户放弃了

            Application.Run(new MainForm(st));
        }
    }

    class MainForm : Form
    {
        GameStatus m_status;

        Label m_lblPath;
        Label m_lblState;
        TabControl m_tabs;

        TextTab m_text;
        FontTab m_font;
        KeybindTab m_keys;

        public GameStatus Status { get { return m_status; } }

        public MainForm(GameStatus st)
        {
            m_status = st;

            Text = "《无人永生》汉化小工具";
            StartPosition = FormStartPosition.CenterScreen;
            ClientSize = new Size(1040, 700);
            MinimumSize = new Size(880, 560);
            Font = new Font("Microsoft YaHei UI", 9f);

            // ---- 顶部:游戏目录 ----
            Panel top = new Panel();
            top.Dock = DockStyle.Top;
            top.Height = 58;
            top.Padding = new Padding(10, 8, 10, 6);

            Label cap = new Label();
            cap.Text = "游戏目录";
            cap.AutoSize = true;
            cap.Location = new Point(10, 10);

            m_lblPath = new Label();
            m_lblPath.AutoEllipsis = true;
            m_lblPath.Location = new Point(76, 9);
            m_lblPath.Size = new Size(760, 20);
            m_lblPath.Font = new Font(Font, FontStyle.Bold);

            m_lblState = new Label();
            m_lblState.AutoEllipsis = true;
            m_lblState.Location = new Point(76, 31);
            m_lblState.Size = new Size(760, 20);
            m_lblState.ForeColor = Color.DimGray;

            Button btnChange = new Button();
            btnChange.Text = "更改…";
            btnChange.Size = new Size(90, 30);
            btnChange.Anchor = AnchorStyles.Top | AnchorStyles.Right;
            btnChange.Location = new Point(ClientSize.Width - 110, 12);
            btnChange.Click += OnChangeDir;

            Button btnOpen = new Button();
            btnOpen.Text = "打开目录";
            btnOpen.Size = new Size(90, 30);
            btnOpen.Anchor = AnchorStyles.Top | AnchorStyles.Right;
            btnOpen.Location = new Point(ClientSize.Width - 206, 12);
            btnOpen.Click += delegate
            {
                try { System.Diagnostics.Process.Start("explorer.exe", "\"" + m_status.Dir + "\""); }
                catch (Exception ex) { MessageBox.Show(this, ex.Message, "打不开目录"); }
            };

            top.Controls.AddRange(new Control[] { cap, m_lblPath, m_lblState, btnOpen, btnChange });

            // ---- 页签 ----
            m_tabs = new TabControl();
            m_tabs.Dock = DockStyle.Fill;
            m_tabs.Padding = new Point(14, 6);

            m_text = new TextTab(this);
            m_font = new FontTab(this);
            m_keys = new KeybindTab(this);

            m_tabs.TabPages.Add(MakePage("文本翻译", m_text));
            m_tabs.TabPages.Add(MakePage("游戏字体", m_font));
            m_tabs.TabPages.Add(MakePage("按键设置", m_keys));

            Controls.Add(m_tabs);
            Controls.Add(top);

            RefreshStatus();
        }

        static TabPage MakePage(string title, Control body)
        {
            TabPage p = new TabPage(title);
            p.Padding = new Padding(10);
            p.UseVisualStyleBackColor = true;
            body.Dock = DockStyle.Fill;
            p.Controls.Add(body);
            return p;
        }

        void OnChangeDir(object sender, EventArgs e)
        {
            if (m_text != null && !m_text.ConfirmDiscardChanges()) return;

            GameStatus s = GameLocator.Ask(this, m_status.Dir);
            if (s == null) return;
            m_status = s;
            RefreshStatus();
            m_text.OnGameDirChanged();
            m_font.OnGameDirChanged();
            m_keys.OnGameDirChanged();
        }

        public void RefreshStatus()
        {
            m_status = GameLocator.Check(m_status.Dir);
            m_lblPath.Text = m_status.Dir;
            m_lblState.Text = m_status.Summary();
            m_lblState.ForeColor = m_status.HasCnProxy ? Color.DimGray : Color.Firebrick;
        }

        protected override void OnFormClosing(FormClosingEventArgs e)
        {
            if (m_text != null && !m_text.ConfirmDiscardChanges()) { e.Cancel = true; return; }
            base.OnFormClosing(e);
        }
    }

    // 三个页签共用的一点小东西
    static class Ui
    {
        public static Button Btn(string text, int w, EventHandler onClick)
        {
            Button b = new Button();
            b.Text = text;
            b.AutoSize = false;
            b.Width = w;
            b.Height = 30;
            if (onClick != null) b.Click += onClick;
            return b;
        }

        public static Label Note(string text)
        {
            Label l = new Label();
            l.Text = text;
            l.AutoSize = false;
            l.ForeColor = Color.DimGray;
            return l;
        }

        public static void Error(IWin32Window owner, string what, Exception ex)
        {
            MessageBox.Show(owner, what + "\r\n\r\n" + ex.Message, "出错了",
                MessageBoxButtons.OK, MessageBoxIcon.Error);
        }

        public static bool Confirm(IWin32Window owner, string text, string caption)
        {
            return MessageBox.Show(owner, text, caption,
                MessageBoxButtons.OKCancel, MessageBoxIcon.Question) == DialogResult.OK;
        }
    }
}
