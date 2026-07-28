// ===================================================================
// NOLF_CN_Toolkit - 译文 TSV 的读写
//
// 文件格式(translations/NOLF_en_zh.tsv):
//   UTF-8 with BOM,CRLF,3 行 # 注释,1 行表头,其后每行 4 列:
//     id  language  english  chinese
//
// 两层转义,不要混淆:
//
//   第一层 CSV:含 " 的字段整个用 " 包起来,内部的 " 写成 ""。
//              全表只有 23 行用到。
//   第二层 反斜杠:字段内部的换行、制表符、反斜杠写作 \n \t \\。
//
// C++ 打包器最初只按 Tab 硬切,把这些引号原样写进了游戏,屏幕上冒出多余的
// " 和 ""。这里两层都要处理,而且顺序不能反。
//
// 为什么记录 WasQuoted
// -------------------
// 表里有两行(10469 和 10994)的中文字段被加了引号,但内容里根本没有引号 ——
// 多半是某次人工编辑留下的。如果保存时一律按"必要才加引号"重写,这两行每次
// 都会产生无意义的 diff。所以:没被改过的字段照原样输出,只有真正编辑过的
// 字段才重新计算是否需要引号。这样「读进来再存出去」与原文件逐字节相同。
// ===================================================================

using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;

namespace NolfCnToolkit
{
    enum TsvLineKind { Blank, Comment, Header, Data }

    class TsvRow
    {
        public TsvLineKind Kind;
        public string RawLine;          // Blank / Comment / Header 原样保存

        public string Id = "";
        public string Language = "";
        public string English = "";
        public string Chinese = "";

        public bool[] WasQuoted = new bool[4];
        public bool[] Edited = new bool[4];

        public int SourceLineNumber;    // 1 起,用于报错

        public string GetField(int i)
        {
            switch (i)
            {
                case 0: return Id;
                case 1: return Language;
                case 2: return English;
                default: return Chinese;
            }
        }

        public void SetField(int i, string v)
        {
            if (GetField(i) == v) return;
            Edited[i] = true;
            switch (i)
            {
                case 0: Id = v; break;
                case 1: Language = v; break;
                case 2: English = v; break;
                default: Chinese = v; break;
            }
        }
    }

    class TsvFile
    {
        public List<TsvRow> Rows = new List<TsvRow>();
        public bool HasBom = true;
        public string NewLine = "\r\n";
        public bool EndsWithNewLine = true;
        public string Path = "";

        public int DataRowCount
        {
            get
            {
                int n = 0;
                for (int i = 0; i < Rows.Count; i++) if (Rows[i].Kind == TsvLineKind.Data) n++;
                return n;
            }
        }

        public bool IsDirty
        {
            get
            {
                for (int i = 0; i < Rows.Count; i++)
                {
                    bool[] e = Rows[i].Edited;
                    for (int k = 0; k < 4; k++) if (e[k]) return true;
                }
                return false;
            }
        }

        public void ClearDirty()
        {
            for (int i = 0; i < Rows.Count; i++)
                for (int k = 0; k < 4; k++) Rows[i].Edited[k] = false;
        }

        // ---------------------------------------------------------------
        // 读取
        // ---------------------------------------------------------------
        public static TsvFile Load(string path, List<string> problems)
        {
            TsvFile f = new TsvFile();
            f.Path = path;

            byte[] raw = File.ReadAllBytes(path);
            f.HasBom = raw.Length >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF;

            string text = new UTF8Encoding(false).GetString(raw, f.HasBom ? 3 : 0, raw.Length - (f.HasBom ? 3 : 0));

            int crlf = CountOccurrences(text, "\r\n");
            f.NewLine = crlf > 0 ? "\r\n" : "\n";
            f.EndsWithNewLine = text.EndsWith(f.NewLine, StringComparison.Ordinal);

            string[] lines = text.Split(new string[] { f.NewLine }, StringSplitOptions.None);
            // Split 在结尾换行处会多出一个空串,去掉它,输出时按 EndsWithNewLine 补回
            int count = lines.Length;
            if (f.EndsWithNewLine && count > 0 && lines[count - 1].Length == 0) count--;

            bool headerSeen = false;

            for (int i = 0; i < count; i++)
            {
                string line = lines[i];
                TsvRow r = new TsvRow();
                r.SourceLineNumber = i + 1;

                if (line.Length == 0)
                {
                    r.Kind = TsvLineKind.Blank; r.RawLine = line; f.Rows.Add(r); continue;
                }
                if (line[0] == '#')
                {
                    r.Kind = TsvLineKind.Comment; r.RawLine = line; f.Rows.Add(r); continue;
                }
                if (!headerSeen)
                {
                    // 表头是第一行非注释内容
                    headerSeen = true;
                    r.Kind = TsvLineKind.Header; r.RawLine = line; f.Rows.Add(r);
                    if (line != "id\tlanguage\tenglish\tchinese")
                        problems.Add(string.Format("第 {0} 行:表头应为 \"id\tlanguage\tenglish\tchinese\",实际是 \"{1}\"", i + 1, line));
                    continue;
                }

                string[] fields;
                bool[] quoted;
                if (!SplitLine(line, out fields, out quoted))
                {
                    problems.Add(string.Format("第 {0} 行:引号不成对,无法解析", i + 1));
                    continue;
                }
                if (fields.Length != 4)
                {
                    problems.Add(string.Format("第 {0} 行:应有 4 列,实际 {1} 列", i + 1, fields.Length));
                    continue;
                }

                int idVal;
                if (!int.TryParse(fields[0], NumberStyles.Integer, CultureInfo.InvariantCulture, out idVal) || idVal <= 0)
                    problems.Add(string.Format("第 {0} 行:id \"{1}\" 不是正整数", i + 1, fields[0]));

                r.Kind = TsvLineKind.Data;
                r.Id = fields[0]; r.Language = fields[1]; r.English = fields[2]; r.Chinese = fields[3];
                r.WasQuoted = quoted;
                f.Rows.Add(r);
            }

            if (f.DataRowCount == 0)
                problems.Add("文件里没有任何数据行 —— 这看起来不是译文 TSV。");

            return f;
        }

