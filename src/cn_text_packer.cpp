// ===================================================================
// NOLF 简体中文 - 文本打包工具
//
// 读取译文 TSV,写进 CRES 的字符串资源,重新打包成 NOLF_CN_GDI.REZ。
// 玩家不需要安装 Python:本工具与 LithRez.exe 一起分发即可。
//
// 流程:
//   1. LithRez x  把原始汉化包解开到临时目录
//   2. 用 Win32 资源接口改写其中的 CRES.DLL
//   3. LithRez c  重新打包
//   4. LithRez x  再解一次,逐个文件比对大小,确认没打坏
//
// 几点说明:
//
// * 每次都从"基础包"重新生成,而不是在上次的产物上继续改。首次运行会把
//   当前 REZ 备份成 .base,之后永远以它为输入。这样重复运行不会累积,也
//   不会让上一次的错误译文残留。
//
// * 字符串资源按 16 条一块存放,UpdateResource 只能整块替换。所以每个被
//   改到的块都要先读出原有的 16 条,替换变化的那几条再整块写回 —— 否则
//   同块里没动过的字符串会被清空。
//
// * 第 4 步的回读校验不是多余的。打包工具一旦出问题,产物往往能被游戏加
//   载但内容缺失,那种故障远比直接报错难查。
// ===================================================================

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <conio.h>
#include <fcntl.h>
#include <io.h>
#include <map>
#include <string>
#include <vector>

