// ===================================================================
// 页签一:文本翻译 —— 编辑 TSV,然后导入游戏
//
// 为什么表格用 VirtualMode
// -----------------------
// 译文表有 5600 多行。往 DataGridView 里逐行 Add 会卡好几秒,而且每次
// 搜索过滤都要重来一遍。VirtualMode 下控件只问它当前要画的那几行,
// 过滤就只是换一个 List 引用 + 设 RowCount,瞬间完成。
//
// 导入是在本进程里完成的
// --------------------
// 见 TextImporter.cs。不再调用 NOLF_CN_TextPacker.exe,也不再需要
// LithRez.exe —— 替换封包里的一个条目只是「写数据 + 改目录项的
// offset/size」,不必解包再重打包。
//
// 那三件不显眼但很致命的事都原样带过来了,而且校验更强:
//   * CSV 引号转义        -> TsvFile.cs
//   * 16 条一块整块替换   -> TextImporter 先读原块再填,不会清空同块里
//                            没在 TSV 出现的字符串(实测这样的有 471 条)
//   * 回读校验            -> 原来只能比对重新解包后各文件的**大小**,
//                            现在直接比对**每一条字符串的内容**
// ===================================================================

using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Text;
using System.Windows.Forms;

namespace NolfCnToolkit
{
    class TextTab : UserControl
    {
        MainForm m_owner;

        TsvFile m_tsv;
        List<TsvRow> m_all = new List<TsvRow>();
        List<TsvRow> m_view = new List<TsvRow>();

        TextBox m_txtPath;
        TextBox m_txtSearch;
        CheckBox m_chkOnlyEdited;
        DataGridView m_grid;
        TextBox m_editor;
        Label m_lblCount;
        Label m_lblRowInfo;
        Button m_btnSave, m_btnImport, m_btnReload;

        bool m_suppressEditorSync;

        public TextTab(MainForm owner)
        {
            m_owner = owner;
            BuildUi();
            AutoLoad();
        }

