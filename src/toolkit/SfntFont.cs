// ===================================================================
// NOLF_CN_Toolkit - 字体处理(sfnt / TTC 解析,改家族名,查汉字覆盖)
//
// 为什么要改字体文件里的名字
// -------------------------
// 中文代理 CSHELL.DLL 是这样拿字体的:
//
//   AddFontResourceExW(L"NOLF_CN\\NOLFCN-Regular.otf", FR_PRIVATE, NULL);
//   AddFontResourceExW(L"NOLF_CN\\NOLFCN-Bold.otf",    FR_PRIVATE, NULL);
//   ...
//   lstrcpynW(lf.lfFaceName, L"NCN01", LF_FACESIZE);
//   CreateFontIndirectW(&lf);
//
// 也就是说 **文件名固定,家族名也固定是 NCN01**。代理里还有一处
// `_stricmp(face, "NCN01")` 的判断,靠它区分该不该走中文渲染路径。
// 所以换字体 = 把用户选的字体的内部家族名改写成 NCN01,再存成那两个文件名。
// 这不是投机取巧,是这套加载方式唯一的接口。
//
// 顺带一提,思源黑体本来就是因为 OFL 的保留字体名称条款才必须改名的
// (Source 是 Reserved Font Name),所以改名这条路径原本就存在。
//
// 授权提醒
// -------
// 用系统自带字体(微软雅黑等)生成的文件**只能自己用**,不能随汉化包一起
// 分发 —— 那些字体是有版权的。工具会在生成后提示这一点。
//
// sfnt 结构备忘
// ------------
//   offset table : sfntVersion(4) numTables(2) searchRange(2)
//                  entrySelector(2) rangeShift(2)
//   table record : tag(4) checkSum(4) offset(4) length(4)   × numTables
//   TTC          : 'ttcf' version(4) numFonts(4) offsets(4×numFonts)
//
// 几个容易错的地方,都在下面的代码里标了:
//   * 表目录必须按 tag 升序排列
//   * 每个表按 4 字节对齐,补零;checkSum 算在补零之后的数据上
//   * head.checkSumAdjustment 要先清零、算完整文件校验和再回填
//   * DSIG(数字签名)改完就失效了,直接丢掉
// ===================================================================

using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

namespace NolfCnToolkit
{
    class SfntTable
    {
        public uint Tag;
        public byte[] Data;
        public string TagName { get { return TagToString(Tag); } }

        public static string TagToString(uint t)
        {
            char[] c = new char[4];
            c[0] = (char)((t >> 24) & 0xFF); c[1] = (char)((t >> 16) & 0xFF);
            c[2] = (char)((t >> 8) & 0xFF); c[3] = (char)(t & 0xFF);
            return new string(c);
        }

        public static uint StringToTag(string s)
        {
            return ((uint)s[0] << 24) | ((uint)s[1] << 16) | ((uint)s[2] << 8) | (uint)s[3];
        }
    }

    class SfntFont
    {
        public uint SfntVersion;
        public List<SfntTable> Tables = new List<SfntTable>();

        public string FamilyName = "";
        public string SubfamilyName = "";
        public string FullName = "";

        public bool IsBold;
        public int WeightClass = 400;

        // ---------------------------------------------------------------
        // 大端读取小工具
        // ---------------------------------------------------------------
        static ushort U16(byte[] b, int o) { return (ushort)((b[o] << 8) | b[o + 1]); }
        static uint U32(byte[] b, int o) { return ((uint)b[o] << 24) | ((uint)b[o + 1] << 16) | ((uint)b[o + 2] << 8) | b[o + 3]; }
        static void W16(byte[] b, int o, int v) { b[o] = (byte)(v >> 8); b[o + 1] = (byte)v; }
        static void W32(byte[] b, int o, uint v) { b[o] = (byte)(v >> 24); b[o + 1] = (byte)(v >> 16); b[o + 2] = (byte)(v >> 8); b[o + 3] = (byte)v; }

