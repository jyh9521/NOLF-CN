#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>

// This source normally builds the stable GDI proxy.  The isolated GPU-bridge
// package enables the D3D7 probe below at compile time; keeping it off by
// default makes it impossible for an experiment to alter the release DLL.
#ifndef NOLF_GPU_BRIDGE_EXPERIMENT
#define NOLF_GPU_BRIDGE_EXPERIMENT 0
#endif

#if NOLF_GPU_BRIDGE_EXPERIMENT
#include <ddraw.h>
#include <d3d.h>
#endif

#include <map>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>


typedef void (__cdecl *GetClientShellFunctionsFn)(void**, void**);
typedef int (__cdecl *GetClientShellVersionFn)();
typedef void (__cdecl *SetInstanceHandleFn)(void*);
typedef HFONT (WINAPI *CreateFontAFn)(int, int, int, int, int, DWORD, DWORD, DWORD,
                                     DWORD, DWORD, DWORD, DWORD, DWORD, LPCSTR);
typedef BOOL (WINAPI *GetTextExtentPoint32AFn)(HDC, LPCSTR, int, LPSIZE);
typedef BOOL (WINAPI *TextOutAFn)(HDC, int, int, LPCSTR, int);
typedef BOOL (WINAPI *ExtTextOutAFn)(HDC, int, int, UINT, const RECT*, LPCSTR,
                                     UINT, const INT*);
typedef int (WINAPI *LoadStringAFn)(HINSTANCE, UINT, LPSTR, int);
#if NOLF_MENU_TRACE
typedef BOOL (WINAPI *BitBltFn)(HDC, int, int, int, int, HDC, int, int, DWORD);
#endif

static HMODULE g_original = NULL;
static GetClientShellFunctionsFn g_get_functions = NULL;
static GetClientShellVersionFn g_get_version = NULL;
static SetInstanceHandleFn g_set_instance = NULL;
static bool g_font_added = false;
static CreateFontAFn g_create_font_a = NULL;

// The release proxy redirects legacy large UI fonts to NCN01 so its GDI
// metrics and the Unicode supersampling path agree.  Keep a build-time escape
// hatch for A/B typography testing: this preserves every text/token/layout
// fix while allowing the game's original font selection to reach the proxy.
#ifndef NOLF_PROXY_KEEP_ORIGINAL_FONT_SELECTION
#define NOLF_PROXY_KEEP_ORIGINAL_FONT_SELECTION 0
#endif

// Some UI paths create their font with APIs other than CreateFontA.  For an
// isolated typography test, normalize the actual supersample draw font to the
// bundled regular face even when the legacy UI requested bold.
#ifndef NOLF_PROXY_FORCE_REGULAR_CJK
#define NOLF_PROXY_FORCE_REGULAR_CJK 1
#endif

// Kept off in the normal package.  The temporary selection-screen diagnostic
// build traces the candidate labels that are supposed to appear below the
// equipped slots, without producing a log for every subtitle in the game.
#ifndef NOLF_MENU_TRACE
#define NOLF_MENU_TRACE 0
#endif

// Certain loadout-list labels are not composited by GDI.  Modernizer reads
// their 16-bit temporary bitmap directly and uploads it as a menu texture.
// This switch is off in the normal build and is used to validate the direct
// GDI compatibility path for precisely those labels.
#ifndef NOLF_PROXY_DIRECT_CANDIDATE_TEXT
#define NOLF_PROXY_DIRECT_CANDIDATE_TEXT 0
#endif

// A rebuilt Modernizer CShell can request its compact menu font at 32 pixels
// instead of the historical 68-72 pixels.  The proxy can promote only that
// compact UI request in an isolated test build; release builds retain 1.
#ifndef NOLF_PROXY_COMPACT_UI_FONT_SCALE
#define NOLF_PROXY_COMPACT_UI_FONT_SCALE 1
#endif

#if defined(NOLF_PROXY_LOAD_CANDIDATE_LIST_FIX_DLL)
#define NOLF_PROXY_ORIGINAL_DLL_NAME L"CSHELL_CANDIDATE_LIST_FIX.DLL"
#else
#define NOLF_PROXY_ORIGINAL_DLL_NAME L"CSHELL_MODERNIZER_ORIG.DLL"
#endif

// The loadout menu also uses a few displayed item names as internal list
// identifiers.  A bridge token is safe for normal UI text but cannot satisfy
// that lookup.  This off-by-default test preserves the original ASCII keys
// for those resources and translates them only at the final GDI draw step.
#ifndef NOLF_PROXY_PRESERVE_SELECTION_ITEM_KEYS
#define NOLF_PROXY_PRESERVE_SELECTION_ITEM_KEYS 0
#endif

// Pure visibility test (diagnostic only).  After the candidate label is drawn,
// overwrite its 16-bit surface with solid magenta.  If magenta bars appear where
// the loadout candidate list should be, the free-control blit does reach the
// visible screen and the fault is downstream; if nothing appears, the engine
// never composites these controls onto the visible panel (a layout/placement
// bug), which no GDI-side change can fix.
#ifndef NOLF_CANDIDATE_FILL_TEST
#define NOLF_CANDIDATE_FILL_TEST 0
#endif

#ifndef NOLF_PROXY_EXT_TEXT_OUT_BRIDGE
#define NOLF_PROXY_EXT_TEXT_OUT_BRIDGE 0
#endif

static GetTextExtentPoint32AFn g_get_text_extent_a = NULL;
static TextOutAFn g_text_out_a = NULL;
static ExtTextOutAFn g_ext_text_out_a = NULL;
static LoadStringAFn g_load_string_a = NULL;
#if NOLF_MENU_TRACE
typedef int (WINAPI *GetDIBitsFn)(HDC, HBITMAP, UINT, UINT, LPVOID, LPBITMAPINFO, UINT);
typedef BOOL (WINAPI *StretchBltFn)(HDC, int, int, int, int, HDC, int, int, int, int, DWORD);
typedef int (WINAPI *StretchDIBitsFn)(HDC, int, int, int, int, int, int, int, int,
                                      const void*, const BITMAPINFO*, UINT, DWORD);
typedef int (WINAPI *SetDIBitsToDeviceFn)(HDC, int, int, DWORD, DWORD, int, int, UINT,
                                          UINT, const void*, const BITMAPINFO*, UINT);
typedef HBITMAP (WINAPI *CreateDIBSectionFn)(HDC, const BITMAPINFO*, UINT, void**,
                                             HANDLE, DWORD);
static BitBltFn g_bit_blt = NULL;
static GetDIBitsFn g_get_di_bits = NULL;
static StretchBltFn g_stretch_blt = NULL;
static StretchDIBitsFn g_stretch_di_bits = NULL;
static SetDIBitsToDeviceFn g_set_di_bits_to_device = NULL;
static CreateDIBSectionFn g_create_dib_section = NULL;
static HDC g_menu_trace_candidate_dc = NULL;
static HBITMAP g_menu_trace_candidate_bitmap = NULL;
static void* g_menu_trace_candidate_bits = NULL;
static volatile LONG g_menu_trace_blit_count = 0;
static volatile LONG g_menu_trace_consumer_count = 0;
static volatile LONG g_menu_trace_dib_count = 0;
#endif
static bool g_gdi_probe_installed = false;
static volatile LONG g_probe_line_count = 0;
static const LONG kProbeLineLimit = 120;
static SRWLOCK g_unicode_map_lock = SRWLOCK_INIT;
static std::map<UINT, std::wstring> g_unicode_strings;
static std::map<std::wstring, UINT> g_unicode_tokens;
static std::map<std::string, std::wstring> g_selection_item_display_strings;
static UINT g_next_unicode_token = 1U;
struct CachedTextBitmap {
	CachedTextBitmap()
		: width(0), height(0), cached_foreground(CLR_INVALID),
		  cached_background(CLR_INVALID), cached_background_mode(-1),
		  cached_dib(NULL), cached_dc(NULL),
		  cached_dib_pixels(NULL) {}
    int width;
    int height;
    // One byte of glyph coverage per destination pixel.  Foreground and
    // background colors are deliberately not baked into the cache: several
    // NOLF menu controls pulse their selected color every frame.
    std::vector<unsigned char> coverage;
    // Most labels retain the same colours for their entire lifetime.  Keep
    // the final 32-bit bitmap alongside the coverage so a normal menu frame
    // does not have to rebuild every glyph.  Transparent labels hold a
    // premultiplied-alpha source for AlphaBlend; opaque labels hold their
    // fully composited background.
    COLORREF cached_foreground;
    COLORREF cached_background;
	int cached_background_mode;
    std::vector<unsigned char> cached_pixels;
	// A persistent top-down DIB avoids calling SetDIBitsToDevice separately for
	// every label on every menu frame.  The cache owns these GDI handles for the
	// lifetime of the client DLL.
	HBITMAP cached_dib;
	HDC cached_dc;
	void* cached_dib_pixels;
};
static SRWLOCK g_text_bitmap_cache_lock = SRWLOCK_INIT;
static std::map<std::wstring, CachedTextBitmap> g_text_bitmap_cache;
static size_t g_text_bitmap_cache_bytes = 0;
// The accounting below tracks only the one-byte coverage mask.  A live entry
// also owns a four-byte colour buffer and a four-byte GDI DIB, so its actual
// long-lived footprint is roughly nine times the counted size.  On a 4K
// display the old 64 MiB/512-entry limit could reserve hundreds of MiB inside
// the 32-bit LithTech process and eventually trigger its Out of memory dialog.
static const size_t kTextBitmapCacheLimit = 4U * 1024U * 1024U;
static const size_t kTextBitmapCacheEntryLimit = 160U;
// LithTech sometimes clips exactly at the logical extent supplied by GDI.
// Keep the engine-facing measurement unchanged, but reserve a full glyph-side
// transparent band at the right of each proxy bitmap.  Some HUD glyphs paint
// several pixels beyond their reported advance; the bitmap itself must retain
// those pixels before the larger engine clip margin can help.
// Several full-size Chinese glyphs plus punctuation may extend past the
// legacy ANSI control's final reported advance.  Keep enough transparent DIB
// area for that whole tail rather than only the clipped half-glyph seen in
// menu descriptions and mission cards.
static const int kTextBitmapRightPadding = 96;
// Right-edge clip fix: unlike the padding above (which only widens the proxy
// bitmap), this margin is ADDED to the width reported back to the engine from
// the GetTextExtentPoint32A hook.  The engine lays out and clips to that
// reported width; without a small margin the final CJK outline can be sheared
// off in HUD hints and objective text.
//
// This must stay deliberately small.  LithTech also uses this measurement to
// centre captions and calculate modal-dialog dimensions.  The former 80-pixel
// workaround made confirmation panels far too wide and displaced their text.
// The proxy bitmap already retains a 96-pixel transparent tail, so this value
// only needs to clear the engine clip by a few logical pixels.
static const int kTextExtentRightMargin = 12;
// The two long option confirmations are intentionally allowed to retain their
// full legacy panel width.  Their original English controls have no reliable
// multi-row reflow path for the CJK proxy, so a wide one-line panel is safer
// than truncating the translated prompt.
static const int kLargeQuestionTextExtentRightMargin = 80;
// Mission place/time cards use a fixed, single-line clip and need the larger
// legacy reserve.  Keep it conditional so modal confirmation panels retain
// their compact, corrected layout.
static const int kSingleLineCardTextExtentRightMargin = 28;
static volatile LONG g_text_bitmap_cache_hit_reported = 0;
static volatile LONG g_text_bitmap_cache_store_reported = 0;
static volatile LONG g_supersample_failure_log_count = 0;
static volatile LONG g_text_bitmap_cache_hits = 0;
static volatile LONG g_text_bitmap_cache_misses = 0;
static volatile LONG g_text_bitmap_draw_calls = 0;
static volatile LONG g_text_extent_cache_hits = 0;
static volatile LONG g_text_extent_cache_misses = 0;
static volatile LONG g_text_bitmap_stats_start_tick = 0;
static volatile LONG g_text_hook_microseconds = 0;
static volatile LONG g_extent_hook_microseconds = 0;
static volatile LONG g_cached_draw_microseconds = 0;
static volatile LONG g_generated_draw_microseconds = 0;
static volatile LONG g_cached_draw_count = 0;
static volatile LONG g_generated_draw_count = 0;
static volatile LONG g_adaptive_supersample_reported = 0;

// Defined in the import-patching section below.  The optional D3D7 bridge
// needs it early so it can arm d3d.ren as soon as that module appears.
static void PatchModuleImport(HMODULE module, const char* dll_name,
                              const char* import_name, void* replacement,
                              void** out_original);
static void LogLine(const char* text);


static bool IsSelectionCandidateText(const wchar_t* text)
{
	if (!text) return false;
	return wcscmp(text, L"\x53D1\x5361") == 0 ||
	       wcscmp(text, L"\x6253\x706B\x673A") == 0 ||
	       wcscmp(text, L"\x5316\x5C38\x7C89") == 0 ||
	       wcscmp(text, L"\x786C\x5E01") == 0 ||
	       wcscmp(text, L"\x592A\x9633\x955C") == 0 ||
	       wcscmp(text, L"\x6C49\x666E\x987F\x5361\x5BBE\x67AA\x7784\x51C6\x955C") == 0 ||
	       wcscmp(text, L"AK-47\x7A81\x51FB\x6B65\x67AA") == 0 ||
	       wcscmp(text, L"\x6E29\x7279\x91CC.38\x8F7B\x578B\x5DE6\x8F6E\x624B\x67AA") == 0;
}

