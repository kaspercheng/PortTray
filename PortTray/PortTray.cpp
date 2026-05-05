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
#include <map>

#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "User32.lib")
#pragma comment(lib, "Advapi32.lib")

static HWND g_hwnd = nullptr;
static NOTIFYICONDATAW g_nid{};
static std::map<UINT, std::wstring> g_menuPortMap;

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

static void ShowDynamicMenu(HWND hwnd)
{
    auto groups = BuildDeviceGroups(g_config.groupByParent);

    HMENU menu = CreatePopupMenu();
    g_menuPortMap.clear();

    AppendMenuW(menu, MF_STRING /* | MF_DISABLED*/, 0, L"List of COM ports");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

    UINT id = ID_DEVICE_BASE;

    if (g_config.groupByParent) {
        for (const auto& pair : groups) {
            const DeviceGroup& group = pair.second;
            HMENU sub = CreatePopupMenu();

            for (const auto& child : group.children) {
                UINT flags = child.portName.empty()
                    ? (MF_STRING | MF_DISABLED)
                    : MF_STRING;

                AppendMenuW(sub, flags, id, child.name.c_str());

                if (!child.portName.empty())
                    g_menuPortMap[id] = child.portName;

                ++id;
            }

            AppendMenuW(
                menu,
                MF_POPUP,
                reinterpret_cast<UINT_PTR>(sub),
                group.parentName.c_str()
            );
        }
    }
    else {
        for (const auto& pair : groups) {
            const DeviceGroup& group = pair.second;

            for (const auto& child : group.children) {
                UINT flags = child.portName.empty()
                    ? (MF_STRING | MF_DISABLED)
                    : MF_STRING;

                AppendMenuW(menu, flags, id, child.name.c_str());

                if (!child.portName.empty())
                    g_menuPortMap[id] = child.portName;

                ++id;
            }
        }
    }

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);

    TrackPopupMenu(
        menu,
        TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_BOTTOMALIGN,
        pt.x,
        pt.y,
        0,
        hwnd,
        nullptr
    );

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

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR cmdLine, int)
{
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
