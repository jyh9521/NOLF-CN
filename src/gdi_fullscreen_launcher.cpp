#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <cwctype>
#include <stdio.h>
#include <string>

#ifndef NOLF_LAUNCH_WITH_HD
#define NOLF_LAUNCH_WITH_HD 0
#endif

#ifndef NOLF_LAUNCH_AUTO_RESOLUTION
#define NOLF_LAUNCH_AUTO_RESOLUTION 0
#endif

// Windowed mode avoids the exclusive-fullscreen display-mode switch that can
// black-screen an external HDMI monitor.  At 200% Windows scaling the 1080p
// window is DPI-virtualized (bitmap-scaled) to roughly fill a 4K panel while
// the game still renders at 1080p, so Chinese stays smooth.
#ifndef NOLF_LAUNCH_WINDOWED
#define NOLF_LAUNCH_WINDOWED 0
#endif

// In a DPI-virtualized windowed launch, fit a 16:9 render surface inside the
// logical desktop. This preserves the old 1920x1080 behaviour on a 4K/200%
// display, while avoiding crop on 16:10 laptop panels such as 2880x1800/200%
// (where the game sees a 1440x900 desktop and receives 1440x810 instead).
#ifndef NOLF_LAUNCH_WINDOWED_FIT_16_9
#define NOLF_LAUNCH_WINDOWED_FIT_16_9 0
#endif

// Some users want a native-resolution, borderless-window test instead of the
// lightweight DPI-virtualized 1080p path.  This mode opts the launcher and
// LithTech child into physical pixels, then still fits a 16:9 game surface
// inside the current monitor so 16:10/ultrawide panels use black bars rather
// than stretching the original UI.
#ifndef NOLF_LAUNCH_WINDOWED_PHYSICAL_DPI
#define NOLF_LAUNCH_WINDOWED_PHYSICAL_DPI 0
#endif

// Keep release and aspect-ratio test launchers quiet.  The old diagnostic log
// is useful only while investigating launcher startup problems.
#ifndef NOLF_LAUNCH_DIAGNOSTIC_LOGGING
#define NOLF_LAUNCH_DIAGNOSTIC_LOGGING 0
#endif

// Keeps token-bridge recovery testing isolated from the release package.
// Normal launchers continue to load NOLF_CN_GDI.REZ unchanged.
#ifndef NOLF_LAUNCH_TOKEN_RECOVERY_TEST
#define NOLF_LAUNCH_TOKEN_RECOVERY_TEST 0
#endif

// A second isolated package used only by the text-editing workflow.  It
// replaces CRES in a copy of the stable REZ and therefore leaves both the
// release package and token-bridge test package untouched.
#ifndef NOLF_LAUNCH_TEXT_TEST
#define NOLF_LAUNCH_TEXT_TEST 0
#endif

// The 1080p release launcher loads a small, isolated layout overlay generated
// from the live MODERNIZER.REZ.  The native-resolution launcher leaves it
// disabled because one fixed 640x480 layout does not fit every physical DPI.
#ifndef NOLF_LAUNCH_1080P_EQUIPMENT_LAYOUT
#define NOLF_LAUNCH_1080P_EQUIPMENT_LAYOUT 0
#endif

// Isolates the D3D7 Chinese-text bridge experiment from both the release and
// ordinary TSV text-test packages.
#ifndef NOLF_LAUNCH_GPU_BRIDGE_TEST
#define NOLF_LAUNCH_GPU_BRIDGE_TEST 0
#endif

// A troubleshooting-only mode that keeps Modernizer and the HD packs but
// omits the Chinese REZ.  It lets us determine whether a save/load crash is
// inside the original Modernizer CShell path or introduced by the GDI proxy.
#ifndef NOLF_LAUNCH_NO_CHINESE_REZ
#define NOLF_LAUNCH_NO_CHINESE_REZ 0
#endif

// Isolated regression test for Morocco scene 2.  This starts the world rather
// than restoring Reload.sav, so a hang can be attributed to scene resources
// or to save deserialization without touching the user's save files.
#ifndef NOLF_LAUNCH_DIRECT_M01S02_TEST
#define NOLF_LAUNCH_DIRECT_M01S02_TEST 0
#endif

// Final save/load triage branch: run the original GOTY code path without
// Modernizer, HD packs or the Chinese REZ while keeping the same Save folder.
#ifndef NOLF_LAUNCH_NO_MODERNIZER
#define NOLF_LAUNCH_NO_MODERNIZER 0
#endif