#if NOLF_GPU_BRIDGE_EXPERIMENT
// ---------------------------------------------------------------------------
// GPU bridge - phase 1 capability probe
//
// The GDI proxy already sees the final Chinese text, font, colour and logical
// coordinates.  Before redirecting any live text away from GDI, verify that a
// D3D7 texture can be uploaded and drawn at EndScene without corrupting this
// old DirectDraw renderer.  This phase deliberately leaves all current GDI
// drawing intact and renders only a small Chinese GPU banner.
// ---------------------------------------------------------------------------
typedef HRESULT (WINAPI *DirectDrawCreateExFn)(GUID*, LPVOID*, REFIID, IUnknown*);
typedef HRESULT (WINAPI *QueryInterfaceFn)(IUnknown*, REFIID, LPVOID*);
typedef HRESULT (WINAPI *D3D7CreateDeviceFn)(IDirect3D7*, REFCLSID,
                                             LPDIRECTDRAWSURFACE7,
                                             LPDIRECT3DDEVICE7*);
typedef HRESULT (WINAPI *D3D7EndSceneFn)(IDirect3DDevice7*);

static DirectDrawCreateExFn g_direct_draw_create_ex = NULL;
static QueryInterfaceFn g_ddraw_query_interface = NULL;
static D3D7CreateDeviceFn g_d3d7_create_device = NULL;
static D3D7EndSceneFn g_d3d7_end_scene = NULL;
static LPDIRECTDRAW7 g_gpu_probe_ddraw = NULL;
static LPDIRECTDRAWSURFACE7 g_gpu_probe_texture = NULL;
static volatile LONG g_gpu_probe_started = 0;
static volatile LONG g_gpu_probe_iat_reported = 0;
static volatile LONG g_gpu_probe_texture_reported = 0;
static volatile LONG g_gpu_probe_draw_reported = 0;
static volatile LONG g_gpu_probe_worker_started = 0;

static void InstallGpuBridgeHooks();

static bool PatchComVtableSlot(void* instance, size_t index,
                               void* replacement, void** original)
{
    if (!instance || !replacement) return false;
    void*** object = reinterpret_cast<void***>(instance);
    if (!object || !*object || !(*object)[index]) return false;
    void** slot = &(*object)[index];
    DWORD old_protect = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_EXECUTE_READWRITE,
                        &old_protect)) {
        return false;
    }
    if (original && !*original) *original = *slot;
    *slot = replacement;
    VirtualProtect(slot, sizeof(void*), old_protect, &old_protect);
    return true;
}

static bool CreateGpuProbeTexture()
{
    if (g_gpu_probe_texture) return true;
    if (!g_gpu_probe_ddraw) return false;

    const DWORD width = 420;
    const DWORD height = 56;
    DDSURFACEDESC2 description = {};
    description.dwSize = sizeof(description);
    description.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    description.dwWidth = width;
    description.dwHeight = height;
    description.ddsCaps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_SYSTEMMEMORY;
    description.ddpfPixelFormat.dwSize = sizeof(description.ddpfPixelFormat);
    description.ddpfPixelFormat.dwFlags = DDPF_RGB;
    description.ddpfPixelFormat.dwRGBBitCount = 32;
    description.ddpfPixelFormat.dwRBitMask = 0x00FF0000;
    description.ddpfPixelFormat.dwGBitMask = 0x0000FF00;
    description.ddpfPixelFormat.dwBBitMask = 0x000000FF;

    LPDIRECTDRAWSURFACE7 texture = NULL;
    if (FAILED(g_gpu_probe_ddraw->CreateSurface(&description, &texture, NULL)) ||
        !texture) {
        LogLine("GPU bridge: CreateSurface(texture) failed");
        return false;
    }

    HDC dc = NULL;
    if (FAILED(texture->GetDC(&dc)) || !dc) {
        texture->Release();
        LogLine("GPU bridge: texture GetDC failed");
        return false;
    }
    RECT rect = {0, 0, static_cast<LONG>(width), static_cast<LONG>(height)};
    HBRUSH background = CreateSolidBrush(RGB(0, 124, 176));
    FillRect(dc, &rect, background);
    DeleteObject(background);
    HFONT font = CreateFontW(-30, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                             DEFAULT_PITCH | FF_DONTCARE, L"NCN01");
    HGDIOBJ previous_font = font ? SelectObject(dc, font) : NULL;
    SetTextColor(dc, RGB(255, 255, 255));
    SetBkMode(dc, TRANSPARENT);
    // Keep source encoding out of this experimental DLL: the normal build
    // environment is CP932, so spell the probe label with UTF-16 escapes.
    static const wchar_t kProbeText[] =
        L"GPU \x4E2D\x6587\x5408\x6210\x63A2\x9488\xFF08GDI \x4ECD\x5728\x5DE5\x4F5C\xFF09";
    TextOutW(dc, 14, 11, kProbeText,
             static_cast<int>(_countof(kProbeText) - 1));
    if (previous_font) SelectObject(dc, previous_font);
    if (font) DeleteObject(font);
    texture->ReleaseDC(dc);
    g_gpu_probe_texture = texture;
    if (InterlockedCompareExchange(&g_gpu_probe_texture_reported, 1, 0) == 0)
        LogLine("GPU bridge: uploaded Chinese D3D7 texture 420x56");
    return true;
}

static void DrawGpuProbe(IDirect3DDevice7* device)
{
    if (!device || !CreateGpuProbeTexture()) return;
    D3DVIEWPORT7 viewport = {};
    if (FAILED(device->GetViewport(&viewport)) || viewport.dwWidth < 32 ||
        viewport.dwHeight < 32) return;

    // NOLF's renderer leaves a large set of fixed-function states live between
    // its own draw batches.  Saving only the four states touched below looked
    // sufficient on paper, but misses texture-stage/fog/cull/alpha states and
    // lets those changes leak into the next scene.  A full D3D7 state block is
    // deliberately used here: this is an observation probe, so preserving the
    // game exactly is more important than the small cost of the marker draw.
    DWORD state_block = 0;
    const HRESULT state_block_result = device->CreateStateBlock(D3DSBT_ALL,
                                                                 &state_block);
    const bool have_state_block = SUCCEEDED(state_block_result) && state_block;
    if (have_state_block) device->CaptureStateBlock(state_block);

    DWORD old_z_enable = TRUE;
    DWORD old_z_write = TRUE;
    DWORD old_alpha = FALSE;
    DWORD old_lighting = TRUE;
    DWORD old_color_op = D3DTOP_MODULATE;
    DWORD old_color_arg1 = D3DTA_TEXTURE;
    DWORD old_color_arg2 = D3DTA_DIFFUSE;
    LPDIRECTDRAWSURFACE7 old_texture = NULL;
    device->GetRenderState(D3DRENDERSTATE_ZENABLE, &old_z_enable);
    device->GetRenderState(D3DRENDERSTATE_ZWRITEENABLE, &old_z_write);
    device->GetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, &old_alpha);
    device->GetRenderState(D3DRENDERSTATE_LIGHTING, &old_lighting);
    device->GetTextureStageState(0, D3DTSS_COLOROP, &old_color_op);
    device->GetTextureStageState(0, D3DTSS_COLORARG1, &old_color_arg1);
    device->GetTextureStageState(0, D3DTSS_COLORARG2, &old_color_arg2);
    device->GetTexture(0, &old_texture);

    device->SetRenderState(D3DRENDERSTATE_ZENABLE, FALSE);
    device->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, FALSE);
    device->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, FALSE);
    device->SetRenderState(D3DRENDERSTATE_LIGHTING, FALSE);
    device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    device->SetTexture(0, g_gpu_probe_texture);

    const float left = static_cast<float>(viewport.dwX + 24);
    const float top = static_cast<float>(viewport.dwY + 22);
    const float right = left + 420.0f;
    const float bottom = top + 56.0f;
    D3DTLVERTEX vertices[4] = {};
    vertices[0] = { left,  top,    0.0f, 1.0f, 0xFFFFFFFF, 0, 0.0f, 0.0f };
    vertices[1] = { right, top,    0.0f, 1.0f, 0xFFFFFFFF, 0, 1.0f, 0.0f };
    vertices[2] = { left,  bottom, 0.0f, 1.0f, 0xFFFFFFFF, 0, 0.0f, 1.0f };
    vertices[3] = { right, bottom, 0.0f, 1.0f, 0xFFFFFFFF, 0, 1.0f, 1.0f };
    const HRESULT drawn = device->DrawPrimitive(
        D3DPT_TRIANGLESTRIP, D3DFVF_TLVERTEX, vertices, 4, 0);

    if (have_state_block) {
        device->ApplyStateBlock(state_block);
        device->DeleteStateBlock(state_block);
    } else {
        // Conservative fallback for a driver that declines an ALL-state block.
        device->SetTexture(0, old_texture);
        device->SetTextureStageState(0, D3DTSS_COLOROP, old_color_op);
        device->SetTextureStageState(0, D3DTSS_COLORARG1, old_color_arg1);
        device->SetTextureStageState(0, D3DTSS_COLORARG2, old_color_arg2);
        device->SetRenderState(D3DRENDERSTATE_ZENABLE, old_z_enable);
        device->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, old_z_write);
        device->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, old_alpha);
        device->SetRenderState(D3DRENDERSTATE_LIGHTING, old_lighting);
    }
    if (old_texture) old_texture->Release();
    if (SUCCEEDED(drawn) &&
        InterlockedCompareExchange(&g_gpu_probe_draw_reported, 1, 0) == 0) {
        LogLine("GPU bridge: DrawPrimitive Chinese probe succeeded");
    }
}

static HRESULT WINAPI HookD3D7EndScene(IDirect3DDevice7* device)
{
    // IMPORTANT: NOLF's legacy d3d.ren path becomes corrupt merely when a
    // foreign DrawPrimitive is inserted at this point, even after an ALL-state
    // restore.  Keep the hook as a discovery-only observation point for now;
    // this confirms lifecycle/device recreation without changing a render
    // state, texture, target, or draw call in the game.
    if (device && InterlockedCompareExchange(&g_gpu_probe_draw_reported, 1, 0) == 0)
        LogLine("GPU bridge: EndScene reached (drawing intentionally disabled)");
    return g_d3d7_end_scene ? g_d3d7_end_scene(device) : D3D_OK;
}

static HRESULT WINAPI HookD3D7CreateDevice(IDirect3D7* d3d, REFCLSID class_id,
                                            LPDIRECTDRAWSURFACE7 target,
                                            LPDIRECT3DDEVICE7* output)
{
    const HRESULT result = g_d3d7_create_device
        ? g_d3d7_create_device(d3d, class_id, target, output) : E_FAIL;
    if (SUCCEEDED(result) && output && *output) {
        if (PatchComVtableSlot(*output, 6,
                reinterpret_cast<void*>(&HookD3D7EndScene),
                reinterpret_cast<void**>(&g_d3d7_end_scene))) {
            LogLine("GPU bridge: installed IDirect3DDevice7 EndScene hook");
        }
    }
    return result;
}

static HRESULT WINAPI HookDdrawQueryInterface(IUnknown* unknown, REFIID iid,
                                               LPVOID* output)
{
    const HRESULT result = g_ddraw_query_interface
        ? g_ddraw_query_interface(unknown, iid, output) : E_NOINTERFACE;
    if (SUCCEEDED(result) && output && *output && IsEqualIID(iid, IID_IDirect3D7)) {
        if (PatchComVtableSlot(*output, 4,
                reinterpret_cast<void*>(&HookD3D7CreateDevice),
                reinterpret_cast<void**>(&g_d3d7_create_device))) {
            LogLine("GPU bridge: installed IDirect3D7 CreateDevice hook");
        }
    }
    return result;
}

static HRESULT WINAPI HookDirectDrawCreateEx(GUID* guid, LPVOID* output,
                                             REFIID iid, IUnknown* outer)
{
    const HRESULT result = g_direct_draw_create_ex
        ? g_direct_draw_create_ex(guid, output, iid, outer) : E_FAIL;
    if (SUCCEEDED(result) && output && *output && IsEqualIID(iid, IID_IDirectDraw7)) {
        LPDIRECTDRAW7 ddraw = static_cast<LPDIRECTDRAW7>(*output);
        if (!g_gpu_probe_ddraw) {
            ddraw->AddRef();
            g_gpu_probe_ddraw = ddraw;
        }
        if (PatchComVtableSlot(ddraw, 0,
                reinterpret_cast<void*>(&HookDdrawQueryInterface),
                reinterpret_cast<void**>(&g_ddraw_query_interface))) {
            LogLine("GPU bridge: installed IDirectDraw7 QueryInterface hook");
        }
    }
    return result;
}

static void PatchGpuBridgeModule(HMODULE module)
{
    PatchModuleImport(module, "ddraw.dll", "DirectDrawCreateEx",
                      reinterpret_cast<void*>(&HookDirectDrawCreateEx),
                      reinterpret_cast<void**>(&g_direct_draw_create_ex));
}

static void InstallGpuBridgeHooks()
{
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0);
    if (snapshot != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W entry = {};
        entry.dwSize = sizeof(entry);
        if (Module32FirstW(snapshot, &entry)) {
            do {
                PatchGpuBridgeModule(entry.hModule);
            } while (Module32NextW(snapshot, &entry));
        }
        CloseHandle(snapshot);
    }
    if (InterlockedCompareExchange(&g_gpu_probe_iat_reported, 1, 0) == 0)
        LogLine("GPU bridge: DirectDrawCreateEx IAT scan armed");
}

static DWORD WINAPI GpuBridgeInstallerThread(void*)
{
    // d3d.ren loads after CSHELL on some boot paths. Re-scan briefly so the
    // DirectDraw import is patched regardless of that race, then stop.
    for (int attempt = 0; attempt < 160; ++attempt) {
        InstallGpuBridgeHooks();
        Sleep(125);
    }
    return 0;
}