        // ---------------------------------------------------------------
        // 这个文件里有几个字体?TTC 可能有很多个(msyh.ttc 就有 3 个)
        // ---------------------------------------------------------------
        public static int CountFonts(byte[] file)
        {
            if (file.Length < 12) return 0;
            if (U32(file, 0) == SfntTable.StringToTag("ttcf"))
                return (int)U32(file, 8);
            return 1;
        }

        public static bool LooksLikeSfnt(byte[] file)
        {
            if (file.Length < 12) return false;
            uint v = U32(file, 0);
            return v == 0x00010000 || v == SfntTable.StringToTag("OTTO")
                || v == SfntTable.StringToTag("true") || v == SfntTable.StringToTag("ttcf");
        }

        // ---------------------------------------------------------------
        // 解析。index 是 TTC 里的第几个字体。
        // ---------------------------------------------------------------
        public static SfntFont Parse(byte[] file, int index)
        {
            if (!LooksLikeSfnt(file))
                throw new InvalidDataException("这不是 TrueType/OpenType 字体(可能是 .fon 点阵字体或已损坏)。");

            int baseOff = 0;
            if (U32(file, 0) == SfntTable.StringToTag("ttcf"))
            {
                int n = (int)U32(file, 8);
                if (index < 0 || index >= n)
                    throw new InvalidDataException("TTC 里没有第 " + index + " 个字体。");
                baseOff = (int)U32(file, 12 + 4 * index);
            }
            else if (index != 0)
                throw new InvalidDataException("这不是字体集合,只有一个字体。");

            SfntFont f = new SfntFont();
            f.SfntVersion = U32(file, baseOff);
            int numTables = U16(file, baseOff + 4);

            for (int i = 0; i < numTables; i++)
            {
                int rec = baseOff + 12 + 16 * i;
                uint tag = U32(file, rec);
                int off = (int)U32(file, rec + 8);
                int len = (int)U32(file, rec + 12);

                if (off < 0 || len < 0 || (long)off + len > file.Length)
                    throw new InvalidDataException("字体表 " + SfntTable.TagToString(tag) + " 越界,文件可能已损坏。");

                // DSIG 一旦改名就失效了,不要带过去
                if (tag == SfntTable.StringToTag("DSIG")) continue;

                SfntTable t = new SfntTable();
                t.Tag = tag;
                t.Data = new byte[len];
                Buffer.BlockCopy(file, off, t.Data, 0, len);
                f.Tables.Add(t);
            }

            f.ReadNames();
            f.ReadStyle();
            return f;
        }

        public SfntTable Find(string tag)
        {
            uint t = SfntTable.StringToTag(tag);
            for (int i = 0; i < Tables.Count; i++) if (Tables[i].Tag == t) return Tables[i];
            return null;
        }

        // ---------------------------------------------------------------
        // name 表:读出来给界面显示
        // ---------------------------------------------------------------
        void ReadNames()
        {
            SfntTable nm = Find("name");
            if (nm == null) return;
            byte[] d = nm.Data;
            if (d.Length < 6) return;

            int count = U16(d, 2);
            int stringOffset = U16(d, 4);

            // 优先取 Windows 平台的英文名,其次任意
            string fam = null, sub = null, full = null;
            string famAny = null, subAny = null, fullAny = null;

            for (int i = 0; i < count; i++)
            {
                int r = 6 + 12 * i;
                if (r + 12 > d.Length) break;
                int plat = U16(d, r), enc = U16(d, r + 2), lang = U16(d, r + 4), id = U16(d, r + 6);
                int len = U16(d, r + 8), off = U16(d, r + 10);
                if (stringOffset + off + len > d.Length) continue;

                string s = DecodeName(d, stringOffset + off, len, plat, enc);
                bool preferred = (plat == 3 && lang == 0x0409);

                if (id == 1 || id == 16) { if (preferred || fam == null) { if (preferred) fam = s; if (famAny == null) famAny = s; } }
                else if (id == 2 || id == 17) { if (preferred) sub = s; if (subAny == null) subAny = s; }
                else if (id == 4) { if (preferred) full = s; if (fullAny == null) fullAny = s; }
            }

            FamilyName = fam ?? famAny ?? "";
            SubfamilyName = sub ?? subAny ?? "Regular";
            FullName = full ?? fullAny ?? FamilyName;
        }