namespace {

// RT_STRING 是 MAKEINTRESOURCE 的宏,未定义 UNICODE 时会展开成 ANSI 版本,
// 与这里统一使用的 ...W 系列 API 类型不符。直接写宽字符版本,不去动编译
// 选项 —— 定义 UNICODE 会顺带改变其它一批宏的解析,代价大于收益。
inline LPCWSTR RtStringW() { return MAKEINTRESOURCEW(6); }

// stdout 必须先切到 UTF-16,否则 wprintf 会按控制台代码页转换宽字符,
// 中文全变成问号;整行都是中文的话干脆什么都不输出,看起来就像程序没暂停。
void EnableUnicodeConsole()
{
    _setmode(_fileno(stdout), _O_U16TEXT);
    _setmode(_fileno(stderr), _O_U16TEXT);
}

void Pause()
{
    // 被 GUI 小工具调用时不要停。_getwch() 直接读控制台,不经过 stdin,
    // 所以父进程重定向管道也解不开它 —— 没有控制台时会一直挂着,GUI 那边
    // 看起来就是"点了导入然后卡死"。用环境变量放行,这样命令行的参数约定
    // (argv[1]=TSV, argv[2]=REZ)完全不用动。
    if (GetEnvironmentVariableW(L"NOLF_CN_NOPAUSE", nullptr, 0) != 0) return;

    wprintf(L"\n按任意键退出...\n");
    fflush(stdout);
    (void)_getwch();   // 不经过 stdin,不受缓冲或重定向影响
}

void Fail(const wchar_t* fmt, ...)
{
    wchar_t buf[1400];
    va_list ap; va_start(ap, fmt);
    _vsnwprintf_s(buf, _countof(buf), _TRUNCATE, fmt, ap);
    va_end(ap);
    wprintf(L"\n[错误] %s\n", buf);
    Pause();
    ExitProcess(1);
}

void Info(const wchar_t* fmt, ...)
{
    wchar_t buf[1400];
    va_list ap; va_start(ap, fmt);
    _vsnwprintf_s(buf, _countof(buf), _TRUNCATE, fmt, ap);
    va_end(ap);
    wprintf(L"%s\n", buf);
}

bool FileExists(const std::wstring& p)
{
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
bool DirExists(const std::wstring& p)
{
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring DirOf(const std::wstring& p)
{
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? L"." : p.substr(0, s);
}

std::vector<unsigned char> ReadFileBytes(const std::wstring& path)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) Fail(L"打不开文件: %s", path.c_str());
    LARGE_INTEGER sz{}; GetFileSizeEx(h, &sz);
    std::vector<unsigned char> data((size_t)sz.QuadPart);
    DWORD got = 0;
    if (!data.empty() && !ReadFile(h, data.data(), (DWORD)data.size(), &got, nullptr))
        Fail(L"读取失败: %s", path.c_str());
    CloseHandle(h);
    return data;
}

void RemoveTree(const std::wstring& root)
{
    if (!DirExists(root)) return;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((root + L"\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do {
            std::wstring name = fd.cFileName;
            if (name == L"." || name == L"..") continue;
            std::wstring full = root + L"\\" + name;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) RemoveTree(full);
            else DeleteFileW(full.c_str());
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(root.c_str());
}

// 递归列出 相对路径 -> 文件大小,用于打包前后的比对
void ListTree(const std::wstring& root, const std::wstring& prefix,
              std::map<std::wstring, unsigned long long>& out)
{
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((root + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring name = fd.cFileName;
        if (name == L"." || name == L"..") continue;
        std::wstring full = root + L"\\" + name;
        std::wstring rel  = prefix.empty() ? name : prefix + L"\\" + name;
        for (size_t i = 0; i < rel.size(); ++i) rel[i] = (wchar_t)towupper(rel[i]);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ListTree(full, rel, out);
        else out[rel] = ((unsigned long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

void RunLithRez(const std::wstring& exe, const wchar_t* mode,
                const std::wstring& rez, const std::wstring& dir)
{
    std::wstring cmd = L"\"" + exe + L"\" " + mode + L" \"" + rez + L"\" \"" + dir + L"\"";
    std::vector<wchar_t> buf(cmd.begin(), cmd.end());
    buf.push_back(L'\0');

    STARTUPINFOW si{}; si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, buf.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        Fail(L"无法运行 LithRez.exe(错误码 %lu)\n       命令: %s", GetLastError(), cmd.c_str());
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    // LithRez 的退出码不可靠,真正的判断放在调用方(检查产物是否存在)
    (void)code;
}

// ---------------------------------------------------------------
// TSV: # 开头是注释,表头 id/language/english/chinese,
//      正文的换行、制表符、反斜杠写作 \n \t \\
// ---------------------------------------------------------------
std::wstring Unescape(const std::wstring& s)
{
    std::wstring out; out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i)
    {
        if (s[i] != L'\\' || i + 1 >= s.size()) { out.push_back(s[i]); continue; }
        switch (s[++i])
        {
        case L'n':  out.push_back(L'\n'); break;
        case L't':  out.push_back(L'\t'); break;
        case L'\\': out.push_back(L'\\'); break;
        default:    out.push_back(L'\\'); out.push_back(s[i]); break;
        }
    }
    return out;
}

// 按 Tab 切分,但要认 CSV 的引号转义:含 " 的字段整个用 " 包起来,内部的 "
// 写成 ""。全表只有三行是这样,可一旦按纯 Tab 硬切,这些引号会原样写进游戏,
// 屏幕上就会冒出多余的 " 和 ""。Python 的 csv 模块默认就处理这个,所以用
// Python 工具链导入时看不出问题,换成自己写的解析器才暴露出来。
static int SplitTsvLine(const std::wstring& line, std::wstring out[4])
{
    int n = 0;
    size_t p = 0;
    while (n < 4)
    {
        std::wstring field;
        if (p < line.size() && line[p] == L'"')
        {
            ++p;
            while (p < line.size())
            {
                if (line[p] == L'"')
                {
                    if (p + 1 < line.size() && line[p + 1] == L'"')
                    {
                        field.push_back(L'"');   // "" 代表一个字面引号
                        p += 2;
                        continue;
                    }
                    ++p;                          // 字段的收尾引号
                    break;
                }
                field.push_back(line[p++]);
            }
            while (p < line.size() && line[p] != L'\t') ++p;   // 容忍收尾引号后的杂字符
        }
        else
        {
            size_t t = line.find(L'\t', p);
            field = (t == std::wstring::npos) ? line.substr(p) : line.substr(p, t - p);
            p = (t == std::wstring::npos) ? line.size() : t;
        }
        out[n++] = field;
        if (p >= line.size()) break;
        ++p;                                       // 跳过分隔用的 Tab
    }
    return n;
}

struct Row { unsigned id; unsigned lang; std::wstring text; };

std::vector<Row> ParseTsv(const std::wstring& path, size_t& badLines)
{
    std::vector<unsigned char> raw = ReadFileBytes(path);
    size_t off = (raw.size() >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF) ? 3 : 0;
    int wlen = MultiByteToWideChar(CP_UTF8, 0, (const char*)raw.data() + off,
                                   (int)(raw.size() - off), nullptr, 0);
    std::wstring text((size_t)wlen, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, (const char*)raw.data() + off,
                        (int)(raw.size() - off), &text[0], wlen);

    std::vector<Row> rows;
    badLines = 0;
    bool headerSeen = false;
    size_t start = 0;
    while (start < text.size())
    {
        size_t end = text.find(L'\n', start);
        if (end == std::wstring::npos) end = text.size();
        std::wstring line = text.substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (line.empty() || line[0] == L'#') continue;

        std::wstring col[4];
        int c = SplitTsvLine(line, col);
        if (!headerSeen && col[0] == L"id") { headerSeen = true; continue; }
        headerSeen = true;
        if (c < 4) { ++badLines; continue; }

        Row r;
        r.id   = (unsigned)_wtoi(col[0].c_str());
        r.lang = (unsigned)_wtoi(col[1].c_str());
        if (r.lang == 0) r.lang = 1033;
        r.text = Unescape(col[3]);
        rows.push_back(r);
    }
    return rows;
}

struct BlockKey { unsigned block; unsigned lang; };
bool operator<(const BlockKey& a, const BlockKey& b)
{
    return a.block != b.block ? a.block < b.block : a.lang < b.lang;
}

void ReadExistingBlock(HMODULE mod, unsigned block, unsigned lang, std::wstring out[16])
{
    for (int i = 0; i < 16; ++i) out[i].clear();
    HRSRC res = FindResourceExW(mod, RtStringW(), MAKEINTRESOURCEW(block), (WORD)lang);
    if (!res) return;
    HGLOBAL h = LoadResource(mod, res);
    if (!h) return;
    const unsigned char* p = (const unsigned char*)LockResource(h);
    DWORD size = SizeofResource(mod, res);
    if (!p) return;
    DWORD o = 0;
    for (int i = 0; i < 16 && o + 2 <= size; ++i)
    {
        unsigned short len = 0;
        memcpy(&len, p + o, 2); o += 2;
        if (o + (DWORD)len * 2 > size) break;
        out[i].assign((const wchar_t*)(p + o), len);
        o += (DWORD)len * 2;
    }
}

std::vector<unsigned char> SerializeBlock(const std::wstring s[16])
{
    std::vector<unsigned char> buf;
    for (int i = 0; i < 16; ++i)
    {
        unsigned short len = (unsigned short)s[i].size();
        buf.insert(buf.end(), (unsigned char*)&len, (unsigned char*)&len + 2);
        const unsigned char* t = (const unsigned char*)s[i].data();
        buf.insert(buf.end(), t, t + (size_t)len * 2);
    }
    return buf;
}

} // namespace

int wmain(int argc, wchar_t** argv)
{
    EnableUnicodeConsole();

    wprintf(L"==============================================\n");
    wprintf(L"  无人永生 简体中文 - 文本打包工具\n");
    wprintf(L"==============================================\n\n");

    wchar_t selfPath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, selfPath, MAX_PATH);
    std::wstring here = DirOf(selfPath);

    std::wstring tsvPath = (argc > 1) ? argv[1] : (here + L"\\NOLF_en_zh.tsv");
    std::wstring rezPath = (argc > 2) ? argv[2] : (here + L"\\Custom\\NOLF_CN_GDI.REZ");
    std::wstring lithrez = here + L"\\LithRez.exe";

    if (!FileExists(tsvPath))
        Fail(L"找不到译文文件:\n       %s\n\n"
             L"请把本工具放在游戏根目录(与 lithtech.exe 同级),\n"
             L"并确保 NOLF_en_zh.tsv 与它同级。", tsvPath.c_str());
    if (!FileExists(rezPath))
        Fail(L"找不到汉化包:\n       %s\n\n"
             L"请把本工具放在游戏根目录(与 lithtech.exe 同级)。", rezPath.c_str());
    if (!FileExists(lithrez))
        Fail(L"找不到 LithRez.exe,它必须与本工具放在同一目录。");

    // 基础包:首次运行留一份原始副本,之后永远以它为输入
    std::wstring basePath = rezPath + L".base";
    if (!FileExists(basePath))
    {
        if (!CopyFileW(rezPath.c_str(), basePath.c_str(), TRUE))
            Fail(L"无法创建原始汉化包备份:\n       %s", basePath.c_str());
        Info(L"[1/6] 已保存原始汉化包副本(仅首次运行)");
    }
    else Info(L"[1/6] 使用已保存的原始汉化包副本");

    size_t badLines = 0;
    std::vector<Row> rows = ParseTsv(tsvPath, badLines);
    if (rows.empty())
        Fail(L"译文文件里没有读到任何条目。\n"
             L"       请确认它仍是以 Tab 分隔的四列,且保存为 UTF-8。");
    if (badLines)
        Info(L"      注意:有 %zu 行列数不足,已跳过(通常是译文里误删了 Tab)", badLines);
    Info(L"[2/6] 读入译文 %zu 条", rows.size());

    wchar_t tmpRoot[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmpRoot);
    std::wstring work = std::wstring(tmpRoot) + L"nolf_cn_pack";
    RemoveTree(work);
    CreateDirectoryW(work.c_str(), nullptr);
    std::wstring stage = work + L"\\stage";
    std::wstring check = work + L"\\check";
    std::wstring outRez = work + L"\\out.rez";
    CreateDirectoryW(stage.c_str(), nullptr);
    CreateDirectoryW(check.c_str(), nullptr);

    RunLithRez(lithrez, L"x", basePath, stage);
    std::wstring cresPath = stage + L"\\CRES.DLL";
    if (!FileExists(cresPath))
        Fail(L"解包后找不到 CRES.DLL,汉化包可能已损坏。");
    Info(L"[3/6] 已解开汉化包");

    std::map<BlockKey, std::wstring*> blocks;
    HMODULE mod = LoadLibraryExW(cresPath.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE);
    if (!mod) Fail(L"无法读取文本资源(错误码 %lu)", GetLastError());
    for (size_t i = 0; i < rows.size(); ++i)
    {
        BlockKey key{ rows[i].id / 16 + 1, rows[i].lang };
        std::map<BlockKey, std::wstring*>::iterator it = blocks.find(key);
        if (it == blocks.end())
        {
            std::wstring* arr = new std::wstring[16];
            ReadExistingBlock(mod, key.block, key.lang, arr);
            it = blocks.insert(std::make_pair(key, arr)).first;
        }
        it->second[rows[i].id % 16] = rows[i].text;
    }
    FreeLibrary(mod);

    HANDLE upd = BeginUpdateResourceW(cresPath.c_str(), FALSE);
    if (!upd) Fail(L"BeginUpdateResource 失败(错误码 %lu)", GetLastError());
    for (std::map<BlockKey, std::wstring*>::iterator it = blocks.begin(); it != blocks.end(); ++it)
    {
        std::vector<unsigned char> payload = SerializeBlock(it->second);
        if (!UpdateResourceW(upd, RtStringW(), MAKEINTRESOURCEW(it->first.block),
                             (WORD)it->first.lang, payload.data(), (DWORD)payload.size()))
            Fail(L"写入字符串块 %u 失败(错误码 %lu)", it->first.block, GetLastError());
        delete[] it->second;
    }
    if (!EndUpdateResourceW(upd, FALSE))
        Fail(L"保存文本资源失败(错误码 %lu)", GetLastError());
    Info(L"[4/6] 已更新 %zu 个字符串块", blocks.size());

    std::map<std::wstring, unsigned long long> expected;
    ListTree(stage, L"", expected);

    RunLithRez(lithrez, L"c", outRez, stage);
    if (!FileExists(outRez))
        Fail(L"LithRez 没有生成封包,打包失败。");

    // 回读校验:重新解开产物,逐个文件比对
    RunLithRez(lithrez, L"x", outRez, check);
    std::map<std::wstring, unsigned long long> actual;
    ListTree(check, L"", actual);
    if (actual != expected)
    {
        std::wstring detail;
        for (std::map<std::wstring, unsigned long long>::iterator it = expected.begin();
             it != expected.end() && detail.size() < 600; ++it)
        {
            std::map<std::wstring, unsigned long long>::iterator f = actual.find(it->first);
            if (f == actual.end())      detail += L"\n       缺失: " + it->first;
            else if (f->second != it->second) detail += L"\n       大小不符: " + it->first;
        }
        Fail(L"打包结果校验未通过,原始汉化包未被改动。%s", detail.c_str());
    }
    Info(L"[5/6] 校验通过:%zu 个资源与打包前一致", expected.size());

    std::vector<unsigned char> finalRez = ReadFileBytes(outRez);
    HANDLE h = CreateFileW(rezPath.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) Fail(L"无法写入 %s", rezPath.c_str());
    DWORD put = 0;
    WriteFile(h, finalRez.data(), (DWORD)finalRez.size(), &put, nullptr);
    CloseHandle(h);
    RemoveTree(work);

    Info(L"[6/6] 已生成 %s(%zu 字节)", rezPath.c_str(), finalRez.size());
    wprintf(L"\n完成,直接启动游戏即可看到新译文。\n");
    wprintf(L"\n想恢复原版译文:删除 Custom\\NOLF_CN_GDI.REZ,\n");
    wprintf(L"把同目录的 NOLF_CN_GDI.REZ.base 改名回 NOLF_CN_GDI.REZ 即可。\n");
    Pause();
    return 0;
}