static void StartGpuBridgeProbe()
{
    if (InterlockedCompareExchange(&g_gpu_probe_worker_started, 1, 0) != 0)
        return;
    HANDLE thread = CreateThread(NULL, 0, GpuBridgeInstallerThread, NULL, 0, NULL);
    if (thread) CloseHandle(thread);
    LogLine("GPU bridge: phase-1 probe worker started");
}
#endif  // NOLF_GPU_BRIDGE_EXPERIMENT


static void AddElapsedMicroseconds(volatile LONG* destination,
                                   const LARGE_INTEGER& start)
{
    if (!destination) return;
    LARGE_INTEGER end = {0};
    LARGE_INTEGER frequency = {0};
    if (!QueryPerformanceCounter(&end) ||
        !QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0) {
        return;
    }
    const LONGLONG ticks = end.QuadPart - start.QuadPart;
    const LONGLONG microseconds = ticks > 0
        ? (ticks * 1000000LL) / frequency.QuadPart : 0;
    InterlockedExchangeAdd(destination, static_cast<LONG>(microseconds));
}


class ScopedMicrosecondTimer
{
public:
    explicit ScopedMicrosecondTimer(volatile LONG* destination)
        : m_destination(destination)
    {
        m_start.QuadPart = 0;
        QueryPerformanceCounter(&m_start);
    }

    ~ScopedMicrosecondTimer()
    {
        if (m_start.QuadPart)
            AddElapsedMicroseconds(m_destination, m_start);
    }

private:
    volatile LONG* m_destination;
    LARGE_INTEGER m_start;
};


static void LogLine(const char* text)
{
#if !defined(NOLF_DIAGNOSTIC_LOGGING)
    // Release builds must not create runtime diagnostic files beside a user's
    // game installation.  Define NOLF_DIAGNOSTIC_LOGGING only for a dedicated
    // troubleshooting build.
    (void)text;
    return;
#else
    wchar_t exe_path[MAX_PATH] = {0};
    if (!GetModuleFileNameW(NULL, exe_path, MAX_PATH)) return;
    wchar_t* slash = wcsrchr(exe_path, L'\\');
    if (!slash) return;
    *slash = L'\0';

    wchar_t log_path[MAX_PATH] = {0};
    _snwprintf_s(log_path, MAX_PATH, _TRUNCATE,
                 L"%s\\NOLF_CN\\proxy_smoke.log", exe_path);
    HANDLE file = CreateFileW(log_path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL,
                              OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(file, text, (DWORD)strlen(text), &written, NULL);
    WriteFile(file, "\r\n", 2, &written, NULL);
    CloseHandle(file);
#endif
}


static void BytesToHex(const char* text, int count, char* output, size_t output_size)
{
    if (!output || output_size == 0) return;
    output[0] = '\0';
    if (!text || count <= 0) return;

    const int limit = count < 48 ? count : 48;
    size_t used = 0;
    for (int index = 0; index < limit; ++index) {
        const unsigned char value = static_cast<unsigned char>(text[index]);
        const int written = _snprintf_s(output + used, output_size - used, _TRUNCATE,
                                        "%s%02X", index ? " " : "", value);
        if (written < 0) break;
        used += static_cast<size_t>(written);
        if (used >= output_size) break;
    }
}


static void LogGdiTextCall(const char* operation, HDC dc, int x, int y,
                           const char* text, int count, const SIZE* measured)
{
    if (InterlockedIncrement(&g_probe_line_count) > kProbeLineLimit) return;

    char face[LF_FACESIZE] = {0};
    GetTextFaceA(dc, LF_FACESIZE, face);

    bool has_high_byte = false;
    for (int index = 0; text && index < count; ++index) {
        if (static_cast<unsigned char>(text[index]) >= 0x80) {
            has_high_byte = true;
            break;
        }
    }
    if (!has_high_byte && _stricmp(face, "NCN01") != 0) return;

    char bytes[3 * 48 + 1] = {0};
    BytesToHex(text, count, bytes, sizeof(bytes));

    char line[512] = {0};
    if (measured) {
        _snprintf_s(line, sizeof(line), _TRUNCATE,
                    "GDI %s face=%s count=%d size=%ldx%ld bytes=[%s]",
                    operation, face, count,
                    static_cast<long>(measured->cx),
                    static_cast<long>(measured->cy), bytes);
    } else {
        _snprintf_s(line, sizeof(line), _TRUNCATE,
                    "GDI %s face=%s count=%d xy=%d,%d bytes=[%s]",
                    operation, face, count, x, y, bytes);
    }
    LogLine(line);
}


// ---------------------------------------------------------------------------
// Chinese text bridge
//
// NOLF is an ANSI title: its CShell calls CreateFontA / GetTextExtentPoint32A /
// TextOutA / LoadStringA.  The translated strings shipped in NOLF_CN_GDI.REZ are
// UTF-8.  The engine therefore hands us UTF-8 byte runs believing they are ANSI.
// Every hook that receives such a run decodes it with CP_UTF8 and renders /
// measures the wide form ourselves, so no codepage assumptions leak into GDI.
// ---------------------------------------------------------------------------
// The engine stores the string returned from LoadStringA in fixed buffers
// sized for the original short ANSI text.  Variable-length UTF-8 (3 bytes per
// Chinese glyph) overflows those buffers and the engine shears off the final
// byte, corrupting the last glyph.  Instead LoadStringA returns a compact
// printable ASCII token (~0012~); the token maps back to the full wide string,
// which the GDI hooks expand for measuring and drawing.  This exact printable
// form is important: the CShell's CP932-facing paths display binary token bytes
// as garbage.
static const int kUnicodeTokenBytes = 6;

static UINT RegisterUnicodeToken(const std::wstring& wide)
{
    AcquireSRWLockExclusive(&g_unicode_map_lock);
    std::map<std::wstring, UINT>::iterator it = g_unicode_tokens.find(wide);
    UINT token;
    if (it != g_unicode_tokens.end()) {
        token = it->second;
    } else {
        token = g_next_unicode_token++;
        if (g_next_unicode_token > 0xFFFFU) g_next_unicode_token = 1U;
        g_unicode_tokens[wide] = token;
        g_unicode_strings[token] = wide;
    }
    ReleaseSRWLockExclusive(&g_unicode_map_lock);
    return token;
}


static const char* SelectionItemOriginalKey(UINT string_id)
{
	switch (string_id) {
		case 4000: return "Shepherd Arms P38 9mm";
		case 4001: return "Petri .38 Airweight Revolver";
		case 4002: return "AK-47 Assault Rifle";
		case 4003: return "Gordon 9mm SMG";
		case 4004: return "Bacalov Corrector";
		case 4005: return "M79 Grenade Launcher";
		case 4006: return "Sportsman EX Crossbow";
		case 4007: return "Geldmacher SVD";
		case 4008: return "Hampton Carbine";
		case 4009: return "Sunglasses";
		case 4010: return "Braun 9mm Parabellum";
		case 4011: return "Morris Model 14 Speargun";
		case 4012: return "Hampton MPL 9mm SMG";
		case 4013: return "Camera Disabler";
		case 4014: return "Code Breaker";
		case 4015: return "Briefcase";
		case 4016: return "Robot Poodle";
		case 4017: return "Laser Gun";
		case 4018: return "<Holster Weapon>";
		case 4019: return "Belt Buckle";
		case 4020: return "Coin";
		case 4021: return "Barrette";
		case 4022: return "Cigarette Lighter";
		case 4023: return "Impact  Explosive";
		case 4024: return "Proximity Explosive";
		case 4025: return "Timed Explosive";
		case 4026: return "Sleeping Gas";
		case 4027: return "Stun Gas";
		case 4028: return "Acid Gas";
		case 4029: return ".50 caliber machinegun";
		case 4030: return "Helicopter rocket launcher";
		case 4031: return "Body remover";
		default: return NULL;
	}
}


static void RegisterSelectionItemDisplayString(const char* key,
										const wchar_t* wide, int count)
{
	if (!key || !wide || count <= 0) return;
	AcquireSRWLockExclusive(&g_unicode_map_lock);
	g_selection_item_display_strings[key] = std::wstring(wide, count);
	ReleaseSRWLockExclusive(&g_unicode_map_lock);
}


static bool LookupSelectionItemDisplayString(const char* text, int count,
										 std::wstring* wide)
{
	if (!text || count <= 0 || !wide) return false;
	std::string key(text, static_cast<size_t>(count));
	AcquireSRWLockShared(&g_unicode_map_lock);
	std::map<std::string, std::wstring>::const_iterator it =
		g_selection_item_display_strings.find(key);
	const bool found = it != g_selection_item_display_strings.end();
	if (found) *wide = it->second;
	ReleaseSRWLockShared(&g_unicode_map_lock);
	return found;
}

static int EncodeUnicodeToken(UINT token, char* out)   // writes ~FFFF~
{
    _snprintf_s(out, kUnicodeTokenBytes + 1, _TRUNCATE, "~%04X~",
                static_cast<unsigned int>(token & 0xFFFFU));
    return kUnicodeTokenBytes;
}

// Preserve structural controls for widgets that lay out text themselves.  A
// briefing becomes "~0001~\n~0002~" rather than one opaque token, letting the
// original UI create one clipped/drawn row per source line.
static int EncodeLineTokenBridge(const wchar_t* wide, int count,
                                 char* out, int out_capacity)
{
    if (!wide || !out || count <= 0 || out_capacity <= 1) return 0;
    int written = 0;
    int start = 0;
    for (int i = 0; i <= count; ++i) {
        const bool at_end = i == count;
        const bool is_break = !at_end &&
            (wide[i] == L'\r' || wide[i] == L'\n' || wide[i] == 0x2028);
        if (!at_end && !is_break) continue;

        if (i > start) {
            if (written + kUnicodeTokenBytes >= out_capacity) return 0;
            const UINT token = RegisterUnicodeToken(
                std::wstring(wide + start, static_cast<size_t>(i - start)));
            if (!token) return 0;
            written += EncodeUnicodeToken(token, out + written);
        }
        if (at_end) break;

        // Preserve CRLF as a pair; normalize the Unicode line separator to LF.
        if (wide[i] == L'\r' && i + 1 < count && wide[i + 1] == L'\n') {
            if (written + 2 >= out_capacity) return 0;
            out[written++] = '\r';
            out[written++] = '\n';
            ++i;
        } else {
            if (written + 1 >= out_capacity) return 0;
            out[written++] = wide[i] == 0x2028 ? '\n'
                                                 : static_cast<char>(wide[i]);
        }
        start = i + 1;
    }
    out[written] = '\0';
    return written;
}

// NOLF expands placeholders such as "%1!s!" after LoadStringA returns.  Its
// formatter is ANSI-only, so passing the full Chinese template as UTF-8
// corrupts bytes around substituted values.  Keep formatter syntax literal,
// and compact-tokenize Chinese literal runs around it.
static bool FindNolfFormatMarker(const wchar_t* wide, int count, int start,
                                 int* marker_length)
{
    if (!wide || !marker_length || start < 0 || start >= count ||
        wide[start] != L'%') return false;
    int pos = start + 1;
    const int digits_start = pos;
    while (pos < count && wide[pos] >= L'0' && wide[pos] <= L'9') ++pos;
    if (pos == digits_start || pos + 2 >= count || wide[pos] != L'!' ||
        wide[pos + 2] != L'!') return false;
    *marker_length = pos + 3 - start;
    return true;
}


static bool AppendTokenizedLiteral(const wchar_t* wide, int count,
                                   char* out, int out_capacity, int* written)
{
    if (!wide || count < 0 || !out || !written) return false;
    int start = 0;
    for (int i = 0; i <= count; ++i) {
        const bool at_end = i == count;
        const bool is_break = !at_end &&
            (wide[i] == L'\r' || wide[i] == L'\n' || wide[i] == 0x2028);
        if (!at_end && !is_break) continue;
        if (i > start) {
            if (*written + kUnicodeTokenBytes >= out_capacity) return false;
            const UINT token = RegisterUnicodeToken(
                std::wstring(wide + start, static_cast<size_t>(i - start)));
            if (!token) return false;
            *written += EncodeUnicodeToken(token, out + *written);
        }
        if (at_end) break;
        if (wide[i] == L'\r' && i + 1 < count && wide[i + 1] == L'\n') {
            if (*written + 2 >= out_capacity) return false;
            out[(*written)++] = '\r';
            out[(*written)++] = '\n';
            ++i;
        } else {
            if (*written + 1 >= out_capacity) return false;
            out[(*written)++] = wide[i] == 0x2028 ? '\n'
                                                    : static_cast<char>(wide[i]);
        }
        start = i + 1;
    }
    out[*written] = '\0';
    return true;
}


static int EncodeFormatTokenBridge(const wchar_t* wide, int count,
                                   char* out, int out_capacity)
{
    if (!wide || !out || count <= 0 || out_capacity <= 1) return 0;
    int written = 0;
    int literal_start = 0;
    int i = 0;
    while (i < count) {
        int marker_length = 0;
        if (!FindNolfFormatMarker(wide, count, i, &marker_length)) {
            ++i;
            continue;
        }
        if (!AppendTokenizedLiteral(wide + literal_start, i - literal_start,
                                    out, out_capacity, &written)) return 0;
        if (written + marker_length >= out_capacity) return 0;
        for (int j = 0; j < marker_length; ++j)
            out[written++] = static_cast<char>(wide[i + j]);
        out[written] = '\0';
        i += marker_length;
        literal_start = i;
    }
    if (!AppendTokenizedLiteral(wide + literal_start, count - literal_start,
                                out, out_capacity, &written)) return 0;
    return written;
}


static bool LookupUnicodeToken(UINT token, std::wstring& out)
{
    bool found = false;
    AcquireSRWLockShared(&g_unicode_map_lock);
    std::map<UINT, std::wstring>::iterator it = g_unicode_strings.find(token);
    if (it != g_unicode_strings.end()) { out = it->second; found = true; }
    ReleaseSRWLockShared(&g_unicode_map_lock);
    return found;
}

static void AppendUtf8Run(std::wstring& result, const std::string& run)
{
    if (run.empty()) return;
    int needed = MultiByteToWideChar(CP_UTF8, 0, run.data(),
                                     static_cast<int>(run.size()), NULL, 0);
    UINT cp = CP_UTF8;
    if (needed <= 0) {
        cp = CP_ACP;
        needed = MultiByteToWideChar(CP_ACP, 0, run.data(),
                                     static_cast<int>(run.size()), NULL, 0);
    }
    if (needed <= 0) return;
    const size_t base = result.size();
    result.resize(base + static_cast<size_t>(needed));
    MultiByteToWideChar(cp, 0, run.data(), static_cast<int>(run.size()),
                        &result[base], needed);
}

static int HexValue(unsigned char value)
{
    if (value >= '0' && value <= '9') return value - '0';
    if (value >= 'A' && value <= 'F') return value - 'A' + 10;
    if (value >= 'a' && value <= 'f') return value - 'a' + 10;
    return -1;
}

static bool DecodeUnicodeTokenAt(const char* text, int count, int i,
                                 UINT* out_token)
{
    if (!text || !out_token || i < 0 || i + kUnicodeTokenBytes > count ||
        text[i] != '~' || text[i + 5] != '~') return false;
    UINT token = 0;
    for (int digit = 1; digit <= 4; ++digit) {
        const int value = HexValue(static_cast<unsigned char>(text[i + digit]));
        if (value < 0) return false;
        token = (token << 4) | static_cast<UINT>(value);
    }
    *out_token = token;
    return true;
}

static std::wstring DecodeEngineText(const char* text, int count)
{
    if (!text || count <= 0) return std::wstring();
	#if NOLF_PROXY_PRESERVE_SELECTION_ITEM_KEYS
	std::wstring selection_item_display;
	if (LookupSelectionItemDisplayString(text, count, &selection_item_display)) {
		return selection_item_display;
	}
	#endif
    std::wstring result;
    std::string run;
    int i = 0;
    while (i < count) {
        UINT token = 0;
        if (DecodeUnicodeTokenAt(text, count, i, &token)) {
            AppendUtf8Run(result, run);
            run.clear();
            std::wstring wide;
            if (LookupUnicodeToken(token, wide)) result += wide;
            else run.append(text + i, kUnicodeTokenBytes);
            i += kUnicodeTokenBytes;
        } else {
            run.push_back(text[i]);
            ++i;
        }
    }
    AppendUtf8Run(result, run);
    return result;
}


static std::wstring BuildTextBitmapCacheKey(const LOGFONTW& font,
                                            const wchar_t* text, int count)
{
    std::wstring key;
    key.reserve(static_cast<size_t>(count) + 32);
    wchar_t header[96] = {0};
    _snwprintf_s(header, _countof(header), _TRUNCATE,
                 L"%d|%d|%d|%d|%s\x1f",
                 font.lfHeight, font.lfWidth, font.lfWeight,
                 font.lfItalic ? 1 : 0, font.lfFaceName);
    key.append(header);
    key.append(text, static_cast<size_t>(count));
    return key;
}


static void ReleaseCachedBitmapResources(CachedTextBitmap& bitmap)
{
	if (bitmap.cached_dc) {
		DeleteDC(bitmap.cached_dc);
		bitmap.cached_dc = NULL;
	}
	if (bitmap.cached_dib) {
		DeleteObject(bitmap.cached_dib);
		bitmap.cached_dib = NULL;
	}
	bitmap.cached_dib_pixels = NULL;
	bitmap.cached_foreground = CLR_INVALID;
	bitmap.cached_background = CLR_INVALID;
	bitmap.cached_background_mode = -1;
}


static void TrimTextBitmapCache()
{
	// Evict oldest-ish entries when either the coverage-byte budget or the
	// entry count is exceeded.  std::map has no LRU ordering, so we simply drop
	// from begin(); menu text churns fast enough that this stays cheap.
	while ((g_text_bitmap_cache_bytes > kTextBitmapCacheLimit ||
	        g_text_bitmap_cache.size() > kTextBitmapCacheEntryLimit) &&
	       !g_text_bitmap_cache.empty()) {
		std::map<std::wstring, CachedTextBitmap>::iterator victim =
			g_text_bitmap_cache.begin();
		g_text_bitmap_cache_bytes -= victim->second.coverage.size();
		ReleaseCachedBitmapResources(victim->second);
		g_text_bitmap_cache.erase(victim);
	}
}


static void StoreTextBitmap(const std::wstring& key, int width, int height,
                            const std::vector<unsigned char>& coverage)
{
	if (width <= 0 || height <= 0) return;
	AcquireSRWLockExclusive(&g_text_bitmap_cache_lock);
	CachedTextBitmap& entry = g_text_bitmap_cache[key];
	ReleaseCachedBitmapResources(entry);
	if (!entry.coverage.empty())
		g_text_bitmap_cache_bytes -= entry.coverage.size();
	entry.width = width;
	entry.height = height;
	entry.coverage = coverage;
	entry.cached_pixels.clear();
	g_text_bitmap_cache_bytes += entry.coverage.size();
	TrimTextBitmapCache();
	ReleaseSRWLockExclusive(&g_text_bitmap_cache_lock);
	if (InterlockedIncrement(&g_text_bitmap_cache_store_reported) == 1)
		LogLine("GDI text bitmap cache first store");
}


// Resolve AlphaBlend at runtime so the proxy keeps the same import set on
// legacy installations.  Windows 10/11 provide it through msimg32.dll.
typedef BOOL (WINAPI *AlphaBlendFn)(HDC, int, int, int, int, HDC, int, int,
                                    int, int, BLENDFUNCTION);

static AlphaBlendFn GetAlphaBlendFn()
{
	static volatile LONG initialized = 0;
	static AlphaBlendFn alpha_blend = NULL;
	if (InterlockedCompareExchange(&initialized, 1, 0) == 0) {
		HMODULE module = LoadLibraryA("msimg32.dll");
		if (module) {
			alpha_blend = reinterpret_cast<AlphaBlendFn>(
				GetProcAddress(module, "AlphaBlend"));
		}
		InterlockedExchange(&initialized, 2);
	} else {
		while (InterlockedCompareExchange(&initialized, 2, 2) != 2) Sleep(0);
	}
	return alpha_blend;
}


// Rebuild the 32-bit BGRA DIB for an entry from its coverage mask.  A
// transparent destination must preserve the pixels already in its offscreen
// menu canvas, so it gets a premultiplied-alpha source; only opaque text gets
// a background-composited SRCCOPY bitmap.
static bool RefreshCachedBitmapPixels(CachedTextBitmap& bitmap,
                                      COLORREF foreground, COLORREF background,
                                      int background_mode)
{
	const int width = bitmap.width;
	const int height = bitmap.height;
	if (width <= 0 || height <= 0) return false;

	if (!bitmap.cached_dc || !bitmap.cached_dib) {
		BITMAPINFO info = {0};
		info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		info.bmiHeader.biWidth = width;
		info.bmiHeader.biHeight = -height;   // top-down
		info.bmiHeader.biPlanes = 1;
		info.bmiHeader.biBitCount = 32;
		info.bmiHeader.biCompression = BI_RGB;
		HDC dc = CreateCompatibleDC(NULL);
		if (!dc) return false;
		void* pixels = NULL;
		HBITMAP dib = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, NULL, 0);
		if (!dib || !pixels) {
			if (dib) DeleteObject(dib);
			DeleteDC(dc);
			return false;
		}
		SelectObject(dc, dib);
		bitmap.cached_dc = dc;
		bitmap.cached_dib = dib;
		bitmap.cached_dib_pixels = pixels;
		bitmap.cached_pixels.assign(
			static_cast<size_t>(width) * static_cast<size_t>(height) * 4U, 0);
		bitmap.cached_foreground = CLR_INVALID;
	}

	if (bitmap.cached_foreground == foreground &&
	    bitmap.cached_background == background &&
	    bitmap.cached_background_mode == background_mode) {
		return true;   // already prepared for these colours and mode
	}

	const unsigned int fg_r = GetRValue(foreground);
	const unsigned int fg_g = GetGValue(foreground);
	const unsigned int fg_b = GetBValue(foreground);
	const unsigned int bg_r = GetRValue(background);
	const unsigned int bg_g = GetGValue(background);
	const unsigned int bg_b = GetBValue(background);
	const bool transparent = background_mode == TRANSPARENT;

	const size_t pixel_count =
		static_cast<size_t>(width) * static_cast<size_t>(height);
	for (size_t index = 0; index < pixel_count; ++index) {
		const unsigned int alpha = bitmap.coverage[index];
		const unsigned int inverse = 255U - alpha;
		if (transparent) {
			// AlphaBlend expects premultiplied BGRA when AC_SRC_ALPHA is set.
			bitmap.cached_pixels[index * 4U + 0] = static_cast<unsigned char>(
				(fg_b * alpha + 127U) / 255U);
			bitmap.cached_pixels[index * 4U + 1] = static_cast<unsigned char>(
				(fg_g * alpha + 127U) / 255U);
			bitmap.cached_pixels[index * 4U + 2] = static_cast<unsigned char>(
				(fg_r * alpha + 127U) / 255U);
			bitmap.cached_pixels[index * 4U + 3] = static_cast<unsigned char>(alpha);
		} else {
			bitmap.cached_pixels[index * 4U + 0] = static_cast<unsigned char>(
				(bg_b * inverse + fg_b * alpha + 127U) / 255U);
			bitmap.cached_pixels[index * 4U + 1] = static_cast<unsigned char>(
				(bg_g * inverse + fg_g * alpha + 127U) / 255U);
			bitmap.cached_pixels[index * 4U + 2] = static_cast<unsigned char>(
				(bg_r * inverse + fg_r * alpha + 127U) / 255U);
			bitmap.cached_pixels[index * 4U + 3] = 0;
		}
	}
	memcpy(bitmap.cached_dib_pixels, bitmap.cached_pixels.data(),
	       bitmap.cached_pixels.size());
	bitmap.cached_foreground = foreground;
	bitmap.cached_background = background;
	bitmap.cached_background_mode = background_mode;
	return true;
}