        static string DecodeName(byte[] d, int off, int len, int plat, int enc)
        {
            // 平台 3(Windows)和平台 0(Unicode)都是 UTF-16BE;平台 1(Mac)按 MacRoman,
            // 对我们关心的这些名字来说等同 ASCII。
            if (plat == 3 || plat == 0)
                return Encoding.BigEndianUnicode.GetString(d, off, len & ~1);
            StringBuilder sb = new StringBuilder(len);
            for (int i = 0; i < len; i++) sb.Append((char)d[off + i]);
            return sb.ToString();
        }

        void ReadStyle()
        {
            SfntTable os2 = Find("OS/2");
            if (os2 != null && os2.Data.Length >= 64)
            {
                WeightClass = U16(os2.Data, 4);
                int fsSelection = U16(os2.Data, 62);
                IsBold = (fsSelection & 0x20) != 0;
            }
            else
            {
                SfntTable head = Find("head");
                if (head != null && head.Data.Length >= 46)
                    IsBold = (U16(head.Data, 44) & 1) != 0;
            }
            if (WeightClass >= 600) IsBold = true;
        }

        // ---------------------------------------------------------------
        // 改家族名。保留原有的粗细/斜体标记,只动名字。
        // ---------------------------------------------------------------
        public void SetFamilyName(string newFamily)
        {
            SfntTable nm = Find("name");
            if (nm == null) throw new InvalidDataException("字体里没有 name 表,无法改名。");

            byte[] d = nm.Data;
            int count = U16(d, 2);
            int stringOffset = U16(d, 4);

            string sub = string.IsNullOrEmpty(SubfamilyName) ? "Regular" : SubfamilyName;
            string subNoSpace = sub.Replace(" ", "");
            string newFull = sub.Equals("Regular", StringComparison.OrdinalIgnoreCase) ? newFamily : newFamily + " " + sub;
            string newPs = newFamily + "-" + subNoSpace;

            List<int[]> keptHeaders = new List<int[]>();   // plat, enc, lang, id
            List<byte[]> keptStrings = new List<byte[]>();

            for (int i = 0; i < count; i++)
            {
                int r = 6 + 12 * i;
                if (r + 12 > d.Length) break;
                int plat = U16(d, r), enc = U16(d, r + 2), lang = U16(d, r + 4), id = U16(d, r + 6);
                int len = U16(d, r + 8), off = U16(d, r + 10);
                if (stringOffset + off + len > d.Length) continue;

                // name table format 1 的 langTagRecord 引用会失效,这些记录整条丢掉
                if (lang >= 0x8000) continue;

                string value;
                if (id == 1 || id == 16 || id == 21) value = newFamily;
                else if (id == 3) value = newPs + ";NOLFCN";      // Unique ID,只要唯一
                else if (id == 4 || id == 18) value = newFull;
                else if (id == 6) value = newPs;
                else
                {
                    keptHeaders.Add(new int[] { plat, enc, lang, id });
                    byte[] orig = new byte[len];
                    Buffer.BlockCopy(d, stringOffset + off, orig, 0, len);
                    keptStrings.Add(orig);
                    continue;
                }

                keptHeaders.Add(new int[] { plat, enc, lang, id });
                keptStrings.Add(EncodeName(value, plat));
            }

            // 重建成 format 0
            int n = keptHeaders.Count;
            int storage = 0;
            for (int i = 0; i < n; i++) storage += keptStrings[i].Length;

            byte[] outData = new byte[6 + 12 * n + storage];
            W16(outData, 0, 0);              // format 0
            W16(outData, 2, n);
            W16(outData, 4, 6 + 12 * n);     // stringOffset

            int cursor = 0;
            for (int i = 0; i < n; i++)
            {
                int r = 6 + 12 * i;
                int[] h = keptHeaders[i];
                W16(outData, r, h[0]); W16(outData, r + 2, h[1]);
                W16(outData, r + 4, h[2]); W16(outData, r + 6, h[3]);
                W16(outData, r + 8, keptStrings[i].Length);
                W16(outData, r + 10, cursor);
                Buffer.BlockCopy(keptStrings[i], 0, outData, 6 + 12 * n + cursor, keptStrings[i].Length);
                cursor += keptStrings[i].Length;
            }

            nm.Data = outData;
            FamilyName = newFamily;
            FullName = newFull;
        }

