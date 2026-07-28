// ===================================================================
// LithTech REZ 封包的最小读写
//
// 只做两件事:按名字取出一个顶层条目、把一个顶层条目换成新内容。
// 有这两件事就不需要 LithRez.exe 了 —— 原来的打包器要靠它
// 「解包到临时目录 → 改 → 重新打包」,而我们其实只动一个条目。
//
// 格式(逆向自 tools/rez_entry.py,那份脚本正是当前发布包的生成方式):
//
//   文件头  "\r\nRezMgr Version 1 Copyright (C) 1995 MONOLITH INC. ...\r\n"
//   数据区  各条目的原始字节,位置任意
//   目录区  每个条目一条记录,记录里含名字(大写 ASCII + \0);
//           **名字那个 \0 往前数 24 字节,是 <位置 uint32><大小 uint32>**
//
// 我们不需要读懂目录记录的其余字段,也不打算重建整个目录 —— 只改这
// 8 个字节。格式没吃透的地方就别动,这是本项目一贯的做法。
//
// 汉化包 NOLF_CN_GDI.REZ 里只有两个条目:
//   CRES    ~596 KB  资源 DLL,所有界面文字都在它的字符串资源里
//   CSHELL  ~48 KB   代理 DLL
//
// 关于写回位置
// -----------
// 新数据装得下就**原地覆盖**,装不下才追加到文件末尾。
// 原地写不会让封包变大;追加会留下一段读不到的旧数据(大小字段限定了
// 可读范围,所以不影响正确性,只是浪费空间)。
// 中文在 UTF-16 下通常比英文短,原地这条路几乎总是走得通。
//
// 不做「压缩重排」:compact_rez.py 干那件事要靠 LithRez,而我们每次都从
// .base 重新生成,浪费不会累积,不值得为此把依赖请回来。
// ===================================================================

using System;
using System.IO;
using System.Text;

namespace NolfCnToolkit
{
    class RezEntryInfo
    {
        public int FieldOffset;    // <位置><大小> 这 8 个字节的起点
        public int Position;
        public int Size;
    }

    static class RezArchive
    {
        public const string HeaderPrefix = "\r\nRezMgr Version 1";

        public static bool LooksLikeRez(byte[] data)
        {
            if (data.Length < 64) return false;
            string head = Encoding.ASCII.GetString(data, 0, 20);
            return head.StartsWith(HeaderPrefix, StringComparison.Ordinal);
        }

        public static RezEntryInfo Find(byte[] data, string name)
        {
            byte[] needle = Encoding.ASCII.GetBytes(name.ToUpperInvariant() + "\0");

            // 从后往前找:名字字符串也可能出现在数据区里,目录在文件尾部
            int at = LastIndexOf(data, needle);
            if (at < 24) throw new InvalidDataException("封包里找不到条目 " + name + "。");

            RezEntryInfo e = new RezEntryInfo();
            e.FieldOffset = at - 24;
            e.Position = BitConverter.ToInt32(data, e.FieldOffset);
            e.Size = BitConverter.ToInt32(data, e.FieldOffset + 4);

            if (e.Position <= 0 || e.Size <= 0 || (long)e.Position + e.Size > data.Length)
                throw new InvalidDataException("条目 " + name + " 的目录记录不合法,封包可能已损坏。");
            return e;
        }

        public static byte[] Extract(byte[] data, string name)
        {
            RezEntryInfo e = Find(data, name);
            byte[] outBuf = new byte[e.Size];
            Buffer.BlockCopy(data, e.Position, outBuf, 0, e.Size);
            return outBuf;
        }

        // 返回新的封包字节;inPlace 说明走的是原地覆盖还是追加
        public static byte[] Replace(byte[] data, string name, byte[] payload, out bool inPlace)
        {
            RezEntryInfo e = Find(data, name);

            if (payload.Length <= e.Size)
            {
                inPlace = true;
                byte[] outBuf = (byte[])data.Clone();
                Buffer.BlockCopy(payload, 0, outBuf, e.Position, payload.Length);
                WriteInt32(outBuf, e.FieldOffset, e.Position);
                WriteInt32(outBuf, e.FieldOffset + 4, payload.Length);
                return outBuf;
            }

            inPlace = false;
            byte[] grown = new byte[data.Length + payload.Length];
            Buffer.BlockCopy(data, 0, grown, 0, data.Length);
            Buffer.BlockCopy(payload, 0, grown, data.Length, payload.Length);
            WriteInt32(grown, e.FieldOffset, data.Length);
            WriteInt32(grown, e.FieldOffset + 4, payload.Length);
            return grown;
        }

        static void WriteInt32(byte[] b, int off, int v)
        {
            b[off] = (byte)v; b[off + 1] = (byte)(v >> 8);
            b[off + 2] = (byte)(v >> 16); b[off + 3] = (byte)(v >> 24);
        }

        static int LastIndexOf(byte[] haystack, byte[] needle)
        {
            for (int i = haystack.Length - needle.Length; i >= 0; i--)
            {
                int k = 0;
                while (k < needle.Length && haystack[i + k] == needle[k]) k++;
                if (k == needle.Length) return i;
            }
            return -1;
        }
    }
}
