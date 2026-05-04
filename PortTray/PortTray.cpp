#define UNICODE
#define _UNICODE

#include <windows.h>
#include <shellapi.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <devguid.h>
#include <ntddser.h>

#include <string>
#include <vector>
#include <map>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <regex>

#pragma comment(lib, "Setupapi.lib")
#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Cfgmgr32.lib")
#pragma comment(lib, "User32.lib")
#pragma comment(lib, "Advapi32.lib")

#define WM_TRAYICON       (WM_USER + 1)
#define ID_TRAY_EXIT      1001
#define ID_TRAY_SETTINGS  1002
#define ID_TRAY_ABOUT     1003
#define ID_DEVICE_BASE    2000

struct ChildDevice {
    std::wstring name;
};

struct DeviceGroup {
    std::wstring parentName;
    std::vector<ChildDevice> children;
};

static HWND g_hwnd = nullptr;
static NOTIFYICONDATAW g_nid{};
static bool g_debug = false;
static std::wofstream g_log;

static void Log(const std::wstring& msg) {
    if (!g_debug || !g_log.is_open())
        return;

    SYSTEMTIME st{};
    GetLocalTime(&st);

    g_log
        << L"["
        << st.wYear << L"-"
        << st.wMonth << L"-"
        << st.wDay << L" "
        << st.wHour << L":"
        << st.wMinute << L":"
        << st.wSecond << L"."
        << st.wMilliseconds
        << L"] "
        << msg << std::endl;
}

static void InitDebugLog(LPWSTR cmdLine) {
    std::wstring cmd = cmdLine ? cmdLine : L"";

    if (cmd.find(L"--debug") == std::wstring::npos &&
        cmd.find(L"/debug") == std::wstring::npos) {
        return;
    }

    g_debug = true;

    wchar_t tempPath[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tempPath);

    std::wstring logPath = std::wstring(tempPath) + L"PortTray.log";

    g_log.open(logPath, std::ios::out | std::ios::trunc);

    if (g_log.is_open()) {
        Log(L"PortTray debug logging started");
        Log(L"Log path: " + logPath);
    }
}

static std::wstring GetRegPropString(
    HDEVINFO hDevInfo,
    SP_DEVINFO_DATA& devInfo,
    DWORD prop
) {
    wchar_t buf[1024]{};
    DWORD type = 0;

    if (SetupDiGetDeviceRegistryPropertyW(
        hDevInfo,
        &devInfo,
        prop,
        &type,
        reinterpret_cast<PBYTE>(buf),
        sizeof(buf),
        nullptr
    )) {
        return buf;
    }

    return L"";
}

static std::wstring GetDeviceId(DEVINST devInst) {
    wchar_t buf[MAX_DEVICE_ID_LEN]{};

    if (CM_Get_Device_IDW(devInst, buf, MAX_DEVICE_ID_LEN, 0) == CR_SUCCESS)
        return buf;

    return L"";
}

static std::wstring GetDeviceDescFromDevInst(DEVINST devInst) {
    wchar_t buf[1024]{};
    ULONG size = sizeof(buf);

    CONFIGRET cr = CM_Get_DevNode_Registry_PropertyW(
        devInst,
        CM_DRP_FRIENDLYNAME,
        nullptr,
        buf,
        &size,
        0
    );

    if (cr == CR_SUCCESS)
        return buf;

    ZeroMemory(buf, sizeof(buf));
    size = sizeof(buf);

    cr = CM_Get_DevNode_Registry_PropertyW(
        devInst,
        CM_DRP_DEVICEDESC,
        nullptr,
        buf,
        &size,
        0
    );

    if (cr == CR_SUCCESS)
        return buf;

    return L"Unknown Device";
}

static std::wstring ExtractVidPid(const std::wstring& instanceId) {
    std::wregex re(L"VID_([0-9A-Fa-f]{4}).*PID_([0-9A-Fa-f]{4})");
    std::wsmatch m;

    if (std::regex_search(instanceId, m, re)) {
        std::wstring vid = m[1].str();
        std::wstring pid = m[2].str();

        std::transform(vid.begin(), vid.end(), vid.begin(), ::towupper);
        std::transform(pid.begin(), pid.end(), pid.begin(), ::towupper);

        return L"VID:" + vid + L" PID:" + pid;
    }

    return L"";
}

