#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <dwmapi.h>
#include <dcomp.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <wrl.h>
#include <WebView2.h>
#include <WebView2EnvironmentOptions.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <thread>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "version.lib")
#pragma comment(lib, "dcomp.lib")

using namespace Microsoft::WRL;

static const wchar_t* kClassName = L"MemoryOrbNativeFloatingBall";
static const wchar_t* kWindowTitle = L"霞云内存球";
static const wchar_t* kMutexName = L"Local\\MemoryOrb_FloatingBall_SingleInstance";
static const wchar_t* kShowEventName = L"Local\\MemoryOrb_FloatingBall_Show";
static const UINT WM_APP_CLEAN_DONE = WM_APP + 42;
static const UINT WM_APP_SHOW_MENU = WM_APP + 43;
static const int IDR_HTML = 101;

static HINSTANCE g_hInst = nullptr;
static HWND g_hwnd = nullptr;
static HANDLE g_mutex = nullptr;
static HANDLE g_showEvent = nullptr;

static ComPtr<ICoreWebView2Environment> g_env;
static ComPtr<ICoreWebView2Controller> g_controller;
static ComPtr<ICoreWebView2CompositionController> g_compController;
static ComPtr<ICoreWebView2> g_webview;
static ComPtr<IDCompositionDevice> g_dcompDevice;
static ComPtr<IDCompositionTarget> g_dcompTarget;
static ComPtr<IDCompositionVisual> g_rootVisual;
static ComPtr<IDCompositionVisual> g_wvVisual;

struct MemStatus { int LoadPct = 0; double TotalGB = 0; double AvailGB = 0; };
struct CleanDoneData { int AfterPct = 0; double FreedGB = 0; double AvailGB = 0; double TotalGB = 0; };

struct ConfigData {
    bool HasLeft = false;
    bool HasTop = false;
    int LeftPhys = 0;
    int TopPhys = 0;
    std::wstring DockSide;
    bool HasAnchor = false;
    double AnchorTang = 0.0;
    bool Topmost = true;
    bool AutoStartInitialized = false;
};

static ConfigData g_config;

static bool g_jsReady = false;
static bool g_cleaning = false;
static bool g_menuOpen = false;
static bool g_isDragging = false;
static bool g_isCollapsed = false;
static bool g_stripExitArmed = false;
static bool g_topmost = true;
static bool g_mouseCaptured = false;
static bool g_mouseTracking = false;

static std::wstring g_dockSide;
static HMONITOR g_dockMonitor = nullptr;
static double g_anchorTang = 0.0;
static double g_leaveMs = 0.0;
static std::wstring g_lastEdgeHint;
static int g_downCursorX = 0, g_downCursorY = 0, g_downWinX = 0, g_downWinY = 0;

static bool g_tweenActive = false;
static int g_tweenSX = 0, g_tweenSY = 0, g_tweenEX = 0, g_tweenEY = 0, g_tweenDur = 1, g_tweenEaseKind = 0;
static ULONGLONG g_tweenStartTick = 0;
static std::function<void()> g_tweenDone;

static ULONGLONG g_lastTickMs = 0;
static ULONGLONG g_lastMemMs = 0;
static ULONGLONG g_cleanStartTick = 0;
static ULONGLONG g_pendingCleanAt = 0;

static void PostToJs(const std::wstring& json) {
    if (g_webview) g_webview->PostWebMessageAsJson(json.c_str());
}

static std::wstring FmtDouble(double v, int prec = 2) {
    wchar_t buf[64];
    swprintf(buf, 64, L"%.*f", prec, v);
    return std::wstring(buf);
}

static std::wstring JsonEscape(const std::wstring& s) {
    std::wstring out = L"\"";
    for (wchar_t c : s) {
        switch (c) {
            case L'\"': out += L"\\\""; break;
            case L'\\': out += L"\\\\"; break;
            case L'\n': out += L"\\n"; break;
            case L'\r': out += L"\\r"; break;
            case L'\t': out += L"\\t"; break;
            default: out += c;
        }
    }
    out += L"\"";
    return out;
}

static size_t JsonValuePos(const std::wstring& j, const std::wstring& key) {
    std::wstring pat = L"\"" + key + L"\"";
    size_t p = j.find(pat);
    if (p == std::wstring::npos) return std::wstring::npos;
    p = j.find(L':', p + pat.size());
    if (p == std::wstring::npos) return std::wstring::npos;
    p++;
    while (p < j.size() && (j[p] == L' ' || j[p] == L'\t' || j[p] == L'\r' || j[p] == L'\n')) p++;
    return p;
}

static std::wstring GetJsonString(const std::wstring& j, const std::wstring& key, bool* found = nullptr) {
    if (found) *found = false;
    size_t p = JsonValuePos(j, key);
    if (p == std::wstring::npos || p >= j.size()) return L"";
    if (j.compare(p, 4, L"null") == 0) { if (found) *found = true; return L""; }
    if (j[p] != L'\"') return L"";
    if (found) *found = true;
    std::wstring out;
    p++;
    while (p < j.size() && j[p] != L'\"') {
        if (j[p] == L'\\' && p + 1 < j.size()) {
            p++;
            wchar_t c = j[p];
            if (c == L'n') out += L'\n';
            else if (c == L'r') out += L'\r';
            else if (c == L't') out += L'\t';
            else if (c == L'u' && p + 4 < j.size()) {
                unsigned int code = 0;
                swscanf(j.c_str() + p + 1, L"%4x", &code);
                out += (wchar_t)code;
                p += 4;
            } else out += c;
        } else out += j[p];
        p++;
    }
    return out;
}

static double GetJsonDouble(const std::wstring& j, const std::wstring& key, double defVal, bool* present = nullptr) {
    if (present) *present = false;
    size_t p = JsonValuePos(j, key);
    if (p == std::wstring::npos || p >= j.size()) return defVal;
    if (j.compare(p, 4, L"null") == 0) return defVal;
    wchar_t* end = nullptr;
    double v = wcstod(j.c_str() + p, &end);
    if (end == j.c_str() + p) return defVal;
    if (present) *present = true;
    return v;
}

static bool GetJsonBool(const std::wstring& j, const std::wstring& key, bool defVal) {
    size_t p = JsonValuePos(j, key);
    if (p == std::wstring::npos) return defVal;
    if (j.compare(p, 4, L"true") == 0) return true;
    if (j.compare(p, 5, L"false") == 0) return false;
    return defVal;
}

static std::wstring GetAppDataDir() {
    wchar_t base[MAX_PATH] = {0};
    if (SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, base) == S_OK)
        return std::wstring(base) + L"\\MemoryOrb";
    wchar_t env[MAX_PATH] = {0};
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", env, MAX_PATH);
    return std::wstring(env, n) + L"\\MemoryOrb";
}