        static byte[] EncodeName(string s, int plat)
        {
            if (plat == 3 || plat == 0) return Encoding.BigEndianUnicode.GetBytes(s);
            byte[] b = new byte[s.Length];
            for (int i = 0; i < s.Length; i++) b[i] = (byte)(s[i] < 128 ? s[i] : '?');
            return b;
        }

        // ---------------------------------------------------------------
        // 写出独立字体文件
        // ---------------------------------------------------------------
        public byte[] Build()
        {
            // 表目录必须按 tag 升序
            Tables.Sort(delegate (SfntTable a, SfntTable b) { return a.Tag.CompareTo(b.Tag); });

            int n = Tables.Count;
            int headerSize = 12 + 16 * n;

            // head.checkSumAdjustment 先清零
            SfntTable head = Find("head");
            if (head != null && head.Data.Length >= 12) W32(head.Data, 8, 0);

            int total = headerSize;
            for (int i = 0; i < n; i++) total += Align4(Tables[i].Data.Length);

            byte[] outFile = new byte[total];
            W32(outFile, 0, SfntVersion);
            W16(outFile, 4, n);

            int entrySelector = 0;
            while ((1 << (entrySelector + 1)) <= n) entrySelector++;
            int searchRange = (1 << entrySelector) * 16;
            W16(outFile, 6, searchRange);
            W16(outFile, 8, entrySelector);
            W16(outFile, 10, n * 16 - searchRange);

            int pos = headerSize;
            int headRecord = -1;
            for (int i = 0; i < n; i++)
            {
                SfntTable t = Tables[i];
                Buffer.BlockCopy(t.Data, 0, outFile, pos, t.Data.Length);

                int rec = 12 + 16 * i;
                W32(outFile, rec, t.Tag);
                W32(outFile, rec + 4, CheckSum(outFile, pos, Align4(t.Data.Length)));
                W32(outFile, rec + 8, (uint)pos);
                W32(outFile, rec + 12, (uint)t.Data.Length);   // 长度是补零前的真实长度

                if (t.Tag == SfntTable.StringToTag("head")) headRecord = pos;
                pos += Align4(t.Data.Length);
            }

            // 全文件校验和 -> checkSumAdjustment
            if (headRecord >= 0 && headRecord + 12 <= outFile.Length)
            {
                uint fileSum = CheckSum(outFile, 0, outFile.Length);
                W32(outFile, headRecord + 8, unchecked(0xB1B0AFBAu - fileSum));
            }

            return outFile;
        }

        static int Align4(int v) { return (v + 3) & ~3; }

        static uint CheckSum(byte[] b, int off, int len)
        {
            uint sum = 0;
            int end = off + (len & ~3);
            for (int i = off; i < end; i += 4)
                sum = unchecked(sum + U32(b, i));
            // 尾部不足 4 字节的部分按补零处理
            int rem = len & 3;
            if (rem != 0)
            {
                uint last = 0;
                for (int i = 0; i < 4; i++)
                {
                    int idx = end + i;
                    last = (last << 8) | (uint)(i < rem && idx < b.Length ? b[idx] : 0);
                }
                sum = unchecked(sum + last);
            }
            return sum;
        }