static bool TryCopyCachedTextBitmap(HDC destination, int x, int y,
                                    const std::wstring& key,
                                    COLORREF foreground, COLORREF background,
                                    int background_mode)
{
	bool copied = false;
	AcquireSRWLockExclusive(&g_text_bitmap_cache_lock);
	std::map<std::wstring, CachedTextBitmap>::iterator it =
		g_text_bitmap_cache.find(key);
	if (it != g_text_bitmap_cache.end() && !it->second.coverage.empty()) {
		CachedTextBitmap& bitmap = it->second;
		if (RefreshCachedBitmapPixels(bitmap, foreground, background,
		                              background_mode)) {
			if (background_mode == TRANSPARENT) {
				AlphaBlendFn alpha_blend = GetAlphaBlendFn();
				if (alpha_blend) {
					BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
					copied = alpha_blend(destination, x, y, bitmap.width, bitmap.height,
						bitmap.cached_dc, 0, 0, bitmap.width, bitmap.height, blend) != FALSE;
				}
			} else {
				copied = BitBlt(destination, x, y, bitmap.width, bitmap.height,
					bitmap.cached_dc, 0, 0, SRCCOPY) != FALSE;
			}
		}
	}
	ReleaseSRWLockExclusive(&g_text_bitmap_cache_lock);
	if (copied) {
		InterlockedIncrement(&g_text_bitmap_cache_hits);
		if (InterlockedIncrement(&g_text_bitmap_cache_hit_reported) == 1)
			LogLine("GDI text bitmap cache first hit");
	}
	return copied;
}


static void MaybeLogTextCacheStats()
{
	const LONG draws = InterlockedIncrement(&g_text_bitmap_draw_calls);
	if ((draws % 4096) != 0) return;
	char line[256] = {0};
	_snprintf_s(line, sizeof(line), _TRUNCATE,
		"GDI cache stats draws=%ld hits=%ld misses=%ld cached_us=%ld gen_us=%ld entries=%zu",
		draws, g_text_bitmap_cache_hits, g_text_bitmap_cache_misses,
		g_cached_draw_microseconds, g_generated_draw_microseconds,
		g_text_bitmap_cache.size());
	LogLine(line);
}