static void EnsureAppDataDir() {
    CreateDirectoryW(GetAppDataDir().c_str(), nullptr);
}

static void AppendLog(const wchar_t* fileName, const std::wstring& line) {
    try {
        std::wstring path = GetAppDataDir() + L"\\" + fileName;
        HANDLE h = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return;
        std::wstring all = line + L"\r\n";
        int bytesLen = WideCharToMultiByte(CP_UTF8, 0, all.c_str(), (int)all.size(), nullptr, 0, nullptr, nullptr);
        if (bytesLen > 0) {
            std::string u8(bytesLen, '\0');
            WideCharToMultiByte(CP_UTF8, 0, all.c_str(), (int)all.size(), &u8[0], bytesLen, nullptr, nullptr);
            DWORD written = 0;
            WriteFile(h, u8.c_str(), (DWORD)u8.size(), &written, nullptr);
        }
        CloseHandle(h);
    } catch (...) {}
}

static std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

static std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}

static void LoadConfig() {
    std::string path = WideToUtf8(GetAppDataDir() + L"\\config.json");
    std::ifstream f(path, std::ios::binary);
    if (!f) return;
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::wstring j = Utf8ToWide(content);
    bool has = false;
    double lv = GetJsonDouble(j, L"LeftPhys", 0, &has); if (has) { g_config.HasLeft = true; g_config.LeftPhys = (int)llround(lv); }
    double tv = GetJsonDouble(j, L"TopPhys", 0, &has); if (has) { g_config.HasTop = true; g_config.TopPhys = (int)llround(tv); }
    g_config.DockSide = GetJsonString(j, L"DockSide");
    double av = GetJsonDouble(j, L"AnchorTang", 0, &has); if (has) { g_config.HasAnchor = true; g_config.AnchorTang = av; }
    g_config.Topmost = GetJsonBool(j, L"Topmost", true);
    g_config.AutoStartInitialized = GetJsonBool(j, L"AutoStartInitialized", false);
}

static void SaveConfigNow() {
    if (!g_hwnd) return;
    RECT r{0,0,0,0};
    GetWindowRect(g_hwnd, &r);
    int w = r.right - r.left, h = r.bottom - r.top;
    std::wstring out = L"{\r\n";
    if (g_dockSide.empty()) {
        out += L"  \"LeftPhys\": " + std::to_wstring(r.left) + L",\r\n";
        out += L"  \"TopPhys\": " + std::to_wstring(r.top) + L",\r\n";
        out += L"  \"DockSide\": null,\r\n";
        out += L"  \"AnchorTang\": 0,\r\n";
    } else {
        RECT wr = r;
        double anchor = g_anchorTang;
        double leftEx = 0, topEx = 0;
        wchar_t waPath[16] = L"";
        HMONITOR mon = MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{sizeof(mi)};
        GetMonitorInfoW(mon, &mi);
        if (g_dockSide == L"left") leftEx = mi.rcWork.left;
        else if (g_dockSide == L"right") leftEx = mi.rcWork.right - w;
        else leftEx = anchor - w / 2.0;
        if (g_dockSide == L"top") topEx = mi.rcWork.top;
        else if (g_dockSide == L"bottom") topEx = mi.rcWork.bottom - h;
        else topEx = anchor - h / 2.0;
        out += L"  \"LeftPhys\": " + std::to_wstring((int)llround(leftEx)) + L",\r\n";
        out += L"  \"TopPhys\": " + std::to_wstring((int)llround(topEx)) + L",\r\n";
        out += L"  \"DockSide\": " + JsonEscape(g_dockSide) + L",\r\n";
        out += L"  \"AnchorTang\": " + FmtDouble(anchor, 2) + L",\r\n";
    }
    out += L"  \"Topmost\": ";
    out += g_topmost ? L"true" : L"false";
    out += L",\r\n  \"AutoStartInitialized\": true\r\n}\r\n";

    std::string u8 = WideToUtf8(out);
    HANDLE hf = CreateFileW((GetAppDataDir() + L"\\config.json").c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hf != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(hf, u8.c_str(), (DWORD)u8.size(), &written, nullptr);
        CloseHandle(hf);
    }
}

static bool RegGetString(HKEY root, const wchar_t* subKey, const wchar_t* valName, std::wstring& out) {
    DWORD size = 0;
    if (RegGetValueW(root, subKey, valName, RRF_RT_REG_SZ, nullptr, nullptr, &size) != ERROR_SUCCESS || size == 0) return false;
    std::wstring buf(size / sizeof(wchar_t) + 1, L'\0');
    if (RegGetValueW(root, subKey, valName, RRF_RT_REG_SZ, nullptr, &buf[0], &size) != ERROR_SUCCESS) return false;
    size_t len = wcslen(buf.c_str());
    out.assign(buf.c_str(), len);
    return true;
}

static int GetInstallerAutoStartPreference() {
    DWORD v = 0, sz = sizeof(v);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\MemoryOrb", L"AutoStartPreference", RRF_RT_REG_DWORD, nullptr, &v, &sz) == ERROR_SUCCESS)
        return (int)v;
    return -1;
}

static bool IsAutoStartEnabled() {
    std::wstring val;
    if (!RegGetString(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"MemoryOrb", val) || val.empty()) return false;
    BYTE bytes[16] = {0};
    DWORD sz = sizeof(bytes);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run", L"MemoryOrb", RRF_RT_REG_BINARY, nullptr, bytes, &sz) == ERROR_SUCCESS && sz > 0)
        return bytes[0] == 2;
    return true;
}

static void SetAutoStart(bool enable) {
    HKEY runKey = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, nullptr, 0, KEY_SET_VALUE, nullptr, &runKey, nullptr) == ERROR_SUCCESS) {
        if (enable) {
            wchar_t exePath[MAX_PATH] = {0};
            GetModuleFileNameW(nullptr, exePath, MAX_PATH);
            std::wstring val = L"\"" + std::wstring(exePath) + L"\"";
            RegSetValueExW(runKey, L"MemoryOrb", 0, REG_SZ, (const BYTE*)val.c_str(), (DWORD)((val.size() + 1) * sizeof(wchar_t)));
        } else {
            RegDeleteValueW(runKey, L"MemoryOrb");
        }
        RegCloseKey(runKey);
    }

    HKEY apKey = nullptr;
    if (enable) {
        if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run", 0, nullptr, 0, KEY_SET_VALUE, nullptr, &apKey, nullptr) == ERROR_SUCCESS) {
            BYTE enabledBytes[12] = {2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
            RegSetValueExW(apKey, L"MemoryOrb", 0, REG_BINARY, enabledBytes, sizeof(enabledBytes));
            RegCloseKey(apKey);
        }
    } else {
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run", 0, KEY_SET_VALUE, &apKey) == ERROR_SUCCESS) {
            RegDeleteValueW(apKey, L"MemoryOrb");
            RegCloseKey(apKey);
        }
    }
}