        // ---------------------------------------------------------------
        // 写出。先写临时文件再替换:直接覆盖时若中途失败,原文件已经没了。
        // ---------------------------------------------------------------
        public void Save(string path)
        {
            StringBuilder sb = new StringBuilder(1 << 20);
            for (int i = 0; i < Rows.Count; i++)
            {
                TsvRow r = Rows[i];
                if (r.Kind == TsvLineKind.Data)
                {
                    for (int k = 0; k < 4; k++)
                    {
                        if (k > 0) sb.Append('\t');
                        sb.Append(EncodeField(r.GetField(k), r.Edited[k] ? NeedsQuoting(r.GetField(k)) : r.WasQuoted[k]));
                    }
                }
                else sb.Append(r.RawLine);

                if (i < Rows.Count - 1 || EndsWithNewLine) sb.Append(NewLine);
            }

            byte[] body = new UTF8Encoding(false).GetBytes(sb.ToString());
            string tmp = path + ".tmp";
            using (FileStream fs = new FileStream(tmp, FileMode.Create, FileAccess.Write))
            {
                if (HasBom) fs.Write(new byte[] { 0xEF, 0xBB, 0xBF }, 0, 3);
                fs.Write(body, 0, body.Length);
            }
            // File.Replace 而不是「先 Delete 再 Move」——后者在 Delete 成功、
            // Move 失败时会把译文弄丢。
            if (File.Exists(path)) File.Replace(tmp, path, null);
            else File.Move(tmp, path);
            Path = path;
        }

        // ---------------------------------------------------------------
        // CSV 层
        // ---------------------------------------------------------------
        static bool SplitLine(string line, out string[] fields, out bool[] quoted)
        {
            List<string> fs = new List<string>(4);
            List<bool> qs = new List<bool>(4);
            int p = 0;
            bool ok = true;

            while (true)
            {
                StringBuilder field = new StringBuilder();
                bool wasQuoted = false;

                if (p < line.Length && line[p] == '"')
                {
                    wasQuoted = true;
                    p++;
                    bool closed = false;
                    while (p < line.Length)
                    {
                        if (line[p] == '"')
                        {
                            if (p + 1 < line.Length && line[p + 1] == '"') { field.Append('"'); p += 2; continue; }
                            p++; closed = true; break;
                        }
                        field.Append(line[p++]);
                    }
                    if (!closed) ok = false;
                    // 容忍收尾引号与 Tab 之间的杂字符
                    while (p < line.Length && line[p] != '\t') p++;
                }
                else
                {
                    int t = line.IndexOf('\t', p);
                    if (t < 0) { field.Append(line, p, line.Length - p); p = line.Length; }
                    else { field.Append(line, p, t - p); p = t; }
                }

                fs.Add(field.ToString());
                qs.Add(wasQuoted);

                if (p >= line.Length) break;
                p++; // 跳过分隔用的 Tab
                if (p == line.Length) { fs.Add(""); qs.Add(false); break; }  // 行尾空字段
            }

            fields = fs.ToArray();
            quoted = qs.ToArray();
            return ok;
        }

        public static bool NeedsQuoting(string s)
        {
            return s.IndexOf('"') >= 0 || s.IndexOf('\t') >= 0 || s.IndexOf('\n') >= 0 || s.IndexOf('\r') >= 0;
        }

        static string EncodeField(string s, bool quote)
        {
            if (!quote && !NeedsQuoting(s)) return s;
            return "\"" + s.Replace("\"", "\"\"") + "\"";
        }

        // ---------------------------------------------------------------
        // 反斜杠层。给多行编辑框用:文件里存的是 \n,编辑时显示成真正的换行。
        // ---------------------------------------------------------------
        public static string Unescape(string s)
        {
            if (s.IndexOf('\\') < 0) return s;
            StringBuilder o = new StringBuilder(s.Length);
            for (int i = 0; i < s.Length; i++)
            {
                if (s[i] != '\\' || i + 1 >= s.Length) { o.Append(s[i]); continue; }
                char c = s[++i];
                if (c == 'n') o.Append('\n');
                else if (c == 't') o.Append('\t');
                else if (c == '\\') o.Append('\\');
                else { o.Append('\\'); o.Append(c); }
            }
            return o.ToString();
        }

        public static string Escape(string s)
        {
            StringBuilder o = new StringBuilder(s.Length + 8);
            for (int i = 0; i < s.Length; i++)
            {
                char c = s[i];
                if (c == '\\') o.Append("\\\\");
                else if (c == '\n') o.Append("\\n");
                else if (c == '\t') o.Append("\\t");
                else if (c == '\r') { /* 编辑框给的是 \r\n,\r 丢掉 */ }
                else o.Append(c);
            }
            return o.ToString();
        }

        static int CountOccurrences(string s, string sub)
        {
            int n = 0, i = 0;
            while ((i = s.IndexOf(sub, i, StringComparison.Ordinal)) >= 0) { n++; i += sub.Length; }
            return n;
        }
    }
}