static BOOL DrawSupersampledText(HDC destination, int x, int y,
                                 const wchar_t* text, int count)
{
    if (!destination || !text || count < 0) return FALSE;

    HFONT original_font = static_cast<HFONT>(GetCurrentObject(destination, OBJ_FONT));
    LOGFONTW font = {0};
    if (!original_font || GetObjectW(original_font, sizeof(font), &font) != sizeof(font)) {
        return FALSE;
    }
    const COLORREF foreground = GetTextColor(destination);
    const COLORREF background = GetBkColor(destination);
    const int background_mode = GetBkMode(destination);
#if NOLF_PROXY_DIRECT_CANDIDATE_TEXT
	if (IsSelectionCandidateText(text)) {
		// The selection menu consumes this 16-bit DIB as texture data, rather
		// than letting GDI composite it later.  Render directly into its native
		// format so no 32-bit cache/DIB conversion can change its key pixels.
		LOGFONTW direct_font = font;
		direct_font.lfWeight = FW_NORMAL;
		direct_font.lfQuality = NONANTIALIASED_QUALITY;
		lstrcpynW(direct_font.lfFaceName, L"NCN01", LF_FACESIZE);
		HFONT direct_handle = CreateFontIndirectW(&direct_font);
		if (!direct_handle) return FALSE;
		HGDIOBJ old_direct_font = SelectObject(destination, direct_handle);
		const BOOL direct_drawn = TextOutW(destination, x, y, text, count);
		SelectObject(destination, old_direct_font);
		DeleteObject(direct_handle);
		return direct_drawn;
	}
#endif
    const std::wstring cache_key = BuildTextBitmapCacheKey(font, text, count);
    MaybeLogTextCacheStats();
    LARGE_INTEGER cached_draw_start = {0};
    QueryPerformanceCounter(&cached_draw_start);
    if (TryCopyCachedTextBitmap(destination, x, y, cache_key,
                                foreground, background, background_mode)) {
        AddElapsedMicroseconds(&g_cached_draw_microseconds, cached_draw_start);
        InterlockedIncrement(&g_cached_draw_count);
        return TRUE;
    }
    InterlockedIncrement(&g_text_bitmap_cache_misses);
	InterlockedIncrement(&g_generated_draw_count);
	ScopedMicrosecondTimer generated_draw_timer(&g_generated_draw_microseconds);

	// Measuring an outline through GDI is relatively expensive and used to run
	// before every cache lookup.  Only a genuinely new font/text pair needs it.
	SIZE low_size = {0, 0};
	if (!GetTextExtentPoint32W(destination, text, count, &low_size)) return FALSE;
	if (low_size.cx <= 0 || low_size.cy <= 0) return TRUE;
	const int bitmap_width = low_size.cx + kTextBitmapRightPadding;

	// A 68-pixel subtitle font is used even by the 1080p renderer.  The old
	// 56-pixel cutoff therefore reduced ordinary cinematic captions to 2x,
	// where grid fitting quantized individual CJK strokes differently and made
	// one sentence look as if it mixed font weights.  Keep 4x coverage through
	// the normal subtitle/UI range; use 2x only for genuinely very-large 4K
	// fonts, where the temporary DIB cost becomes material.
	const int scale = abs(font.lfHeight) >= 96 ? 2 : 4;
	if (scale == 2 && InterlockedCompareExchange(
			&g_adaptive_supersample_reported, 1, 0) == 0) {
		LogLine("GDI adaptive supersample2x active for font height >= 56");
	}
	const int high_width = bitmap_width * scale;
	const int high_height = low_size.cy * scale;
	if (high_width <= 0 || high_height <= 0 ||
		high_width > 8192 || high_height > 2048) {
		return FALSE;
	}

    font.lfHeight *= scale;
    font.lfWidth *= scale;
    if (NOLF_PROXY_FORCE_REGULAR_CJK) {
        font.lfWeight = FW_NORMAL;
        // Some UI paths bypass CreateFontA, leaving the selected font as a
        // legacy bold face.  Choose the bundled regular family here instead
        // of relying on GDI fallback/weight matching at draw time.
        lstrcpynW(font.lfFaceName, L"NCN01", LF_FACESIZE);
    }
    // Deliberately generate coverage ourselves.  The box filter remains
    // deterministic even when the legacy destination HDC disables smoothing.
    font.lfQuality = NONANTIALIASED_QUALITY;
    HFONT high_font = CreateFontIndirectW(&font);
    if (!high_font) return FALSE;

    BITMAPINFO high_info = {0};
    high_info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    high_info.bmiHeader.biWidth = high_width;
    high_info.bmiHeader.biHeight = -high_height;
    high_info.bmiHeader.biPlanes = 1;
    high_info.bmiHeader.biBitCount = 32;
    high_info.bmiHeader.biCompression = BI_RGB;

    void* high_pixels_raw = NULL;
    HDC high_dc = CreateCompatibleDC(destination);
    HBITMAP high_bitmap = high_dc
        ? CreateDIBSection(high_dc, &high_info, DIB_RGB_COLORS,
                           &high_pixels_raw, NULL, 0)
        : NULL;
    if (!high_dc || !high_bitmap || !high_pixels_raw) {
        if (high_bitmap) DeleteObject(high_bitmap);
        if (high_dc) DeleteDC(high_dc);
        DeleteObject(high_font);
        return FALSE;
    }

    HGDIOBJ old_bitmap = SelectObject(high_dc, high_bitmap);
    HGDIOBJ old_font = SelectObject(high_dc, high_font);
    // Generate an immutable black-to-white coverage mask.  Current menu
    // colors are applied only when copying the cached result.
    SetTextColor(high_dc, RGB(255, 255, 255));
    SetBkColor(high_dc, RGB(0, 0, 0));
    SetBkMode(high_dc, OPAQUE);

    unsigned char* high_pixels = static_cast<unsigned char*>(high_pixels_raw);
    memset(high_pixels, 0,
           static_cast<size_t>(high_width) * high_height * 4U);

    const BOOL drawn = TextOutW(high_dc, 0, 0, text, count);
    GdiFlush();

    std::vector<unsigned char> coverage(
        static_cast<size_t>(bitmap_width) * static_cast<size_t>(low_size.cy));
    int intermediate_pixels = 0;
    for (int low_y = 0; low_y < low_size.cy; ++low_y) {
        for (int low_x = 0; low_x < bitmap_width; ++low_x) {
            unsigned int sum = 0;
            for (int sub_y = 0; sub_y < scale; ++sub_y) {
                const int high_y = low_y * scale + sub_y;
                for (int sub_x = 0; sub_x < scale; ++sub_x) {
                    const int high_x = low_x * scale + sub_x;
                    const unsigned char* source = high_pixels +
                        (static_cast<size_t>(high_y) * high_width + high_x) * 4U;
                    sum += source[0];
                }
            }
            const unsigned int sample_count = static_cast<unsigned int>(scale * scale);
            const unsigned char value = static_cast<unsigned char>(
                (sum + sample_count / 2U) / sample_count);
            coverage[static_cast<size_t>(low_y) * bitmap_width + low_x] = value;
            if (value != 0 && value != 255) ++intermediate_pixels;
        }
    }

    if (drawn) StoreTextBitmap(cache_key, bitmap_width, low_size.cy, coverage);
    const int copied_lines = drawn && TryCopyCachedTextBitmap(
        destination, x, y, cache_key, foreground, background, background_mode)
        ? low_size.cy : 0;

#if NOLF_MENU_TRACE
	if (IsSelectionCandidateText(text)) {
		g_menu_trace_candidate_dc = destination;
		// Fingerprint the surface the label was drawn into so the consumer
		// hooks below can recognise it.  GetObject returning sizeof(DIBSECTION)
		// also tells us the canvas is a DIBSection and hands us its raw bits
		// pointer, which is what a direct memory upload would read.
		{
			HGDIOBJ candidate_bmp = GetCurrentObject(destination, OBJ_BITMAP);
			g_menu_trace_candidate_bitmap = static_cast<HBITMAP>(candidate_bmp);
			DIBSECTION candidate_ds = {0};
			if (candidate_bmp &&
			    GetObject(candidate_bmp, sizeof(candidate_ds), &candidate_ds) ==
			        sizeof(candidate_ds)) {
				g_menu_trace_candidate_bits = candidate_ds.dsBm.bmBits;
			} else {
				g_menu_trace_candidate_bits = NULL;
			}
			char fp[192] = {0};
			_snprintf_s(fp, sizeof(fp), _TRUNCATE,
				"MENU candidate canvas dc=%p bmp=%p bits=%p is_dibsection=%d",
				destination, g_menu_trace_candidate_bitmap,
				g_menu_trace_candidate_bits,
				g_menu_trace_candidate_bits ? 1 : 0);
			LogLine(fp);
			// Decisive check: read the DIBSection memory the engine uploads,
			// AFTER our copy above.  nonzero>0 means our pixels are physically in
			// the upload buffer (so the bug is engine compositing/layout, not
			// pixel delivery); nonzero==0 means the copy never lands here.
			if (g_menu_trace_candidate_bits) {
				GdiFlush();
				const unsigned short* px =
					static_cast<const unsigned short*>(candidate_ds.dsBm.bmBits);
				const int wpx = candidate_ds.dsBm.bmWidth;
				const int hpx = candidate_ds.dsBm.bmHeight < 0
					? -candidate_ds.dsBm.bmHeight : candidate_ds.dsBm.bmHeight;
				const int stride = candidate_ds.dsBm.bmWidthBytes / 2;
				int nonzero = 0;
				unsigned short sample = 0;
				if (px && stride > 0) {
					for (int yy = 0; yy < hpx; ++yy) {
						for (int xx = 0; xx < wpx; ++xx) {
							const unsigned short v = px[yy * stride + xx];
							if (v) { ++nonzero; if (!sample) sample = v; }
						}
					}
				}
				char rb[192] = {0};
				_snprintf_s(rb, sizeof(rb), _TRUNCATE,
					"MENU candidate readback bits=%p %dx%d stride=%d nonzero=%d sample=%04X",
					candidate_ds.dsBm.bmBits, wpx, hpx, stride, nonzero, sample);
				LogLine(rb);
			}
#if NOLF_CANDIDATE_FILL_TEST
			// Visibility test: paint the whole label surface solid magenta,
			// AFTER the readback so the readback still measures the real text.
			// Magenta on screen => the free-control blit reaches the panel.
			if (g_menu_trace_candidate_bits) {
				unsigned short* fillpx =
					static_cast<unsigned short*>(candidate_ds.dsBm.bmBits);
				const int fwpx = candidate_ds.dsBm.bmWidth;
				const int fhpx = candidate_ds.dsBm.bmHeight < 0
					? -candidate_ds.dsBm.bmHeight : candidate_ds.dsBm.bmHeight;
				const int fstride = candidate_ds.dsBm.bmWidthBytes / 2;
				if (fillpx && fstride > 0) {
					for (int yy = 0; yy < fhpx; ++yy)
						for (int xx = 0; xx < fwpx; ++xx)
							fillpx[yy * fstride + xx] = 0xF81F; // magenta RGB565
					GdiFlush();
					LogLine("MENU candidate FILL applied (solid magenta)");
				}
			}
#endif
		}
		char utf8[128] = {0};
		WideCharToMultiByte(CP_UTF8, 0, text, count, utf8,
		                    static_cast<int>(sizeof(utf8) - 1), NULL, NULL);
		BITMAP destination_bitmap = {0};
		HGDIOBJ selected_bitmap = GetCurrentObject(destination, OBJ_BITMAP);
		if (selected_bitmap) GetObject(selected_bitmap, sizeof(destination_bitmap),
		                               &destination_bitmap);
		RECT clip = {0, 0, 0, 0};
		GetClipBox(destination, &clip);
		char line[512] = {0};
		_snprintf_s(line, sizeof(line), _TRUNCATE,
			"MENU candidate text=[%s] xy=%d,%d size=%ldx%ld copied=%d "
			"bk_mode=%d fg=%06lX bg=%06lX bitmap=%ldx%ld@%ubpp "
			"clip=%ld,%ld,%ld,%ld dest=%p",
			utf8, x, y, low_size.cx, low_size.cy, copied_lines,
			background_mode, static_cast<unsigned long>(foreground),
			static_cast<unsigned long>(background), destination_bitmap.bmWidth,
			destination_bitmap.bmHeight,
			static_cast<unsigned int>(destination_bitmap.bmBitsPixel),
			clip.left, clip.top, clip.right, clip.bottom, destination);
		LogLine(line);
	}
#endif

    if (InterlockedIncrement(&g_probe_line_count) <= kProbeLineLimit) {
        BITMAP destination_bitmap = {0};
        HGDIOBJ selected_bitmap = GetCurrentObject(destination, OBJ_BITMAP);
        if (selected_bitmap) GetObject(selected_bitmap, sizeof(destination_bitmap),
                                       &destination_bitmap);
        char line[512] = {0};
        _snprintf_s(line, sizeof(line), _TRUNCATE,
                    "GDI supersample%dx size=%ldx%ld high=%dx%d shades=%d copied=%d dest_bpp=%u bk_mode=%d fg=%06lX bg=%06lX",
                    scale, low_size.cx, low_size.cy, high_width, high_height,
                    intermediate_pixels, copied_lines,
                    static_cast<unsigned int>(destination_bitmap.bmBitsPixel),
                    background_mode, static_cast<unsigned long>(foreground),
                    static_cast<unsigned long>(background));
        LogLine(line);
#if NOLF_MENU_TRACE
        // Baseline readback on the first working (non-candidate) labels so the
        // candidate readback above has something to compare against.
        {
            DIBSECTION base_ds = {0};
            if (selected_bitmap &&
                GetObject(selected_bitmap, sizeof(base_ds), &base_ds) ==
                    sizeof(base_ds) && base_ds.dsBm.bmBits) {
                GdiFlush();
                const unsigned short* px =
                    static_cast<const unsigned short*>(base_ds.dsBm.bmBits);
                const int wpx = base_ds.dsBm.bmWidth;
                const int hpx = base_ds.dsBm.bmHeight < 0
                    ? -base_ds.dsBm.bmHeight : base_ds.dsBm.bmHeight;
                const int stride = base_ds.dsBm.bmWidthBytes / 2;
                int nonzero = 0;
                unsigned short sample = 0;
                if (px && stride > 0) {
                    for (int yy = 0; yy < hpx; ++yy)
                        for (int xx = 0; xx < wpx; ++xx) {
                            const unsigned short v = px[yy * stride + xx];
                            if (v) { ++nonzero; if (!sample) sample = v; }
                        }
                }
                char rb[192] = {0};
                _snprintf_s(rb, sizeof(rb), _TRUNCATE,
                    "MENU baseline readback bits=%p %dx%d stride=%d nonzero=%d sample=%04X",
                    base_ds.dsBm.bmBits, wpx, hpx, stride, nonzero, sample);
                LogLine(rb);
            }
        }
#endif
    }

    SelectObject(high_dc, old_font);
    SelectObject(high_dc, old_bitmap);
    DeleteObject(high_bitmap);
    DeleteDC(high_dc);
    DeleteObject(high_font);
    return drawn && copied_lines == low_size.cy;
}