static MemStatus GetMemStatus() {
    MEMORYSTATUSEX ms{sizeof(ms)};
    MemStatus s;
    if (GlobalMemoryStatusEx(&ms)) {
        s.TotalGB = ms.ullTotalPhys / (1024.0 * 1024.0 * 1024.0);
        s.AvailGB = ms.ullAvailPhys / (1024.0 * 1024.0 * 1024.0);
        s.LoadPct = (int)std::min<DWORD>(100, std::max<DWORD>(0, ms.dwMemoryLoad));
    }
    return s;
}

static double GetDpiScale() {
    if (!g_hwnd) return 1.5;
    UINT dpi = GetDpiForWindow(g_hwnd);
    return dpi == 0 ? 1.5 : dpi / 96.0;
}

static void MoveWindowPhys(int x, int y) {
    if (g_hwnd) SetWindowPos(g_hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

static RECT GetWindowRectPhys() {
    RECT r{0,0,0,0};
    if (g_hwnd) GetWindowRect(g_hwnd, &r);
    return r;
}

static RECT GetWorkAreaAt(int x, int y) {
    HMONITOR mon = MonitorFromPoint(POINT{x, y}, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof(mi)};
    if (GetMonitorInfoW(mon, &mi)) return mi.rcWork;
    return RECT{0, 0, 1920, 1040};
}

static RECT GetWorkAreaOfMonitor(HMONITOR mon) {
    MONITORINFO mi{sizeof(mi)};
    if (mon && GetMonitorInfoW(mon, &mi)) return mi.rcWork;
    RECT r = GetWindowRectPhys();
    return GetWorkAreaAt((r.left + r.right) / 2, (r.top + r.bottom) / 2);
}

static RECT GetPrimaryWorkArea() {
    MONITORINFO mi{sizeof(mi)};
    HMONITOR mon = MonitorFromPoint(POINT{1, 1}, MONITOR_DEFAULTTONEAREST);
    if (GetMonitorInfoW(mon, &mi)) return mi.rcWork;
    return RECT{0, 0, 2560, 1392};
}

static bool IsValidSide(const std::wstring& s) {
    return s == L"left" || s == L"right" || s == L"top" || s == L"bottom";
}

static int ToStripSide(const std::wstring& side) {
    if (side == L"left") return 0;
    if (side == L"right") return 1;
    if (side == L"top") return 2;
    return 3;
}

static double EaseOutCubic(double t) { return 1 - std::pow(1 - t, 3); }
static double EaseInOutCubic(double t) { return t < 0.5 ? 4 * t * t * t : 1 - std::pow(-2 * t + 2, 3) / 2; }
static double EaseOutQuart(double t) { return 1 - std::pow(1 - t, 4); }

static void CancelTween() {
    g_tweenActive = false;
    g_tweenDone = nullptr;
}

static void StartTween(int ex, int ey, int durMs, int easeKind, std::function<void()> done) {
    CancelTween();
    RECT r = GetWindowRectPhys();
    if (std::abs(r.left - ex) < 1 && std::abs(r.top - ey) < 1) {
        if (done) done();
        return;
    }
    g_tweenSX = r.left; g_tweenSY = r.top;
    g_tweenEX = ex; g_tweenEY = ey;
    g_tweenDur = std::max(1, durMs);
    g_tweenEaseKind = easeKind;
    g_tweenDone = std::move(done);
    g_tweenStartTick = GetTickCount64();
    g_tweenActive = true;
}

static void UpdateTween() {
    if (!g_tweenActive) return;
    double t = (double)(GetTickCount64() - g_tweenStartTick) / (double)g_tweenDur;
    double tc = std::max(0.0, std::min(1.0, t));
    double ev = tc;
    if (g_tweenEaseKind == 0) ev = EaseOutCubic(tc);
    else if (g_tweenEaseKind == 1) ev = EaseInOutCubic(tc);
    else if (g_tweenEaseKind == 2) ev = EaseOutQuart(tc);
    int x = (int)llround(g_tweenSX + (g_tweenEX - g_tweenSX) * ev);
    int y = (int)llround(g_tweenSY + (g_tweenEY - g_tweenSY) * ev);
    MoveWindowPhys(x, y);
    if (t >= 1.0) {
        auto done = g_tweenDone;
        CancelTween();
        if (done) done();
    }
}

static void BringToFrontNoActivate() {
    if (!g_hwnd) return;
    SetWindowPos(g_hwnd, g_topmost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
        SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

static void SendDockVisual() {
    if (g_dockSide.empty()) return;
    std::wstring json = std::wstring(L"{\"type\":\"dockVisual\",\"collapsed\":") + (g_isCollapsed ? L"true" : L"false") +
        L",\"stripSide\":" + std::to_wstring(ToStripSide(g_dockSide)) + L"}";
    PostToJs(json);
}

static void SendEdgeHint(const std::wstring& side) {
    if (g_lastEdgeHint == side) return;
    g_lastEdgeHint = side;
    PostToJs(L"{\"type\":\"edgeHint\",\"side\":" + JsonEscape(side) + L"}");
}

static void PushMemStatus() {
    if (!g_jsReady || g_cleaning) return;
    MemStatus s = GetMemStatus();
    std::wstring json = L"{\"type\":\"mem\",\"pct\":" + std::to_wstring(s.LoadPct) +
        L",\"availGB\":" + FmtDouble(s.AvailGB, 1) + L",\"totalGB\":" + FmtDouble(s.TotalGB, 1) + L"}";
    PostToJs(json);
}

static void ClampAnchor(const RECT& wa, const RECT& r) {
    double w = r.right - r.left, h = r.bottom - r.top;
    if (g_dockSide == L"left" || g_dockSide == L"right") {
        double mn = wa.top + h / 2.0, mx = wa.bottom - h / 2.0;
        g_anchorTang = (mx >= mn) ? std::max(mn, std::min(mx, g_anchorTang)) : (wa.top + wa.bottom) / 2.0;
    } else {
        double mn = wa.left + w / 2.0, mx = wa.right - w / 2.0;
        g_anchorTang = (mx >= mn) ? std::max(mn, std::min(mx, g_anchorTang)) : (wa.left + wa.right) / 2.0;
    }
}

static std::pair<int, int> GetDockPosPhys(const std::wstring& side) {
    RECT r = GetWindowRectPhys();
    RECT wa = GetWorkAreaOfMonitor(g_dockMonitor);
    int w = r.right - r.left, h = r.bottom - r.top;
    ClampAnchor(wa, r);
    if (side == L"left") return {wa.left, (int)llround(g_anchorTang - h / 2.0)};
    if (side == L"right") return {wa.right - w, (int)llround(g_anchorTang - h / 2.0)};
    if (side == L"top") return {(int)llround(g_anchorTang - w / 2.0), wa.top};
    return {(int)llround(g_anchorTang - w / 2.0), wa.bottom - h};
}

static void CollapseToStrip() {
    if (g_dockSide.empty()) return;
    CancelTween();
    g_isCollapsed = true;
    g_stripExitArmed = false;
    g_leaveMs = 0;
    SendDockVisual();
    SaveConfigNow();
}

static void ExpandFromDock() {
    if (g_dockSide.empty()) return;
    CancelTween();
    g_isCollapsed = false;
    g_stripExitArmed = false;
    g_leaveMs = 0;
    BringToFrontNoActivate();
    SendDockVisual();
    SaveConfigNow();
}

static std::pair<int, int> GetUnDockFloatPos() {
    RECT r = GetWindowRectPhys();
    RECT wa = GetWorkAreaOfMonitor(g_dockMonitor);
    double dpi = GetDpiScale();
    int margin = (int)(36 * dpi);
    int w = r.right - r.left, h = r.bottom - r.top;
    int minX = (int)wa.left + margin, maxX = minX;
    maxX = std::max(minX, (int)wa.right - w - margin);
    int minY = (int)wa.top + margin, maxY = minY;
    maxY = std::max(minY, (int)wa.bottom - h - margin);
    int tx = std::max(minX, std::min(maxX, (int)r.left));
    int ty = std::max(minY, std::min(maxY, (int)r.top));
    return {tx, ty};
}

static void UnDockKeepFloating() {
    CancelTween();
    g_dockSide.clear();
    g_isCollapsed = false;
    g_leaveMs = 0;
    PostToJs(L"{\"type\":\"dockVisual\",\"collapsed\":false,\"stripSide\":1}");
    auto p = GetUnDockFloatPos();
    StartTween(p.first, p.second, 320, 0, []() { SaveConfigNow(); });
}

static void EnsureInsideWorkArea() {
    RECT r = GetWindowRectPhys();
    RECT wa = GetWorkAreaAt((r.left + r.right) / 2, (r.top + r.bottom) / 2);
    int w = r.right - r.left, h = r.bottom - r.top;
    int minX = (int)wa.left, maxX = std::max((int)wa.left, (int)wa.right - w);
    int minY = (int)wa.top, maxY = std::max((int)wa.top, (int)wa.bottom - h);
    int nx = std::max(minX, std::min(maxX, (int)r.left));
    int ny = std::max(minY, std::min(maxY, (int)r.top));
    if (nx != r.left || ny != r.top) StartTween(nx, ny, 200, 0, []() { SaveConfigNow(); });
    else SaveConfigNow();
}

static void DockToEdge(const std::wstring& side) {
    g_dockSide = side;
    g_isCollapsed = false;
    g_leaveMs = 0;

    RECT r = GetWindowRectPhys();
    g_dockMonitor = MonitorFromPoint(POINT{(r.left + r.right) / 2, (r.top + r.bottom) / 2}, MONITOR_DEFAULTTONEAREST);
    RECT wa = GetWorkAreaOfMonitor(g_dockMonitor);

    if (side == L"left" || side == L"right") g_anchorTang = r.top + (r.bottom - r.top) / 2.0;
    else g_anchorTang = r.left + (r.right - r.left) / 2.0;

    ClampAnchor(wa, r);
    SendDockVisual();
    SaveConfigNow();

    auto p = GetDockPosPhys(side);
    StartTween(p.first, p.second, 180, 0, []() { CollapseToStrip(); });
}

static void DockToNearestEdge() {
    RECT r = GetWindowRectPhys();
    RECT wa = GetWorkAreaAt((r.left + r.right) / 2, (r.top + r.bottom) / 2);
    double dLeft = std::abs(r.left - wa.left);
    double dRight = std::abs(r.right - wa.right);
    double dTop = std::abs(r.top - wa.top);
    double dBottom = std::abs(r.bottom - wa.bottom);
    std::wstring best = L"left"; double minD = dLeft;
    if (dRight < minD) { minD = dRight; best = L"right"; }
    if (dTop < minD) { minD = dTop; best = L"top"; }
    if (dBottom < minD) { minD = dBottom; best = L"bottom"; }
    DockToEdge(best);
}

static void CaptureDragBaseline() {
    POINT cur{0, 0};
    GetCursorPos(&cur);
    RECT r = GetWindowRectPhys();
    g_downCursorX = cur.x;
    g_downCursorY = cur.y;
    g_downWinX = r.left;
    g_downWinY = r.top;
}

static void ApplyDragMove() {
    POINT cur{0, 0};
    GetCursorPos(&cur);
    int tx = g_downWinX + (cur.x - g_downCursorX);
    int ty = g_downWinY + (cur.y - g_downCursorY);
    RECT r = GetWindowRectPhys();
    int w = r.right - r.left, h = r.bottom - r.top;
    RECT wa = GetWorkAreaAt(cur.x, cur.y);
    double dpi = GetDpiScale();
    double snap = 22 * dpi;

    std::wstring hint;
    double bestSnapDist = 1e18;
    double dl = std::abs(tx - wa.left), dr = std::abs((tx + w) - wa.right);
    double dt = std::abs(ty - wa.top), db = std::abs((ty + h) - wa.bottom);

    if (dl <= snap && dl < bestSnapDist) { tx = wa.left; bestSnapDist = dl; hint = L"left"; }
    if (dr <= snap && dr < bestSnapDist) { tx = wa.right - w; bestSnapDist = dr; hint = L"right"; }
    if (dt <= snap && dt < bestSnapDist) { ty = wa.top; bestSnapDist = dt; hint = L"top"; }
    if (db <= snap && db < bestSnapDist) { ty = wa.bottom - h; bestSnapDist = db; hint = L"bottom"; }

    int minTx = (int)wa.left, minTy = (int)wa.top;
    int maxTx = (int)wa.right - w; if (maxTx < minTx) maxTx = minTx;
    int maxTy = (int)wa.bottom - h; if (maxTy < minTy) maxTy = minTy;
    tx = std::max(minTx, std::min(maxTx, tx));
    ty = std::max(minTy, std::min(maxTy, ty));

    if (hint.empty()) {
        if (std::abs(tx - wa.left) < 2) hint = L"left";
        else if (std::abs(tx - maxTx) < 2) hint = L"right";
        else if (std::abs(ty - wa.top) < 2) hint = L"top";
        else if (std::abs(ty - maxTy) < 2) hint = L"bottom";
    }

    MoveWindowPhys(tx, ty);
    SendEdgeHint(hint);
}

static void EndDrag() {
    g_isDragging = false;
    SendEdgeHint(L"");
    RECT r = GetWindowRectPhys();
    RECT wa = GetWorkAreaAt((r.left + r.right) / 2, (r.top + r.bottom) / 2);
    double dpi = GetDpiScale();
    double threshold = 32 * dpi;

    double dLeft = std::abs(r.left - wa.left), dRight = std::abs(r.right - wa.right);
    double dTop = std::abs(r.top - wa.top), dBottom = std::abs(r.bottom - wa.bottom);
    std::wstring best = L"left"; double minD = dLeft;
    if (dRight < minD) { minD = dRight; best = L"right"; }
    if (dTop < minD) { minD = dTop; best = L"top"; }
    if (dBottom < minD) { minD = dBottom; best = L"bottom"; }

    if (minD <= threshold) {
        DockToEdge(best);
    } else {
        g_dockSide.clear();
        g_isCollapsed = false;
        g_leaveMs = 0;
        EnsureInsideWorkArea();
        PostToJs(L"{\"type\":\"dockVisual\",\"collapsed\":false,\"stripSide\":1}");
        SaveConfigNow();
    }
}

static bool IsSkipProcessName(const std::wstring& nameW) {
    std::wstring n = nameW;
    std::transform(n.begin(), n.end(), n.begin(), [](wchar_t c) { return (wchar_t)towlower(c); });
    static const wchar_t* skip[] = {
        L"idle.exe", L"system", L"registry", L"memory compression", L"secure system",
        L"smss.exe", L"csrss.exe", L"wininit.exe", L"winlogon.exe", L"lsass.exe",
        L"services.exe", L"fontdrvhost.exe", L"dwm.exe"
    };
    for (auto s : skip) if (n == s) return true;
    if (n.size() >= 4 && n.compare(n.size() - 4, 4, L".exe") == 0) {
        std::wstring withoutExe = n.substr(0, n.size() - 4);
        for (auto s : skip) if (withoutExe == s) return true;
    }
    return false;
}

static void CleanWorkerProc(HWND hwnd) {
    MemStatus before = GetMemStatus();
    int selfPid = (int)GetCurrentProcessId();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe{sizeof(pe)};
        if (Process32FirstW(snap, &pe)) {
            do {
                DWORD pid = pe.th32ProcessID;
                if (pid <= 4 || (int)pid == selfPid || IsSkipProcessName(pe.szExeFile)) continue;
                HANDLE hp = OpenProcess(PROCESS_SET_QUOTA | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
                if (!hp) hp = OpenProcess(PROCESS_SET_QUOTA, FALSE, pid);
                if (hp) {
                    if (!EmptyWorkingSet(hp)) SetProcessWorkingSetSize(hp, (SIZE_T)-1, (SIZE_T)-1);
                    CloseHandle(hp);
                }
            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);
    }
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
    Sleep(140);
    MemStatus after = GetMemStatus();
    CleanDoneData* data = new CleanDoneData();
    data->AfterPct = after.LoadPct;
    data->FreedGB = std::max(0.0, after.AvailGB - before.AvailGB);
    data->AvailGB = after.AvailGB;
    data->TotalGB = after.TotalGB;
    if (!PostMessageW(hwnd, WM_APP_CLEAN_DONE, 0, (LPARAM)data)) delete data;
}

static void TriggerClean() {
    if (g_cleaning) return;
    if (g_isCollapsed && !g_dockSide.empty()) {
        ExpandFromDock();
        g_pendingCleanAt = GetTickCount64() + 420;
        return;
    }
    g_cleaning = true;
    g_cleanStartTick = GetTickCount64();
    MemStatus before = GetMemStatus();
    PostToJs(L"{\"type\":\"startClean\",\"beforePct\":" + std::to_wstring(before.LoadPct) + L"}");
    HWND h = g_hwnd;
    std::thread(CleanWorkerProc, h).detach();
}

static void ShowContextMenu() {
    if (g_menuOpen) return;
    g_menuOpen = true;
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, 1, L"立即清理内存");
    AppendMenuW(menu, MF_STRING, 2, g_dockSide.empty() ? L"贴边收起成霞光" : L"取消贴边并展开");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (IsAutoStartEnabled() ? MF_CHECKED : MF_UNCHECKED), 3, L"开机自动启动");
    AppendMenuW(menu, MF_STRING | (g_topmost ? MF_CHECKED : MF_UNCHECKED), 4, L"始终置顶显示");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 5, L"退出");

    POINT pt{0, 0};
    GetCursorPos(&pt);
    int cmd = (int)TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_LEFTBUTTON, pt.x, pt.y, g_hwnd, nullptr);
    DestroyMenu(menu);
    g_menuOpen = false;
    g_leaveMs = 0;

    switch (cmd) {
        case 1: TriggerClean(); break;
        case 2: if (!g_dockSide.empty()) UnDockKeepFloating(); else DockToNearestEdge(); break;
        case 3: SetAutoStart(!IsAutoStartEnabled()); break;
        case 4:
            g_topmost = !g_topmost;
            BringToFrontNoActivate();
            SaveConfigNow();
            break;
        case 5: PostMessageW(g_hwnd, WM_CLOSE, 0, 0); break;
        default: break;
    }
}

static void OnTick(ULONGLONG now) {
    if (g_pendingCleanAt && now >= g_pendingCleanAt) {
        g_pendingCleanAt = 0;
        TriggerClean();
    }
    if (g_cleaning && (now - g_cleanStartTick) > 8000) {
        g_cleaning = false;
        PushMemStatus();
    }
    if (now - g_lastMemMs >= 1000) {
        g_lastMemMs = now;
        PushMemStatus();
    }

    ULONGLONG dtRaw = now - g_lastTickMs;
    g_lastTickMs = now;
    double dtMs = (dtRaw == 0 || dtRaw > 1000) ? 28.0 : (double)dtRaw;

    if (g_menuOpen || g_isDragging || g_tweenActive || !g_hwnd) return;

    POINT cur{0, 0};
    GetCursorPos(&cur);
    RECT r = GetWindowRectPhys();
    double dpi = GetDpiScale();

    if (g_isCollapsed && !g_dockSide.empty()) {
        RECT wa = GetWorkAreaOfMonitor(g_dockMonitor);
        double cy = r.top + (r.bottom - r.top) / 2.0;
        double cx = r.left + (r.right - r.left) / 2.0;
        double stripScale = (r.right - r.left) / (240.0 * dpi);
        double band = std::max(14 * dpi * stripScale, 9 * dpi);
        double halfLen = std::max(94 * dpi * stripScale, 38 * dpi);

        auto inBand = [&](double b, double hl) {
            if (g_dockSide == L"left") return cur.x >= wa.left - 1 && cur.x <= wa.left + b && std::abs(cur.y - cy) <= hl;
            if (g_dockSide == L"right") return cur.x <= wa.right + 1 && cur.x >= wa.right - b && std::abs(cur.y - cy) <= hl;
            if (g_dockSide == L"top") return cur.y >= wa.top - 1 && cur.y <= wa.top + b && std::abs(cur.x - cx) <= hl;
            if (g_dockSide == L"bottom") return cur.y <= wa.bottom + 1 && cur.y >= wa.bottom - b && std::abs(cur.x - cx) <= hl;
            return false;
        };

        bool inside = inBand(band, halfLen);
        bool inWide = inBand(band + 5 * dpi, halfLen + 10 * dpi);
        if (!inWide) g_stripExitArmed = true;
        if (inside && g_stripExitArmed) {
            g_stripExitArmed = false;
            ExpandFromDock();
        }
    } else if (!g_dockSide.empty()) {
        double pad = 4 * dpi;
        bool inside = cur.x >= r.left - pad && cur.x <= r.right + pad && cur.y >= r.top - pad && cur.y <= r.bottom + pad;
        if (inside || g_cleaning) g_leaveMs = 0;
        else g_leaveMs += dtMs;
        if (g_leaveMs >= 700) {
            g_leaveMs = 0;
            CollapseToStrip();
        }
    }
}

static bool IsPositionVisible(int x, int y, int w, int h) {
    RECT wa = GetWorkAreaAt(x + w / 2, y + h / 2);
    return x + w > wa.left - 100 && x < wa.right + 100 && y + h > wa.top - 100 && y < wa.bottom + 100;
}

static void OnWebMessage(const std::wstring& json) {
    std::wstring type = GetJsonString(json, L"type");
    if (type == L"ready") {
        g_jsReady = true;
        BringToFrontNoActivate();
        MemStatus s = GetMemStatus();
        int stripSide = g_dockSide.empty() ? 1 : ToStripSide(g_dockSide);
        std::wstring msg = L"{\"type\":\"init\",\"pct\":" + std::to_wstring(s.LoadPct) +
            L",\"availGB\":" + FmtDouble(s.AvailGB, 1) + L",\"totalGB\":" + FmtDouble(s.TotalGB, 1) +
            L",\"collapsed\":" + (g_isCollapsed ? L"true" : L"false") +
            L",\"stripSide\":" + std::to_wstring(stripSide) + L"}";
        PostToJs(msg);
    } else if (type == L"pointerDown") {
        CaptureDragBaseline();
    } else if (type == L"dragStart") {
        g_isDragging = true;
        CancelTween();
        if (g_isCollapsed) {
            g_isCollapsed = false;
            SendDockVisual();
        }
        g_leaveMs = 0;
    } else if (type == L"dragMove") {
        if (g_isDragging) ApplyDragMove();
    } else if (type == L"dragEnd") {
        if (g_isDragging) EndDrag();
    } else if (type == L"dragCancel") {
        if (g_isDragging) {
            g_isDragging = false;
            SendEdgeHint(L"");
            EnsureInsideWorkArea();
            SaveConfigNow();
        }
    } else if (type == L"click") {
        if (!g_menuOpen) TriggerClean();
    } else if (type == L"stripClick") {
        if (g_isCollapsed) ExpandFromDock();
    } else if (type == L"contextMenu") {
        PostMessageW(g_hwnd, WM_APP_SHOW_MENU, 0, 0);
    } else if (type == L"cleanAnimDone") {
        g_cleaning = false;
        PushMemStatus();
    } else if (type == L"jsError") {
        AppendLog(L"error.log", L"JS: " + GetJsonString(json, L"msg"));
    }
}

static void InitWebView() {
    std::wstring dataDir = GetAppDataDir() + L"\\WebView2Data";
    CreateDirectoryW(dataDir.c_str(), nullptr);

    auto options = Make<CoreWebView2EnvironmentOptions>();
    options->put_AdditionalBrowserArguments(L"--disable-background-timer-throttling --disable-renderer-backgrounding --disable-features=CalculateNativeWinOcclusion");

    HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(nullptr, dataDir.c_str(), options.Get(),
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
                if (FAILED(result) || !env) {
                    AppendLog(L"error.log", L"CreateCoreWebView2Environment failed hr=" + std::to_wstring(result));
                    return E_FAIL;
                }
                g_env = env;
                ComPtr<ICoreWebView2Environment3> env3;
                if (FAILED(env->QueryInterface(IID_PPV_ARGS(&env3))) || !env3) {
                    AppendLog(L"error.log", L"ICoreWebView2Environment3 unavailable");
                    return E_NOINTERFACE;
                }
                env3->CreateCoreWebView2CompositionController(g_hwnd,
                    Callback<ICoreWebView2CreateCoreWebView2CompositionControllerCompletedHandler>(
                        [](HRESULT result, ICoreWebView2CompositionController* cc) -> HRESULT {
                            if (FAILED(result) || !cc) {
                                AppendLog(L"error.log", L"CreateCoreWebView2CompositionController failed hr=" + std::to_wstring(result));
                                return E_FAIL;
                            }
                            g_compController = cc;
                            if (FAILED(cc->QueryInterface(IID_PPV_ARGS(&g_controller))) || !g_controller) {
                                AppendLog(L"error.log", L"Controller QI failed");
                                return E_NOINTERFACE;
                            }

                            g_compController->put_RootVisualTarget(g_wvVisual.Get());
                            g_dcompDevice->Commit();

                            ComPtr<ICoreWebView2Controller2> c2;
                            if (SUCCEEDED(g_controller->QueryInterface(IID_PPV_ARGS(&c2))) && c2)
                                c2->put_DefaultBackgroundColor(COREWEBVIEW2_COLOR{0, 0, 0, 0});

                            g_controller->put_IsVisible(TRUE);
                            RECT client{0, 0, 0, 0};
                            GetClientRect(g_hwnd, &client);
                            g_controller->put_Bounds(client);
                            g_controller->put_ZoomFactor(1.0);

                            g_compController->add_CursorChanged(
                                Callback<ICoreWebView2CursorChangedEventHandler>(
                                    [](ICoreWebView2CompositionController* sender, IUnknown*) -> HRESULT {
                                        HCURSOR cursor = nullptr;
                                        if (SUCCEEDED(sender->get_Cursor(&cursor)) && cursor)
                                            SetClassLongPtrW(g_hwnd, GCLP_HCURSOR, (LONG_PTR)cursor);
                                        return S_OK;
                                    }).Get(), nullptr);

                            if (FAILED(g_controller->get_CoreWebView2(&g_webview)) || !g_webview) {
                                AppendLog(L"error.log", L"get_CoreWebView2 failed");
                                return E_FAIL;
                            }

                            ComPtr<ICoreWebView2Settings> settings;
                            if (SUCCEEDED(g_webview->get_Settings(&settings)) && settings) {
                                settings->put_AreDefaultContextMenusEnabled(FALSE);
                                settings->put_IsStatusBarEnabled(FALSE);
                                settings->put_AreDevToolsEnabled(FALSE);
                                settings->put_IsZoomControlEnabled(FALSE);
                                ComPtr<ICoreWebView2Settings3> s3;
                                if (SUCCEEDED(settings->QueryInterface(IID_PPV_ARGS(&s3))) && s3)
                                    s3->put_AreBrowserAcceleratorKeysEnabled(FALSE);
                            }

                            g_webview->AddWebResourceRequestedFilter(L"https://memoryorb.local/*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
                            g_webview->add_WebResourceRequested(
                                Callback<ICoreWebView2WebResourceRequestedEventHandler>(
                                    [](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
                                        HRSRC hRes = FindResourceW(g_hInst, MAKEINTRESOURCEW(IDR_HTML), RT_RCDATA);
                                        if (!hRes) return S_OK;
                                        HGLOBAL hGlob = LoadResource(g_hInst, hRes);
                                        if (!hGlob) return S_OK;
                                        DWORD sz = SizeofResource(g_hInst, hRes);
                                        const void* data = LockResource(hGlob);
                                        if (!data || sz == 0) return S_OK;
                                        ComPtr<IStream> stream(SHCreateMemStream((const BYTE*)data, (UINT)sz));
                                        if (!stream) return E_FAIL;
                                        ComPtr<ICoreWebView2WebResourceResponse> resp;
                                        if (SUCCEEDED(g_env->CreateWebResourceResponse(stream.Get(), 200, L"OK",
                                            L"Content-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nAccess-Control-Allow-Origin: *", &resp)) && resp) {
                                            args->put_Response(resp.Get());
                                        }
                                        return S_OK;
                                    }).Get(), nullptr);

                            g_webview->add_NavigationStarting(
                                Callback<ICoreWebView2NavigationStartingEventHandler>(
                                    [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
                                        LPWSTR uri = nullptr;
                                        if (SUCCEEDED(args->get_Uri(&uri)) && uri) {
                                            const wchar_t* prefix = L"https://memoryorb.local/";
                                            if (_wcsnicmp(uri, prefix, wcslen(prefix)) != 0)
                                                args->put_Cancel(TRUE);
                                            CoTaskMemFree(uri);
                                        }
                                        return S_OK;
                                    }).Get(), nullptr);

                            g_webview->add_WebMessageReceived(
                                Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                                    [](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                                        LPWSTR json = nullptr;
                                        if (SUCCEEDED(args->get_WebMessageAsJson(&json)) && json) {
                                            OnWebMessage(json);
                                            CoTaskMemFree(json);
                                        }
                                        return S_OK;
                                    }).Get(), nullptr);

                            const wchar_t* errHook =
                                L"window.addEventListener('error',function(e){try{chrome.webview.postMessage({type:'jsError',msg:String(e.message||e)+' @'+String(e.filename)+':'+String(e.lineno)});}catch(_){}});"
                                L"window.addEventListener('unhandledrejection',function(e){try{chrome.webview.postMessage({type:'jsError',msg:'rejection: '+String(e.reason)});}catch(_){}});"
                                L"(function(){var ce=console.error;console.error=function(){try{chrome.webview.postMessage({type:'jsError',msg:Array.prototype.slice.call(arguments).map(String).join(' ')});}catch(_){}ce.apply(console,arguments);};})();";
                            g_webview->AddScriptToExecuteOnDocumentCreated(errHook,
                                Callback<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>(
                                    [](HRESULT, LPCWSTR) -> HRESULT { return S_OK; }).Get());

                            g_webview->Navigate(L"https://memoryorb.local/index.html");
                            return S_OK;
                        }).Get());
                return S_OK;
            }).Get());

    if (FAILED(hr)) AppendLog(L"error.log", L"CreateCoreWebView2EnvironmentWithOptions returned hr=" + std::to_wstring(hr));
}