        // ---------------------------------------------------------------
        // cmap:这个字体到底有没有这些汉字
        //
        // 只认 Unicode 的子表:(3,10) format 12 覆盖辅助平面,(3,1) format 4
        // 覆盖 BMP。中文界面用到的字基本都在 BMP,但生僻字可能在扩展区,
        // 所以两种都要认。
        // ---------------------------------------------------------------
        public HashSet<int> BuildCoverage()
        {
            HashSet<int> cps = new HashSet<int>();
            SfntTable cm = Find("cmap");
            if (cm == null) return cps;

            byte[] d = cm.Data;
            if (d.Length < 4) return cps;
            int numTables = U16(d, 2);

            int best = -1, bestScore = -1;
            for (int i = 0; i < numTables; i++)
            {
                int r = 4 + 8 * i;
                if (r + 8 > d.Length) break;
                int plat = U16(d, r), enc = U16(d, r + 2);
                int off = (int)U32(d, r + 4);
                if (off < 0 || off + 4 > d.Length) continue;

                int score = -1;
                if (plat == 3 && enc == 10) score = 4;
                else if (plat == 0 && enc >= 4) score = 3;
                else if (plat == 3 && enc == 1) score = 2;
                else if (plat == 0) score = 1;
                if (score > bestScore) { bestScore = score; best = off; }
            }
            if (best < 0) return cps;

            int format = U16(d, best);
            if (format == 4) ReadCmap4(d, best, cps);
            else if (format == 12) ReadCmap12(d, best, cps);
            else if (format == 6) ReadCmap6(d, best, cps);
            return cps;
        }

        static void ReadCmap4(byte[] d, int off, HashSet<int> cps)
        {
            int segX2 = U16(d, off + 6);
            int seg = segX2 / 2;
            int endBase = off + 14;
            int startBase = endBase + segX2 + 2;
            int deltaBase = startBase + segX2;
            int rangeBase = deltaBase + segX2;

            for (int i = 0; i < seg; i++)
            {
                if (rangeBase + 2 * i + 2 > d.Length) break;
                int end = U16(d, endBase + 2 * i);
                int start = U16(d, startBase + 2 * i);
                short delta = (short)U16(d, deltaBase + 2 * i);
                int rangeOff = U16(d, rangeBase + 2 * i);
                if (start > end) continue;

                for (int c = start; c <= end && c != 0xFFFF; c++)
                {
                    int g;
                    if (rangeOff == 0) g = (c + delta) & 0xFFFF;
                    else
                    {
                        int gi = rangeBase + 2 * i + rangeOff + 2 * (c - start);
                        if (gi + 2 > d.Length) continue;
                        g = U16(d, gi);
                        if (g != 0) g = (g + delta) & 0xFFFF;
                    }
                    if (g != 0) cps.Add(c);
                }
            }
        }

        static void ReadCmap12(byte[] d, int off, HashSet<int> cps)
        {
            if (off + 16 > d.Length) return;
            int nGroups = (int)U32(d, off + 12);
            for (int i = 0; i < nGroups; i++)
            {
                int g = off + 16 + 12 * i;
                if (g + 12 > d.Length) break;
                int start = (int)U32(d, g);
                int end = (int)U32(d, g + 4);
                int startGlyph = (int)U32(d, g + 8);
                if (startGlyph == 0 && start == 0) continue;
                if (end - start > 0x30000) end = start + 0x30000;   // 防御异常数据
                for (int c = start; c <= end; c++) cps.Add(c);
            }
        }

        static void ReadCmap6(byte[] d, int off, HashSet<int> cps)
        {
            if (off + 10 > d.Length) return;
            int first = U16(d, off + 6), cnt = U16(d, off + 8);
            for (int i = 0; i < cnt; i++)
            {
                int gi = off + 10 + 2 * i;
                if (gi + 2 > d.Length) break;
                if (U16(d, gi) != 0) cps.Add(first + i);
            }
        }
    }
}