// A token represents a complete Unicode resource string.  That means the
// engine no longer sees its embedded CR/LF characters and cannot split the
// resource before reaching TextOutA.  TextOutW treats those controls as normal
// glyph input, so restore the original line semantics here.
static bool ContainsLineBreak(const std::wstring& text)
{
    return text.find(L'\r') != std::wstring::npos ||
           text.find(L'\n') != std::wstring::npos ||
           text.find(static_cast<wchar_t>(0x2028)) != std::wstring::npos;
}

static int ProxyLineHeight(HDC dc)
{
    TEXTMETRICW metrics = {0};
    if (GetTextMetricsW(dc, &metrics) && metrics.tmHeight > 0) {
        return metrics.tmHeight;
    }
    SIZE sample = {0, 0};
    return GetTextExtentPoint32W(dc, L"Ag", 2, &sample) && sample.cy > 0
        ? sample.cy : 1;
}

// LithTech asks GetTextExtentPoint32A for the width of a confirmation prompt
// and then derives the whole panel from that result.  Chinese text can be much
// wider than the original Latin sentence, which used to turn one long prompt
// into an oversized modal.  Wrap only long logical paragraphs and use the
// exact same generated lines for measuring and rendering.  The hardware
// cursor confirmation is 37 CJK characters, so its old 40-character cutoff
// bypassed this protection even though it is the same kind of modal prompt.
static const size_t kProxyAutoWrapMinimumChars = 36U;
static const int kProxyAutoWrapMinimumWidth = 520;
// A fixed narrow measurement makes the 37-character hardware-cursor prompt
// actually produce two rows instead of retaining its oversized one-line box.
static const int kProxyAutoWrapMaximumWidth = 520;

static bool ProxyHasSingleLineClip(HDC dc, int line_height)
{
    RECT clip = {0, 0, 0, 0};
    const int region = GetClipBox(dc, &clip);
    const int clip_height = clip.bottom - clip.top;
    return region != ERROR && clip_height > 0 &&
           clip_height < line_height * 2;
}

static bool ProxyIsQuestionPrompt(const std::wstring& wide)
{
    for (size_t index = wide.size(); index > 0; --index) {
        const wchar_t ch = wide[index - 1];
        if (ch == L'\r' || ch == L'\n' || ch == static_cast<wchar_t>(0x2028) ||
            ch == L' ' || ch == L'\t') {
            continue;
        }
        return ch == L'?' || ch == static_cast<wchar_t>(0xFF1F);
    }
    return false;
}

static int ProxyTextExtentRightMargin(HDC dc, const std::wstring& wide)
{
    if (ProxyIsQuestionPrompt(wide)) {
        return kLargeQuestionTextExtentRightMargin;
    }
    const int line_height = ProxyLineHeight(dc);
    // The lower-left mission date/location card is measured one row at a time
    // in a fixed-height clip.  Its long CJK place names need the old 28-pixel
    // reserve, while a question prompt uses the compact 12-pixel reserve so
    // its modal panel does not grow again.
    if (ProxyHasSingleLineClip(dc, line_height) &&
        !ProxyIsQuestionPrompt(wide)) {
        return kSingleLineCardTextExtentRightMargin;
    }
    return kTextExtentRightMargin;
}

static int ProxyAutoWrapWidth(HDC dc, const std::wstring& wide)
{
    size_t printable_count = 0;
    for (size_t index = 0; index < wide.size(); ++index) {
        if (wide[index] != L'\r' && wide[index] != L'\n' &&
            wide[index] != static_cast<wchar_t>(0x2028)) {
            ++printable_count;
        }
    }
    if (printable_count < kProxyAutoWrapMinimumChars) return 0;

    // Confirmation panels use the complete unwrapped measurement.  Their
    // layout therefore expands to the full Chinese sentence instead of
    // clipping it inside the small original-English panel.
    if (ProxyIsQuestionPrompt(wide)) return 0;

    const int line_height = ProxyLineHeight(dc);
    // One-line subtitle/objective controls clip any extra rows.  Let their
    // layout request the full one-line extent instead of creating an invisible
    // second line; modal panels have room for multiple rows and still wrap.
    // Modal prompts are often measured while their text field is still only
    // one line high.  Keep question prompts on the modal wrapping path; other
    // fixed-height HUD/subtitle rows must remain a single long line.
    if (ProxyHasSingleLineClip(dc, line_height) &&
        !ProxyIsQuestionPrompt(wide)) return 0;

    int width = line_height * 12;
    if (width < kProxyAutoWrapMinimumWidth) width = kProxyAutoWrapMinimumWidth;
    if (width > kProxyAutoWrapMaximumWidth) width = kProxyAutoWrapMaximumWidth;
    return width;
}

static BOOL AppendProxyWrappedLine(HDC dc, const wchar_t* text, size_t length,
                                   int wrap_width,
                                   std::vector<std::wstring>* lines)
{
    if (!lines) return FALSE;
    if (length == 0) {
        lines->push_back(L"");
        return TRUE;
    }
    if (wrap_width <= 0) {
        lines->push_back(std::wstring(text, length));
        return TRUE;
    }

    size_t line_start = 0;
    for (size_t next = 1; next <= length; ++next) {
        SIZE extent = {0, 0};
        if (!GetTextExtentPoint32W(dc, text + line_start,
                                   static_cast<int>(next - line_start),
                                   &extent)) {
            return FALSE;
        }
        if (extent.cx > wrap_width && next - line_start > 1) {
            lines->push_back(std::wstring(text + line_start,
                                         next - line_start - 1));
            line_start = next - 1;
        }
    }
    lines->push_back(std::wstring(text + line_start, length - line_start));
    return TRUE;
}

static BOOL BuildProxyTextLines(HDC dc, const std::wstring& wide,
                                std::vector<std::wstring>* lines)
{
    if (!lines) return FALSE;
    lines->clear();
    const int wrap_width = ProxyAutoWrapWidth(dc, wide);
    size_t start = 0;
    while (start <= wide.size()) {
        size_t end = start;
        while (end < wide.size() && wide[end] != L'\r' &&
               wide[end] != L'\n' && wide[end] != 0x2028) {
            ++end;
        }
        if (!AppendProxyWrappedLine(dc, wide.c_str() + start, end - start,
                                    wrap_width, lines)) {
            return FALSE;
        }
        if (end == wide.size()) break;
        if (wide[end] == L'\r' && end + 1 < wide.size() &&
            wide[end + 1] == L'\n') ++end;
        start = end + 1;
    }
    return TRUE;
}

static BOOL MeasureProxyText(HDC dc, const std::wstring& wide, LPSIZE size)
{
    std::vector<std::wstring> lines;
    if (!BuildProxyTextLines(dc, wide, &lines)) return FALSE;
    const int line_height = ProxyLineHeight(dc);
    int max_width = 0;
    for (size_t index = 0; index < lines.size(); ++index) {
        SIZE line = {0, 0};
        if (!lines[index].empty() && !GetTextExtentPoint32W(
                dc, lines[index].c_str(), static_cast<int>(lines[index].size()),
                &line)) {
            return FALSE;
        }
        if (line.cx > max_width) max_width = line.cx;
    }
    if (size) {
        size->cx = max_width;
        size->cy = line_height * static_cast<int>(lines.size());
    }
    return TRUE;
}

static BOOL DrawProxyText(HDC dc, int x, int y, const std::wstring& wide)
{
    std::vector<std::wstring> lines;
    if (!BuildProxyTextLines(dc, wide, &lines)) return FALSE;
    const int line_height = ProxyLineHeight(dc);
    int pen_y = y;
    for (size_t index = 0; index < lines.size(); ++index) {
        if (!lines[index].empty() && !DrawSupersampledText(
                dc, x, pen_y, lines[index].c_str(),
                static_cast<int>(lines[index].size()))) {
            return FALSE;
        }
        pen_y += line_height;
    }
    return TRUE;
}

static BOOL DrawProxyTextFallback(HDC dc, int x, int y,
                                  const std::wstring& wide)
{
    // The fallback is used only when supersampling cannot allocate its bitmap.
    // It previously drew with whatever font the engine had selected.  That
    // allowed unhooked CreateFontIndirect* callers to reintroduce bold CJK
    // glyphs even though the normal supersampled path uses FW_NORMAL.
    HFONT current_font = static_cast<HFONT>(GetCurrentObject(dc, OBJ_FONT));
    LOGFONTW regular_logfont = {0};
    if (!current_font || !GetObjectW(current_font, sizeof(regular_logfont),
                                     &regular_logfont)) {
        return FALSE;
    }
    regular_logfont.lfWeight = FW_NORMAL;
    lstrcpynW(regular_logfont.lfFaceName, L"NCN01", LF_FACESIZE);
    HFONT regular_font = CreateFontIndirectW(&regular_logfont);
    if (!regular_font) return FALSE;
    HGDIOBJ previous_font = SelectObject(dc, regular_font);

    std::vector<std::wstring> lines;
    if (!BuildProxyTextLines(dc, wide, &lines)) {
        SelectObject(dc, previous_font);
        DeleteObject(regular_font);
        return FALSE;
    }
    const int line_height = ProxyLineHeight(dc);
    int pen_y = y;
    BOOL result = TRUE;
    for (size_t index = 0; index < lines.size(); ++index) {
        if (!lines[index].empty() && !TextOutW(
                dc, x, pen_y, lines[index].c_str(),
                static_cast<int>(lines[index].size()))) {
            result = FALSE;
            break;
        }
        pen_y += line_height;
    }
    SelectObject(dc, previous_font);
    DeleteObject(regular_font);
    return result;
}


// ---------------------------------------------------------------------------
// GDI hooks installed into the original Modernizer CShell import table.
// ---------------------------------------------------------------------------
static bool TextRunNeedsProxy(const char* text, int count)
{
	#if NOLF_PROXY_PRESERVE_SELECTION_ITEM_KEYS
	std::wstring selection_item_display;
	if (LookupSelectionItemDisplayString(text, count, &selection_item_display)) {
		return true;
	}
	#endif
    for (int index = 0; text && index < count; ++index) {
        if (static_cast<unsigned char>(text[index]) >= 0x80) return true;
        UINT token = 0;
        if (DecodeUnicodeTokenAt(text, count, index, &token)) {
            std::wstring ignored;
            if (LookupUnicodeToken(token, ignored)) return true;
        }
    }
    return false;
}


static HFONT WINAPI HookCreateFontA(int height, int width, int escapement,
        int orientation, int weight, DWORD italic, DWORD underline,
        DWORD strikeout, DWORD charset, DWORD out_precision,
        DWORD clip_precision, DWORD quality, DWORD pitch_and_family,
        LPCSTR face)
{
    // The in-game debug console advances rows using its original tiny bitmap
    // metrics.  It draws only ANSI diagnostics, so substituting a CJK outline
    // makes its rows overlap without providing any translation benefit.  The
    // normal translated UI requests 68 logical pixels or more; preserve the
    // original small fonts for the console and other ASCII diagnostics.
    const int absolute_height = height < 0 ? -height : height;
    const bool promote_compact_ui =
        NOLF_PROXY_COMPACT_UI_FONT_SCALE > 1 &&
        absolute_height >= 28 && absolute_height < 60;
    if (!promote_compact_ui && height > -60 && height < 60) {
        return g_create_font_a
            ? g_create_font_a(height, width, escapement, orientation, weight,
                              italic, underline, strikeout, charset,
                              out_precision, clip_precision, quality,
                              pitch_and_family, face)
            : CreateFontA(height, width, escapement, orientation, weight,
                          italic, underline, strikeout, charset, out_precision,
                          clip_precision, quality, pitch_and_family, face);
    }

    // Redirect every UI font to the bundled Source Han family (registered as
    // NCN01) so both GDI's own metrics and our supersampled path use the same
    // Chinese outline.  Non-Latin coverage comes from the OTF, not the engine
    // font that has no CJK glyphs.
    LOGFONTW logfont = {0};
    logfont.lfHeight = promote_compact_ui
        ? height * NOLF_PROXY_COMPACT_UI_FONT_SCALE : height;
    // NCN01 was deliberately condensed.  Applying that exact width to a
    // modern CJK outline makes Chinese look too tall and cramped, so give the
    // outline a small width correction while retaining the original layout.
    logfont.lfWidth = width ? MulDiv(width, 11, 10) : 0;
    logfont.lfEscapement = escapement;
    logfont.lfOrientation = orientation;
    // The legacy bitmap font asked for bold to keep its pixels legible.  The
    // bundled Source Han outline has a much heavier bold member, so use the
    // regular member for a cleaner Chinese UI.
    logfont.lfWeight = FW_NORMAL;
    logfont.lfItalic = static_cast<BYTE>(italic);
    logfont.lfUnderline = static_cast<BYTE>(underline);
    logfont.lfStrikeOut = static_cast<BYTE>(strikeout);
    logfont.lfCharSet = DEFAULT_CHARSET;
    logfont.lfOutPrecision = static_cast<BYTE>(out_precision);
    logfont.lfClipPrecision = static_cast<BYTE>(clip_precision);
    logfont.lfQuality = static_cast<BYTE>(quality);
    logfont.lfPitchAndFamily = static_cast<BYTE>(pitch_and_family);
    lstrcpynW(logfont.lfFaceName, L"NCN01", LF_FACESIZE);

    if (InterlockedIncrement(&g_probe_line_count) <= kProbeLineLimit) {
        char line[256] = {0};
        _snprintf_s(line, sizeof(line), _TRUNCATE,
            "GDI CreateFontA face=%s height=%d width=%d->%d weight=%d->%d charset=%lu quality=%lu->%lu",
            face ? face : "(null)", height, width, logfont.lfWidth, weight,
            logfont.lfWeight,
            charset, quality, static_cast<unsigned long>(logfont.lfQuality));
        LogLine(line);
    }
    return CreateFontIndirectW(&logfont);
}