        // ---------------------------------------------------------------
        // 界面
        // ---------------------------------------------------------------
        void BuildUi()
        {
            Panel head = new Panel();
            head.Dock = DockStyle.Top;
            head.Height = 76;

            Label l1 = new Label(); l1.Text = "译文文件"; l1.AutoSize = true; l1.Location = new Point(0, 8);

            m_txtPath = new TextBox();
            m_txtPath.Location = new Point(66, 5);
            m_txtPath.Width = 620;
            m_txtPath.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;
            m_txtPath.ReadOnly = true;
            m_txtPath.BackColor = SystemColors.Window;

            Button btnBrowse = Ui.Btn("浏览…", 80, OnBrowse);
            btnBrowse.Location = new Point(694, 3);
            btnBrowse.Anchor = AnchorStyles.Top | AnchorStyles.Right;

            m_btnReload = Ui.Btn("重新载入", 90, delegate { if (ConfirmDiscardChanges()) LoadTsv(m_txtPath.Text); });
            m_btnReload.Location = new Point(780, 3);
            m_btnReload.Anchor = AnchorStyles.Top | AnchorStyles.Right;

            Label l2 = new Label(); l2.Text = "搜索"; l2.AutoSize = true; l2.Location = new Point(0, 46);

            m_txtSearch = new TextBox();
            m_txtSearch.Location = new Point(66, 43);
            m_txtSearch.Width = 380;
            m_txtSearch.TextChanged += delegate { ApplyFilter(); };

            m_chkOnlyEdited = new CheckBox();
            m_chkOnlyEdited.Text = "只看改过的";
            m_chkOnlyEdited.AutoSize = true;
            m_chkOnlyEdited.Location = new Point(456, 45);
            m_chkOnlyEdited.CheckedChanged += delegate { ApplyFilter(); };

            m_lblCount = Ui.Note("");
            m_lblCount.Location = new Point(566, 46);
            m_lblCount.Size = new Size(300, 20);

            head.Controls.AddRange(new Control[] { l1, m_txtPath, btnBrowse, m_btnReload, l2, m_txtSearch, m_chkOnlyEdited, m_lblCount });

            // ---- 表格 ----
            m_grid = new DataGridView();
            m_grid.Dock = DockStyle.Fill;
            m_grid.VirtualMode = true;
            m_grid.AllowUserToAddRows = false;
            m_grid.AllowUserToDeleteRows = false;
            m_grid.AllowUserToResizeRows = false;
            m_grid.RowHeadersVisible = false;
            m_grid.SelectionMode = DataGridViewSelectionMode.FullRowSelect;
            m_grid.MultiSelect = false;
            m_grid.EditMode = DataGridViewEditMode.EditOnEnter;
            m_grid.BackgroundColor = SystemColors.Window;

            AddCol("id", "ID", 70, true);
            AddCol("en", "英文原文", 380, true);
            AddCol("zh", "中文译文", 460, false);

            m_grid.CellValueNeeded += OnCellValueNeeded;
            m_grid.CellValuePushed += OnCellValuePushed;
            m_grid.SelectionChanged += OnSelectionChanged;
            m_grid.CellFormatting += OnCellFormatting;

            // ---- 底部编辑框 ----
            Panel bottom = new Panel();
            bottom.Dock = DockStyle.Bottom;
            bottom.Height = 190;
            bottom.Padding = new Padding(0, 8, 0, 0);

            m_lblRowInfo = Ui.Note("选中一行后可以在下面编辑;这里显示的是真正的换行,存回文件时会写成 \\n");
            m_lblRowInfo.Dock = DockStyle.Top;
            m_lblRowInfo.Height = 20;

            m_editor = new TextBox();
            m_editor.Multiline = true;
            m_editor.ScrollBars = ScrollBars.Vertical;
            m_editor.Dock = DockStyle.Fill;
            m_editor.AcceptsReturn = true;
            m_editor.Font = new Font("Microsoft YaHei UI", 10.5f);
            m_editor.TextChanged += OnEditorChanged;

            Panel buttons = new Panel();
            buttons.Dock = DockStyle.Bottom;
            buttons.Height = 44;
            buttons.Padding = new Padding(0, 8, 0, 0);

            m_btnSave = Ui.Btn("保存译文", 110, OnSave);
            m_btnSave.Location = new Point(0, 8);

            m_btnImport = Ui.Btn("导入游戏", 130, OnImport);
            m_btnImport.Location = new Point(120, 8);
            m_btnImport.Font = new Font(Font, FontStyle.Bold);

            Label hint = Ui.Note("导入会先备份 Custom\\NOLF_CN_GDI.REZ,写入后回读校验每一条,校验通过才覆盖");
            hint.Location = new Point(266, 14);
            hint.Size = new Size(720, 20);
            hint.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;

            buttons.Controls.AddRange(new Control[] { m_btnSave, m_btnImport, hint });

            bottom.Controls.Add(m_editor);
            bottom.Controls.Add(m_lblRowInfo);
            bottom.Controls.Add(buttons);

            Controls.Add(m_grid);
            Controls.Add(bottom);
            Controls.Add(head);
        }

        void AddCol(string name, string header, int width, bool readOnly)
        {
            DataGridViewTextBoxColumn c = new DataGridViewTextBoxColumn();
            c.Name = name;
            c.HeaderText = header;
            c.Width = width;
            c.ReadOnly = readOnly;
            c.SortMode = DataGridViewColumnSortMode.NotSortable;
            if (name == "zh") c.AutoSizeMode = DataGridViewAutoSizeColumnMode.Fill;
            m_grid.Columns.Add(c);
        }

        // ---------------------------------------------------------------
        // 载入
        // ---------------------------------------------------------------
        public void OnGameDirChanged() { AutoLoad(); }

        void AutoLoad()
        {
            string p = Path.Combine(m_owner.Status.Dir, "NOLF_en_zh.tsv");
            if (File.Exists(p)) LoadTsv(p);
            else
            {
                m_txtPath.Text = "";
                SetRows(new List<TsvRow>());
                m_lblCount.Text = "游戏目录里没有 NOLF_en_zh.tsv,请手动选择";
            }
            UpdateButtons();
        }