static std::wstring GetPortName(
    HDEVINFO hDevInfo,
    SP_DEVINFO_DATA& devInfo
) {
    HKEY hKey = SetupDiOpenDevRegKey(
        hDevInfo,
        &devInfo,
        DICS_FLAG_GLOBAL,
        0,
        DIREG_DEV,
        KEY_READ
    );

    if (hKey == INVALID_HANDLE_VALUE)
        return L"";

    wchar_t port[128]{};
    DWORD size = sizeof(port);
    DWORD type = 0;

    LONG ret = RegQueryValueExW(
        hKey,
        L"PortName",
        nullptr,
        &type,
        reinterpret_cast<LPBYTE>(port),
        &size
    );

    RegCloseKey(hKey);

    if (ret == ERROR_SUCCESS && type == REG_SZ)
        return port;

    return L"";
}

static std::wstring StripComSuffix(std::wstring s) {
    size_t pos = s.rfind(L"(COM");
    if (pos != std::wstring::npos) {
        while (pos > 0 && s[pos - 1] == L' ')
            --pos;
        s = s.substr(0, pos);
    }
    return s;
}

static DEVINST FindGroupingParent(DEVINST child) {
    DEVINST current = child;
    DEVINST parent = 0;

    for (int depth = 0; depth < 12; ++depth) {
        if (CM_Get_Parent(&parent, current, 0) != CR_SUCCESS)
            break;

        std::wstring id = GetDeviceId(parent);

        Log(L"Parent candidate: " + id);

        if (id.rfind(L"USB\\", 0) == 0 ||
            id.rfind(L"PCI\\", 0) == 0 ||
            id.rfind(L"ACPI\\", 0) == 0 ||
            id.rfind(L"BTH\\", 0) == 0 ||
            id.rfind(L"BTHENUM\\", 0) == 0 ||
            id.rfind(L"ROOT\\", 0) == 0 ||
            id.rfind(L"SWD\\", 0) == 0) {
            return parent;
        }

        current = parent;
    }

    return child;
}

static std::wstring BuildParentName(DEVINST childDevInst) {
    DEVINST parent = FindGroupingParent(childDevInst);

    std::wstring desc = GetDeviceDescFromDevInst(parent);
    std::wstring id = GetDeviceId(parent);
    std::wstring vidpid = ExtractVidPid(id);

    if (!vidpid.empty())
        desc += L" (" + vidpid + L")";

    Log(L"Group parent: " + desc);
    Log(L"Group parent ID: " + id);

    return desc;
}

static void AddChild(
    std::map<std::wstring, DeviceGroup>& groups,
    const std::wstring& parentName,
    const std::wstring& childName
) {
    if (childName.empty())
        return;

    auto& group = groups[parentName];
    group.parentName = parentName;

    for (const auto& c : group.children) {
        if (_wcsicmp(c.name.c_str(), childName.c_str()) == 0)
            return;
    }

    group.children.push_back({ childName });
}

static void EnumerateComPorts(std::map<std::wstring, DeviceGroup>& groups) {
    HDEVINFO hDevInfo = SetupDiGetClassDevsW(
        &GUID_DEVINTERFACE_COMPORT,
        nullptr,
        nullptr,
        DIGCF_PRESENT | DIGCF_DEVICEINTERFACE
    );

    if (hDevInfo == INVALID_HANDLE_VALUE) {
        Log(L"SetupDiGetClassDevsW COM failed");
        return;
    }

    for (DWORD i = 0;; ++i) {
        SP_DEVICE_INTERFACE_DATA ifData{};
        ifData.cbSize = sizeof(ifData);

        if (!SetupDiEnumDeviceInterfaces(
            hDevInfo,
            nullptr,
            &GUID_DEVINTERFACE_COMPORT,
            i,
            &ifData
        )) {
            break;
        }

        DWORD required = 0;

        SetupDiGetDeviceInterfaceDetailW(
            hDevInfo,
            &ifData,
            nullptr,
            0,
            &required,
            nullptr
        );

        std::vector<BYTE> buffer(required);

        auto detail =
            reinterpret_cast<PSP_DEVICE_INTERFACE_DETAIL_DATA_W>(
                buffer.data()
                );

        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);

        SP_DEVINFO_DATA devInfo{};
        devInfo.cbSize = sizeof(devInfo);

        if (!SetupDiGetDeviceInterfaceDetailW(
            hDevInfo,
            &ifData,
            detail,
            required,
            nullptr,
            &devInfo
        )) {
            continue;
        }

        std::wstring friendly =
            GetRegPropString(hDevInfo, devInfo, SPDRP_FRIENDLYNAME);

        if (friendly.empty())
            friendly = GetRegPropString(hDevInfo, devInfo, SPDRP_DEVICEDESC);

        std::wstring parent = BuildParentName(devInfo.DevInst);

        Log(L"COM child: " + friendly);

        AddChild(groups, parent, friendly);
    }

    SetupDiDestroyDeviceInfoList(hDevInfo);
}

