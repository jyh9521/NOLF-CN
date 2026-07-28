// ===================================================================
// 文本导入:译文 TSV -> 游戏的 NOLF_CN_GDI.REZ
//
// 整个流程都在本进程里完成,不再需要 NOLF_CN_TextPacker.exe,
// 也不再需要 LithRez.exe:
//
//   1. 确保存在 .base(第一次运行时从当前 REZ 复制),之后**永远以它为输入**
//   2. 从 .base 里取出 CRES 条目,落成临时文件
//   3. 按 16 条一块读出原有内容,填入译文,整块写回
//   4. **回读校验**:重新打开产物,把每一条都读出来和期望值逐字比对
//   5. 校验通过才把 CRES 塞回封包、覆盖游戏里的 REZ
//
// 为什么每次都从 .base 开始
// -----------------------
// 重复运行不会累积,上一次的错误译文也不会残留。代价是 .base 必须是一份
// 干净的原始包 —— 开发机上这份曾经是从改过的 REZ 生成的,所以那台机器上
// 的"还原原版"是坏的;全新安装的玩家不受影响。
//
// 为什么回读校验值得写
// -----------------
// 打包工具出问题时,产物往往**能被游戏加载但内容缺失**,那种故障远比直接
// 报错难查。原来的 C++ 打包器只能比对重新解包后各文件的大小;现在直接
// 比对字符串内容,是更强的检查。
// ===================================================================

using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

namespace NolfCnToolkit
{
    class ImportResult
    {
        public bool Ok;
        public string Message = "";
        public int RowCount;
        public int BlockCount;
        public int RezSize;
        public bool InPlace;
        public string BasePath = "";
        public List<string> Log = new List<string>();
    }

    static class TextImporter
    {
        public const string CresEntry = "CRES";