        void OnBrowse(object sender, EventArgs e)
        {
            if (!ConfirmDiscardChanges()) return;
            using (OpenFileDialog dlg = new OpenFileDialog())
            {
                dlg.Title = "选择译文 TSV";
                dlg.Filter = "译文表 (*.tsv)|*.tsv|所有文件 (*.*)|*.*";
                if (!string.IsNullOrEmpty(m_txtPath.Text))
                    dlg.InitialDirectory = Path.GetDirectoryName(m_txtPath.Text);
                else dlg.InitialDirectory = m_owner.Status.Dir;
                if (dlg.ShowDialog(this) == DialogResult.OK) LoadTsv(dlg.FileName);
            }
        }

        void LoadTsv(string path)
        {
            if (string.IsNullOrEmpty(path) || !File.Exists(path)) return;
            try
            {
                List<string> problems = new List<string>();
                TsvFile f = TsvFile.Load(path, problems);

                if (problems.Count > 0)
                {
                    StringBuilder sb = new StringBuilder();
                    sb.AppendLine("这个文件有 " + problems.Count + " 处问题:");
                    sb.AppendLine();
                    for (int i = 0; i < problems.Count && i < 15; i++) sb.AppendLine("  · " + problems[i]);
                    if (problems.Count > 15) sb.AppendLine("  … 还有 " + (problems.Count - 15) + " 处");
                    sb.AppendLine();
                    sb.AppendLine("有问题的行会被跳过。仍然要载入吗?");
                    if (!Ui.Confirm(this, sb.ToString(), "译文文件校验")) return;
                }

                m_tsv = f;
                m_txtPath.Text = path;

                m_all.Clear();
                for (int i = 0; i < f.Rows.Count; i++)
                    if (f.Rows[i].Kind == TsvLineKind.Data) m_all.Add(f.Rows[i]);

                ApplyFilter();
            }
            catch (Exception ex) { Ui.Error(this, "载入译文失败。", ex); }
            UpdateButtons();
        }

        // ---------------------------------------------------------------
        // 过滤
        // ---------------------------------------------------------------
        void ApplyFilter()
        {
            string q = m_txtSearch.Text.Trim();
            bool onlyEdited = m_chkOnlyEdited.Checked;

            List<TsvRow> view = new List<TsvRow>(m_all.Count);
            for (int i = 0; i < m_all.Count; i++)
            {
                TsvRow r = m_all[i];
                if (onlyEdited && !r.Edited[3]) continue;
                if (q.Length > 0)
                {
                    if (r.Id.IndexOf(q, StringComparison.OrdinalIgnoreCase) < 0 &&
                        r.English.IndexOf(q, StringComparison.OrdinalIgnoreCase) < 0 &&
                        r.Chinese.IndexOf(q, StringComparison.OrdinalIgnoreCase) < 0) continue;
                }
                view.Add(r);
            }
            SetRows(view);
        }

        void SetRows(List<TsvRow> view)
        {
            m_view = view;
            m_grid.RowCount = 0;
            m_grid.RowCount = m_view.Count;
            m_grid.Invalidate();

            int edited = 0;
            for (int i = 0; i < m_all.Count; i++) if (m_all[i].Edited[3]) edited++;
            m_lblCount.Text = string.Format("显示 {0} / 共 {1} 条{2}",
                m_view.Count, m_all.Count, edited > 0 ? "  ·  已修改 " + edited + " 条" : "");
            ShowSelectedInEditor();
        }

        // ---------------------------------------------------------------
        // VirtualMode 回调
        // ---------------------------------------------------------------
        void OnCellValueNeeded(object sender, DataGridViewCellValueEventArgs e)
        {
            if (e.RowIndex < 0 || e.RowIndex >= m_view.Count) return;
            TsvRow r = m_view[e.RowIndex];
            if (e.ColumnIndex == 0) e.Value = r.Id;
            else if (e.ColumnIndex == 1) e.Value = r.English;
            else e.Value = r.Chinese;
        }