static void EnumerateModems(std::map<std::wstring, DeviceGroup>& groups) {
    HDEVINFO hDevInfo = SetupDiGetClassDevsW(
        &GUID_DEVCLASS_MODEM,
        nullptr,
        nullptr,
        DIGCF_PRESENT
    );

    if (hDevInfo == INVALID_HANDLE_VALUE) {
        Log(L"SetupDiGetClassDevsW modem failed");
        return;
    }

    for (DWORD i = 0;; ++i) {
        SP_DEVINFO_DATA devInfo{};
        devInfo.cbSize = sizeof(devInfo);

        if (!SetupDiEnumDeviceInfo(hDevInfo, i, &devInfo))
            break;

        std::wstring friendly =
            GetRegPropString(hDevInfo, devInfo, SPDRP_FRIENDLYNAME);

        if (friendly.empty())
            friendly = GetRegPropString(hDevInfo, devInfo, SPDRP_DEVICEDESC);

        std::wstring port = GetPortName(hDevInfo, devInfo);

        friendly = StripComSuffix(friendly);

        if (!port.empty()) {
            friendly += L"(";
            friendly += port;
            friendly += L")";
        }

        std::wstring parent = BuildParentName(devInfo.DevInst);

        Log(L"Modem child: " + friendly);

        AddChild(groups, parent, friendly);
    }

    SetupDiDestroyDeviceInfoList(hDevInfo);
}

static std::map<std::wstring, DeviceGroup> BuildDeviceGroups() {
    std::map<std::wstring, DeviceGroup> groups;

    EnumerateComPorts(groups);
    EnumerateModems(groups);

    return groups;
}

static void ShowDynamicMenu(HWND hwnd) {
    auto groups = BuildDeviceGroups();

    HMENU menu = CreatePopupMenu();

    AppendMenuW(menu, MF_STRING | MF_DISABLED, 0, L"List of com ports");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

    UINT id = ID_DEVICE_BASE;

    for (const auto& pair : groups) {
        const DeviceGroup& group = pair.second;

        HMENU sub = CreatePopupMenu();

        for (const auto& child : group.children) {
            AppendMenuW(
                sub,
                MF_STRING | MF_DISABLED,
                id++,
                child.name.c_str()
            );
        }

        AppendMenuW(
            menu,
            MF_POPUP,
            reinterpret_cast<UINT_PTR>(sub),
            group.parentName.c_str()
        );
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

static void ShowStaticMenu(HWND hwnd) {
    HMENU menu = CreatePopupMenu();

    AppendMenuW(menu, MF_STRING, ID_TRAY_SETTINGS, L"Settings");
    AppendMenuW(menu, MF_STRING, ID_TRAY_ABOUT, L"About");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"Exit");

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
static void AddTrayIcon(HWND hwnd) {
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = hwnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = LoadIcon(nullptr, IDI_APPLICATION);

    wcscpy_s(g_nid.szTip, L"PortTray");

    Shell_NotifyIconW(NIM_ADD, &g_nid);
}

static void RemoveTrayIcon() {
    Shell_NotifyIconW(NIM_DELETE, &g_nid);
}

static LRESULT CALLBACK WndProc(
    HWND hwnd,
    UINT msg,
    WPARAM wParam,
    LPARAM lParam
) {
    switch (msg) {
    case WM_CREATE:
        AddTrayIcon(hwnd);
        return 0;

    case WM_TRAYICON:
        if (lParam == WM_LBUTTONUP) {
            ShowDynamicMenu(hwnd);
        }
        else if (lParam == WM_RBUTTONUP) {
            ShowStaticMenu(hwnd);
        }
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case ID_TRAY_SETTINGS:
            return 0;

        case ID_TRAY_ABOUT:
            return 0;

        case ID_TRAY_EXIT:
            DestroyWindow(hwnd);
            return 0;
        }
        return 0;

    case WM_DESTROY:
        RemoveTrayIcon();
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(
    HINSTANCE hInstance,
    HINSTANCE,
    PWSTR cmdLine,
    int
) {
    InitDebugLog(cmdLine);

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
        nullptr
    );

    if (!g_hwnd)
        return 1;

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    Log(L"PortTray exiting");

    if (g_log.is_open())
        g_log.close();

    return 0;
}