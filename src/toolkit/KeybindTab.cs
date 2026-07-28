// ===================================================================
// 页签三:按键设置
//
// 由原来的独立程序 KeybindEditor.cs 移植而来,逻辑原样保留,只是从
// Form 改成了 UserControl,配置文件路径改为跟随主窗口的游戏目录。
//
// 它存在的原因:非拉丁语言的 Windows 上,游戏内的改键界面有 bug,按下去
// 认不出键。所以绕开它,直接改 autoexec.cfg —— 键盘写 ##扫描码,鼠标写
// ##3/##4/##5,滚轮写 ##z-axis。下拉框选键,不受键盘布局影响。
//
// autoexec.cfg 用 Encoding.Default(系统 ANSI)读写,不是 UTF-8。
// 游戏就是按 ANSI 读的,换成 UTF-8 会让它读不懂。
// ===================================================================

using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;

namespace NolfCnToolkit
{
    class KeyOpt
    {
        public string Name; public string Kind; public int Code;
        public KeyOpt(string n, string k, int c) { Name = n; Kind = k; Code = c; }
    }

    class KeybindTab : UserControl
    {
        const string Unbound = "(未绑定)";

        MainForm m_owner;

        List<KeyOpt> keys = new List<KeyOpt>();
        Dictionary<string, string> tokenToName = new Dictionary<string, string>();
        Dictionary<string, KeyOpt> nameToOpt = new Dictionary<string, KeyOpt>();
        List<string[]> actions = new List<string[]>();      // {eng, zh}
        HashSet<string> managed = new HashSet<string>();

        TextBox txtPath;
        DataGridView grid;
        Label lblStatus;
        Dictionary<int, string> rowAction = new Dictionary<int, string>();
        bool suppress;
        string prevVal;

        public KeybindTab(MainForm owner)
        {
            m_owner = owner;
            BuildKeys();
            BuildActions();
            BuildUi();
            OnGameDirChanged();
        }

        public void OnGameDirChanged()
        {
            txtPath.Text = GameLocator.AutoexecPath(m_owner.Status.Dir);
            LoadGrid(false);
        }

        // ---------------------------------------------------------------
        string TokenOf(KeyOpt k)
        {
            if (k.Kind == "kb") return "kb:" + k.Code;
            if (k.Kind == "mb") return "mb:" + k.Code;
            return k.Kind;   // wu / wd / none
        }

        void AddKey(string name, string kind, int code)
        {
            KeyOpt k = new KeyOpt(name, kind, code);
            keys.Add(k);
            tokenToName[TokenOf(k)] = name;
            nameToOpt[name] = k;
        }

        void BuildKeys()
        {
            string[] kbd = {
                "A:30","B:48","C:46","D:32","E:18","F:33","G:34","H:35","I:23","J:36","K:37","L:38","M:50",
                "N:49","O:24","P:25","Q:16","R:19","S:31","T:20","U:22","V:47","W:17","X:45","Y:44","Z:21",
                "1:2","2:3","3:4","4:5","5:6","6:7","7:8","8:9","9:10","0:11",
                "空格 Space:57","回车 Enter:28","Tab:15","退格 Backspace:14","Esc:1",
                "左Ctrl:29","左Shift:42","左Alt:56","CapsLock:58",
                "- 减号:12","= 等号:13","[ 左括号:26","] 右括号:27","; 分号:39","' 引号:40","` 波浪键:41","\\ 反斜杠:43",
                ", 逗号:51",". 句号:52","/ 斜杠:53",
                "↑ 上箭头:200","↓ 下箭头:208","← 左箭头:203","→ 右箭头:205",
                "Home:199","End:207","PageUp:201","PageDown:209","Insert:210","Delete:211"
            };
            foreach (string s in kbd)
            {
                int p = s.LastIndexOf(':');
                AddKey(s.Substring(0, p), "kb", int.Parse(s.Substring(p + 1)));
            }
            for (int i = 1; i <= 12; i++) AddKey("F" + i, "kb", 58 + i);
            AddKey("鼠标左键", "mb", 3);
            AddKey("鼠标右键", "mb", 4);
            AddKey("鼠标中键", "mb", 5);
            AddKey("鼠标滚轮上", "wu", 0);
            AddKey("鼠标滚轮下", "wd", 0);
            AddKey(Unbound, "none", 0);
        }

