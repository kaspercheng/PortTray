#pragma once

#include <windows.h>
#include <string>
#include <vector>

#include "Resource.h"

#define WM_TRAYICON       (WM_USER + 1)
#define ID_TRAY_EXIT      40010
#define ID_TRAY_SETTINGS  40011
#define ID_TRAY_ABOUT     40012
#define ID_DEVICE_BASE    41000

struct ChildDevice {
    std::wstring name;      // Display name, e.g. Quectel USB AT Port (COM16)
    std::wstring portName;  // Raw COM port, e.g. COM16
};

struct DeviceGroup {
    std::wstring parentName;
    std::vector<ChildDevice> children;
};
