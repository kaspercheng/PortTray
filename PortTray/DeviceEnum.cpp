#define UNICODE
#define _UNICODE

#include "DeviceEnum.h"
#include "Helpers.h"

#include <windows.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <devguid.h>
#include <ntddser.h>

#include <algorithm>
#include <regex>
#include <vector>

#pragma comment(lib, "Setupapi.lib")
#pragma comment(lib, "Cfgmgr32.lib")

static std::wstring GetRegPropString(HDEVINFO hDevInfo, SP_DEVINFO_DATA& devInfo, DWORD prop)
{
    wchar_t buf[1024]{};
    DWORD type = 0;

    if (SetupDiGetDeviceRegistryPropertyW(
        hDevInfo,
        &devInfo,
        prop,
        &type,
        reinterpret_cast<PBYTE>(buf),
        sizeof(buf),
        nullptr)) {
        return buf;
    }

    return L"";
}

static std::wstring GetDeviceId(DEVINST devInst)
{
    wchar_t buf[MAX_DEVICE_ID_LEN]{};

    if (CM_Get_Device_IDW(devInst, buf, MAX_DEVICE_ID_LEN, 0) == CR_SUCCESS)
        return buf;

    return L"";
}

static std::wstring GetDeviceDescFromDevInst(DEVINST devInst)
{
    wchar_t buf[1024]{};
    ULONG size = sizeof(buf);

    CONFIGRET cr = CM_Get_DevNode_Registry_PropertyW(
        devInst,
        CM_DRP_FRIENDLYNAME,
        nullptr,
        buf,
        &size,
        0);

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
        0);

    if (cr == CR_SUCCESS)
        return buf;

    return L"Unknown Device";
}

static std::wstring ExtractVidPid(const std::wstring& instanceId)
{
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

static std::wstring GetPortName(HDEVINFO hDevInfo, SP_DEVINFO_DATA& devInfo)
{
    HKEY hKey = SetupDiOpenDevRegKey(
        hDevInfo,
        &devInfo,
        DICS_FLAG_GLOBAL,
        0,
        DIREG_DEV,
        KEY_READ);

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
        &size);

    RegCloseKey(hKey);

    if (ret == ERROR_SUCCESS && type == REG_SZ)
        return port;

    return L"";
}

static std::wstring StripComSuffix(std::wstring s)
{
    size_t pos = s.rfind(L"(COM");
    if (pos != std::wstring::npos) {
        while (pos > 0 && s[pos - 1] == L' ')
            --pos;
        s = s.substr(0, pos);
    }
    return s;
}

static DEVINST FindGroupingParent(DEVINST child)
{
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

static std::wstring BuildParentName(DEVINST childDevInst)
{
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

static std::wstring MakeFlatGroupName(const std::wstring& portName)
{
    if (_wcsicmp(portName.c_str(), L"COM1") == 0 || _wcsicmp(portName.c_str(), L"COM2") == 0)
        return L"COM / Modem Devices";

    return L"COM / Modem Devices";
}

static void AddChild(
    std::map<std::wstring, DeviceGroup>& groups,
    const std::wstring& parentName,
    const ChildDevice& child)
{
    if (child.name.empty())
        return;

    auto& group = groups[parentName];
    group.parentName = parentName;

    for (const auto& c : group.children) {
        if (_wcsicmp(c.name.c_str(), child.name.c_str()) == 0)
            return;
    }

    group.children.push_back(child);
}

static void EnumerateComPorts(std::map<std::wstring, DeviceGroup>& groups, bool groupByParent)
{
    HDEVINFO hDevInfo = SetupDiGetClassDevsW(
        &GUID_DEVINTERFACE_COMPORT,
        nullptr,
        nullptr,
        DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);

    if (hDevInfo == INVALID_HANDLE_VALUE) {
        Log(L"SetupDiGetClassDevsW COM failed");
        return;
    }

    for (DWORD i = 0;; ++i) {
        SP_DEVICE_INTERFACE_DATA ifData{};
        ifData.cbSize = sizeof(ifData);

        if (!SetupDiEnumDeviceInterfaces(hDevInfo, nullptr, &GUID_DEVINTERFACE_COMPORT, i, &ifData))
            break;

        DWORD required = 0;
        SetupDiGetDeviceInterfaceDetailW(hDevInfo, &ifData, nullptr, 0, &required, nullptr);

        std::vector<BYTE> buffer(required);
        auto detail = reinterpret_cast<PSP_DEVICE_INTERFACE_DETAIL_DATA_W>(buffer.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);

        SP_DEVINFO_DATA devInfo{};
        devInfo.cbSize = sizeof(devInfo);

        if (!SetupDiGetDeviceInterfaceDetailW(hDevInfo, &ifData, detail, required, nullptr, &devInfo))
            continue;

        std::wstring friendly = GetRegPropString(hDevInfo, devInfo, SPDRP_FRIENDLYNAME);
        if (friendly.empty())
            friendly = GetRegPropString(hDevInfo, devInfo, SPDRP_DEVICEDESC);

        std::wstring port = GetPortName(hDevInfo, devInfo);
        std::wstring parent = groupByParent ? BuildParentName(devInfo.DevInst) : MakeFlatGroupName(port);

        Log(L"COM child: " + friendly + L" port=" + port);
        AddChild(groups, parent, { friendly, port });
    }

    SetupDiDestroyDeviceInfoList(hDevInfo);
}

static void EnumerateModems(std::map<std::wstring, DeviceGroup>& groups, bool groupByParent)
{
    HDEVINFO hDevInfo = SetupDiGetClassDevsW(&GUID_DEVCLASS_MODEM, nullptr, nullptr, DIGCF_PRESENT);

    if (hDevInfo == INVALID_HANDLE_VALUE) {
        Log(L"SetupDiGetClassDevsW modem failed");
        return;
    }

    for (DWORD i = 0;; ++i) {
        SP_DEVINFO_DATA devInfo{};
        devInfo.cbSize = sizeof(devInfo);

        if (!SetupDiEnumDeviceInfo(hDevInfo, i, &devInfo))
            break;

        std::wstring friendly = GetRegPropString(hDevInfo, devInfo, SPDRP_FRIENDLYNAME);
        if (friendly.empty())
            friendly = GetRegPropString(hDevInfo, devInfo, SPDRP_DEVICEDESC);

        std::wstring port = GetPortName(hDevInfo, devInfo);

        friendly = StripComSuffix(friendly);
        if (!port.empty()) {
            friendly += L"(";
            friendly += port;
            friendly += L")";
        }

        std::wstring parent = groupByParent ? BuildParentName(devInfo.DevInst) : MakeFlatGroupName(port);

        Log(L"Modem child: " + friendly + L" port=" + port);
        AddChild(groups, parent, { friendly, port });
    }

    SetupDiDestroyDeviceInfoList(hDevInfo);
}

std::map<std::wstring, DeviceGroup> BuildDeviceGroups(bool groupByParent)
{
    std::map<std::wstring, DeviceGroup> groups;

    EnumerateComPorts(groups, groupByParent);
    EnumerateModems(groups, groupByParent);

    return groups;
}