        void AddAction(string eng, string zh)
        {
            actions.Add(new string[] { eng, zh });
            managed.Add(eng);
        }

        void BuildActions()
        {
            AddAction("Forward", "前进"); AddAction("Backward", "后退");
            AddAction("StrafeLeft", "向左侧移"); AddAction("StrafeRight", "向右侧移");
            AddAction("Left", "左转"); AddAction("Right", "右转"); AddAction("Strafe", "侧移(按住)");
            AddAction("Speed", "奔跑"); AddAction("RunLock", "切换始终奔跑");
            AddAction("TurnAround", "转身"); AddAction("Jump", "跳跃"); AddAction("Duck", "蹲下");
            AddAction("LookUp", "向上看"); AddAction("LookDown", "向下看"); AddAction("CenterView", "视角回正");
            AddAction("MouseAim", "鼠标瞄准");
            AddAction("Fire", "开火"); AddAction("Reload", "换弹");
            AddAction("NextWeapon", "下一件武器"); AddAction("PrevWeapon", "上一件武器");
            AddAction("NextAmmo", "切换弹药"); AddAction("HolsterWeapon", "收起武器");
            AddAction("ZoomIn", "瞄准镜放大"); AddAction("ZoomOut", "瞄准镜缩小");
            AddAction("Activate", "使用/交互"); AddAction("Inventory", "物品栏"); AddAction("FlashLight", "手电筒");
            AddAction("Mission", "任务简报"); AddAction("Score", "记分板");
            AddAction("QuickSave", "快速保存"); AddAction("QuickLoad", "快速读取");
            for (int i = 1; i <= 9; i++) AddAction("Weapon_" + i, "武器槽" + i);
            AddAction("Weapon_0", "武器槽0");
            AddAction("SendMessage", "发送消息"); AddAction("TeamMessage", "队伍消息");
        }

