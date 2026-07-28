import struct, sys

def replace_cshell(rez_path, new_dll_path, out_path):
    data = bytearray(open(rez_path,'rb').read())
    z = data.find(b'\x1a')
    off = z+1
    ver, rootpos, rootsize = struct.unpack_from('<III', data, off)
    # 定位 CSHELL 资源项:找旧 pos/size 对 (1036136, 46592) 唯一出现处
    # 通用做法:从目录区找“CSHELL”名字,回溯其 pos/size 字段
    name = b'CSHELL\x00'
    # CSHELL 项结构: [pos][size][time][typeID][type8][name...]  -> name 前有 4 个DWORD+8字节type = 24 字节
    idx = data.rfind(name)
    if idx < 0: raise SystemExit("找不到 CSHELL 名")
    field = idx - 24   # pos 字段起点
    oldpos, oldsize, t, tid = struct.unpack_from('<IIII', data, field)
    typ = bytes(data[field+16:field+24])
    # Keep build output ASCII: this helper is also run from CP932 consoles.
    print(f"CSHELL entry@{field}: pos={oldpos} size={oldsize} type={typ}")
    if oldpos==0 or oldsize==0: raise SystemExit("字段定位错")
    new = open(new_dll_path,'rb').read()
    newpos = len(data)                      # 追加到文件尾
    out = bytearray(data)
    out += new
    struct.pack_into('<II', out, field, newpos, len(new))  # 改指向新数据
    open(out_path,'wb').write(out)
    print(f"Wrote REZ: {out_path}  CSHELL -> pos={newpos} size={len(new)} total={len(out)}")
    return field, oldpos, oldsize

if __name__=='__main__':
    replace_cshell(*sys.argv[1:4])