// Isolated typography A/B package.  It contains the current text bridge but
// leaves CreateFontA under the game's original control.
#ifndef NOLF_LAUNCH_ORIGINAL_FONT_TEST
#define NOLF_LAUNCH_ORIGINAL_FONT_TEST 0
#endif

// Isolated test package that forces regular (not legacy bold) weight in the
// actual Unicode supersample draw path.
#ifndef NOLF_LAUNCH_REGULAR_WEIGHT_TEST
#define NOLF_LAUNCH_REGULAR_WEIGHT_TEST 0
#endif

// LAA launchers start a separately copied, LAA-marked executable.  The stock
// lithtech.exe remains untouched for rollback and compatibility.
#ifndef NOLF_LAUNCH_LAA_TEST
#define NOLF_LAUNCH_LAA_TEST 0
#endif

namespace {

constexpr wchar_t kLetterboxClassName[] = L"NolfChineseLetterboxBackdrop";

struct ChildWindowSearch {
    DWORD process_id = 0;
    HWND window = nullptr;
};

std::wstring DirectoryOf(const std::wstring& path) {
    const size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"." : path.substr(0, slash);
}

bool ContainsCaseInsensitive(std::wstring value, std::wstring needle) {
    std::transform(value.begin(), value.end(), value.begin(), towlower);
    std::transform(needle.begin(), needle.end(), needle.begin(), towlower);
    return value.find(needle) != std::wstring::npos;
}

bool DetectPrimaryDisplayResolution(int* width, int* height) {
    if (!width || !height) {
        return false;
    }

    // EnumDisplaySettings reports the physical display mode and is not
    // virtualized by Windows display scaling.  This is important on 200% DPI
    // laptops where GetSystemMetrics may otherwise report half resolution.
    DEVMODEW mode = {};
    mode.dmSize = sizeof(mode);
    if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode) &&
        mode.dmPelsWidth >= 640 && mode.dmPelsHeight >= 480) {
        *width = static_cast<int>(mode.dmPelsWidth);
        *height = static_cast<int>(mode.dmPelsHeight);
        return true;
    }

    // Fallback for unusual remote/virtual display drivers.
    SetProcessDPIAware();
    const int metric_width = GetSystemMetrics(SM_CXSCREEN);
    const int metric_height = GetSystemMetrics(SM_CYSCREEN);
    if (metric_width >= 640 && metric_height >= 480) {
        *width = metric_width;
        *height = metric_height;
        return true;
    }
    return false;
}

bool FitWindowed16By9(int* width, int* height) {
    if (!width || !height) {
        return false;
    }
    const int desktop_width = GetSystemMetrics(SM_CXSCREEN);
    const int desktop_height = GetSystemMetrics(SM_CYSCREEN);
    if (desktop_width < 640 || desktop_height < 480) {
        return false;
    }

    int target_width = desktop_width;
    int target_height = target_width * 9 / 16;
    if (target_height > desktop_height) {
        target_height = desktop_height;
        target_width = target_height * 16 / 9;
    }
    // Keep both dimensions even for old DirectDraw surfaces.
    target_width &= ~1;
    target_height &= ~1;
    if (target_width < 640 || target_height < 360) {
        return false;
    }
    *width = target_width;
    *height = target_height;
    return true;
}