static bool ForwardMouseMsg(UINT msg) {
    switch (msg) {
        case WM_MOUSEMOVE:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
        case WM_XBUTTONDOWN:
        case WM_XBUTTONUP:
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
        case WM_MOUSELEAVE:
            return true;
        default:
            return false;
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_ERASEBKGND:
            return 1;
        case WM_CONTEXTMENU:
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(hwnd, &ps);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOVE:
            if (g_controller) g_controller->NotifyParentWindowPositionChanged();
            break;
        case WM_SIZE:
            if (g_controller) {
                RECT c{0, 0, 0, 0};
                GetClientRect(hwnd, &c);
                g_controller->put_Bounds(c);
            }
            break;
        case WM_DPICHANGED: {
            RECT* prc = (RECT*)lParam;
            if (prc) SetWindowPos(hwnd, nullptr, prc->left, prc->top, prc->right - prc->left, prc->bottom - prc->top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN:
        case WM_XBUTTONDOWN:
            if (!g_mouseCaptured) {
                SetCapture(hwnd);
                g_mouseCaptured = true;
            }
            break;
        case WM_CAPTURECHANGED:
            g_mouseCaptured = false;
            break;
        default:
            break;
    }

    if (ForwardMouseMsg(msg)) {
        if (msg == WM_MOUSEMOVE && !g_mouseTracking) {
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            g_mouseTracking = true;
        } else if (msg == WM_MOUSELEAVE) {
            g_mouseTracking = false;
        }

        POINT p{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        if (msg == WM_MOUSEWHEEL || msg == WM_MOUSEHWHEEL) ScreenToClient(hwnd, &p);
        if (msg == WM_MOUSELEAVE) { p.x = 0; p.y = 0; }

        UINT32 data = 0;
        if (msg == WM_MOUSEWHEEL || msg == WM_MOUSEHWHEEL) data = GET_WHEEL_DELTA_WPARAM(wParam);
        else if (msg == WM_XBUTTONDOWN || msg == WM_XBUTTONUP) data = GET_XBUTTON_WPARAM(wParam);

        if (g_compController) {
            g_compController->SendMouseInput((COREWEBVIEW2_MOUSE_EVENT_KIND)msg,
                (COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS)GET_KEYSTATE_WPARAM(wParam), data, p);
        }

        if (msg == WM_LBUTTONUP || msg == WM_RBUTTONUP || msg == WM_MBUTTONUP || msg == WM_XBUTTONUP) {
            if (GetCapture() == hwnd) ReleaseCapture();
            g_mouseCaptured = false;
        }
        return 0;
    }

    switch (msg) {
        case WM_APP_SHOW_MENU:
            ShowContextMenu();
            return 0;
        case WM_APP_CLEAN_DONE: {
            CleanDoneData* d = (CleanDoneData*)lParam;
            if (d) {
                std::wstring msgJson = L"{\"type\":\"cleanResult\",\"afterPct\":" + std::to_wstring(d->AfterPct) +
                    L",\"freedGB\":" + FmtDouble(d->FreedGB, 2) +
                    L",\"availGB\":" + FmtDouble(d->AvailGB, 1) +
                    L",\"totalGB\":" + FmtDouble(d->TotalGB, 1) + L"}";
                PostToJs(msgJson);
                delete d;
            }
            return 0;
        }
        case WM_QUERYENDSESSION:
            return TRUE;
        case WM_ENDSESSION:
            if (wParam) SaveConfigNow();
            return 0;
        case WM_CLOSE:
            SaveConfigNow();
            if (g_controller) g_controller->Close();
            if (g_dcompTarget) g_dcompTarget->SetRoot(nullptr);
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
    g_hInst = hInst;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    g_mutex = CreateMutexW(nullptr, TRUE, kMutexName);
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, kShowEventName);
        if (ev) {
            SetEvent(ev);
            CloseHandle(ev);
        }
        CoUninitialize();
        return 0;
    }
    g_showEvent = CreateEventW(nullptr, FALSE, FALSE, kShowEventName);

    EnsureAppDataDir();
    LoadConfig();

    HICON hIcon = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE);
    WNDCLASSEXW wc{sizeof(wc)};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = hIcon;
    wc.hIconSm = hIcon;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = kClassName;
    wc.hbrBackground = nullptr;
    RegisterClassExW(&wc);

    double sysDpi = GetDpiForSystem() / 96.0;
    int initW = (int)llround(120.0 * sysDpi);
    int initH = (int)llround(120.0 * sysDpi);

    g_hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        kClassName, kWindowTitle, WS_POPUP, 200, 200, initW, initH, nullptr, nullptr, hInst, nullptr);
    if (!g_hwnd) return 1;

    MARGINS margins{-1, -1, -1, -1};
    DwmExtendFrameIntoClientArea(g_hwnd, &margins);

    HMODULE hdcomp = LoadLibraryW(L"dcomp.dll");
    if (hdcomp) {
        auto fnCreate = (HRESULT (WINAPI*)(IUnknown*, REFIID, void**))GetProcAddress(hdcomp, "DCompositionCreateDevice2");
        if (fnCreate && SUCCEEDED(fnCreate(nullptr, IID_PPV_ARGS(&g_dcompDevice))) && g_dcompDevice) {
            g_dcompDevice->CreateTargetForHwnd(g_hwnd, TRUE, &g_dcompTarget);
            g_dcompDevice->CreateVisual(&g_rootVisual);
            g_dcompTarget->SetRoot(g_rootVisual.Get());
            g_dcompDevice->CreateVisual(&g_wvVisual);
            g_rootVisual->AddVisual(g_wvVisual.Get(), TRUE, nullptr);
        }
    }
    if (!g_dcompDevice) {
        AppendLog(L"error.log", L"DCompositionCreateDevice2 failed");
        return 1;
    }

    ShowWindow(g_hwnd, SW_SHOWNOACTIVATE);
    UpdateWindow(g_hwnd);

    double dpi = GetDpiScale();
    int w = (int)llround(120.0 * dpi), h = (int)llround(120.0 * dpi);

    if (!g_config.DockSide.empty() && IsValidSide(g_config.DockSide)) {
        g_dockSide = g_config.DockSide;
        int defX = GetPrimaryWorkArea().right - w - (int)(40 * dpi);
        int defY = GetPrimaryWorkArea().bottom - h - (int)(40 * dpi);
        int refX = g_config.HasLeft ? g_config.LeftPhys : defX;
        int refY = g_config.HasTop ? g_config.TopPhys : defY;
        g_dockMonitor = MonitorFromPoint(POINT{refX, refY}, MONITOR_DEFAULTTONEAREST);
        RECT wa = GetWorkAreaOfMonitor(g_dockMonitor);
        g_anchorTang = g_config.HasAnchor ? g_config.AnchorTang : ((g_dockSide == L"left" || g_dockSide == L"right") ? (wa.top + wa.bottom) / 2.0 : (wa.left + wa.right) / 2.0);
        g_isCollapsed = true;
        g_stripExitArmed = false;
        auto p = GetDockPosPhys(g_dockSide);
        MoveWindowPhys(p.first, p.second);
    } else if (g_config.HasLeft && g_config.HasTop && IsPositionVisible(g_config.LeftPhys, g_config.TopPhys, w, h)) {
        MoveWindowPhys(g_config.LeftPhys, g_config.TopPhys);
    } else {
        RECT wa = GetPrimaryWorkArea();
        MoveWindowPhys(wa.right - w - (int)(36 * dpi), wa.bottom - h - (int)(44 * dpi));
    }

    g_topmost = g_config.Topmost;
    BringToFrontNoActivate();

    if (!g_config.AutoStartInitialized) {
        int pref = GetInstallerAutoStartPreference();
        if (pref >= 0) {
            if (pref != 0) SetAutoStart(true);
        } else if (!IsAutoStartEnabled()) {
            SetAutoStart(true);
        }
        g_config.AutoStartInitialized = true;
    }
    SaveConfigNow();

    InitWebView();

    g_lastTickMs = GetTickCount64();
    g_lastMemMs = g_lastTickMs;

    bool quit = false;
    while (!quit) {
        DWORD timeout = g_tweenActive ? 8 : 25;
        DWORD handles = g_showEvent ? 1 : 0;
        HANDLE evHandle = g_showEvent ? g_showEvent : nullptr;
        DWORD wr = MsgWaitForMultipleObjects(handles, evHandle ? &evHandle : nullptr, FALSE, timeout, QS_ALLINPUT);
        if (handles && wr == WAIT_OBJECT_0) {
            if (g_isCollapsed) ExpandFromDock();
            BringToFrontNoActivate();
        }
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { quit = true; break; }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (quit) break;
        UpdateTween();
        OnTick(GetTickCount64());
    }

    if (g_webview) g_webview.Reset();
    if (g_controller) g_controller.Reset();
    if (g_compController) g_compController.Reset();
    if (g_dcompTarget) g_dcompTarget.Reset();
    if (g_rootVisual) g_rootVisual.Reset();
    if (g_wvVisual) g_wvVisual.Reset();
    if (g_dcompDevice) g_dcompDevice.Reset();
    if (g_showEvent) CloseHandle(g_showEvent);
    if (g_mutex) { ReleaseMutex(g_mutex); CloseHandle(g_mutex); }
    CoUninitialize();
    return 0;
}