static BOOL WINAPI HookGetTextExtentPoint32A(HDC dc, LPCSTR text, int count,
                                             LPSIZE size)
{
    if (!TextRunNeedsProxy(text, count)) {
        return g_get_text_extent_a
            ? g_get_text_extent_a(dc, text, count, size)
            : GetTextExtentPoint32A(dc, text, count, size);
    }
    const std::wstring wide = DecodeEngineText(text, count);
    SIZE measured = {0, 0};
    const BOOL ok = MeasureProxyText(dc, wide, &measured);
    if (ok && size) {
        // Right-edge clip fix: hand the engine a slightly wider box than the
        // tight GDI advance so its clip rect clears the last CJK glyph's body.
        measured.cx += ProxyTextExtentRightMargin(dc, wide);
        *size = measured;
    }
    if (size) LogGdiTextCall("GetTextExtentA", dc, 0, 0, text, count, size);
    return ok;
}

static BOOL DrawCompactConsoleText(HDC dc, int x, int y, LPCSTR text,
                                   int count)
{
    // NOLF's diagnostics console still advances its historical 16-pixel
    // rows, while the native-resolution build creates a 72-pixel GDI font
    // for the rasterized ANSI diagnostic text.  Keep its glyphs within the
    // old row pitch.  Translated UI text uses the Unicode path below and is
    // unaffected; the Modernizer version label is the lone normal UI string
    // emitted through this same 72-pixel ANSI font.
    if (!text || count <= 0 ||
        (count == 13 && 0 == strncmp(text, "v1.006 Modern", 13))) {
        return g_text_out_a ? g_text_out_a(dc, x, y, text, count)
                            : TextOutA(dc, x, y, text, count);
    }

    TEXTMETRICA metrics = {0};
    if (!GetTextMetricsA(dc, &metrics) || metrics.tmHeight < 68 ||
        metrics.tmHeight > 76) {
        return g_text_out_a ? g_text_out_a(dc, x, y, text, count)
                            : TextOutA(dc, x, y, text, count);
    }

    HFONT current_font = static_cast<HFONT>(GetCurrentObject(dc, OBJ_FONT));
    LOGFONTW compact_logfont = {0};
    if (!current_font || !GetObjectW(current_font, sizeof(compact_logfont),
                                     &compact_logfont)) {
        return g_text_out_a ? g_text_out_a(dc, x, y, text, count)
                            : TextOutA(dc, x, y, text, count);
    }
    compact_logfont.lfHeight = compact_logfont.lfHeight < 0 ? -32 : 32;
    compact_logfont.lfWidth = 0;
    HFONT compact_font = CreateFontIndirectW(&compact_logfont);
    if (!compact_font) {
        return g_text_out_a ? g_text_out_a(dc, x, y, text, count)
                            : TextOutA(dc, x, y, text, count);
    }
    HGDIOBJ previous = SelectObject(dc, compact_font);
    const BOOL result = g_text_out_a ? g_text_out_a(dc, x, y, text, count)
                                     : TextOutA(dc, x, y, text, count);
    SelectObject(dc, previous);
    DeleteObject(compact_font);
    return result;
}


static BOOL WINAPI HookTextOutA(HDC dc, int x, int y, LPCSTR text, int count)
{
    if (!TextRunNeedsProxy(text, count)) {
        return DrawCompactConsoleText(dc, x, y, text, count);
    }
    ScopedMicrosecondTimer text_hook_timer(&g_text_hook_microseconds);
    const std::wstring wide = DecodeEngineText(text, count);
    LogGdiTextCall("TextOutA", dc, x, y, text, count, NULL);
    if (!wide.empty() && DrawProxyText(dc, x, y, wide)) {
        return TRUE;
    }
    // Fall back to a direct wide draw if the supersampled path declined.
    return DrawProxyTextFallback(dc, x, y, wide);
}


static BOOL WINAPI HookExtTextOutA(HDC dc, int x, int y, UINT options,
                                   const RECT* rect, LPCSTR text, UINT count,
                                   const INT* dx)
{
	if (!TextRunNeedsProxy(text, static_cast<int>(count))) {
		return g_ext_text_out_a
			? g_ext_text_out_a(dc, x, y, options, rect, text, count, dx)
			: ExtTextOutA(dc, x, y, options, rect, text, count, dx);
	}

	// The loadout list is the one menu family that uses ExtTextOutA instead
	// of TextOutA.  It was never bridged, leaving its token text on the
	// pre-rendered label surfaces.  Preserve the engine's opaque fill and clip
	// rectangle, then emit the decoded Unicode string through the same raster
	// path used by every other Chinese control.
	const std::wstring wide = DecodeEngineText(text, static_cast<int>(count));
	if (wide.empty()) return TRUE;
	int saved_dc = 0;
	if ((options & ETO_CLIPPED) && rect) {
		saved_dc = SaveDC(dc);
		IntersectClipRect(dc, rect->left, rect->top, rect->right, rect->bottom);
	}
	if ((options & ETO_OPAQUE) && rect) {
		ExtTextOutW(dc, x, y, ETO_OPAQUE, rect, L"", 0, NULL);
	}
	const BOOL result = DrawProxyText(dc, x, y, wide)
		? TRUE : DrawProxyTextFallback(dc, x, y, wide);
	if (saved_dc) RestoreDC(dc, saved_dc);
	return result;
}


#if NOLF_MENU_TRACE
// Candidate labels are rasterized at (0,0) into a reusable 16-bit surface.
// Follow copies out of that surface to determine whether the menu ever places
// the generated label on its visible note panel.
static BOOL WINAPI HookBitBlt(HDC destination, int x, int y, int width, int height,
                              HDC source, int source_x, int source_y, DWORD rop)
{
	const BOOL result = g_bit_blt
		? g_bit_blt(destination, x, y, width, height, source, source_x, source_y, rop)
		: BitBlt(destination, x, y, width, height, source, source_x, source_y, rop);
	if (source && source == g_menu_trace_candidate_dc &&
		InterlockedIncrement(&g_menu_trace_blit_count) <= 160) {
		char line[256] = {0};
		_snprintf_s(line, sizeof(line), _TRUNCATE,
			"MENU candidate BitBlt src=%p(%d,%d) -> dst=%p(%d,%d) size=%dx%d "
			"rop=%08lX result=%d",
			source, source_x, source_y, destination, x, y, width, height,
			static_cast<unsigned long>(rop), result ? 1 : 0);
		LogLine(line);
	}
	return result;
}

// The candidate label surface is never pasted with a plain BitBlt (already
// confirmed).  These hooks watch every other way GDI can move those pixels off
// the recorded 16-bit canvas: reading it back (GetDIBits), scaled copies
// (StretchBlt / StretchDIBits) and device uploads (SetDIBitsToDevice).  If none
// of them ever names the recorded surface, the engine is reading the DIBSection
// bits directly (memcpy into a DirectDraw/D3D texture) and no GDI hook can reach
// it - which is itself the answer we need.
static int WINAPI HookGetDIBits(HDC dc, HBITMAP bmp, UINT start, UINT lines,
                                LPVOID bits, LPBITMAPINFO info, UINT usage)
{
	const int result = g_get_di_bits
		? g_get_di_bits(dc, bmp, start, lines, bits, info, usage)
		: GetDIBits(dc, bmp, start, lines, bits, info, usage);
	if (g_menu_trace_candidate_bitmap &&
		(bmp == g_menu_trace_candidate_bitmap || dc == g_menu_trace_candidate_dc) &&
		InterlockedIncrement(&g_menu_trace_consumer_count) <= 200) {
		char line[256] = {0};
		_snprintf_s(line, sizeof(line), _TRUNCATE,
			"MENU consumer GetDIBits dc=%p bmp=%p start=%u lines=%u dst=%p result=%d",
			dc, bmp, start, lines, bits, result);
		LogLine(line);
	}
	return result;
}

static BOOL WINAPI HookStretchBlt(HDC dst, int xd, int yd, int wd, int hd,
                                  HDC src, int xs, int ys, int ws, int hs, DWORD rop)
{
	const BOOL result = g_stretch_blt
		? g_stretch_blt(dst, xd, yd, wd, hd, src, xs, ys, ws, hs, rop)
		: StretchBlt(dst, xd, yd, wd, hd, src, xs, ys, ws, hs, rop);
	if (src && src == g_menu_trace_candidate_dc &&
		InterlockedIncrement(&g_menu_trace_consumer_count) <= 200) {
		char line[256] = {0};
		_snprintf_s(line, sizeof(line), _TRUNCATE,
			"MENU consumer StretchBlt src=%p(%d,%d,%dx%d) -> dst=%p(%d,%d,%dx%d) "
			"rop=%08lX result=%d",
			src, xs, ys, ws, hs, dst, xd, yd, wd, hd,
			static_cast<unsigned long>(rop), result ? 1 : 0);
		LogLine(line);
	}
	return result;
}

static int WINAPI HookStretchDIBits(HDC dc, int xd, int yd, int wd, int hd,
                                    int xs, int ys, int ws, int hs,
                                    const void* bits, const BITMAPINFO* info,
                                    UINT usage, DWORD rop)
{
	const int result = g_stretch_di_bits
		? g_stretch_di_bits(dc, xd, yd, wd, hd, xs, ys, ws, hs, bits, info, usage, rop)
		: StretchDIBits(dc, xd, yd, wd, hd, xs, ys, ws, hs, bits, info, usage, rop);
	if (bits && bits == g_menu_trace_candidate_bits &&
		InterlockedIncrement(&g_menu_trace_consumer_count) <= 200) {
		char line[256] = {0};
		_snprintf_s(line, sizeof(line), _TRUNCATE,
			"MENU consumer StretchDIBits bits=%p -> dc=%p dst=%d,%d,%dx%d "
			"src=%d,%d,%dx%d result=%d",
			bits, dc, xd, yd, wd, hd, xs, ys, ws, hs, result);
		LogLine(line);
	}
	return result;
}

static int WINAPI HookSetDIBitsToDevice(HDC dc, int xd, int yd, DWORD w, DWORD h,
                                        int xs, int ys, UINT start, UINT lines,
                                        const void* bits, const BITMAPINFO* info,
                                        UINT usage)
{
	const int result = g_set_di_bits_to_device
		? g_set_di_bits_to_device(dc, xd, yd, w, h, xs, ys, start, lines, bits, info, usage)
		: SetDIBitsToDevice(dc, xd, yd, w, h, xs, ys, start, lines, bits, info, usage);
	if (bits && bits == g_menu_trace_candidate_bits &&
		InterlockedIncrement(&g_menu_trace_consumer_count) <= 200) {
		char line[256] = {0};
		_snprintf_s(line, sizeof(line), _TRUNCATE,
			"MENU consumer SetDIBitsToDevice bits=%p -> dc=%p dst=%d,%d %lux%lu "
			"lines=%u result=%d",
			bits, dc, xd, yd, static_cast<unsigned long>(w),
			static_cast<unsigned long>(h), lines, result);
		LogLine(line);
	}
	return result;
}

// Log every 16-bit DIBSection the process creates.  One of them is the reused
// candidate canvas; correlating its bits pointer with a later StretchDIBits /
// SetDIBitsToDevice source (or with a DirectDraw texture memcpy that never
// appears here) reveals the upload path.  32-bit sections - including this
// proxy's own supersample scratch and colour cache - are ignored.
static HBITMAP WINAPI HookCreateDIBSection(HDC dc, const BITMAPINFO* info, UINT usage,
                                           void** bits, HANDLE section, DWORD offset)
{
	const HBITMAP result = g_create_dib_section
		? g_create_dib_section(dc, info, usage, bits, section, offset)
		: CreateDIBSection(dc, info, usage, bits, section, offset);
	if (result && info && info->bmiHeader.biBitCount == 16 &&
		InterlockedIncrement(&g_menu_trace_dib_count) <= 80) {
		char line[256] = {0};
		_snprintf_s(line, sizeof(line), _TRUNCATE,
			"MENU dib16 CreateDIBSection hbmp=%p bits=%p %ldx%ld",
			result, bits ? *bits : NULL,
			info->bmiHeader.biWidth, info->bmiHeader.biHeight);
		LogLine(line);
	}
	return result;
}
#endif


