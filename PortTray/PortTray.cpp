#ifndef UNICODE
#define UNICODE
#endif

#ifndef UNICODE
#define _UNICODE
#endif

#include "PortTray.h"
#include "AboutBox.h"
#include "DeviceEnum.h"
#include "Helpers.h"
#include "PortCommand.h"
#include "Settings.h"

#include <shellapi.h>
#include <algorithm>
#include <cstdlib>
#include <map>
#include <vector>

#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "User32.lib")
#pragma comment(lib, "Advapi32.lib")

static HWND g_hwnd = nullptr;
static NOTIFYICONDATAW g_nid{};
static std::map<UINT, std::wstring> g_menuPortMap;
static HANDLE g_hSingletonMutex = nullptr;

static bool CommandLineHasDebugFlag(PWSTR cmdLine)
{
    std::wstring cmd = cmdLine ? cmdLine : L"";
    return cmd.find(L"--debug") != std::wstring::npos || cmd.find(L"/debug") != std::wstring::npos;
}

static void AddTrayIcon(HWND hwnd)
{
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = hwnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = LoadIcon(GetModuleHandle(nullptr), MAKEINTRESOURCE(IDI_PORTTRAY));
    if (!g_nid.hIcon)
        g_nid.hIcon = LoadIcon(nullptr, IDI_APPLICATION);

    wcscpy_s(g_nid.szTip, L"PortTray");
    Shell_NotifyIconW(NIM_ADD, &g_nid);
}

static void RemoveTrayIcon()
{
    Shell_NotifyIconW(NIM_DELETE, &g_nid);
}

static int GetComNumber(const std::wstring& portName)
{
    if (portName.size() > 3 && _wcsnicmp(portName.c_str(), L"COM", 3) == 0)
        return _wtoi(portName.c_str() + 3);

    return 999999;
}

static void AppendPortMenuItem(HMENU menu, UINT& id, const ChildDevice& child)
{
    UINT flags = child.portName.empty() ? (MF_STRING | MF_DISABLED) : MF_STRING;

    AppendMenuW(menu, flags, id, child.name.c_str());

    if (!child.portName.empty())
        g_menuPortMap[id] = child.portName;

    ++id;
}

static void ShowDynamicMenu(HWND hwnd)
{
    // Always collect real parent names. The setting only controls whether the
    // UI shows parent submenus or a flat top-level list sorted by parent.
    auto groups = BuildDeviceGroups();

    HMENU menu = CreatePopupMenu();
    g_menuPortMap.clear();

    AppendMenuW(menu, MF_STRING | MF_DISABLED, 0, L"List of com ports");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

    UINT id = ID_DEVICE_BASE;

    if (g_config.groupByParent) {
        for (const auto& pair : groups) {
            const DeviceGroup& group = pair.second;
            HMENU sub = CreatePopupMenu();

            for (const auto& child : group.children)
                AppendPortMenuItem(sub, id, child);

            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(sub), group.parentName.c_str());
        }
    } else {
        struct FlatItem {
            std::wstring parentName;
            ChildDevice child;
        };

        std::vector<FlatItem> flat;

        for (const auto& pair : groups) {
            const DeviceGroup& group = pair.second;

            for (const auto& child : group.children)
                flat.push_back({ group.parentName, child });
        }

        std::sort(flat.begin(), flat.end(), [](const FlatItem& a, const FlatItem& b) {
            int parentCmp = _wcsicmp(a.parentName.c_str(), b.parentName.c_str());
            if (parentCmp != 0)
                return parentCmp < 0;

            int aCom = GetComNumber(a.child.portName);
            int bCom = GetComNumber(b.child.portName);
            if (aCom != bCom)
                return aCom < bCom;

            return _wcsicmp(a.child.name.c_str(), b.child.name.c_str()) < 0;
        });

        for (const auto& item : flat)
            AppendPortMenuItem(menu, id, item.child);
    }

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);

    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, nullptr);
    DestroyMenu(menu);
}

static void ShowStaticMenu(HWND hwnd)
{
    HMENU menu = CreatePopupMenu();

    AppendMenuW(menu, MF_STRING, ID_TRAY_SETTINGS, L"Settings");
    AppendMenuW(menu, MF_STRING, ID_TRAY_ABOUT, L"About");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"Exit");

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);

    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, nullptr);
    DestroyMenu(menu);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE:
        AddTrayIcon(hwnd);
        return 0;

    case WM_TRAYICON:
        if (lParam == WM_LBUTTONUP) {
            ShowDynamicMenu(hwnd);
        } else if (lParam == WM_RBUTTONUP) {
            ShowStaticMenu(hwnd);
        }
        return 0;

    case WM_COMMAND:
    {
        UINT commandId = LOWORD(wParam);

        auto portIt = g_menuPortMap.find(commandId);
        if (portIt != g_menuPortMap.end()) {
            RunPortCommand(portIt->second);
            return 0;
        }

        switch (commandId) {
        case ID_TRAY_SETTINGS:
            DialogBoxW(GetModuleHandle(nullptr), MAKEINTRESOURCE(IDD_SETTINGS), hwnd, SettingsDlgProc);
            return 0;

        case ID_TRAY_ABOUT:
            DialogBoxW(GetModuleHandle(nullptr), MAKEINTRESOURCE(IDD_ABOUTBOX), hwnd, AboutDlgProc);
            return 0;

        case ID_TRAY_EXIT:
            DestroyWindow(hwnd);
            return 0;
        }
        return 0;
    }

    case WM_DESTROY:
        RemoveTrayIcon();
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static bool CreateSingletonMutex()
{
    g_hSingletonMutex = CreateMutexW(
        nullptr,
        TRUE,
        L"Global\\PortTraySingletonMutex"
    );

    if (!g_hSingletonMutex)
        return false;

    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(g_hSingletonMutex);
        g_hSingletonMutex = nullptr;
        return false;
    }

    return true;
}

int WINAPI wWinMain(
    _In_ HINSTANCE hInstance,
    _In_opt_ HINSTANCE hPrevInstance,
    _In_ PWSTR cmdLine,
    _In_ int nCmdShow
)
{
    if (!CreateSingletonMutex()) {
        MessageBoxW(
            nullptr,
            L"PortTray is already running.",
            L"PortTray",
            MB_OK | MB_ICONINFORMATION
        );

        return 0;
    }

    LoadConfig();
    SetDebugEnabled(g_config.debug || CommandLineHasDebugFlag(cmdLine));

    const wchar_t CLASS_NAME[] = L"PortTrayHiddenWindow";

    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;

    if (!RegisterClassW(&wc))
        return 1;

    g_hwnd = CreateWindowExW(
        0,
        CLASS_NAME,
        L"PortTray",
        0,
        0, 0, 0, 0,
        nullptr,
        nullptr,
        hInstance,
        nullptr);

    if (!g_hwnd)
        return 1;

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    CloseDebugLog();
    return 0;
}