        // ---------------------------------------------------------------
        void BuildUi()
        {
            Panel head = new Panel();
            head.Dock = DockStyle.Top;
            head.Height = 40;

            Label lblPath = new Label();
            lblPath.Text = "配置文件"; lblPath.AutoSize = true; lblPath.Location = new Point(0, 8);

            txtPath = new TextBox();
            txtPath.Location = new Point(66, 5);
            txtPath.Width = 700;
            txtPath.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;
            txtPath.ReadOnly = true;
            txtPath.BackColor = SystemColors.Window;

            Button btnReload = Ui.Btn("重新读取", 90, delegate { LoadGrid(true); });
            btnReload.Location = new Point(774, 3);
            btnReload.Anchor = AnchorStyles.Top | AnchorStyles.Right;

            head.Controls.AddRange(new Control[] { lblPath, txtPath, btnReload });

            grid = new DataGridView();
            grid.Dock = DockStyle.Fill;
            grid.AllowUserToAddRows = false;
            grid.AllowUserToDeleteRows = false;
            grid.AllowUserToResizeRows = false;
            grid.ColumnHeadersHeight = 30;
            grid.ColumnHeadersHeightSizeMode = DataGridViewColumnHeadersHeightSizeMode.DisableResizing;
            grid.RowHeadersVisible = false;
            grid.AutoSizeColumnsMode = DataGridViewAutoSizeColumnsMode.Fill;
            grid.SelectionMode = DataGridViewSelectionMode.CellSelect;
            grid.EditMode = DataGridViewEditMode.EditOnEnter;
            grid.BackgroundColor = SystemColors.Window;

            DataGridViewTextBoxColumn colAct = new DataGridViewTextBoxColumn();
            colAct.HeaderText = "动作"; colAct.ReadOnly = true; colAct.FillWeight = 45;
            colAct.SortMode = DataGridViewColumnSortMode.NotSortable;

            DataGridViewComboBoxColumn colKey = new DataGridViewComboBoxColumn();
            colKey.HeaderText = "按键"; colKey.FillWeight = 55;
            colKey.FlatStyle = FlatStyle.Flat;
            colKey.DisplayStyle = DataGridViewComboBoxDisplayStyle.DropDownButton;
            colKey.SortMode = DataGridViewColumnSortMode.NotSortable;
            foreach (KeyOpt k in keys) colKey.Items.Add(k.Name);

            grid.Columns.Add(colAct);
            grid.Columns.Add(colKey);

            grid.DataError += delegate (object s, DataGridViewDataErrorEventArgs e) { e.ThrowException = false; };

            // 下拉只能选,不能手打
            grid.EditingControlShowing += delegate (object s, DataGridViewEditingControlShowingEventArgs e)
            {
                ComboBox cb = e.Control as ComboBox;
                if (cb != null) cb.DropDownStyle = ComboBoxStyle.DropDownList;
            };
            // 记下改动前的值,冲突时回退
            grid.CellBeginEdit += delegate (object s, DataGridViewCellCancelEventArgs e)
            {
                if (e.ColumnIndex == 1 && e.RowIndex >= 0)
                    prevVal = grid.Rows[e.RowIndex].Cells[1].Value as string;
            };
            // 让下拉选择立即提交,才会触发 CellValueChanged
            grid.CurrentCellDirtyStateChanged += delegate (object s, EventArgs e)
            {
                if (grid.IsCurrentCellDirty) grid.CommitEdit(DataGridViewDataErrorContexts.Commit);
            };
            // 实时冲突检测:同一个键不允许绑给两个动作
            grid.CellValueChanged += delegate (object s, DataGridViewCellEventArgs e)
            {
                if (suppress || e.ColumnIndex != 1 || e.RowIndex < 0) return;
                string val = grid.Rows[e.RowIndex].Cells[1].Value as string;
                if (val == null || val == Unbound) return;
                for (int i = 0; i < grid.Rows.Count; i++)
                {
                    if (i == e.RowIndex) continue;
                    if ((grid.Rows[i].Cells[1].Value as string) == val)
                    {
                        string who = grid.Rows[i].Cells[0].Value as string;
                        MessageBox.Show(this,
                            "「" + val + "」已经分配给【" + who + "】,不能重复设置。\r\n" +
                            "请先把那个动作改成别的键,或给本动作选其它键。",
                            "按键冲突", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                        suppress = true;
                        grid.Rows[e.RowIndex].Cells[1].Value = (prevVal != null ? prevVal : Unbound);
                        suppress = false;
                        return;
                    }
                }
            };

            Panel bottom = new Panel();
            bottom.Dock = DockStyle.Bottom;
            bottom.Height = 60;
            bottom.Padding = new Padding(0, 10, 0, 0);

            Button btnSave = Ui.Btn("保存", 140, delegate { DoSave(); });
            btnSave.Location = new Point(0, 10);
            btnSave.Height = 34;
            btnSave.Font = new Font(Font, FontStyle.Bold);

            Label hint = Ui.Note("改完保存,直接进游戏即可 —— 这个页签不需要重打包任何东西。");
            hint.Location = new Point(154, 18);
            hint.Size = new Size(520, 20);

            lblStatus = new Label();
            lblStatus.Location = new Point(154, 38);
            lblStatus.AutoSize = true;
            lblStatus.ForeColor = Color.DarkGreen;

            bottom.Controls.AddRange(new Control[] { btnSave, hint, lblStatus });

            Controls.Add(grid);
            Controls.Add(bottom);
            Controls.Add(head);
        }

        // ---------------------------------------------------------------
        // 读取当前绑定:action -> token(优先级 鼠标键 > 滚轮 > 键盘)
        // ---------------------------------------------------------------
        Dictionary<string, string> ReadBindings(string path)
        {
            Dictionary<string, string> map = new Dictionary<string, string>();
            Dictionary<string, int> pri = new Dictionary<string, int>();
            if (!File.Exists(path)) return map;

            string[] lines = File.ReadAllLines(path, Encoding.Default);
            Regex btn = new Regex("rangebind\\s+\"##(keyboard|mouse)\"\\s+\"##(\\d+)\"\\s+[-\\d.eE+]+\\s+[-\\d.eE+]+\\s+\"([A-Za-z_0-9]+)\"");
            Regex zax = new Regex("rangebind\\s+\"##mouse\"\\s+\"##z-axis\"\\s+([-\\d.]+)\\s+([-\\d.]+)\\s+\"(\\w+)\"(?:\\s+([-\\d.]+)\\s+([-\\d.]+)\\s+\"(\\w+)\")?");

            foreach (string line in lines)
            {
                Match mz = zax.Match(line);
                if (mz.Success)
                {
                    AssignWheel(map, pri, mz.Groups[1].Value, mz.Groups[3].Value);
                    if (mz.Groups[6].Success) AssignWheel(map, pri, mz.Groups[4].Value, mz.Groups[6].Value);
                    continue;
                }
                Match mb = btn.Match(line);
                if (mb.Success)
                {
                    string dev = mb.Groups[1].Value, code = mb.Groups[2].Value, act = mb.Groups[3].Value;
                    if (dev == "mouse" && code != "3" && code != "4" && code != "5") continue;
                    int p = (dev == "mouse") ? 3 : 1;
                    string tok = (dev == "mouse") ? ("mb:" + code) : ("kb:" + code);
                    SetIfHigher(map, pri, act, tok, p);
                }
            }
            return map;
        }

        void AssignWheel(Dictionary<string, string> map, Dictionary<string, int> pri, string lo, string act)
        {
            double v;
            double.TryParse(lo, System.Globalization.NumberStyles.Any,
                System.Globalization.CultureInfo.InvariantCulture, out v);
            SetIfHigher(map, pri, act, (v < 0) ? "wd" : "wu", 2);
        }

        void SetIfHigher(Dictionary<string, string> map, Dictionary<string, int> pri, string act, string tok, int p)
        {
            if (!managed.Contains(act)) return;
            if (!pri.ContainsKey(act) || p > pri[act]) { map[act] = tok; pri[act] = p; }
        }

        void LoadGrid(bool complainIfMissing)
        {
            string path = txtPath.Text;
            suppress = true;
            grid.Rows.Clear();
            rowAction.Clear();
            lblStatus.Text = "";

            if (!File.Exists(path))
            {
                suppress = false;
                grid.Enabled = false;
                lblStatus.ForeColor = Color.Firebrick;
                lblStatus.Text = "找不到 autoexec.cfg —— 先进游戏一次让它生成。";
                if (complainIfMissing) MessageBox.Show(this, "找不到配置文件:\r\n" + path, "读取失败");
                return;
            }

            grid.Enabled = true;
            Dictionary<string, string> cur = ReadBindings(path);
            foreach (string[] a in actions)
            {
                string disp = Unbound;
                if (cur.ContainsKey(a[0]) && tokenToName.ContainsKey(cur[a[0]])) disp = tokenToName[cur[a[0]]];
                int idx = grid.Rows.Add(new object[] { a[1], disp });
                rowAction[idx] = a[0];
            }
            suppress = false;
        }

        void DoSave()
        {
            if (grid.IsCurrentCellInEditMode) grid.EndEdit();
            string path = txtPath.Text;
            if (!File.Exists(path)) { MessageBox.Show(this, "找不到配置文件:\r\n" + path, "保存失败"); return; }

            Dictionary<string, KeyOpt> sel = new Dictionary<string, KeyOpt>();
            for (int i = 0; i < grid.Rows.Count; i++)
            {
                object v = grid.Rows[i].Cells[1].Value;
                string name = v == null ? null : v.ToString();
                if (name == null || name == Unbound) continue;
                if (nameToOpt.ContainsKey(name)) sel[rowAction[i]] = nameToOpt[name];
            }

            Dictionary<string, string> used = new Dictionary<string, string>();
            List<string> dup = new List<string>();
            foreach (KeyValuePair<string, KeyOpt> kv in sel)
            {
                string t = TokenOf(kv.Value);
                if (used.ContainsKey(t)) dup.Add(kv.Value.Name);
                else used[t] = kv.Key;
            }
            if (dup.Count > 0)
            {
                if (MessageBox.Show(this,
                    "以下键位被多个动作占用:\r\n" + string.Join(", ", dup.ToArray()) + "\r\n仍要保存吗?",
                    "冲突", MessageBoxButtons.YesNo, MessageBoxIcon.Warning) != DialogResult.Yes) return;
            }

            try
            {
                FileInfo fi = new FileInfo(path);
                if (fi.IsReadOnly) fi.IsReadOnly = false;

                // 改之前留一份备份。autoexec.cfg 里除了键位还有别的设置,
                // 万一正则漏杀或误杀,能拿回来。
                try { GameLocator.BackupFile(path); }
                catch { }

                List<string> lines = new List<string>(File.ReadAllLines(path, Encoding.Default));

                Regex btn = new Regex("rangebind\\s+\"##(keyboard|mouse)\"\\s+\"##(\\d+)\"\\s+[-\\d.eE+]+\\s+[-\\d.eE+]+\\s+\"([A-Za-z_0-9]+)\"");
                Regex zax = new Regex("rangebind\\s+\"##mouse\"\\s+\"##z-axis\"");

                // 1) 删掉受管动作的旧 键盘/鼠标按钮 绑定,以及 z-axis 行
                List<string> kept = new List<string>();
                foreach (string line in lines)
                {
                    bool drop = false;
                    Match mb = btn.Match(line);
                    if (mb.Success)
                    {
                        string dev = mb.Groups[1].Value, code = mb.Groups[2].Value, act = mb.Groups[3].Value;
                        if (managed.Contains(act))
                        {
                            if (dev == "keyboard") drop = true;
                            else if (dev == "mouse" && (code == "3" || code == "4" || code == "5")) drop = true;
                        }
                    }
                    if (zax.IsMatch(line)) drop = true;
                    if (!drop) kept.Add(line);
                }

                // 2) 生成新绑定
                List<string> kbLines = new List<string>();
                List<string> moLines = new List<string>();
                string wheelUp = null, wheelDown = null;
                foreach (string[] a in actions)
                {
                    if (!sel.ContainsKey(a[0])) continue;
                    KeyOpt k = sel[a[0]];
                    if (k.Kind == "kb")
                        kbLines.Add(string.Format("rangebind \"##keyboard\" \"##{0}\" 0.000000 0.000000 \"{1}\" ", k.Code, a[0]));
                    else if (k.Kind == "mb")
                        moLines.Add(string.Format("rangebind \"##mouse\" \"##{0}\" 0.000000 0.000000 \"{1}\" ", k.Code, a[0]));
                    else if (k.Kind == "wu") wheelUp = a[0];
                    else if (k.Kind == "wd") wheelDown = a[0];
                }

                string zline = null;
                if (wheelDown != null && wheelUp != null)
                    zline = string.Format("rangebind \"##mouse\" \"##z-axis\" -255.000000 -0.100000 \"{0}\" 0.100000 255.000000 \"{1}\" ", wheelDown, wheelUp);
                else if (wheelUp != null)
                    zline = string.Format("rangebind \"##mouse\" \"##z-axis\" 0.100000 255.000000 \"{0}\" ", wheelUp);
                else if (wheelDown != null)
                    zline = string.Format("rangebind \"##mouse\" \"##z-axis\" -255.000000 -0.100000 \"{0}\" ", wheelDown);
                if (zline != null) moLines.Add(zline);

                // 3) 插到对应的 enabledevice 段之后
                List<string> outLines = new List<string>();
                foreach (string line in kept)
                {
                    outLines.Add(line);
                    string t = line.Trim();
                    if (t == "enabledevice \"##keyboard\"") outLines.AddRange(kbLines);
                    if (t == "enabledevice \"##mouse\"") outLines.AddRange(moLines);
                }

                File.WriteAllLines(path, outLines.ToArray(), Encoding.Default);
                lblStatus.ForeColor = Color.DarkGreen;
                lblStatus.Text = "已保存 " + DateTime.Now.ToString("HH:mm:ss") + "   备份在 backup 子目录";
            }
            catch (Exception ex) { Ui.Error(this, "保存失败。", ex); }
        }
    }
}