        void OnCellValuePushed(object sender, DataGridViewCellValueEventArgs e)
        {
            if (e.RowIndex < 0 || e.RowIndex >= m_view.Count) return;
            if (e.ColumnIndex != 2) return;
            m_view[e.RowIndex].SetField(3, e.Value == null ? "" : e.Value.ToString());
            RefreshCounts();
            ShowSelectedInEditor();
        }

        void OnCellFormatting(object sender, DataGridViewCellFormattingEventArgs e)
        {
            if (e.RowIndex < 0 || e.RowIndex >= m_view.Count) return;
            if (m_view[e.RowIndex].Edited[3])
            {
                e.CellStyle.BackColor = Color.FromArgb(255, 250, 205);
                e.CellStyle.SelectionBackColor = Color.FromArgb(210, 190, 120);
            }
        }

        void RefreshCounts()
        {
            int edited = 0;
            for (int i = 0; i < m_all.Count; i++) if (m_all[i].Edited[3]) edited++;
            m_lblCount.Text = string.Format("显示 {0} / 共 {1} 条{2}",
                m_view.Count, m_all.Count, edited > 0 ? "  ·  已修改 " + edited + " 条" : "");
            UpdateButtons();
        }

        // ---------------------------------------------------------------
        // 底部多行编辑框:显示真正的换行,存回去时再转成 \n
        // ---------------------------------------------------------------
        TsvRow Current
        {
            get
            {
                if (m_grid.CurrentRow == null) return null;
                int i = m_grid.CurrentRow.Index;
                return (i >= 0 && i < m_view.Count) ? m_view[i] : null;
            }
        }

        void OnSelectionChanged(object sender, EventArgs e) { ShowSelectedInEditor(); }

        void ShowSelectedInEditor()
        {
            TsvRow r = Current;
            m_suppressEditorSync = true;
            if (r == null)
            {
                m_editor.Text = "";
                m_editor.Enabled = false;
                m_lblRowInfo.Text = "选中一行后可以在下面编辑;这里显示的是真正的换行,存回文件时会写成 \\n";
            }
            else
            {
                m_editor.Enabled = true;
                m_editor.Text = TsvFile.Unescape(r.Chinese).Replace("\n", "\r\n");
                m_lblRowInfo.Text = "id " + r.Id + "   ·   原文:" + Shorten(r.English, 110);
            }
            m_suppressEditorSync = false;
        }

        static string Shorten(string s, int n)
        {
            s = s.Replace("\\n", " ");
            return s.Length <= n ? s : s.Substring(0, n) + "…";
        }

        void OnEditorChanged(object sender, EventArgs e)
        {
            if (m_suppressEditorSync) return;
            TsvRow r = Current;
            if (r == null) return;
            r.SetField(3, TsvFile.Escape(m_editor.Text));
            m_grid.InvalidateRow(m_grid.CurrentRow.Index);
            RefreshCounts();
        }

        // ---------------------------------------------------------------
        // 保存 / 放弃
        // ---------------------------------------------------------------
        public bool ConfirmDiscardChanges()
        {
            if (m_tsv == null || !m_tsv.IsDirty) return true;
            DialogResult r = MessageBox.Show(this,
                "译文有未保存的修改。要先保存吗?", "未保存的修改",
                MessageBoxButtons.YesNoCancel, MessageBoxIcon.Warning);
            if (r == DialogResult.Cancel) return false;
            if (r == DialogResult.Yes) return DoSave();
            return true;
        }

        void OnSave(object sender, EventArgs e) { DoSave(); }

        bool DoSave()
        {
            if (m_tsv == null) return true;
            try
            {
                m_tsv.Save(m_txtPath.Text);
                m_tsv.ClearDirty();
                m_grid.Invalidate();
                RefreshCounts();
                MessageBox.Show(this, "已保存:\r\n" + m_txtPath.Text, "保存成功",
                    MessageBoxButtons.OK, MessageBoxIcon.Information);
                return true;
            }
            catch (Exception ex) { Ui.Error(this, "保存失败。", ex); return false; }
        }

        void UpdateButtons()
        {
            bool loaded = m_tsv != null;
            m_btnSave.Enabled = loaded;
            m_btnReload.Enabled = loaded;
            m_btnImport.Enabled = loaded && m_owner.Status.CanImportText;
        }