        public static ImportResult Import(string rezPath, TsvFile tsv)
        {
            ImportResult r = new ImportResult();
            string work = Path.Combine(Path.GetTempPath(), "nolf_cn_toolkit");
            Directory.CreateDirectory(work);
            string cresPath = Path.Combine(work, "CRES_work.dll");

            try
            {
                // ---- 1. .base ----
                string basePath = rezPath + ".base";
                if (!File.Exists(basePath))
                {
                    File.Copy(rezPath, basePath);
                    r.Log.Add("[1/5] 已保存原始汉化包副本(仅首次运行):" + Path.GetFileName(basePath));
                }
                else r.Log.Add("[1/5] 使用已保存的原始汉化包副本");
                r.BasePath = basePath;

                byte[] baseRez = File.ReadAllBytes(basePath);
                if (!RezArchive.LooksLikeRez(baseRez))
                    throw new InvalidDataException("这不是 LithTech 封包(文件头不对):" + basePath);

                // ---- 2. 取出 CRES ----
                byte[] cres = RezArchive.Extract(baseRez, CresEntry);
                File.WriteAllBytes(cresPath, cres);
                r.Log.Add(string.Format("[2/5] 已取出 {0}({1})", CresEntry, GameLocator.HumanSize(cres.Length)));

                // ---- 3. 组块 ----
                Dictionary<BlockKey, string[]> blocks = new Dictionary<BlockKey, string[]>();
                int rows = 0;

                using (CresStrings.CresReader reader = new CresStrings.CresReader(cresPath))
                {
                    for (int i = 0; i < tsv.Rows.Count; i++)
                    {
                        TsvRow row = tsv.Rows[i];
                        if (row.Kind != TsvLineKind.Data) continue;

                        int id, lang;
                        if (!int.TryParse(row.Id, out id) || id < 0) continue;
                        if (!int.TryParse(row.Language, out lang) || lang == 0) lang = 1033;

                        BlockKey key = new BlockKey(CresStrings.BlockOf(id), lang);
                        string[] slots;
                        if (!blocks.TryGetValue(key, out slots))
                        {
                            // 必须先读出这块原有的 16 条,否则同块里没在 TSV 出现的
                            // 字符串会被整块替换清空
                            slots = reader.ReadBlock(key.Block, key.Lang);
                            blocks[key] = slots;
                        }
                        slots[CresStrings.SlotOf(id)] = TsvFile.Unescape(row.Chinese);
                        rows++;
                    }
                }

                if (rows == 0) throw new InvalidDataException("译文里没有读到任何可导入的条目。");
                r.RowCount = rows;
                r.BlockCount = blocks.Count;
                r.Log.Add(string.Format("[3/5] 读入译文 {0} 条,涉及 {1} 个字符串块", rows, blocks.Count));

                // ---- 4. 写入 + 回读校验 ----
                CresStrings.WriteBlocks(cresPath, blocks);

                string mismatch = Verify(cresPath, blocks);
                if (mismatch != null)
                    throw new InvalidDataException("回读校验未通过,游戏里的封包没有被改动。\r\n" + mismatch);
                r.Log.Add("[4/5] 回读校验通过:" + blocks.Count + " 个块、" + (blocks.Count * 16) + " 个槽位内容一致");

                // ---- 5. 塞回封包 ----
                byte[] newCres = File.ReadAllBytes(cresPath);
                bool inPlace;
                byte[] outRez = RezArchive.Replace(baseRez, CresEntry, newCres, out inPlace);

                // 校验一遍新封包自己:目录项要能指回我们刚写进去的内容
                byte[] check = RezArchive.Extract(outRez, CresEntry);
                if (check.Length != newCres.Length)
                    throw new InvalidDataException("写回封包后目录项对不上,已中止。");

                WriteAtomic(rezPath, outRez);

                r.InPlace = inPlace;
                r.RezSize = outRez.Length;
                r.Log.Add(string.Format("[5/5] 已写入 {0}({1},{2})",
                    Path.GetFileName(rezPath), GameLocator.HumanSize(outRez.Length),
                    inPlace ? "原地替换" : "追加写入"));

                r.Ok = true;
                r.Message = "导入成功,直接启动游戏就能看到新译文。";
            }
            catch (Exception ex)
            {
                r.Ok = false;
                r.Message = ex.Message;
                r.Log.Add("[失败] " + ex.Message);
            }
            finally
            {
                try { if (File.Exists(cresPath)) File.Delete(cresPath); }
                catch { }
            }

            return r;
        }

        // 重新打开产物,逐条比对。返回 null 表示一致。
        static string Verify(string cresPath, Dictionary<BlockKey, string[]> expected)
        {
            using (CresStrings.CresReader reader = new CresStrings.CresReader(cresPath))
            {
                foreach (KeyValuePair<BlockKey, string[]> kv in expected)
                {
                    string[] actual = reader.ReadBlock(kv.Key.Block, kv.Key.Lang);
                    for (int i = 0; i < 16; i++)
                    {
                        string want = kv.Value[i] ?? "";
                        string got = actual[i] ?? "";
                        if (want == got) continue;

                        int id = (kv.Key.Block - 1) * 16 + i;
                        StringBuilder sb = new StringBuilder();
                        sb.AppendLine("  第一处不一致:id " + id + "(块 " + kv.Key.Block + " 槽 " + i + ")");
                        sb.AppendLine("    期望:" + Preview(want));
                        sb.AppendLine("    实际:" + Preview(got));
                        return sb.ToString();
                    }
                }
            }
            return null;
        }

        static string Preview(string s)
        {
            if (s.Length == 0) return "(空)";
            s = s.Replace("\r", "\\r").Replace("\n", "\\n");
            return s.Length <= 60 ? s : s.Substring(0, 60) + "…";
        }

        static void WriteAtomic(string path, byte[] data)
        {
            string tmp = path + ".tmp";
            File.WriteAllBytes(tmp, data);
            if (File.Exists(path)) File.Replace(tmp, path, null);
            else File.Move(tmp, path);
        }
    }
}
