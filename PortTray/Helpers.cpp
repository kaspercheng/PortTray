#ifndef UNICODE
#define UNICODE
#endif

#ifndef UNICODE
#define _UNICODE
#endif

#include "Helpers.h"

#include <fstream>

static bool g_debug = false;
static std::wofstream g_log;

std::wstring GetExeDirectory()
{
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);

    std::wstring s = path;
    size_t pos = s.find_last_of(L"\\/");
    if (pos != std::wstring::npos)
        s = s.substr(0, pos + 1);

    return s;
}

std::wstring GetIniPath()
{
    return GetExeDirectory() + L"PortTray.ini";
}

void CenterWindowOnCurrentMonitor(HWND hWnd)
{
    RECT rc{};
    GetWindowRect(hWnd, &rc);

    int width = rc.right - rc.left;
    int height = rc.bottom - rc.top;

    POINT pt{};
    GetCursorPos(&pt);

    HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);

    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfo(hMon, &mi);

    RECT work = mi.rcWork;

    int x = work.left + ((work.right - work.left) - width) / 2;
    int y = work.top + ((work.bottom - work.top) - height) / 2;

    SetWindowPos(hWnd, nullptr, x, y, 0, 0, SWP_NOZORDER | SWP_NOSIZE);
}

void SetDebugEnabled(bool enabled)
{
    if (enabled == g_debug && (!enabled || g_log.is_open()))
        return;

    if (!enabled) {
        if (g_log.is_open()) {
            Log(L"PortTray debug logging stopped");
            g_log.close();
        }
        g_debug = false;
        return;
    }

    g_debug = true;

    if (!g_log.is_open()) {
        wchar_t tempPath[MAX_PATH]{};
        GetTempPathW(MAX_PATH, tempPath);

        std::wstring logPath = std::wstring(tempPath) + L"PortTray.log";
        g_log.open(logPath, std::ios::out | std::ios::trunc);

        if (g_log.is_open()) {
            Log(L"PortTray debug logging started");
            Log(L"Log path: " + logPath);
        }
    }
}

bool IsDebugEnabled()
{
    return g_debug;
}

void Log(const std::wstring& msg)
{
    if (!g_debug || !g_log.is_open())
        return;

    SYSTEMTIME st{};
    GetLocalTime(&st);

    wchar_t stamp[64]{};
    swprintf_s(
        stamp,
        L"[%04u-%02u-%02u %02u:%02u:%02u.%03u] ",
        st.wYear, st.wMonth, st.wDay,
        st.wHour, st.wMinute, st.wSecond, st.wMilliseconds
    );

    g_log << stamp << msg << std::endl;
}

void CloseDebugLog()
{
    if (g_log.is_open()) {
        Log(L"PortTray exiting");
        g_log.close();
    }
    g_debug = false;
}

std::wstring TwoDigit(int value)
{
    wchar_t buf[8]{};
    swprintf_s(buf, L"%02d", value);
    return buf;
}

void ReplaceAll(std::wstring& s, const std::wstring& from, const std::wstring& to)
{
    if (from.empty())
        return;

    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::wstring::npos) {
        s.replace(pos, from.length(), to);
        pos += to.length();
    }
}