        // ---------------------------------------------------------------
        // 导入
        // ---------------------------------------------------------------
        void OnImport(object sender, EventArgs e)
        {
            GameStatus st = m_owner.Status;
            if (!st.CanImportText)
            {
                MessageBox.Show(this,
                    "这个游戏目录里没有汉化包:\r\n" + GameLocator.RezPath(st.Dir) +
                    "\r\n\r\n请先安装汉化补丁。",
                    "无法导入", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }

            if (m_tsv.IsDirty)
            {
                DialogResult r = MessageBox.Show(this,
                    "有未保存的修改。导入前要先保存到 TSV 吗?",
                    "先保存?", MessageBoxButtons.YesNoCancel, MessageBoxIcon.Question);
                if (r == DialogResult.Cancel) return;
                if (r == DialogResult.Yes && !DoSave()) return;
            }

            string rez = GameLocator.RezPath(st.Dir);
            if (!Ui.Confirm(this,
                "即将把译文写进游戏:\r\n\r\n" +
                "  译文  " + m_txtPath.Text + "\r\n" +
                "  目标  " + rez + "\r\n\r\n" +
                "原 REZ 会先备份到同目录的 backup 文件夹。", "确认导入")) return;

            string backup;
            try { backup = GameLocator.BackupFile(rez); }
            catch (Exception ex) { Ui.Error(this, "备份 REZ 失败,已中止,没有改动任何东西。", ex); return; }

            ImportResult res;
            Cursor prev = Cursor;
            Cursor = Cursors.WaitCursor;
            m_btnImport.Enabled = false;
            try { res = TextImporter.Import(rez, m_tsv); }
            finally { Cursor = prev; m_btnImport.Enabled = true; }

            ShowImportResult(res, rez, backup);
        }

        void ShowImportResult(ImportResult res, string rez, string backup)
        {
            StringBuilder sb = new StringBuilder();
            sb.AppendLine(res.Ok
                ? res.Message
                : "导入失败。校验不通过时不会写游戏里的封包,所以现在的汉化包仍是导入前的样子。");
            sb.AppendLine();
            if (!res.Ok) { sb.AppendLine(res.Message); sb.AppendLine(); }

            if (res.Ok)
            {
                sb.AppendLine("译文条目  " + res.RowCount);
                sb.AppendLine("字符串块  " + res.BlockCount);
                sb.AppendLine("封包大小  " + GameLocator.HumanSize(res.RezSize) +
                              (res.InPlace ? "  (原地替换,大小不变)" : "  (追加写入)"));
            }
            if (!string.IsNullOrEmpty(res.BasePath))
                sb.AppendLine("原始副本  " + res.BasePath);
            if (!string.IsNullOrEmpty(backup))
                sb.AppendLine("本次备份  " + backup);

            sb.AppendLine();
            sb.AppendLine("—— 过程 ——");
            for (int i = 0; i < res.Log.Count; i++) sb.AppendLine(res.Log[i]);

            using (Form f = new Form())
            {
                f.Text = res.Ok ? "导入完成" : "导入失败";
                f.StartPosition = FormStartPosition.CenterParent;
                f.ClientSize = new Size(720, 460);
                f.Font = Font;

                TextBox tb = new TextBox();
                tb.Multiline = true;
                tb.ReadOnly = true;
                tb.ScrollBars = ScrollBars.Both;
                tb.WordWrap = false;
                tb.Dock = DockStyle.Fill;
                tb.Font = new Font("Consolas", 9.5f);
                tb.Text = sb.ToString().Replace("\n", "\r\n").Replace("\r\r\n", "\r\n");

                Button close = Ui.Btn("关闭", 90, delegate { f.Close(); });
                Panel pnl = new Panel(); pnl.Dock = DockStyle.Bottom; pnl.Height = 46; pnl.Padding = new Padding(8);
                close.Dock = DockStyle.Right;
                pnl.Controls.Add(close);

                f.Controls.Add(tb);
                f.Controls.Add(pnl);
                f.ShowDialog(this);
            }
        }
    }
}
