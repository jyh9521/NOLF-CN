// Starts NOLF with the Chinese package at desktop resolution (the client DLL makes it borderless).
//
// The original game files are never changed.  Everything the package needs lives in the NOLF_CN
// folder, including a copy of lithtech.exe that gets the UTF-8 code page manifest and the large
// address aware flag on the first start.  Extra arguments are passed on to the game.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <string>
#include <vector>

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "user32.lib")

static const wchar_t kTitle[] = L"《无人永生》中文版";

static int Fail(const std::wstring& text) {
    MessageBoxW(nullptr, text.c_str(), kTitle, MB_ICONERROR | MB_SETFOREGROUND);
    return 1;
}

static bool Exists(const std::wstring& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

static bool ReadAll(const std::wstring& path, std::vector<BYTE>& data) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    data.resize(GetFileSize(file, nullptr));
    DWORD read = 0;
    bool ok = ReadFile(file, data.data(), (DWORD)data.size(), &read, nullptr) && read == data.size();
    CloseHandle(file);
    return ok;
}

static bool WriteAll(const std::wstring& path, const std::vector<BYTE>& data) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = WriteFile(file, data.data(), (DWORD)data.size(), &written, nullptr) && written == data.size();
    CloseHandle(file);
    return ok;
}

// MD5 of the unmodified lithtech.exe 1.004.  The client DLL relies on addresses in this version.
static bool IsSupportedEngine(const std::vector<BYTE>& data) {
    static const BYTE kExpected[16] = {0x20, 0x62, 0x83, 0x0e, 0xda, 0xf1, 0xe5, 0x8e,
                                       0x91, 0x6b, 0xb7, 0x37, 0xc9, 0x02, 0x95, 0x99};
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    BYTE digest[16] = {};
    DWORD size = sizeof(digest);
    if (!CryptAcquireContextW(&provider, nullptr, nullptr, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) return false;
    bool ok = CryptCreateHash(provider, CALG_MD5, 0, 0, &hash) &&
              CryptHashData(hash, data.data(), (DWORD)data.size(), 0) &&
              CryptGetHashParam(hash, HP_HASHVAL, digest, &size, 0) &&
              memcmp(digest, kExpected, sizeof(digest)) == 0;
    if (hash) CryptDestroyHash(hash);
    CryptReleaseContext(provider, 0);
    return ok;
}

static bool PrepareEngine(const std::wstring& source, const std::wstring& target, std::wstring& error) {
    std::vector<BYTE> data;
    if (!ReadAll(source, data)) {
        error = L"找不到 lithtech.exe。请把汉化文件放在游戏根目录。";
        return false;
    }
    DWORD pe = data.size() > 0x40 ? *(DWORD*)&data[0x3C] : 0;
    if (!pe || pe + 24 > data.size()) {
        error = L"lithtech.exe 已损坏。";
        return false;
    }
    // Accept a file that only had the large address aware flag set by another patch
    WORD& flags = *(WORD*)&data[pe + 22];
    flags &= ~IMAGE_FILE_LARGE_ADDRESS_AWARE;
    if (!IsSupportedEngine(data)) {
        error = L"不支持这个版本的 lithtech.exe。\n需要 GOTY 版或已升级到 1.004 的游戏。";
        return false;
    }
    flags |= IMAGE_FILE_LARGE_ADDRESS_AWARE;

    HRSRC resource = FindResourceW(nullptr, L"ENGINE_MANIFEST", RT_RCDATA);
    void* manifest = LockResource(LoadResource(nullptr, resource));
    const DWORD size = SizeofResource(nullptr, resource);
    const std::wstring temp = target + L".tmp";
    HANDLE update = nullptr;
    if (!WriteAll(temp, data) || !(update = BeginUpdateResourceW(temp.c_str(), FALSE)) ||
        !UpdateResourceW(update, RT_MANIFEST, MAKEINTRESOURCEW(1), 1033, manifest, size) ||
        !EndUpdateResourceW(update, FALSE) ||
        !MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(temp.c_str());
        error = L"无法写入 " + target + L"。\n请检查文件夹权限，或把游戏移出 Program Files。";
        return false;
    }
    return true;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR arguments, int) {
    SetProcessDPIAware();

    wchar_t self[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    const std::wstring path(self);
    const std::wstring root = path.substr(0, path.find_last_of(L'\\') + 1);

    static const wchar_t* const kGame[] = {L"NOLF.REZ", L"NOLF2.REZ", L"nolfu003.rez", L"NOLFCRES003.REZ", L"NOLFGOTY.REZ"};
    static const wchar_t* const kX4[] = {L"HD-COMMON1-X4.REZ", L"HD-COMMON2-X4.REZ", L"HD-TEX1-X4.REZ", L"HD-TEX2-X4.REZ",
                                         L"HD-TEX3-X4.REZ", L"HD-TEX4-X4.REZ", L"HD-TEX-FIX-V4.REZ"};
    static const wchar_t* const kX2[] = {L"HD-COMMON-X2.REZ", L"HD-TEX1-X2.REZ", L"HD-TEX2-X2.REZ", L"HD-TEX-FIX-V4.REZ"};
    static const wchar_t* const kChinese[] = {L"NOLF_CN\\MODERNIZER.REZ", L"NOLF_CN\\NOLF_CN.REZ"};

    std::wstring rez;
    for (const wchar_t* name : kGame) {
        if (!Exists(root + name)) return Fail(std::wstring(L"缺少游戏文件 ") + name + L"。\n请把汉化文件放在 GOTY 版游戏的根目录。");
        rez += std::wstring(L" -rez ") + name;
    }
    // A texture pack is only used when it is complete
    auto addPack = [&](const wchar_t* const* names, int count) {
        std::wstring pack;
        for (int i = 0; i < count; i++) {
            if (!Exists(root + L"Custom\\" + names[i])) return false;
            pack += std::wstring(L" -rez Custom\\") + names[i];
        }
        rez += pack;
        return true;
    };
    const bool x4 = addPack(kX4, ARRAYSIZE(kX4));
    const bool x2 = !x4 && addPack(kX2, ARRAYSIZE(kX2));
    for (const wchar_t* name : kChinese) {
        if (!Exists(root + name)) return Fail(std::wstring(L"缺少汉化文件 ") + name + L"，请重新安装。");
        rez += std::wstring(L" -rez ") + name;
    }
    // Level surfaces are mapped in texture pixels, and every texture pack brings levels for its own size.
    // The Chinese images must match the levels in use.  Those for X4 are an optional download that goes
    // next to the pack; without it the images of the pack stay as they are.
    const wchar_t* const images = x4 ? L"Custom\\NOLF_CN_HD.REZ" : x2 ? L"NOLF_CN\\NOLF_CN_TEX2.REZ" : L"NOLF_CN\\NOLF_CN_TEX.REZ";
    if (Exists(root + images)) rez += std::wstring(L" -rez ") + images;
    else if (!x4) return Fail(std::wstring(L"缺少汉化文件 ") + images + L"，请重新安装。");

    const std::wstring engine = root + L"NOLF_CN\\lithtech.exe";
    std::wstring error;
    if (!Exists(engine) && !PrepareEngine(root + L"lithtech.exe", engine, error)) return Fail(error);

    const int width = GetSystemMetrics(SM_CXSCREEN), height = GetSystemMetrics(SM_CYSCREEN);
    std::wstring command = L"\"" + engine + L"\" -windowtitle \"No One Lives Forever\"" + rez +
        L" +windowed 1 +ScreenWidth " + std::to_wstring(width) + L" +ScreenHeight " + std::to_wstring(height) +
        L" " + arguments;

    STARTUPINFOW startup = {sizeof(startup)};
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(engine.c_str(), &command[0], nullptr, nullptr, FALSE, 0, nullptr, root.c_str(), &startup, &process)) {
        return Fail(L"无法启动游戏，错误代码 " + std::to_wstring(GetLastError()) + L"。");
    }
    AllowSetForegroundWindow(process.dwProcessId);
    return 0;
}