static int WINAPI HookLoadStringA(HINSTANCE instance, UINT string_id,
                                  LPSTR buffer, int buffer_max)
{
    if (!buffer || buffer_max <= 1) {
        return g_load_string_a
            ? g_load_string_a(instance, string_id, buffer, buffer_max)
            : LoadStringA(instance, string_id, buffer, buffer_max);
    }
    // Fetch the TRUE Unicode string.  Going through ANSI LoadStringA would run
    // it through the system code page (CP932 on the user's machine), which
    // silently turns Chinese-only glyphs into '?'.
    wchar_t wide[1024] = {0};
    const int wlen = LoadStringW(instance, string_id, wide, _countof(wide));
    if (wlen <= 0) {
        return g_load_string_a
            ? g_load_string_a(instance, string_id, buffer, buffer_max)
            : LoadStringA(instance, string_id, buffer, buffer_max);
    }
#if NOLF_PROXY_PRESERVE_SELECTION_ITEM_KEYS
	const char* selection_key = SelectionItemOriginalKey(string_id);
	if (selection_key) {
		const int key_length = static_cast<int>(strlen(selection_key));
		if (key_length < buffer_max) {
			RegisterSelectionItemDisplayString(selection_key, wide, wlen);
			memcpy(buffer, selection_key, static_cast<size_t>(key_length));
			buffer[key_length] = '\0';
			return key_length;
		}
	}
#endif

    bool has_high = false;
    bool has_format_marker = false;
    bool has_line_break = false;
    for (int i = 0; i < wlen; ++i) {
        if (static_cast<unsigned short>(wide[i]) >= 0x80) { has_high = true; break; }
    }
    for (int i = 0; i < wlen; ++i) {
        if (wide[i] == L'\r' || wide[i] == L'\n' || wide[i] == 0x2028) {
            has_line_break = true;
            break;
        }
    }
    // NOLF's FormatString grammar uses entries such as %1!d! and %1!s!.
    // These markers are kept literal while the surrounding Chinese is bridged.
    for (int i = 0; i + 3 < wlen; ++i) {
        if (wide[i] != L'%') continue;
        const wchar_t* bang = wcschr(wide + i + 1, L'!');
        if (bang && bang[1] && bang[2] == L'!') {
            has_format_marker = true;
            break;
        }
    }

    // Critical: CShell keeps LoadStringA results in fixed buffers sized for
    // the original English resource.  Writing UTF-8 here expands each Chinese
    // glyph to three bytes and corrupts adjacent data (the visible symptom was
    // a spurious trailing 'E' on almost every item).  Return a fixed printable
    // bridge token instead.  The GDI hooks below expand that token back to this
    // exact wide string when they measure and draw it.
    int written = 0;
    const char* bridge = "ascii";
    if (has_high) {
        if (has_format_marker) {
            written = EncodeFormatTokenBridge(wide, wlen, buffer, buffer_max);
            if (written > 0) bridge = "format-tokens";
        } else if (has_line_break) {
            written = EncodeLineTokenBridge(wide, wlen, buffer, buffer_max);
            if (written > 0) {
                bridge = "line-tokens";
            }
        }
        if (written <= 0) {
        const int required = kUnicodeTokenBytes;
        if (buffer_max <= required) {
            if (InterlockedIncrement(&g_probe_line_count) <= kProbeLineLimit) {
                char line[192] = {0};
                _snprintf_s(line, sizeof(line), _TRUNCATE,
                            "Unicode bridge buffer too small id=%u required=%d max=%d",
                            string_id, required + 1, buffer_max);
                LogLine(line);
            }
            return g_load_string_a
                ? g_load_string_a(instance, string_id, buffer, buffer_max)
                : LoadStringA(instance, string_id, buffer, buffer_max);
        }
        const UINT token = RegisterUnicodeToken(
            std::wstring(wide, static_cast<size_t>(wlen)));
        if (!token) {
            LogLine("Unicode bridge token allocation failed");
            return g_load_string_a
                ? g_load_string_a(instance, string_id, buffer, buffer_max)
                : LoadStringA(instance, string_id, buffer, buffer_max);
        }
        written = EncodeUnicodeToken(token, buffer);
        buffer[written] = '\0';
        bridge = "token";
        }
    } else {
        written = WideCharToMultiByte(CP_UTF8, 0, wide, wlen,
                                      buffer, buffer_max - 1, NULL, NULL);
        if (written < 0) written = 0;
        buffer[written] = '\0';
    }

    if (InterlockedIncrement(&g_probe_line_count) <= kProbeLineLimit) {
        char utf8dbg[256] = {0};
        WideCharToMultiByte(CP_UTF8, 0, wide, wlen, utf8dbg,
                            sizeof(utf8dbg) - 1, NULL, NULL);
        char line[640] = {0};
        _snprintf_s(line, sizeof(line), _TRUNCATE,
            "Unicode LoadString id=%u bridge=%s utf16=%d utf8=[%.200s]",
            string_id, bridge, wlen, utf8dbg);
        LogLine(line);
    }
    return written;
}


// ---------------------------------------------------------------------------
// IAT patching: redirect the original CShell's gdi32/user32 imports to the
// hooks above.  Import names are matched case-insensitively per module.
// ---------------------------------------------------------------------------
static void PatchModuleImport(HMODULE module, const char* dll_name,
                              const char* import_name, void* replacement,
                              void** out_original)
{
    if (!module) return;
    BYTE* base = reinterpret_cast<BYTE*>(module);
    IMAGE_DOS_HEADER* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    IMAGE_NT_HEADERS* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;
    DWORD import_rva =
        nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!import_rva) return;

    IMAGE_IMPORT_DESCRIPTOR* import =
        reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + import_rva);
    for (; import->Name; ++import) {
        const char* name = reinterpret_cast<const char*>(base + import->Name);
        if (_stricmp(name, dll_name) != 0) continue;

        IMAGE_THUNK_DATA* orig = import->OriginalFirstThunk
            ? reinterpret_cast<IMAGE_THUNK_DATA*>(base + import->OriginalFirstThunk)
            : reinterpret_cast<IMAGE_THUNK_DATA*>(base + import->FirstThunk);
        IMAGE_THUNK_DATA* iat =
            reinterpret_cast<IMAGE_THUNK_DATA*>(base + import->FirstThunk);
        for (; orig->u1.AddressOfData; ++orig, ++iat) {
            if (orig->u1.Ordinal & IMAGE_ORDINAL_FLAG) continue;
            IMAGE_IMPORT_BY_NAME* by_name =
                reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + orig->u1.AddressOfData);
            if (_stricmp(reinterpret_cast<const char*>(by_name->Name),
                         import_name) != 0) {
                continue;
            }
            DWORD old_protect = 0;
            if (VirtualProtect(&iat->u1.Function, sizeof(void*),
                               PAGE_READWRITE, &old_protect)) {
                if (out_original && !*out_original)
                    *out_original = reinterpret_cast<void*>(iat->u1.Function);
                iat->u1.Function = reinterpret_cast<ULONG_PTR>(replacement);
                VirtualProtect(&iat->u1.Function, sizeof(void*),
                               old_protect, &old_protect);
            }
            return;
        }
    }
}


static void EnsureChineseFontLoaded()
{
    if (g_font_added) return;
    wchar_t exe_path[MAX_PATH] = {0};
    if (!GetModuleFileNameW(NULL, exe_path, MAX_PATH)) return;
    wchar_t* slash = wcsrchr(exe_path, L'\\');
    if (!slash) return;
    *slash = L'\0';

    const wchar_t* faces[] = { L"NOLFCN-Regular.otf", L"NOLFCN-Bold.otf" };
    int added = 0;
    for (int i = 0; i < 2; ++i) {
        wchar_t path[MAX_PATH] = {0};
        _snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%s\\NOLF_CN\\%s", exe_path,
                     faces[i]);
        added += AddFontResourceExW(path, FR_PRIVATE, NULL);
    }
    if (added <= 0) LogLine("AddFontResourceExW Source Han family failed");
    g_font_added = true;
}


static void PatchOneModule(HMODULE module)
{
    if (!module) return;
#if !NOLF_PROXY_KEEP_ORIGINAL_FONT_SELECTION
    PatchModuleImport(module, "gdi32.dll", "CreateFontA",
                      reinterpret_cast<void*>(&HookCreateFontA),
                      reinterpret_cast<void**>(&g_create_font_a));
#endif
    PatchModuleImport(module, "gdi32.dll", "GetTextExtentPoint32A",
                      reinterpret_cast<void*>(&HookGetTextExtentPoint32A),
                      reinterpret_cast<void**>(&g_get_text_extent_a));
    PatchModuleImport(module, "gdi32.dll", "TextOutA",
                      reinterpret_cast<void*>(&HookTextOutA),
                      reinterpret_cast<void**>(&g_text_out_a));
#if NOLF_PROXY_EXT_TEXT_OUT_BRIDGE || NOLF_MENU_TRACE
	// The loadout candidate list draws through ExtTextOutA, so a menu-trace
	// build must hook it too or DrawSupersampledText never sees those labels
	// and the consumer trace has nothing to fingerprint.
	PatchModuleImport(module, "gdi32.dll", "ExtTextOutA",
				  reinterpret_cast<void*>(&HookExtTextOutA),
				  reinterpret_cast<void**>(&g_ext_text_out_a));
#endif
#if NOLF_MENU_TRACE
	PatchModuleImport(module, "gdi32.dll", "BitBlt",
				  reinterpret_cast<void*>(&HookBitBlt),
				  reinterpret_cast<void**>(&g_bit_blt));
	PatchModuleImport(module, "gdi32.dll", "GetDIBits",
				  reinterpret_cast<void*>(&HookGetDIBits),
				  reinterpret_cast<void**>(&g_get_di_bits));
	PatchModuleImport(module, "gdi32.dll", "StretchBlt",
				  reinterpret_cast<void*>(&HookStretchBlt),
				  reinterpret_cast<void**>(&g_stretch_blt));
	PatchModuleImport(module, "gdi32.dll", "StretchDIBits",
				  reinterpret_cast<void*>(&HookStretchDIBits),
				  reinterpret_cast<void**>(&g_stretch_di_bits));
	PatchModuleImport(module, "gdi32.dll", "SetDIBitsToDevice",
				  reinterpret_cast<void*>(&HookSetDIBitsToDevice),
				  reinterpret_cast<void**>(&g_set_di_bits_to_device));
	PatchModuleImport(module, "gdi32.dll", "CreateDIBSection",
				  reinterpret_cast<void*>(&HookCreateDIBSection),
				  reinterpret_cast<void**>(&g_create_dib_section));
#endif
    PatchModuleImport(module, "user32.dll", "LoadStringA",
                      reinterpret_cast<void*>(&HookLoadStringA),
                      reinterpret_cast<void**>(&g_load_string_a));
}


static void InstallGdiHooks()
{
    // Re-scanning is idempotent (PatchModuleImport keeps the first saved
    // original and only rewrites the IAT slot), so this runs on every export
    // call to also catch modules loaded after the first call.
    // The GDI text calls that paint the UI do not necessarily originate in the
    // CShell module: on this engine they come from lithtech.exe / the render
    // DLL.  Patch the import table of EVERY loaded module so the calls are
    // intercepted no matter which module makes them.
    int patched = 0;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0);
    if (snapshot != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W entry = {0};
        entry.dwSize = sizeof(entry);
        if (Module32FirstW(snapshot, &entry)) {
            do {
                // Skip the system DLLs that export the very functions we hook.
                if (_wcsicmp(entry.szModule, L"gdi32.dll") == 0 ||
                    _wcsicmp(entry.szModule, L"user32.dll") == 0 ||
                    _wcsicmp(entry.szModule, L"ntdll.dll") == 0 ||
                    _wcsicmp(entry.szModule, L"kernel32.dll") == 0) {
                    continue;
                }
                PatchOneModule(entry.hModule);
                ++patched;
            } while (Module32NextW(snapshot, &entry));
        }
        CloseHandle(snapshot);
    }
    // Always cover the original CShell even if the snapshot missed it.
    if (g_original) PatchOneModule(g_original);
    if (!g_gdi_probe_installed) {
        g_gdi_probe_installed = true;
        char line[128] = {0};
        _snprintf_s(line, sizeof(line), _TRUNCATE,
                    "GDI hooks installed across %d modules", patched);
        LogLine(line);
    }
}


// ---------------------------------------------------------------------------
// Load the real Modernizer CShell that this proxy forwards to.
// ---------------------------------------------------------------------------
static bool EnsureOriginalLoaded()
{
    if (g_original) return true;
    wchar_t exe_path[MAX_PATH] = {0};
    if (!GetModuleFileNameW(NULL, exe_path, MAX_PATH)) return false;
    wchar_t* slash = wcsrchr(exe_path, L'\\');
    if (!slash) return false;
    *slash = L'\0';

    wchar_t dll_path[MAX_PATH] = {0};
    _snwprintf_s(dll_path, MAX_PATH, _TRUNCATE,
                  L"%s\\NOLF_CN\\%s", exe_path, NOLF_PROXY_ORIGINAL_DLL_NAME);
    g_original = LoadLibraryW(dll_path);
    if (!g_original) {
        LogLine("failed to load configured Modernizer CSHELL DLL");
        return false;
    }
    g_get_functions = reinterpret_cast<GetClientShellFunctionsFn>(
        GetProcAddress(g_original, "GetClientShellFunctions"));
    g_get_version = reinterpret_cast<GetClientShellVersionFn>(
        GetProcAddress(g_original, "GetClientShellVersion"));
    g_set_instance = reinterpret_cast<SetInstanceHandleFn>(
        GetProcAddress(g_original, "SetInstanceHandle"));
    if (!g_get_functions || !g_get_version) {
        LogLine("original CSHELL export lookup failed");
        return false;
    }
    LogLine("original Modernizer CSHELL loaded");
    EnsureChineseFontLoaded();
    InstallGdiHooks();
#if NOLF_GPU_BRIDGE_EXPERIMENT
    StartGpuBridgeProbe();
#endif
    return true;
}


// ---------------------------------------------------------------------------
// Exported CShell entry points (forwarded to the original after init).
// ---------------------------------------------------------------------------
extern "C" __declspec(dllexport) void __cdecl GetClientShellFunctions(
    void** out_a, void** out_b)
{
    if (EnsureOriginalLoaded()) {
        InstallGdiHooks();
        if (g_get_functions) g_get_functions(out_a, out_b);
    }
}


extern "C" __declspec(dllexport) int __cdecl GetClientShellVersion()
{
    if (EnsureOriginalLoaded()) {
        InstallGdiHooks();
        if (g_get_version) return g_get_version();
    }
    return 0;
}


extern "C" __declspec(dllexport) void __cdecl SetInstanceHandle(void* instance)
{
    if (EnsureOriginalLoaded()) {
        InstallGdiHooks();
        if (g_set_instance) g_set_instance(instance);
    }
}


BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}
