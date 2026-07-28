// ===================================================================
// CRES.DLL 里的字符串资源读写
//
// 游戏的所有界面文字都在这个资源 DLL 的 RT_STRING 里。
// 用 Win32 的资源 API 读写,和原来的 C++ 打包器走同一条路 —— 那条路是
// 验证过的,而在 C# 里手工重排 PE 资源节完全没必要。
//
// **十六条一块**,这是这里最容易出事的地方
// ----------------------------------------
// RT_STRING 不是一条一个资源,而是 16 条打包成一个"块":
//
//     块号 = id / 16 + 1        块内下标 = id % 16
//
// 而 UpdateResource 只能**整块替换**。所以要改其中一条,必须先把这块原有
// 的 16 条全读出来,替换掉要改的那几条,再整块写回去。
// 只写要改的那几条,同块里没动过的字符串会被清空 —— 表现是游戏里一片
// 界面文字凭空消失,而打包过程一切正常。
//
// 块内布局:16 组 <长度 uint16(单位是字符不是字节)><长度×2 字节的 UTF-16LE>
// 长度 0 表示该槽位为空。
//
// 关于跨位数
// ---------
// LOAD_LIBRARY_AS_DATAFILE 只是把文件映射进来当数据看,不校验目标平台,
// 所以 64 位进程读写 32 位 DLL 的资源没有问题。
// ===================================================================

using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;

namespace NolfCnToolkit
{
    struct BlockKey : IEquatable<BlockKey>
    {
        public int Block;
        public int Lang;
        public BlockKey(int b, int l) { Block = b; Lang = l; }
        public bool Equals(BlockKey o) { return Block == o.Block && Lang == o.Lang; }
        public override bool Equals(object o) { return o is BlockKey && Equals((BlockKey)o); }
        public override int GetHashCode() { return (Block << 8) ^ Lang; }
    }

    static class CresStrings
    {
        const uint LOAD_LIBRARY_AS_DATAFILE = 0x00000002;
        static readonly IntPtr RT_STRING = new IntPtr(6);

        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        static extern IntPtr LoadLibraryExW(string file, IntPtr reserved, uint flags);
        [DllImport("kernel32.dll", SetLastError = true)]
        [return: MarshalAs(UnmanagedType.Bool)]
        static extern bool FreeLibrary(IntPtr module);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        static extern IntPtr FindResourceExW(IntPtr module, IntPtr type, IntPtr name, ushort lang);
        [DllImport("kernel32.dll", SetLastError = true)]
        static extern IntPtr LoadResource(IntPtr module, IntPtr res);
        [DllImport("kernel32.dll")]
        static extern IntPtr LockResource(IntPtr resData);
        [DllImport("kernel32.dll", SetLastError = true)]
        static extern uint SizeofResource(IntPtr module, IntPtr res);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        static extern IntPtr BeginUpdateResourceW(string file, [MarshalAs(UnmanagedType.Bool)] bool deleteExisting);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        [return: MarshalAs(UnmanagedType.Bool)]
        static extern bool UpdateResourceW(IntPtr update, IntPtr type, IntPtr name, ushort lang, byte[] data, uint size);
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        [return: MarshalAs(UnmanagedType.Bool)]
        static extern bool EndUpdateResourceW(IntPtr update, [MarshalAs(UnmanagedType.Bool)] bool discard);

        public static int BlockOf(int id) { return id / 16 + 1; }
        public static int SlotOf(int id) { return id % 16; }

        // ---------------------------------------------------------------
        // 打开一个 CRES.DLL 读资源。用法:
        //     using (CresReader r = new CresReader(path)) { ... }
        // ---------------------------------------------------------------
        public class CresReader : IDisposable
        {
            IntPtr m_module;

            public CresReader(string path)
            {
                m_module = LoadLibraryExW(path, IntPtr.Zero, LOAD_LIBRARY_AS_DATAFILE);
                if (m_module == IntPtr.Zero)
                    throw new Win32Exception(Marshal.GetLastWin32Error(), "无法以数据方式打开 CRES.DLL:" + path);
            }

            // 返回该块的 16 个槽位;不存在的块返回 16 个空串
            public string[] ReadBlock(int block, int lang)
            {
                string[] slots = new string[16];
                for (int i = 0; i < 16; i++) slots[i] = "";

                IntPtr res = FindResourceExW(m_module, RT_STRING, new IntPtr(block), (ushort)lang);
                if (res == IntPtr.Zero) return slots;

                IntPtr h = LoadResource(m_module, res);
                if (h == IntPtr.Zero) return slots;

                IntPtr p = LockResource(h);
                if (p == IntPtr.Zero) return slots;

                int size = (int)SizeofResource(m_module, res);
                if (size <= 0) return slots;

                byte[] buf = new byte[size];
                Marshal.Copy(p, buf, 0, size);

                int off = 0;
                for (int i = 0; i < 16 && off + 2 <= size; i++)
                {
                    int len = buf[off] | (buf[off + 1] << 8);
                    off += 2;
                    if (off + len * 2 > size) break;
                    slots[i] = Encoding.Unicode.GetString(buf, off, len * 2);
                    off += len * 2;
                }
                return slots;
            }

            public void Dispose()
            {
                if (m_module != IntPtr.Zero) { FreeLibrary(m_module); m_module = IntPtr.Zero; }
            }
        }

        public static byte[] SerializeBlock(string[] slots)
        {
            using (MemoryStream ms = new MemoryStream())
            {
                for (int i = 0; i < 16; i++)
                {
                    string s = slots[i] ?? "";
                    ushort len = (ushort)s.Length;
                    ms.WriteByte((byte)len);
                    ms.WriteByte((byte)(len >> 8));
                    if (len > 0)
                    {
                        byte[] b = Encoding.Unicode.GetBytes(s);
                        ms.Write(b, 0, b.Length);
                    }
                }
                return ms.ToArray();
            }
        }

        // ---------------------------------------------------------------
        // 把若干块整块写进 DLL 文件
        // ---------------------------------------------------------------
        public static void WriteBlocks(string dllPath, Dictionary<BlockKey, string[]> blocks)
        {
            IntPtr upd = BeginUpdateResourceW(dllPath, false);
            if (upd == IntPtr.Zero)
                throw new Win32Exception(Marshal.GetLastWin32Error(), "BeginUpdateResource 失败:" + dllPath);

            bool committed = false;
            try
            {
                foreach (KeyValuePair<BlockKey, string[]> kv in blocks)
                {
                    byte[] payload = SerializeBlock(kv.Value);
                    if (!UpdateResourceW(upd, RT_STRING, new IntPtr(kv.Key.Block),
                                         (ushort)kv.Key.Lang, payload, (uint)payload.Length))
                        throw new Win32Exception(Marshal.GetLastWin32Error(),
                            "写入字符串块 " + kv.Key.Block + " 失败");
                }

                if (!EndUpdateResourceW(upd, false))
                    throw new Win32Exception(Marshal.GetLastWin32Error(), "保存资源失败");
                committed = true;
            }
            finally
            {
                // 中途抛异常时把这次更新丢弃,不要留下改了一半的文件
                if (!committed) EndUpdateResourceW(upd, true);
            }
        }
    }
}