LRESULT CALLBACK LetterboxWindowProc(HWND window, UINT message,
                                     WPARAM wparam, LPARAM lparam) {
    // Keep the background fully black even after Explorer/DWM asks the
    // borderless host window to repaint.
    if (message == WM_ERASEBKGND) {
        RECT rect = {};
        GetClientRect(window, &rect);
        FillRect(reinterpret_cast<HDC>(wparam), &rect,
                 static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        return 1;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

HWND CreateLetterboxBackdrop(int width, int height) {
    WNDCLASSW window_class = {};
    window_class.lpfnWndProc = LetterboxWindowProc;
    window_class.hInstance = GetModuleHandleW(nullptr);
    window_class.lpszClassName = kLetterboxClassName;
    window_class.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    if (!RegisterClassW(&window_class) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return nullptr;
    }
    HWND backdrop = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        kLetterboxClassName, L"", WS_POPUP,
        0, 0, width, height,
        nullptr, nullptr, window_class.hInstance, nullptr);
    if (backdrop) {
        ShowWindow(backdrop, SW_SHOWNOACTIVATE);
        UpdateWindow(backdrop);
    }
    return backdrop;
}

BOOL CALLBACK FindTopLevelWindowForProcess(HWND window, LPARAM parameter) {
    auto* const search = reinterpret_cast<ChildWindowSearch*>(parameter);
    DWORD process_id = 0;
    GetWindowThreadProcessId(window, &process_id);
    if (process_id == search->process_id && IsWindowVisible(window) &&
        GetWindow(window, GW_OWNER) == nullptr) {
        search->window = window;
        return FALSE;
    }
    return TRUE;
}

void PlaceBorderlessGameWindow(DWORD process_id, int desktop_width,
                               int desktop_height, int width, int height) {
    const int left = (desktop_width - width) / 2;
    const int top = (desktop_height - height) / 2;
    // LithTech creates its window shortly after CreateProcess.  In letterbox
    // mode the black backdrop stays visible around the centered 16:9 surface;
    // in native-aspect test mode this same path creates a borderless window
    // that occupies the entire physical desktop.
    for (int attempt = 0; attempt < 150; ++attempt) {
        ChildWindowSearch search = {};
        search.process_id = process_id;
        EnumWindows(FindTopLevelWindowForProcess,
                    reinterpret_cast<LPARAM>(&search));
        if (search.window) {
            LONG_PTR style = GetWindowLongPtrW(search.window, GWL_STYLE);
            style &= ~(WS_CAPTION | WS_THICKFRAME | WS_BORDER | WS_DLGFRAME |
                       WS_MAXIMIZEBOX | WS_MINIMIZEBOX | WS_SYSMENU);
            style |= WS_POPUP;
            SetWindowLongPtrW(search.window, GWL_STYLE, style);
            LONG_PTR ex_style = GetWindowLongPtrW(search.window, GWL_EXSTYLE);
            ex_style &= ~(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE |
                          WS_EX_CLIENTEDGE | WS_EX_STATICEDGE);
            SetWindowLongPtrW(search.window, GWL_EXSTYLE, ex_style);
            SetWindowPos(search.window, HWND_TOP, left, top, width, height,
                         SWP_FRAMECHANGED | SWP_SHOWWINDOW);
            SetForegroundWindow(search.window);
            return;
        }
        Sleep(20);
    }
}

DWORD WaitForProcessAndPumpMessages(HANDLE process) {
    // The letterbox backdrop is owned by this launcher. A plain blocking wait
    // makes Windows label the launcher as hung, even though the game itself is
    // fine. Wait on both the child process and this thread's message queue.
    for (;;) {
        const DWORD result = MsgWaitForMultipleObjects(
            1, &process, FALSE, INFINITE, QS_ALLINPUT);
        if (result == WAIT_OBJECT_0 || result == WAIT_FAILED) {
            return result;
        }
        if (result == WAIT_OBJECT_0 + 1) {
            MSG message = {};
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
        }
    }
}

void LogAutoLaunch(const std::wstring& work_dir, int width, int height,
                   bool with_hd, bool wait_for_child, bool probe_only,
                   bool detected) {
    const std::wstring path = work_dir + L"\\_work\\runtime\\launcher_auto.log";
    HANDLE file = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ,
                              nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }

    SYSTEMTIME now = {};
    GetLocalTime(&now);
    char line[256] = {};
    const int count = _snprintf_s(
        line, sizeof(line), _TRUNCATE,
        "%04u-%02u-%02u %02u:%02u:%02u resolution=%dx%d detected=%d hd=%d wait=%d probe=%d\r\n",
        now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond,
        width, height, detected ? 1 : 0, with_hd ? 1 : 0,
        wait_for_child ? 1 : 0, probe_only ? 1 : 0);
    if (count > 0) {
        DWORD written = 0;
        WriteFile(file, line, static_cast<DWORD>(count), &written, nullptr);
    }
    CloseHandle(file);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR command_line, int) {
    wchar_t module_path[MAX_PATH] = {};
    if (!GetModuleFileNameW(nullptr, module_path, MAX_PATH)) {
        return 10;
    }

    const std::wstring self(module_path);
    // The deployed launcher lives beside lithtech.exe, so its own directory is
    // the game root (the archived smoke launcher used to live under _work).
    const std::wstring work_dir = DirectoryOf(self);
    const std::wstring game_dir = work_dir;
    // Build-time flags produce the four intentionally separate launchers.
    // Resolution auto-detection uses the physical display mode, not the DPI
    // virtualized desktop size, and every variant is true fullscreen.
    const bool with_hd = NOLF_LAUNCH_WITH_HD != 0;
    const bool auto_resolution = NOLF_LAUNCH_AUTO_RESOLUTION != 0;
    const bool windowed = NOLF_LAUNCH_WINDOWED != 0;
    const bool fit_windowed_16_9 = NOLF_LAUNCH_WINDOWED_FIT_16_9 != 0;
    const bool physical_windowed = windowed &&
        NOLF_LAUNCH_WINDOWED_PHYSICAL_DPI != 0;
    const bool letterbox_windowed = windowed && fit_windowed_16_9;
    const bool borderless_windowed = windowed &&
        (fit_windowed_16_9 || physical_windowed);
    const bool wait_for_child = ContainsCaseInsensitive(self, L"launch_steam_") ||
        borderless_windowed;
    const bool probe_only = command_line &&
        ContainsCaseInsensitive(command_line, L"--probe");

    // Must happen before GetSystemMetrics and before creating the backdrop so
    // both the host and LithTech use the monitor's real pixel coordinates.
    if (physical_windowed) {
        SetProcessDPIAware();
    }

    int screen_width = 1920;
    int screen_height = 1080;
    bool detected = false;
    if (auto_resolution) {
        detected = DetectPrimaryDisplayResolution(&screen_width, &screen_height);
        if (!detected) {
            screen_width = 1920;
            screen_height = 1080;
        }
    }
    if (windowed && fit_windowed_16_9) {
        FitWindowed16By9(&screen_width, &screen_height);
    }

    const std::wstring game_executable = game_dir +
        (NOLF_LAUNCH_LAA_TEST ? L"\\lithtech_laa.exe"
                              : L"\\lithtech.exe");
    const std::wstring common =
        L"\"" + game_executable + L"\""
        L" -rez NOLF.rez -rez NOLF2.rez -rez nolfu003.rez"
        L" -rez NOLFCRES003.rez -rez NOLFGOTY.rez" +
        (NOLF_LAUNCH_NO_MODERNIZER ? L"" : L" -rez Custom\\MODERNIZER.REZ");
    // Auto-detect which HD pack is installed (X4 or X2) and load the matching
    // -rez set, so the +HD launcher works with either pack, no user action.
    auto hd_exists = [&](const wchar_t* rel) -> bool {
        return GetFileAttributesW((game_dir + L"\\" + rel).c_str())
               != INVALID_FILE_ATTRIBUTES;
    };
    std::wstring hd;
    const bool has_x4 =
        hd_exists(L"Custom\\HD-COMMON1-X4.REZ") &&
        hd_exists(L"Custom\\HD-COMMON2-X4.REZ") &&
        hd_exists(L"Custom\\HD-TEX1-X4.REZ") &&
        hd_exists(L"Custom\\HD-TEX2-X4.REZ") &&
        hd_exists(L"Custom\\HD-TEX3-X4.REZ") &&
        hd_exists(L"Custom\\HD-TEX4-X4.REZ") &&
        hd_exists(L"Custom\\HD-TEX-FIX-V4.REZ");
    const bool has_x2 =
        hd_exists(L"Custom\\HD-COMMON-X2.REZ") &&
        hd_exists(L"Custom\\HD-TEX1-X2.REZ") &&
        hd_exists(L"Custom\\HD-TEX2-X2.REZ") &&
        hd_exists(L"Custom\\HD-TEX-FIX-V4.REZ");
    // X4 wins if both sets are present. A partial install is deliberately
    // ignored: loading only part of a pack gives missing textures in-game.
    if (has_x4) {
        hd = L" -rez Custom\\HD-COMMON1-X4.REZ"
             L" -rez Custom\\HD-COMMON2-X4.REZ"
             L" -rez Custom\\HD-TEX1-X4.REZ"
             L" -rez Custom\\HD-TEX2-X4.REZ"
             L" -rez Custom\\HD-TEX3-X4.REZ"
             L" -rez Custom\\HD-TEX4-X4.REZ"
             L" -rez Custom\\HD-TEX-FIX-V4.REZ";
    } else if (has_x2) {
        hd = L" -rez Custom\\HD-COMMON-X2.REZ"
             L" -rez Custom\\HD-TEX1-X2.REZ"
             L" -rez Custom\\HD-TEX2-X2.REZ"
             L" -rez Custom\\HD-TEX-FIX-V4.REZ";
    }
    const std::wstring resolution =
        std::wstring(L" +windowed ") + (windowed ? L"1" : L"0") +
        L" +screenwidth " + std::to_wstring(screen_width) +
        L" +screenheight " + std::to_wstring(screen_height) +
        L" +bitdepth 32";
    const wchar_t* cn_rez = L"Custom\\NOLF_CN_GDI.REZ";
    if (NOLF_LAUNCH_GPU_BRIDGE_TEST) {
        cn_rez = L"Custom\\NOLF_CN_GDI_GPU_BRIDGE_TEST.REZ";
    } else if (NOLF_LAUNCH_REGULAR_WEIGHT_TEST) {
        cn_rez = L"Custom\\NOLF_CN_GDI_REGULAR_WEIGHT_TEST.REZ";
    } else if (NOLF_LAUNCH_ORIGINAL_FONT_TEST) {
        cn_rez = L"Custom\\NOLF_CN_GDI_ORIGINAL_FONT_TEST.REZ";
    } else if (NOLF_LAUNCH_TEXT_TEST) {
        cn_rez = L"Custom\\NOLF_CN_GDI_TEXT_TEST.REZ";
    } else if (NOLF_LAUNCH_TOKEN_RECOVERY_TEST) {
        cn_rez = L"Custom\\NOLF_CN_GDI_TOKEN_RECOVERY_TEST.REZ";
    }
    const std::wstring chinese_rez = NOLF_LAUNCH_NO_CHINESE_REZ
        ? L""
        : std::wstring(L" -rez ") + cn_rez;
    const std::wstring equipment_layout_rez =
        NOLF_LAUNCH_1080P_EQUIPMENT_LAYOUT
        ? L" -rez Custom\\NOLF_CN_LAYOUT_1080P.REZ"
        : L"";
    const std::wstring direct_world = NOLF_LAUNCH_DIRECT_M01S02_TEST
        ? L" +LoadWorld Worlds\\m01s02"
        : L"";
    const std::wstring tail = chinese_rez + equipment_layout_rez +
        L" +multiplayer 0 +DisableMovies 1 +Subtitles 1" + direct_world;

    const std::wstring enabled_hd = NOLF_LAUNCH_NO_MODERNIZER
        ? L""
        : (with_hd ? hd : L"");
    std::wstring command = common + enabled_hd + tail + resolution;
    command.push_back(L'\0');

    if (auto_resolution && (probe_only || NOLF_LAUNCH_DIAGNOSTIC_LOGGING)) {
        LogAutoLaunch(work_dir, screen_width, screen_height, with_hd,
                      wait_for_child, probe_only, detected);
    }
    if (probe_only) {
        return detected || !auto_resolution ? 0 : 12;
    }

    // NOLF/SDL otherwise sees the 1920x1080 DPI-virtualized desktop on a
    // 3840x2160 monitor at 200% Windows scaling.  Limit the compatibility
    // layer to this launcher and its child so the game receives real physical
    // coordinates without asking the user to change the system-wide scale.
    // Windowed mode intentionally skips this: it relies on Windows DPI
    // virtualization to bitmap-scale the 1080p window up toward the 4K panel,
    // and it must not switch the exclusive display mode (external-HDMI black
    // screen).
    if (!windowed || physical_windowed)
        SetEnvironmentVariableW(L"__COMPAT_LAYER", L"HIGHDPIAWARE");

    HWND letterbox_backdrop = nullptr;
    if (letterbox_windowed) {
        // This process is intentionally DPI-unaware in windowed mode, so these
        // are the same logical desktop coordinates that LithTech receives.
        letterbox_backdrop = CreateLetterboxBackdrop(
            GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    }

    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    const BOOL ok = CreateProcessW(
        nullptr,
        &command[0],
        nullptr,
        nullptr,
        FALSE,
        0,
        nullptr,
        game_dir.c_str(),
        &startup,
        &process);
    if (!ok) {
        if (letterbox_backdrop) {
            DestroyWindow(letterbox_backdrop);
        }
        return static_cast<int>(GetLastError());
    }

    CloseHandle(process.hThread);
    if (borderless_windowed) {
        PlaceBorderlessGameWindow(process.dwProcessId,
                                  GetSystemMetrics(SM_CXSCREEN),
                                  GetSystemMetrics(SM_CYSCREEN),
                                  screen_width, screen_height);
    }
    DWORD exit_code = 0;
    if (wait_for_child) {
        if (letterbox_windowed) {
            WaitForProcessAndPumpMessages(process.hProcess);
        } else {
            WaitForSingleObject(process.hProcess, INFINITE);
        }
        if (!GetExitCodeProcess(process.hProcess, &exit_code) ||
            exit_code == STILL_ACTIVE) {
            exit_code = 0;
        }
    }
    CloseHandle(process.hProcess);
    if (letterbox_backdrop) {
        DestroyWindow(letterbox_backdrop);
    }
    return static_cast<int>(exit_code);
}
